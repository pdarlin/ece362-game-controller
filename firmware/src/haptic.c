#include "haptic.h"
#include "hardware/pwm.h"
#include "pins.h"

//Two vibration motors, one in each grip. Both get the same PWM level for now.
static const uint haptic_pins[] = { HAPTIC_LEFT_PIN, HAPTIC_RIGHT_PIN };   // GPIO25, GPIO21
#define NUM_MOTORS (sizeof haptic_pins / sizeof haptic_pins[0])

//Game patterns: { strength 0-100, ms }. Change these to change how each event feels.
//Small motors may not spin up from a stop below ~40%, so each pattern starts with a short full-power kick.
static const haptic_step_t APPLE_PATTERN[] = {
    { 100, 20 },    // kick so the motor actually starts
    {  60, 60 },    // short, light tap
};

static const haptic_step_t DEATH_PATTERN[] = {
    { 100, 250 },   // BZZT
    {   0, 120 },   // pause
    { 100, 450 },   // BZZZZZT (longer, so it feels different from an apple)
};

#define PATTERN_LENGTH(p)  ((uint8_t)(sizeof(p) / sizeof((p)[0])))

static bool haptic_active = false;
static uint64_t pulse_end_us = 0;           // 0 = no pulse/step running

static const haptic_step_t *pattern = NULL; // pattern being played (NULL = none)
static uint8_t pattern_count = 0;
static uint8_t pattern_step = 0;
static bool death_playing = false;          // an apple can't cut off the death buzz

static void set_level(uint16_t level) {
    for (uint motor = 0; motor < NUM_MOTORS; motor++) {
        pwm_set_gpio_level(haptic_pins[motor], level);
    }
}

//0-100 -> PWM level, without touching the timers
static void set_intensity(uint8_t intensity) {
    if (intensity > 100) {
        intensity = 100; // Set intensity at 100%
    }

    uint16_t level = (intensity * 1000) / 100; // Convert intensity to PWM level (0-1000)
    set_level(level);
    haptic_active = (intensity > 0);
}

//start step number `step` of the current pattern
static void start_step(uint8_t step) {
    pattern_step = step;
    set_intensity(pattern[step].intensity);
    pulse_end_us = time_us_64() + (uint64_t)pattern[step].duration_ms * 1000;
}

void haptic_init(void) {
    for (uint motor = 0; motor < NUM_MOTORS; motor++) {
        uint slice_num = pwm_gpio_to_slice_num(haptic_pins[motor]);
        pwm_config config = pwm_get_default_config();
        pwm_config_set_clkdiv(&config, 150.0f); // Set clock divider for 1kHz
        pwm_config_set_wrap(&config, 999); // Set TOP value for 1kHz
        gpio_set_function(haptic_pins[motor], GPIO_FUNC_PWM);
        pwm_init(slice_num, &config, true);
    }
    set_level(0); // Start with 0% duty cycle
}

void haptic_start(uint8_t intensity) {
    pulse_end_us  = 0;      // runs until haptic_stop
    pattern       = NULL;   // cancels any pattern
    death_playing = false;
    set_intensity(intensity);
}

void haptic_stop(void) {
    set_level(0); // Set duty cycle to 0%
    haptic_active = false;
    pulse_end_us  = 0;
    pattern       = NULL;
    death_playing = false;
}

bool haptic_is_active(void) {
    return haptic_active;
}

void haptic_pulse(uint8_t intensity, uint32_t duration_ms) {
    if (duration_ms == 0) {
        return;
    }
    haptic_start(intensity);
    pulse_end_us = time_us_64() + (uint64_t)duration_ms * 1000;
}

void haptic_play(const haptic_step_t *steps, uint8_t count) {
    if (steps == NULL || count == 0) {
        return;
    }
    pattern       = steps;
    pattern_count = count;
    death_playing = false;
    start_step(0);
}

void haptic_apple(void) {
    if (death_playing) {
        return; // dying is more important than the last apple
    }
    haptic_play(APPLE_PATTERN, PATTERN_LENGTH(APPLE_PATTERN));
}

void haptic_death(void) {
    haptic_play(DEATH_PATTERN, PATTERN_LENGTH(DEATH_PATTERN));
    death_playing = true;   // set after haptic_play, which clears it
}

void haptic_update(void) {
    if (pulse_end_us == 0 || time_us_64() < pulse_end_us) {
        return; // nothing running, or not time yet
    }

    //a pattern moves on to its next step
    if (pattern != NULL && pattern_step + 1 < pattern_count) {
        start_step(pattern_step + 1);
        return;
    }

    haptic_stop(); // pulse or pattern finished
}
