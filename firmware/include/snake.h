#ifndef SNAKE_H
#define SNAKE_H

#include <stdint.h>
#include <stdbool.h>
#include "game.h"

void snake_start(void);
bool snake_update(const game_input_t *in, uint32_t dt_ms);   // false = back to menu
void snake_draw(void);

#endif
