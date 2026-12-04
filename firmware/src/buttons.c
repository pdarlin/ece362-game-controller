// DONE: Implement D-pad and action button inputs
// DONE: Configure GPIO pins
// DONE: Add button debouncing
// DONE: Detect button presses and releases
// TODO: React to any changes and send information out

//include other files
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "buttons.h"
#include "pins.h"


//Pins
//Buttons are wired pin -> button -> GND (active low, internal pull-ups) "change pins here as needed"
//The PCB has no D-pad cross: its four switches are two pairs (pin numbers are in pins.h).
//  bottom-left pair: SW101 (outer) and SW102 (inner) -> spare, reported as D-pad left/right
//  top-right pair:   SW103 (inner) = B, SW104 (outer) = A
//Steering comes from the left stick, so D-pad up/down have no switch.
#define NO_PIN                0xFF
#define DPAD_UP_PIN           NO_PIN
#define DPAD_DOWN_PIN         NO_PIN
#define DPAD_LEFT_PIN         DPAD_SW1_PIN        // GPIO30, SW101
#define DPAD_RIGHT_PIN        DPAD_SW2_PIN        // GPIO29, SW102
#define BUTTON_A_PIN          DPAD_SW4_PIN        // GPIO1,  SW104
#define BUTTON_B_PIN          DPAD_SW3_PIN        // GPIO4,  SW103
#define LEFT_STICK_CLICK_PIN  JOYSTICK_L_SW_PIN   // GPIO26, the "SW" pin on the left joystick module
#define RIGHT_STICK_CLICK_PIN JOYSTICK_R_SW_PIN   // GPIO3,  the "SW" pin on the right joystick module

//Tuning
#define BUTTONS_PERIOD_MS     5   // 200 Hz update rate
#define DEBOUNCE_READS        3   // a change must last 3 reads (3 x 5 ms = 15 ms)

//Must be in the same order as button_id_t in buttons.h
static const uint button_pins[NUM_BUTTONS] =
{
    DPAD_UP_PIN, DPAD_DOWN_PIN, DPAD_LEFT_PIN, DPAD_RIGHT_PIN,
    BUTTON_A_PIN, BUTTON_B_PIN,
    LEFT_STICK_CLICK_PIN, RIGHT_STICK_CLICK_PIN
};

#ifdef BUTTONS_DEBUG
static const char *button_names[NUM_BUTTONS] =
{
    "UP", "DOWN", "LEFT", "RIGHT", "A", "B", "L-STICK", "R-STICK"
};
#endif

//Shared state
buttons_state_t buttons;

//Private state
static uint16_t debounced_held;                 // stable button states, one bit each
static uint8_t  disagree_count[NUM_BUTTONS];    // reads in a row that differ from debounced_held


//GPIO helper: which buttons are down right now (not debounced)
static uint16_t read_buttons_raw(void)
{
    uint64_t pin_levels = gpio_get_all64();   // one snapshot of every pin
    uint16_t raw_held = 0;

    for (int button = 0; button < NUM_BUTTONS; button++)
    {
        if (button_pins[button] == NO_PIN)
        {
            continue;   // no switch on the board for this one
        }

        bool pin_is_low = ((pin_levels >> button_pins[button]) & 1u) == 0;

        if (pin_is_low)   // active low: pressed pulls the pin to GND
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
    //set button pins as inputs with pull-ups
    for (int button = 0; button < NUM_BUTTONS; button++)
    {
        disagree_count[button] = 0;

        if (button_pins[button] == NO_PIN)
        {
            continue;
        }

        gpio_init(button_pins[button]);
        gpio_set_dir(button_pins[button], GPIO_IN);
        gpio_pull_up(button_pins[button]);
    }

    debounced_held = 0;
    sleep_ms(10);   // let the pull-ups settle before the first read
}

//Have it read the buttons
void buttons_read(void)
{
    debounce_buttons(read_buttons_raw());
}

//React to any changes and send information out
void buttons_react(void)
{
    //Check a button like this:
    //  if (buttons.pressed & BUTTON_BIT(BTN_A))   -> A was just pressed
    //  if (buttons.held    & BUTTON_BIT(BTN_A))   -> A is being held

    //TODO: send `buttons` to the game (same way as the gyro stick values)
}

//function to constantly read the buttons while the controller is used
void buttons_task(void)
{
    absolute_time_t next_read_time = get_absolute_time();

    for (;;)
    {
        buttons_read();
        buttons_react();

        //debugger to help
        /*#ifdef BUTTONS_DEBUG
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
        #endif*/

        next_read_time = delayed_by_ms(next_read_time, BUTTONS_PERIOD_MS);
        sleep_until(next_read_time);
    }
}
