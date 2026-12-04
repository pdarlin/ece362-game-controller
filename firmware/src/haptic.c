#include "haptic.h"
#include "hardware/pwm.h"
#include "pins.h"

//Two vibration motors, one in each grip. Both get the same PWM level for now.
static const uint haptic_pins[] = { HAPTIC_LEFT_PIN, HAPTIC_RIGHT_PIN };   // GPIO25, GPIO21
#define NUM_MOTORS (sizeof haptic_pins / sizeof haptic_pins[0])

static bool haptic_active = false;
static uint64_t pulse_end_us = 0;   // 0 = no pulse running

static void set_level(uint16_t level) {
    for (uint motor = 0; motor < NUM_MOTORS; motor++) {
        pwm_set_gpio_level(haptic_pins[motor], level);
    }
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
    pulse_end_us = 0; // runs until haptic_stop

    if (intensity > 100) {
        intensity = 100; // Set intensity at 100%
    }

    uint16_t level = (intensity * 1000) / 100; // Convert intensity to PWM level (0-1000)
    set_level(level);

    if (intensity > 0) {
        haptic_active = true;
    } else {
        haptic_active = false;
    }
}

void haptic_stop(void) {
    set_level(0); // Set duty cycle to 0%
    haptic_active = false;
    pulse_end_us = 0;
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

void haptic_update(void) {
    if (pulse_end_us != 0 && time_us_64() >= pulse_end_us) {
        haptic_stop();
    }
}