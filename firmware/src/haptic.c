#include <stdio.h>
#include "haptic.h"
#include "hardware/pwm.h"
#include "hardware/gpio.h"
#include "pins.h"

//Two vibration motors, one in each grip. Both get the same PWM level for now.
static const uint haptic_pins[] = { HAPTIC_LEFT_PIN, HAPTIC_RIGHT_PIN };   // GPIO25, GPIO21
#define NUM_MOTORS (sizeof haptic_pins / sizeof haptic_pins[0])

//Game patterns: { strength 0-100, ms }. Change these to change how each event feels.
//Full strength even for the short one: a small vibration motor barely spins up in 60 ms at 40%.
static const haptic_step_t APPLE_PATTERN[] = {
    { 100, 100 },   // short buzz for each apple
};

static const haptic_step_t DEATH_PATTERN[] = {
    { 100, 2000 },  // two seconds at crash onset
    {   0, 120 },   // pause
    { 100, 500 },   // second pulse
};

#define PATTERN_LENGTH(p)  ((uint8_t)(sizeof(p) / sizeof((p)[0])))

#define PWM_TOP  999   // 1 kHz with the /150 clock divider (level 1000 = always on)

static bool haptic_active = false;
static uint64_t pulse_end_us = 0;           // 0 = no pulse/step running

static const haptic_step_t *pattern = NULL; // pattern being played (NULL = none)
static uint8_t pattern_count = 0;
static uint8_t pattern_step = 0;
static bool death_playing = false;          // an apple can't cut off the death buzz

//Set up one motor pin for PWM
static void setup_motor(uint pin) {
    uint slice_num = pwm_gpio_to_slice_num(pin);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, 150.0f); // Set clock divider for 1kHz
    pwm_config_set_wrap(&config, PWM_TOP); // Set TOP value for 1kHz
    gpio_set_function(pin, GPIO_FUNC_PWM);
    pwm_init(slice_num, &config, true);
}

//Before buzzing, make sure each motor pin is still a running 1 kHz PWM output.
//Fixes it if haptic_init() was never called, or if another file took over the pin
//or its PWM slice afterwards (GPIO25 shares PWM slice 4B with GPIO9, the TFT backlight).
static void make_sure_pwm_ready(void) {
    for (uint motor = 0; motor < NUM_MOTORS; motor++) {
        uint pin   = haptic_pins[motor];
        uint slice = pwm_gpio_to_slice_num(pin);

        bool is_pwm  = (gpio_get_function(pin) == GPIO_FUNC_PWM);
        bool running = (pwm_hw->en >> slice) & 1u;
        bool right_top = (pwm_hw->slice[slice].top == PWM_TOP);

        if (!is_pwm || !running || !right_top) {
            printf("haptic: GPIO%u wasn't set up for PWM (%s), fixing it\r\n", pin,
                   !is_pwm ? "pin changed by another file, or haptic_init not called"
                           : "PWM slice changed by another file");
            setup_motor(pin);
        }
    }
}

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

    if (level > 0) {
        make_sure_pwm_ready();   // cheap check: 3 register reads per motor
    }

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
        setup_motor(haptic_pins[motor]);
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
#ifdef HAPTIC_DEBUG
    if (haptic_active) {
        printf("haptic: stop\r\n");
    }
#endif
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
#ifdef HAPTIC_DEBUG
    printf("haptic: apple\r\n");
#endif
    haptic_play(APPLE_PATTERN, PATTERN_LENGTH(APPLE_PATTERN));
}

void haptic_death(void) {
#ifdef HAPTIC_DEBUG
    printf("haptic: death\r\n");
#endif
    haptic_play(DEATH_PATTERN, PATTERN_LENGTH(DEATH_PATTERN));
    death_playing = true;   // set after haptic_play, which clears it
}

//TESTING: left motor, then right motor, 0.5 s each at full power (blocks ~1.5 s)
void haptic_test(void) {
    make_sure_pwm_ready();
    for (uint motor = 0; motor < NUM_MOTORS; motor++) {
        printf("haptic_test: motor on GPIO%u at 100%%\r\n", haptic_pins[motor]);
        pwm_set_gpio_level(haptic_pins[motor], PWM_TOP + 1);
        sleep_ms(500);
        pwm_set_gpio_level(haptic_pins[motor], 0);
        sleep_ms(250);
    }
}

//TESTING: print each motor pin's PWM setup
void haptic_check(void) {
    for (uint motor = 0; motor < NUM_MOTORS; motor++) {
        uint pin     = haptic_pins[motor];
        uint slice   = pwm_gpio_to_slice_num(pin);
        uint channel = pwm_gpio_to_channel(pin);
        bool is_pwm  = (gpio_get_function(pin) == GPIO_FUNC_PWM);
        bool running = (pwm_hw->en >> slice) & 1u;
        uint top     = pwm_hw->slice[slice].top;
        uint level   = (pwm_hw->slice[slice].cc >> (channel ? 16 : 0)) & 0xFFFF;

        printf("haptic_check: GPIO%u  PWM mode:%s  slice %u%c running:%s  top:%u (want %u)  level:%u\r\n",
               pin, is_pwm ? "yes" : "NO", slice, channel ? 'B' : 'A',
               running ? "yes" : "NO", top, PWM_TOP, level);
    }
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
