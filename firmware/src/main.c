//Console entry point.
//The default build (pio run -e proton) boots the console: start every driver, mount the SD card,
//then run the menu / games at ~30 frames per second.
//The test builds (pio run -e test_sd / test_display / test_input) run one hardware test instead,
//see tests/tests.h.

//include other files
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "tests/tests.h"

#if defined(TEST_SD)

int main(void)
{
    stdio_init_all();
    test_sd_run();
}

#elif defined(TEST_DISPLAY)

int main(void)
{
    stdio_init_all();
    test_display_run();
}

#elif defined(TEST_INPUT)

int main(void)
{
    stdio_init_all();
    test_input_run();
}

#else

#include "display.h"
#include "buttons.h"
#include "joystick.h"
#include "gyro.h"
#include "audio.h"
#include "haptic.h"
#include "game.h"
#include "sd/fatfs/ff.h"

//Timing
#define FRAME_MS          33    // game_update + game_draw ~30 times a second
#define INPUT_PERIOD_MS   5     // buttons are read at 200 Hz so the debounce in buttons.c works

//Boot screen
#define BOOT_LINE_H       12
#define BOOT_TEXT_X       8
#define BOOT_FIRST_LINE   40
#define BOOT_SHOW_MS      1000  // how long the boot results stay up

static FATFS sd_fs;             // must stay alive as long as the card is mounted
static int boot_line;

//One line of boot progress, on the screen and the serial monitor
static void boot_status(const char *what, const char *result, bool ok)
{
    char line[48];
    snprintf(line, sizeof line, "%-10s %s", what, result);

    display_draw_text(BOOT_TEXT_X, BOOT_FIRST_LINE + boot_line * BOOT_LINE_H, line,
                      ok ? COLOR_GREEN : COLOR_RED, COLOR_BLACK, 1);
    printf("%s\n", line);
    boot_line++;
}

//Start every driver. Nothing here stops the boot: a missing gyro or SD card
//just means the games run without them.
static bool boot(void)
{
    display_init();   // first, so everything after it can report on screen
    display_draw_text(BOOT_TEXT_X, 8, "ECE 362 console", COLOR_WHITE, COLOR_BLACK, 2);
    boot_status("Display", "OK", true);

    buttons_set();
    boot_status("Buttons", "OK", true);

    joystick_set();   // measures the stick centers, so don't touch the sticks while booting
    boot_status("Sticks", "OK", true);

    audio_init();
    haptic_init();
    boot_status("Sound", "OK", true);

    display_draw_text(BOOT_TEXT_X, 24, "Hold still...", COLOR_GRAY, COLOR_BLACK, 1);
    bool gyro_ok = gyro_set();   // calibrates "level" for about a second
    display_draw_text(BOOT_TEXT_X, 24, "             ", COLOR_GRAY, COLOR_BLACK, 1);
    boot_status("Gyro", gyro_ok ? "OK" : "not found", gyro_ok);

    FRESULT sd_result = f_mount(&sd_fs, "0:", 1);
    char sd_text[24];
    snprintf(sd_text, sizeof sd_text, sd_result == FR_OK ? "OK" : "no card (%d)", sd_result);
    boot_status("SD card", sd_text, sd_result == FR_OK);

    sleep_ms(BOOT_SHOW_MS);
    return gyro_ok;
}

int main(void)
{
    stdio_init_all();

    bool gyro_ok = boot();
    game_init();

    game_input_t input = {0};
    uint16_t pressed_since_frame  = 0;   // buttons.pressed only covers one 5 ms read,
    uint16_t released_since_frame = 0;   // so collect them until the next frame

    absolute_time_t next_input = get_absolute_time();
    absolute_time_t next_frame = next_input;
    absolute_time_t last_frame = next_input;

    for (;;)
    {
        //200 Hz: buttons and sound
        sleep_until(next_input);
        next_input = delayed_by_ms(next_input, INPUT_PERIOD_MS);
        if (time_reached(next_input))   // fell behind (a long draw): don't try to catch up
        {
            next_input = make_timeout_time_ms(INPUT_PERIOD_MS);
        }

        buttons_read();
        pressed_since_frame  |= buttons.pressed;
        released_since_frame |= buttons.released;
        audio_update();
        haptic_update();

        if (!time_reached(next_frame))
        {
            continue;
        }

        //30 Hz: sticks, gyro, then one game frame
        absolute_time_t now = get_absolute_time();
        uint32_t dt_ms = (uint32_t)(absolute_time_diff_us(last_frame, now) / 1000);
        last_frame = now;

        next_frame = delayed_by_ms(next_frame, FRAME_MS);
        if (time_reached(next_frame))
        {
            next_frame = make_timeout_time_ms(FRAME_MS);
        }

        joystick_read();

        if (gyro_ok && gyro_read())
        {
            gyro_react();
        }

        input.held     = buttons.held;
        input.pressed  = pressed_since_frame;
        input.released = released_since_frame;
        pressed_since_frame  = 0;
        released_since_frame = 0;

        input.left_x  = joysticks.left_stick_x;
        input.left_y  = joysticks.left_stick_y;
        input.right_x = joysticks.right_stick_x;
        input.right_y = joysticks.right_stick_y;
        input.tilt_x  = gyro_ok ? stick_left_right   : 0;
        input.tilt_y  = gyro_ok ? stick_forward_back : 0;
        input.gyro_ok = gyro_ok;

        game_update(&input, dt_ms);
        game_draw();
    }
}

#endif
