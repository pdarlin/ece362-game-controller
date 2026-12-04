// DONE: Implement action button inputs (A = accept/yes, B = decline/no)
// DONE: Configure GPIO pins
// DONE: Add button debouncing
// DONE: Detect button presses and releases
// DONE: React to any changes and send information out (buttons_react + buttons_send)

//include other files
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "pico/sync.h"
#include "hardware/gpio.h"
#include "buttons.h"
#include "pins.h"


//Pins (from pins.h) "change pins here as needed"
//A and B use two of the PCB's D-pad switches. Swap in DPAD_SW3_PIN / DPAD_SW4_PIN,
//or JOYSTICK_L_SW_PIN (pressing the stick down), if a different switch should be A or B.
#define BUTTON_A_PIN          DPAD_SW1_PIN   // GPIO30  accept / yes
#define BUTTON_B_PIN          DPAD_SW2_PIN   // GPIO29  decline / no

//1 = button connects the pin to GND when pressed (internal pull-up, reads 0 when pressed)
//0 = button connects the pin to 3.3V when pressed (internal pull-down, reads 1 when pressed)
#define BUTTONS_ACTIVE_LOW    1

//Tuning
#define BUTTONS_PERIOD_MS     5   // 200 Hz update rate
#define DEBOUNCE_READS        3   // a change must last 3 reads (3 x 5 ms = 15 ms)

//Must be in the same order as button_id_t in buttons.h
static const uint button_pins[NUM_BUTTONS] =
{
    BUTTON_A_PIN, BUTTON_B_PIN
};

#ifdef BUTTONS_DEBUG
static const char *button_names[NUM_BUTTONS] =
{
    "A", "B"
};
#endif

//Shared state
buttons_state_t buttons;

//Private state
static uint16_t debounced_held;                 // stable button states, one bit each
static uint8_t  disagree_count[NUM_BUTTONS];    // reads in a row that differ from debounced_held

//Buttons are read every 5 ms but the game only runs ~30 times a second.
//Presses/releases are saved here until buttons_send() hands them to the game,
//so a quick tap between two frames is never lost.
static uint16_t unsent_pressed;
static uint16_t unsent_released;
static critical_section_t unsent_lock;          // safe even if reading runs on the other core


//GPIO helper: which buttons are down right now (not debounced)
static uint16_t read_buttons_raw(void)
{
    uint64_t pin_levels = gpio_get_all64();   // one snapshot of every pin
    uint16_t raw_held = 0;

    for (int button = 0; button < NUM_BUTTONS; button++)
    {
        bool pin_is_high = ((pin_levels >> button_pins[button]) & 1u) != 0;
        bool pressed = BUTTONS_ACTIVE_LOW ? !pin_is_high : pin_is_high;

        if (pressed)
        {
            raw_held |= BUTTON_BIT(button);
        }
    }

    return raw_held;
}

//A button only changes state after it reads the new way DEBOUNCE_READS times in a row.
//This hides the bouncing a mechanical button does for a few ms when pressed.
static void debounce_buttons(uint16_t raw_held)
{
    uint16_t newly_pressed  = 0;
    uint16_t newly_released = 0;

    for (int button = 0; button < NUM_BUTTONS; button++)
    {
        uint16_t button_bit = BUTTON_BIT(button);
        bool raw_down    = raw_held & button_bit;
        bool stable_down = debounced_held & button_bit;

        if (raw_down == stable_down)
        {
            disagree_count[button] = 0;
            continue;
        }

        disagree_count[button]++;

        if (disagree_count[button] >= DEBOUNCE_READS)
        {
            disagree_count[button] = 0;
            debounced_held ^= button_bit;   // flip to the new state

            if (raw_down)
            {
                newly_pressed |= button_bit;
            }
            else
            {
                newly_released |= button_bit;
            }
        }
    }

    buttons.held     = debounced_held;
    buttons.pressed  = newly_pressed;
    buttons.released = newly_released;
}

//Setup the buttons
void buttons_set(void)
{
    //set button pins as inputs with pull-ups (or pull-downs if the buttons go to 3.3V)
    for (int button = 0; button < NUM_BUTTONS; button++)
    {
        gpio_init(button_pins[button]);
        gpio_set_dir(button_pins[button], GPIO_IN);

        #if BUTTONS_ACTIVE_LOW
        gpio_pull_up(button_pins[button]);
        #else
        gpio_pull_down(button_pins[button]);   // see RP2350 erratum E9 if a button "sticks" pressed
        #endif

        disagree_count[button] = 0;
    }

    critical_section_init(&unsent_lock);
    debounced_held  = 0;
    unsent_pressed  = 0;
    unsent_released = 0;
    sleep_ms(10);   // let the pull-ups settle before the first read
}

//Have it read the buttons
void buttons_read(void)
{
    debounce_buttons(read_buttons_raw());
}

//React to any changes: save them until the game asks for them
void buttons_react(void)
{
    if (buttons.pressed == 0 && buttons.released == 0)
    {
        return;   // nothing changed on this read
    }

    critical_section_enter_blocking(&unsent_lock);
    unsent_pressed  |= buttons.pressed;
    unsent_released |= buttons.released;
    critical_section_exit(&unsent_lock);
}

//Send information out: called by main.c once per frame while building game_input_t.
//The menu and snake check these with BUTTON_BIT(BTN_A) / BUTTON_BIT(BTN_B).
void buttons_send(game_input_t *in)
{
    critical_section_enter_blocking(&unsent_lock);

    in->held     = buttons.held;
    in->pressed  = unsent_pressed;    // every press since the last frame
    in->released = unsent_released;

    unsent_pressed  = 0;              // handed over, start collecting again
    unsent_released = 0;

    critical_section_exit(&unsent_lock);
}

//function to constantly read the buttons while the controller is used (handy for testing alone)
void buttons_task(void)
{
    absolute_time_t next_read_time = get_absolute_time();

    for (;;)
    {
        buttons_read();
        buttons_react();

        //debugger to help
        #ifdef BUTTONS_DEBUG
        for (int button = 0; button < NUM_BUTTONS; button++)
        {
            if (buttons.pressed & BUTTON_BIT(button))
            {
                printf("Pressed: %s\r\n", button_names[button]);
            }
            if (buttons.released & BUTTON_BIT(button))
            {
                printf("Released: %s\r\n", button_names[button]);
            }
        }
        #endif

        next_read_time = delayed_by_ms(next_read_time, BUTTONS_PERIOD_MS);
        sleep_until(next_read_time);
    }
}
