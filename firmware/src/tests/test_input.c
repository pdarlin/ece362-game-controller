//Input + feedback test (serial output only, doesn't need the screen or SD card)
//Build/flash with:  pio run -e test_input -t upload   then   pio device monitor
//
//Checks that the buttons, joystick, gyro, buzzer and vibration motors are on the pins in pins.h:
//  - every A/B press and release is printed
//  - at the start: one beep, then both motors buzz for 1 s (no buttons needed)
//  - A beeps, B buzzes both motors
//  - the joystick (left stick header, works like a D-pad) and tilt are printed 5 times a second,
//    only while something changes

//include other files
#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "buttons.h"
#include "joystick.h"
#include "gyro.h"
#include "audio.h"
#include "haptic.h"
#include "tests.h"

#define READ_PERIOD_MS   5
#define PRINT_PERIOD_MS  200
#define BUZZ_MS          150
#define CHANGE_TO_PRINT  8      // stick/tilt must move this much before it prints again

static const char *button_names[NUM_BUTTONS] =
{
    "A (SW101, GPIO30)", "B (SW102, GPIO29)"
};

static const char *dir_names[] = { "-", "UP", "DOWN", "LEFT", "RIGHT" };

static bool moved(int8_t now, int8_t before)
{
    return abs((int)now - (int)before) >= CHANGE_TO_PRINT;
}

void test_input_run(void)
{
    tests_wait_for_monitor();   // output goes over USB: wait for a serial monitor
    printf("\n=== Input test ===\n");

    buttons_set();
    printf("Buttons ready. Don't touch the joystick...\n");
    joystick_set();
    printf("Joystick centered.\n");
    audio_init();
    haptic_init();

    printf("Gyro: hold still...\n");
    bool gyro_ok = gyro_set();
    printf("Gyro %s\n", gyro_ok ? "OK" : "NOT FOUND (check wiring: SDA 36 / SCL 37, NCS to 3V3, AD0 to GND)");

    //buzzer + motors once on their own, so they can be checked without any buttons wired
    printf("Beep...\n");
    audio_play_tone(880, 300);
    for (int ms = 0; ms < 400; ms += 5) { sleep_ms(5); audio_update(); }

    printf("Buzzing both motors for 1 s...\n");
    haptic_pulse(80, 1000);
    for (int ms = 0; ms < 1100; ms += 5) { sleep_ms(5); haptic_update(); }

    printf("You should have heard a beep and felt both motors.\n");
    printf("Now press A and B, move the joystick, tilt the board.\n\n");

    joystick_state_t last_printed = {0};
    int8_t last_tilt_x = 0, last_tilt_y = 0;
    absolute_time_t next_read  = get_absolute_time();
    absolute_time_t next_print = next_read;

    for (;;)
    {
        sleep_until(next_read);
        next_read = delayed_by_ms(next_read, READ_PERIOD_MS);

        buttons_read();
        audio_update();
        haptic_update();

        for (int button = 0; button < NUM_BUTTONS; button++)
        {
            if (buttons.pressed & BUTTON_BIT(button))
            {
                printf("Pressed:  %s\n", button_names[button]);
            }
            if (buttons.released & BUTTON_BIT(button))
            {
                printf("Released: %s\n", button_names[button]);
            }
        }

        if (buttons.pressed & BUTTON_BIT(BTN_A)) audio_play_tone(1000, 80);
        if (buttons.pressed & BUTTON_BIT(BTN_B)) haptic_pulse(80, BUZZ_MS);

        if (!time_reached(next_print))
        {
            continue;
        }
        next_print = make_timeout_time_ms(PRINT_PERIOD_MS);

        joystick_read();
        joystick_react();

        int8_t tilt_x = 0, tilt_y = 0;
        if (gyro_ok && gyro_read())
        {
            gyro_react();
            tilt_x = stick_left_right;
            tilt_y = stick_forward_back;
        }

        if (moved(joystick.stick_x, last_printed.stick_x) ||
            moved(joystick.stick_y, last_printed.stick_y) ||
            joystick.dir != last_printed.dir ||
            moved(tilt_x, last_tilt_x) || moved(tilt_y, last_tilt_y))
        {
            printf("stick (%4d, %4d) %-5s  tilt (%4d, %4d)\n",
                   joystick.stick_x, joystick.stick_y, dir_names[joystick.dir], tilt_x, tilt_y);
            last_printed = joystick;
            last_tilt_x = tilt_x;
            last_tilt_y = tilt_y;
        }
    }
}
