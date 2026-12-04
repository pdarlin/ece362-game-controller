#ifndef HAPTIC_H
#define HAPTIC_H

#include <stdint.h>
#include "pico/stdlib.h"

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

// ends a pulse when its time is up; call often (main.c does it every 5 ms)
void haptic_update(void);

#endif // HAPTIC_H



