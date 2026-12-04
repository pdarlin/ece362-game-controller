//DONE: Initialize ADC inputs
//DONE: Read X and Y axes
//DONE: Handle joystick dead zones
//DONE: Act like a D-pad and send it to the game (joystick_react + joystick_send)

//include other files
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "joystick.h"
#include "pins.h"


//Pins (from pins.h) "Chage pins here"
//Joystick axes must be ADC pins. On the RP2350B, ADC channel n is GP(40 + n), so GP40-47.
//Uses the LEFT joystick. For the right one, use JOYSTICK_R_X_PIN / JOYSTICK_R_Y_PIN (GP45 / GP47).
#define ADC_FIRST_PIN        40
#define STICK_X_PIN          JOYSTICK_L_X_PIN   // GPIO40 = ADC0
#define STICK_Y_PIN          JOYSTICK_L_Y_PIN   // GPIO41 = ADC1

#if STICK_X_PIN < 40 || STICK_X_PIN > 47 || STICK_Y_PIN < 40 || STICK_Y_PIN > 47
#error "Joystick X/Y must be on GP40-GP47 (the RP2350B ADC pins)"
#endif

//Tuning
#define ADC_MAX_COUNTS         4095  // 12-bit ADC
#define STICK_MAX              127   // largest stick value in either direction
#define STICK_DEADZONE_COUNTS  120   // counts around center that count as "not moved" (~3%)
#define STICK_EDGE_MARGIN      80    // most sticks never quite reach 0 or 4095
#define STICK_OVERSAMPLES      4     // ADC reads averaged per axis to cut noise
#define CENTER_CAL_SAMPLES     32    // samples averaged when finding the center
#define JOYSTICK_PERIOD_MS     5     // 200 Hz update rate

//D-pad tuning (same 64 the menu and snake use, so they all agree)
#define DPAD_PRESS          64    // pushed past this = that direction
#define DPAD_RELEASE        32    // has to drop under this before it lets go
#define DPAD_SWITCH_MARGIN  24    // another direction must be this much stronger to take over

//Axis bookkeeping (same order as the arrays below)
enum { AXIS_X = 0, AXIS_Y, NUM_AXES };

static const uint axis_pins[NUM_AXES] =
{
    STICK_X_PIN, STICK_Y_PIN
};

//Flip either of these if a direction comes out backwards.
//Most modules read lower when pushed up, so Y starts flipped (+ = up).
static const bool axis_inverted[NUM_AXES] = { false, true };

//Shared state
joystick_state_t joystick;

//Private state
static uint16_t axis_center_counts[NUM_AXES];   // resting value of each axis


//ADC helper: average a few reads of one axis
static uint16_t read_axis_counts(int axis)
{
    uint32_t total_counts = 0;

    adc_select_input(axis_pins[axis] - ADC_FIRST_PIN);   // pin -> channel number

    for (int sample = 0; sample < STICK_OVERSAMPLES; sample++)
    {
        total_counts += adc_read();
    }

    return total_counts / STICK_OVERSAMPLES;
}

//Turn a raw ADC reading into -127..127, using that axis's measured center
static int8_t counts_to_stick(uint16_t counts, uint16_t center_counts, bool inverted)
{
    int offset_counts = (int)counts - (int)center_counts;
    int range_counts;

    //the center is rarely exactly 2048, so each side gets its own range
    if (offset_counts > 0)
    {
        range_counts = (ADC_MAX_COUNTS - STICK_EDGE_MARGIN) - center_counts;
    }
    else
    {
        range_counts = center_counts - STICK_EDGE_MARGIN;
    }

    int distance_past_deadzone = abs(offset_counts) - STICK_DEADZONE_COUNTS;
    int usable_range = range_counts - STICK_DEADZONE_COUNTS;

    if (distance_past_deadzone <= 0 || usable_range <= 0)
    {
        return 0;
    }

    int stick_value = distance_past_deadzone * STICK_MAX / usable_range;

    if (stick_value > STICK_MAX)
    {
        stick_value = STICK_MAX;
    }

    if (offset_counts < 0)
    {
        stick_value = -stick_value;
    }

    if (inverted)
    {
        stick_value = -stick_value;
    }

    return (int8_t)stick_value;
}


//D-pad helper: pick ONE direction from an x/y stick (+x = right, +y = up).
//Keeps the current direction until the stick clearly lets go or clearly points
//somewhere else, so a diagonal push doesn't flicker between two directions.
direction_t dpad_update(direction_t current, int x, int y)
{
    //strongest direction right now
    direction_t strongest;
    int strongest_amount;

    if (abs(x) >= abs(y))
    {
        strongest = (x > 0) ? DIR_RIGHT : DIR_LEFT;
        strongest_amount = abs(x);
    }
    else
    {
        strongest = (y > 0) ? DIR_UP : DIR_DOWN;
        strongest_amount = abs(y);
    }

    //how far the stick is still pushed the way we're already going
    int current_amount = 0;

    switch (current)
    {
        case DIR_UP:    current_amount =  y; break;
        case DIR_DOWN:  current_amount = -y; break;
        case DIR_RIGHT: current_amount =  x; break;
        case DIR_LEFT:  current_amount = -x; break;
        default:        break;
    }

    if (current != DIR_NONE && current_amount >= DPAD_RELEASE)
    {
        //still held this way: only switch if another way is clearly stronger
        if (strongest != current &&
            strongest_amount >= DPAD_PRESS &&
            strongest_amount >= current_amount + DPAD_SWITCH_MARGIN)
        {
            return strongest;
        }

        return current;
    }

    return (strongest_amount >= DPAD_PRESS) ? strongest : DIR_NONE;
}

//D-pad helper: direction -> full-push stick values the menu and snake understand
void dpad_to_stick(direction_t dir, int8_t *x, int8_t *y)
{
    *x = 0;
    *y = 0;

    switch (dir)
    {
        case DIR_UP:    *y =  STICK_MAX; break;
        case DIR_DOWN:  *y = -STICK_MAX; break;
        case DIR_RIGHT: *x =  STICK_MAX; break;
        case DIR_LEFT:  *x = -STICK_MAX; break;
        default:        break;
    }
}


//Setup the joystick
void joystick_set(void)
{
    //set joystick pins as ADC inputs
    adc_init();

    for (int axis = 0; axis < NUM_AXES; axis++)
    {
        adc_gpio_init(axis_pins[axis]);
    }

    joystick.stick_x = 0;
    joystick.stick_y = 0;
    joystick.dir     = DIR_NONE;

    //find where the stick rests
    joystick_set_center();
}

//Don't touch the stick while this runs (~0.1 s). That position becomes "centered".
void joystick_set_center(void)
{
    for (int axis = 0; axis < NUM_AXES; axis++)
    {
        uint32_t total_counts = 0;

        for (int sample = 0; sample < CENTER_CAL_SAMPLES; sample++)
        {
            total_counts += read_axis_counts(axis);
            sleep_ms(1);
        }

        axis_center_counts[axis] = total_counts / CENTER_CAL_SAMPLES;
    }
}

//Have it read the stick
void joystick_read(void)
{
    joystick.stick_x = counts_to_stick(read_axis_counts(AXIS_X), axis_center_counts[AXIS_X], axis_inverted[AXIS_X]);
    joystick.stick_y = counts_to_stick(read_axis_counts(AXIS_Y), axis_center_counts[AXIS_Y], axis_inverted[AXIS_Y]);
}

//React to any changes: the stick acts like a D-pad (one direction at a time)
void joystick_react(void)
{
    joystick.dir = dpad_update(joystick.dir, joystick.stick_x, joystick.stick_y);
}

//Send information out: called by main.c once per frame while building game_input_t.
//The D-pad direction goes out as a full push, so the menu moves up/down
//and the snake turns, exactly like a real D-pad.
void joystick_send(game_input_t *in)
{
    dpad_to_stick(joystick.dir, &in->left_x, &in->left_y);

    in->right_x = 0;   // only one joystick now
    in->right_y = 0;
}

//function to constantly read the joystick while the controller is used (handy for testing alone)
void joystick_task(void)
{
    absolute_time_t next_read_time = get_absolute_time();

    #ifdef JOYSTICK_DEBUG
    static const char *dir_names[] = { "-", "UP", "DOWN", "LEFT", "RIGHT" };
    direction_t last_dir = DIR_NONE;
    #endif

    for (;;)
    {
        joystick_read();
        joystick_react();

        //debugger to help: prints whenever the D-pad direction changes
        #ifdef JOYSTICK_DEBUG
        if (joystick.dir != last_dir)
        {
            last_dir = joystick.dir;
            printf("stick (%4d, %4d)  ->  %s\r\n",
                   joystick.stick_x, joystick.stick_y, dir_names[joystick.dir]);
        }
        #endif

        next_read_time = delayed_by_ms(next_read_time, JOYSTICK_PERIOD_MS);
        sleep_until(next_read_time);
    }
}
