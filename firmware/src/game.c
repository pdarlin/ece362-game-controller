//TODO:
//pick the game, then make the menu -> playing -> game over screens, update it every frame and draw it

//include other files
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "buttons.h"
#include "audio.h"
#include "haptic.h"
#include "display.h"
//#include "sdcard.h"
#include "game.h"


//Setup the game (called once, after every driver is set up)
void game_init(void)
{
    //TODO:
    //set the starting state (probably the title menu), reset the score, player position, etc.,
    //and grab the high score off the SD card if there is one
}

//Move the game forward one frame (called ~30 times/second)
void game_update(const game_input_t *in, uint32_t dt_ms)
{
    //TODO:
    //check the buttons (in->pressed / in->held with BUTTON_BIT(BTN_...)), the sticks and the tilt.
    //move stuff based on dt_ms so speed doesn't depend on frame rate, do collisions, scoring and
    //switching screens, and play sounds (audio_play_tone) or buzz (haptic_start / haptic_stop)
    (void)in;
    (void)dt_ms;
}

//Draw the current frame (called right after game_update)
void game_draw(void)
{
    //TODO:
    //only redraw what changed since last frame (redrawing the whole screen over SPI is slow),
    //then draw the score/menu text
}
