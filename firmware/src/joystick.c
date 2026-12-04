//DONE: Initialize ADC inputs
//DONE: Read X and Y axes
//DONE: Handle joystick dead zones
//TODO: send `joysticks` to the game (same way as the gyro stick values)

//include other files
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "joystick.h"
#include "pins.h"


//Pins
//Joystick axes must be ADC pins. On the RP2350B, ADC channel n is GP(40 + n). "Chage pins here"
#define ADC_FIRST_PIN        40
#define LEFT_STICK_X_PIN     JOYSTICK_L_X_PIN   // GPIO40 = ADC0
#define LEFT_STICK_Y_PIN     JOYSTICK_L_Y_PIN   // GPIO41 = ADC1
#define RIGHT_STICK_X_PIN    JOYSTICK_R_X_PIN   // GPIO45 = ADC5
#define RIGHT_STICK_Y_PIN    JOYSTICK_R_Y_PIN   // GPIO47 = ADC7

//Tuning
#define ADC_MAX_COUNTS         4095  // 12-bit ADC
#define STICK_MAX              127   // largest stick value in either direction
#define STICK_DEADZONE_COUNTS  120   // counts around center that count as "not moved" (~3%)
#define STICK_EDGE_MARGIN      80    // most sticks never quite reach 0 or 4095
#define STICK_OVERSAMPLES      4     // ADC reads averaged per axis to cut noise
#define CENTER_CAL_SAMPLES     32    // samples averaged when finding each center
#define JOYSTICK_PERIOD_MS     5     // 200 Hz update rate

//Axis bookkeeping (same order as the arrays below)
enum { LEFT_X = 0, LEFT_Y, RIGHT_X, RIGHT_Y, NUM_AXES };

static const uint axis_pins[NUM_AXES] =
{
    LEFT_STICK_X_PIN, LEFT_STICK_Y_PIN, RIGHT_STICK_X_PIN, RIGHT_STICK_Y_PIN
};

//Flip any of these if a direction comes out backwards.
static const bool axis_inverted[NUM_AXES] = { false, true, false, true };

//Shared state
joystick_state_t joysticks;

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

//Setup the joysticks
void joystick_set(void)
{
    //set joystick pins as ADC inputs
    adc_init();

    for (int axis = 0; axis < NUM_AXES; axis++)
    {
        adc_gpio_init(axis_pins[axis]);
    }

    //find where each stick rests
    joystick_set_center();
}

//Don't touch the sticks while this runs (~0.1 s). That position becomes "centered".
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

//Have it read the sticks
void joystick_read(void)
{
    uint16_t axis_counts[NUM_AXES];

    for (int axis = 0; axis < NUM_AXES; axis++)
    {
        axis_counts[axis] = read_axis_counts(axis);
    }

    joysticks.left_stick_x  = counts_to_stick(axis_counts[LEFT_X],  axis_center_counts[LEFT_X],  axis_inverted[LEFT_X]);
    joysticks.left_stick_y  = counts_to_stick(axis_counts[LEFT_Y],  axis_center_counts[LEFT_Y],  axis_inverted[LEFT_Y]);
    joysticks.right_stick_x = counts_to_stick(axis_counts[RIGHT_X], axis_center_counts[RIGHT_X], axis_inverted[RIGHT_X]);
    joysticks.right_stick_y = counts_to_stick(axis_counts[RIGHT_Y], axis_center_counts[RIGHT_Y], axis_inverted[RIGHT_Y]);
}

//React to any changes and send information out
void joystick_react(void)
{
    //TODO: send `joysticks` to the game (same way as the gyro stick values)
}

//function to constantly read the joysticks while the controller is used
void joystick_task(void)
{
    absolute_time_t next_read_time = get_absolute_time();

    #ifdef JOYSTICK_DEBUG
    int reads_since_print = 0;
    #endif

    for (;;)
    {
        joystick_read();
        joystick_react();

        //debugger to help
        /*#ifdef JOYSTICK_DEBUG
        if (++reads_since_print >= 20)   // ~10 times/second
        {
            reads_since_print = 0;
            printf("L (%4d, %4d)   R (%4d, %4d)\r\n",
                   joysticks.left_stick_x, joysticks.left_stick_y,
                   joysticks.right_stick_x, joysticks.right_stick_y);
        }
        #endif*/

        next_read_time = delayed_by_ms(next_read_time, JOYSTICK_PERIOD_MS);
        sleep_until(next_read_time);
    }
}
