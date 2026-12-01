#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdint.h>
#include <stdbool.h>

// Uncomment to print button presses/releases to the Serial Monitor
// #define BUTTONS_DEBUG

// Each button gets one bit in the held/pressed/released masks below.
typedef enum {
    BTN_DPAD_UP = 0,
    BTN_DPAD_DOWN,
    BTN_DPAD_LEFT,
    BTN_DPAD_RIGHT,
    BTN_A,
    BTN_B,
    BTN_LEFT_STICK,    // clicking the left stick down
    BTN_RIGHT_STICK,   // clicking the right stick down
    NUM_BUTTONS
} button_id_t;

#define BUTTON_BIT(id)   (1u << (id))

typedef struct {
    uint16_t held;       // bit set = button is down right now
    uint16_t pressed;    // bit set = button went down on the latest read
    uint16_t released;   // bit set = button came up on the latest read
} buttons_state_t;

extern buttons_state_t buttons;

void buttons_set(void);     // pins as inputs with pull-ups
void buttons_read(void);    // sample + debounce, update `buttons`
void buttons_react(void);   // send button events to the game
void buttons_task(void);    // infinite 200 Hz read/react loop

#endif
