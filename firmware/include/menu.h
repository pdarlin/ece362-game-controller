#ifndef MENU_H
#define MENU_H

#include <stdint.h>
#include <stdbool.h>
#include "game.h"

#define MENU_MAX_ITEMS  7   // what fits on screen (no scrolling yet)

//One row in the menu
typedef struct {
    const char *name;       // shown on the row
    int32_t high_score;     // -1 = don't show one
    bool available;         // false = grayed out, can't be picked
} menu_item_t;

void menu_open(const menu_item_t *items, int count);         // items must stay around while the menu is open
int  menu_update(const game_input_t *in);                    // index of the picked item, or -1
void menu_draw(void);                                        // only redraws what changed

#endif
