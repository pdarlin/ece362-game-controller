//include other files
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "pico/stdlib.h"
#include "buttons.h"
#include "audio.h"
#include "haptic.h"
#include "display.h"
#include "menu.h"

// Uncomment to print the menu to the Serial Monitor whenever it changes
// (lets you test the menu before the display works)
// #define MENU_DEBUG


//Controls
#define MENU_SELECT_BTN   BUTTON_BIT(BTN_A)   // change once the button names are final
#define STICK_PRESS       64     // stick past this counts as a push
#define STICK_RELEASE     32     // has to come back under this before it counts again
#define REPEAT_DELAY_MS   400    // hold this long before it starts repeating
#define REPEAT_RATE_MS    150    // then move once every this long

//Layout (5x7 font at 2x = 12 x 16 px per character)
#define TEXT_SCALE   2
#define CHAR_W       (6 * TEXT_SCALE)
#define CHAR_H       (8 * TEXT_SCALE)
#define MARGIN_X     8
#define TITLE_H      40
#define HINT_H       28
#define ROW_H        24
#define LIST_Y       (TITLE_H + 4)
#define HINT_Y       (DISPLAY_HEIGHT - HINT_H)

//Colors
#define COLOR_BG          COLOR_BLACK
#define COLOR_TEXT        COLOR_WHITE
#define COLOR_DISABLED    COLOR_GRAY
#define COLOR_HIGHLIGHT   COLOR_BLUE
#define COLOR_ACCENT      COLOR_GREEN

//Sounds (frequency Hz, length ms)
#define TICK_HZ     1200
#define TICK_MS     15
#define SELECT_HZ   1800
#define SELECT_MS   60
#define ERROR_HZ    200
#define ERROR_MS    120

//Buzz when a game is picked (intensity 0-100, length ms)
#define SELECT_BUZZ      50
#define SELECT_BUZZ_MS   40


//Private state
static const menu_item_t *menu_items;
static int menu_count;
static int selected = 0;           // kept between opens, so you come back to the game you just played
static int previous_selected;      // row to un-highlight on the next draw
static bool redraw_all;            // whole screen needs drawing
static bool redraw_rows;           // just the old + new selected rows

//Stick state (makes the stick act like a button with auto-repeat)
static int8_t held_dir;            // -1 down, 0 centered, +1 up
static uint64_t held_since_us;     // when the stick was first pushed this way
static uint32_t next_repeat_ms;


//Stick helper: which way is the stick pushed, with some "stickiness" so it
//doesn't flicker on and off right at the threshold
static int8_t read_stick_dir(int8_t stick_y)
{
    if (stick_y >= STICK_PRESS)
    {
        return 1;
    }

    if (stick_y <= -STICK_PRESS)
    {
        return -1;
    }

    if (stick_y > -STICK_RELEASE && stick_y < STICK_RELEASE)
    {
        return 0;
    }

    return held_dir;   // in between the two thresholds: keep whatever it was
}

//Move the highlight up (-1) or down (+1), wrapping around the ends
static void move_selection(int step)
{
    if (menu_count < 2)
    {
        return;
    }

    previous_selected = selected;
    selected = (selected + step + menu_count) % menu_count;
    redraw_rows = true;

    audio_play_tone(TICK_HZ, TICK_MS);
}


//Drawing helpers
static void draw_text_centered(int y, const char *text, uint16_t fg, uint16_t bg)
{
    int text_w = (int)strlen(text) * CHAR_W;
    display_draw_text((DISPLAY_WIDTH - text_w) / 2, y, text, fg, bg, TEXT_SCALE);
}

static void draw_title(void)
{
    draw_text_centered((TITLE_H - CHAR_H) / 2, "SELECT A GAME", COLOR_TEXT, COLOR_BG);
    display_fill_rect(0, TITLE_H - 2, DISPLAY_WIDTH, 2, COLOR_ACCENT);   // line under the title
}

static void draw_hint(void)
{
    display_fill_rect(0, HINT_Y, DISPLAY_WIDTH, 2, COLOR_ACCENT);         // line above the hint
    draw_text_centered(HINT_Y + (HINT_H - CHAR_H) / 2 + 1, "STICK: MOVE  A: PLAY", COLOR_DISABLED, COLOR_BG);
}

static void draw_row(int index)
{
    const menu_item_t *item = &menu_items[index];
    bool is_selected = (index == selected);

    int y      = LIST_Y + index * ROW_H;
    int text_y = y + (ROW_H - CHAR_H) / 2;
    uint16_t bg = is_selected ? COLOR_HIGHLIGHT : COLOR_BG;
    uint16_t fg = item->available ? COLOR_TEXT : COLOR_DISABLED;

    //background (also erases the old highlight)
    display_fill_rect(0, y, DISPLAY_WIDTH, ROW_H, bg);

    //arrow + name
    if (is_selected)
    {
        display_draw_text(MARGIN_X, text_y, ">", fg, bg, TEXT_SCALE);
    }

    display_draw_text(MARGIN_X + 2 * CHAR_W, text_y, item->name, fg, bg, TEXT_SCALE);

    //high score on the right
    if (item->high_score >= 0)
    {
        char score_text[16];
        snprintf(score_text, sizeof score_text, "HI %03ld", (long)item->high_score);

        int text_w = (int)strlen(score_text) * CHAR_W;
        display_draw_text(DISPLAY_WIDTH - MARGIN_X - text_w, text_y, score_text, fg, bg, TEXT_SCALE);
    }
}

#ifdef MENU_DEBUG
static void print_menu(void)
{
    printf("---- MENU ----\r\n");

    for (int index = 0; index < menu_count; index++)
    {
        printf("%c %s%s\r\n",
               index == selected ? '>' : ' ',
               menu_items[index].name,
               menu_items[index].available ? "" : " (unavailable)");
    }
}
#endif


//Open the menu (call when coming back from a game, too)
void menu_open(const menu_item_t *items, int count)
{
    menu_items = items;
    menu_count = (count > MENU_MAX_ITEMS) ? MENU_MAX_ITEMS : count;

    if (selected >= menu_count)
    {
        selected = 0;
    }

    previous_selected = selected;
    redraw_all = true;
    redraw_rows = false;

    held_dir = 0;
    held_since_us = 0;
    next_repeat_ms = REPEAT_DELAY_MS;
}

//Handle input. Returns the index of the picked item, or -1 if nothing was picked.
int menu_update(const game_input_t *in)
{
    if (menu_count == 0)
    {
        return -1;
    }

    //moving: one step when the stick is pushed, then auto-repeat while held
    int8_t dir = read_stick_dir(in->left_y);
    uint64_t now_us = time_us_64();

    if(dir != held_dir)
    {
        held_dir = dir;
        held_since_us = now_us;
        next_repeat_ms = REPEAT_DELAY_MS;

        if(dir != 0)
        {
            move_selection(-dir);   // stick up (+) = up the list (smaller index). Flip if backwards.
        }
    }
    else if (dir != 0)
    {
        uint32_t held_ms = (uint32_t)((now_us - held_since_us) / 1000);   // how long it's been held

        if (held_ms >= next_repeat_ms)
        {
            next_repeat_ms += REPEAT_RATE_MS;
            move_selection(-dir);
        }
    }

    //picking
    if (in->pressed & MENU_SELECT_BTN)
    {
        if (menu_items[selected].available)
        {
            audio_play_tone(SELECT_HZ, SELECT_MS);
            haptic_pulse(SELECT_BUZZ, SELECT_BUZZ_MS);
            return selected;
        }

        audio_play_tone(ERROR_HZ, ERROR_MS);   // grayed out
    }

    return -1;
}

//Draw only what changed since last time
void menu_draw(void)
{
    if (redraw_all)
    {
        display_fill_screen(COLOR_BG);
        draw_title();

        if (menu_count == 0)
        {
            draw_text_centered(DISPLAY_HEIGHT / 2 - CHAR_H / 2, "NO GAMES FOUND", COLOR_DISABLED, COLOR_BG);
        }

        for (int index = 0; index < menu_count; index++)
        {
            draw_row(index);
        }

        draw_hint();

        redraw_all  = false;
        redraw_rows = false;

        #ifdef MENU_DEBUG
        print_menu();
        #endif
    }
    else if (redraw_rows)
    {
        draw_row(previous_selected);   // un-highlight
        draw_row(selected);            // highlight
        redraw_rows = false;

        #ifdef MENU_DEBUG
        print_menu();
        #endif
    }
}
