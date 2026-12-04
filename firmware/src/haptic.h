#ifndef HAPTIC_H
#define HAPTIC_H

#include <stdint.h>
#include "pico/stdlib.h"

// Uncomment to print every apple / death / stop to the Serial Monitor
// #define HAPTIC_DEBUG

// Uncomment to print every apple / death / stop to the Serial Monitor
// #define HAPTIC_DEBUG

// One step of a buzz pattern: motor strength 0-100 for this many ms (0 strength = pause)
typedef struct {
    uint8_t  intensity;
    uint16_t duration_ms;
} haptic_step_t;

// initialize PWM for haptic feedback
void haptic_init(void);

// start vibration at specific intensity (0-100)
void haptic_start(uint8_t intensity);

// stop vibration
void haptic_stop(void);

// check if haptic feedback is currently active
bool haptic_is_active(void);

// buzz for duration_ms, then stop by itself (needs haptic_update to be called)
void haptic_pulse(uint8_t intensity, uint32_t duration_ms);

// play a list of steps one after another, without blocking (needs haptic_update)
void haptic_play(const haptic_step_t *steps, uint8_t count);

// game events (patterns are at the top of haptic.c)
void haptic_apple(void);    // short tap: snake ate an apple
void haptic_death(void);    // long double buzz: snake died

// TESTING: buzz the left motor, then the right, 0.5 s each (blocks for ~1.5 s).
// Call right after haptic_init() in main. No buzz = wiring/power problem, not the game code.
void haptic_test(void);

// TESTING: print whether each motor pin is still set up for PWM.
// Call once after EVERYTHING is initialized (display, audio, ...) to catch another file
// taking over a motor pin or its PWM slice.
void haptic_check(void);

// TESTING: buzz the left motor, then the right, 0.5 s each (blocks ~1.5 s).
// Call right after haptic_init() in main. No buzz = wiring/power problem, not code.
void haptic_test(void);

// TESTING: print whether each motor pin is still set up for PWM
void haptic_check(void);

// ends a pulse / moves a pattern along when its time is up; call often (main.c does it every 5 ms)
void haptic_update(void);

#endif // HAPTIC_H
