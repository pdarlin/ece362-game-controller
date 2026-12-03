
#ifndef GAME_LIBRARY_H
#define GAME_LIBRARY_H

#include <stdint.h>
#include <stdbool.h>

#include "../sd/fatfs/ff.h"
#include "../emulator/rom_loader.h"
// Maximum # of games stored in memory.
#define GAME_LIBRARY_MAX_GAMES 32

//Max lengths of game information.
#define GAME_NAME_MAX 64
#define GAME_PATH_MAX 128

//game info
typedef struct
{
    char name[GAME_NAME_MAX];
    char directory[GAME_PATH_MAX];
    gb_cartridge_header_t cartridge;
} game_info_t;

//Game library functions.
FRESULT game_library_scan(void);
uint32_t game_library_count(void);
const game_info_t *game_library_get(uint32_t index);
void game_library_clear(void);

#endif
