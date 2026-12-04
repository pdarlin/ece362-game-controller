#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdint.h>
#include <stdbool.h>
#include "game.h"

// Uncomment to print button presses/releases to the Serial Monitor
// #define BUTTONS_DEBUG

// Only two buttons now. Each gets one bit in the held/pressed/released masks.
typedef enum {
    BTN_A = 0,      // accept / yes
    BTN_B,          // decline / no
    NUM_BUTTONS
} button_id_t;

#define BUTTON_BIT(id)   (1u << (id))

typedef struct {
    uint16_t held;       // bit set = button is down right now
    uint16_t pressed;    // bit set = button went down on the latest read
    uint16_t released;   // bit set = button came up on the latest read
} buttons_state_t;

extern buttons_state_t buttons;

void buttons_set(void);                  // pins as inputs with pull-ups
void buttons_read(void);                 // sample + debounce, update `buttons`
void buttons_react(void);                // save presses/releases until the game collects them
void buttons_send(game_input_t *in);     // fill in->held/pressed/released (once per frame)
void buttons_task(void);                 // infinite 200 Hz read/react loop (for testing)

#endif
