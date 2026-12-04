#ifndef JOYSTICK_H
#define JOYSTICK_H

#include <stdint.h>
#include <stdbool.h>
#include "game.h"

// Uncomment to print stick values to the Serial Monitor
// #define JOYSTICK_DEBUG

// The joystick works like a D-pad: it is always exactly one of these.
// (The gyro uses the same directions, so they live here.)
typedef enum {
    DIR_NONE = 0,
    DIR_UP,
    DIR_DOWN,
    DIR_LEFT,
    DIR_RIGHT
} direction_t;

typedef struct {
    int8_t stick_x;      // -127..127 after the deadzone, + = right
    int8_t stick_y;      // -127..127 after the deadzone, + = up
    direction_t dir;     // which D-pad direction that counts as
} joystick_state_t;

extern joystick_state_t joystick;

void joystick_set(void);                 // ADC setup + find the stick's center
void joystick_set_center(void);          // re-measure the center (stick untouched)
void joystick_read(void);                // sample the stick, update joystick.stick_x/y
void joystick_react(void);               // turn the stick into a D-pad direction
void joystick_send(game_input_t *in);    // fill in->left_x/left_y (once per frame)
void joystick_task(void);                // infinite 200 Hz read/react loop (for testing)

// D-pad helpers (also used by the gyro)
direction_t dpad_update(direction_t current, int x, int y);       // stick -> direction
void dpad_to_stick(direction_t dir, int8_t *x, int8_t *y);        // direction -> +-127 stick

#endif
