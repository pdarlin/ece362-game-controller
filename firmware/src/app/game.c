//include other files
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "pico/stdlib.h"
#include "menu.h"
#include "game.h"
#include "game_files.h"
#include "snake.h"
#include "haptic.h"


//list every game the console can run
typedef struct {
    const char *name;                                       // shown in the menu
    const char *folder;                                     // its folder on the SD card (game.cfg, hiscore.txt)
    void (*start)(void);                                    // load files, reset everything
    bool (*update)(const game_input_t *in, uint32_t dt_ms); // return false to go back to the menu
    void (*draw)(void);
} game_entry_t;

static const game_entry_t games[] = //only snake for now
{
    { "Snake", "0:/snake", snake_start, snake_update, snake_draw },
    //next game goes here
};

#define NUM_GAMES   ((int)(sizeof games / sizeof games[0]))


//2 states, a screen on the game
typedef enum {
    SCREEN_MENU,
    SCREEN_PLAYING
} screen_t;

static screen_t screen;
static const game_entry_t *current_game;
static menu_item_t menu_items[NUM_GAMES];
static char menu_names[NUM_GAMES][24];   // names from game.cfg live here while the menu shows them


static void build_menu_items(void)
{
    for (int index = 0; index < NUM_GAMES; index++)
    {
        static game_cfg_t cfg;   // static: holds the whole file
        int32_t high_score;

        //name: "name=" in game.cfg, or the built-in one
        game_cfg_load(games[index].folder, &cfg);
        if (game_cfg_get_text(&cfg, "name", menu_names[index], sizeof menu_names[index]))
        {
            menu_items[index].name = menu_names[index];
        }
        else
        {
            menu_items[index].name = games[index].name;
        }

        //high score: hiscore.txt, or none shown
        menu_items[index].high_score = game_high_score_load(games[index].folder, &high_score) ? high_score : -1;
        menu_items[index].available = true;
    }
}

//Go to the menu
static void open_menu(void)
{
    build_menu_items();   // rebuilt every time so a new high score shows up
    menu_open(menu_items, NUM_GAMES);

    current_game = NULL;
    screen = SCREEN_MENU;
}

//Start the game the player picked
static void start_game(int index)
{
    current_game = &games[index];
    current_game->start();
    screen = SCREEN_PLAYING;
}


//Setup the game helper
void game_init(void)
{
    open_menu();
}

//UPDATE GAME 30x per second
void game_update(const game_input_t *in, uint32_t dt_ms)
{
    //ends buzzes on time and moves the apple/death patterns along.
    //Done here so it works for every game even if main.c forgets to call it.
    //(Calling it from main.c as well is fine.)
    haptic_update();

    switch(screen)
    {
        case SCREEN_MENU:
        {
            int picked = menu_update(in); //menu does not need to update that fast - 
            if (picked >= 0)
            {
                start_game(picked);
            }
            break;
        }

        case SCREEN_PLAYING:
        {
            bool keep_playing = current_game->update(in, dt_ms);

            if (!keep_playing)
            {
                open_menu();
            }
            break;
        }
    }
}

//Draw the current frame (called right after game_update)
void game_draw(void)
{
    switch (screen)
    {
        case SCREEN_MENU:
            menu_draw();
            break;

        case SCREEN_PLAYING:
            current_game->draw();
            break;
    }
}
