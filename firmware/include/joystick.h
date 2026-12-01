#ifndef JOYSTICK_H
#define JOYSTICK_H

#include <stdint.h>
#include <stdbool.h>

// Uncomment to print stick values to the Serial Monitor
// #define JOYSTICK_DEBUG

typedef struct {
    int8_t left_stick_x,  left_stick_y;    // -127..127, 0 = centered
    int8_t right_stick_x, right_stick_y;   // -127..127, 0 = centered
} joystick_state_t;

extern joystick_state_t joysticks;

void joystick_set(void);         // ADC setup + find stick centers
void joystick_set_center(void);  // re-measure stick centers (sticks untouched)
void joystick_read(void);        // sample both sticks, update `joysticks`
void joystick_react(void);       // send the stick values to the game
void joystick_task(void);        // infinite 200 Hz read/react loop

#endif
