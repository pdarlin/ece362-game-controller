//Display test (doesn't need the SD card or any buttons)
//Build/flash with:  pio run -e test_display -t upload   then   pio device monitor
//
//What you should see, in a loop:
//  1. Full screen RED, then GREEN, then BLUE (1 s each). If red and blue are swapped,
//     flip the BGR bit (0x08) in TFT_MADCTL in display.c.
//  2. A black screen with a white border, a colored square in each corner and labels.
//     "TOP LEFT" must be in the top-left corner when the screen is the right way up.
//     If it's upside down, toggle MX and MY (0xC0) in TFT_MADCTL in display.c.
//  3. Text at scales 1, 2 and 3, and every character in the font.
//Serial prints how long a full-screen fill takes.

//include other files
#include <stdio.h>
#include "pico/stdlib.h"
#include "display.h"
#include "tests.h"

#define STEP_MS     1500
#define CORNER      30      // corner square size in pixels

static void show_solid(uint16_t color, const char *name)
{
    absolute_time_t start = get_absolute_time();
    display_fill_screen(color);
    int64_t fill_us = absolute_time_diff_us(start, get_absolute_time());

    printf("  %-5s fill: %ld us (%.1f fills/s)\n", name, (long)fill_us, 1e6 / (double)fill_us);   // the Pico printf has no %lld
    sleep_ms(STEP_MS);
}

static void show_orientation(void)
{
    display_fill_screen(COLOR_BLACK);

    //1-pixel white border: all four edges should be visible
    display_fill_rect(0, 0, DISPLAY_WIDTH, 1, COLOR_WHITE);
    display_fill_rect(0, DISPLAY_HEIGHT - 1, DISPLAY_WIDTH, 1, COLOR_WHITE);
    display_fill_rect(0, 0, 1, DISPLAY_HEIGHT, COLOR_WHITE);
    display_fill_rect(DISPLAY_WIDTH - 1, 0, 1, DISPLAY_HEIGHT, COLOR_WHITE);

    //corner squares
    display_fill_rect(1, 1, CORNER, CORNER, COLOR_RED);
    display_fill_rect(DISPLAY_WIDTH - 1 - CORNER, 1, CORNER, CORNER, COLOR_GREEN);
    display_fill_rect(1, DISPLAY_HEIGHT - 1 - CORNER, CORNER, CORNER, COLOR_BLUE);
    display_fill_rect(DISPLAY_WIDTH - 1 - CORNER, DISPLAY_HEIGHT - 1 - CORNER, CORNER, CORNER, COLOR_WHITE);

    display_draw_text(CORNER + 6, 8, "TOP LEFT (red)", COLOR_WHITE, COLOR_BLACK, 1);
    display_draw_text(DISPLAY_WIDTH - CORNER - 6 - 17 * 6, 8, "TOP RIGHT (green)", COLOR_WHITE, COLOR_BLACK, 1);
    display_draw_text(CORNER + 6, DISPLAY_HEIGHT - 16, "BOTTOM LEFT (blue)", COLOR_WHITE, COLOR_BLACK, 1);

    display_draw_text(88, 112, "320 x 240", COLOR_WHITE, COLOR_BLACK, 3);

    sleep_ms(STEP_MS * 2);
}

static void show_text(void)
{
    char all_chars[96];
    int length = 0;

    for (char c = ' '; c <= '~'; c++)
    {
        all_chars[length++] = c;
    }
    all_chars[length] = '\0';

    display_fill_screen(COLOR_BLACK);
    display_draw_text(4, 4, "Scale 1: The quick brown fox", COLOR_WHITE, COLOR_BLACK, 1);
    display_draw_text(4, 20, "Scale 2: Snake 0123", COLOR_GREEN, COLOR_BLACK, 2);
    display_draw_text(4, 44, "Scale 3", COLOR_RED, COLOR_BLACK, 3);
    display_draw_text(4, 80, "Inverted text", COLOR_BLACK, COLOR_WHITE, 2);

    //whole font, wrapped by hand at 52 characters (52 * 6 = 312 px)
    display_draw_text(4, 110, all_chars, COLOR_WHITE, COLOR_BLACK, 1);
    display_draw_text(4, 120, all_chars + 52, COLOR_WHITE, COLOR_BLACK, 1);

    //off-screen and clipped drawing must not hang or wrap around
    display_fill_rect(-20, 200, 60, 60, COLOR_BLUE);        // clipped at left and bottom
    display_fill_rect(300, -10, 50, 30, COLOR_GREEN);       // clipped at right and top
    display_draw_text(310, 150, "cut", COLOR_WHITE, COLOR_BLACK, 2);   // skipped, won't fit

    sleep_ms(STEP_MS * 2);
}

void test_display_run(void)
{
    tests_wait_for_monitor();   // output goes over USB: wait for a serial monitor
    printf("\n=== Display test ===\n");

    absolute_time_t start = get_absolute_time();
    display_init();
    printf("display_init took %ld ms\n", (long)(absolute_time_diff_us(start, get_absolute_time()) / 1000));

    for (int round = 1; ; round++)
    {
        printf("Round %d\n", round);
        show_solid(COLOR_RED, "red");
        show_solid(COLOR_GREEN, "green");
        show_solid(COLOR_BLUE, "blue");
        show_orientation();
        show_text();
    }
}
