#ifndef GAME_FILES_H
#define GAME_FILES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

//Each game keeps its files in one folder on the SD card, e.g. 0:/snake:
//  game.cfg     settings, one key=value per line ('#' starts a comment)
//  hiscore.txt  the best score as a number, written by the game
//File names must be 8.3 (long file names are turned off in ffconf.h).
//Every function here fails quietly when there's no card, so games just use their defaults.

#define GAME_FILE_MAX       1024    // biggest settings/level file read into memory
#define GAME_PATH_MAX_LEN   48

typedef struct {
    char text[GAME_FILE_MAX + 1];   // the whole game.cfg, '\0'-terminated
    bool loaded;
} game_cfg_t;

//Read a whole small text file into buffer ('\0'-terminated). Returns its length, or -1.
int  game_file_read(const char *folder, const char *file, char *buffer, size_t buffer_size);

//game.cfg
bool    game_cfg_load(const char *folder, game_cfg_t *cfg);
bool    game_cfg_get_text(const game_cfg_t *cfg, const char *key, char *out, size_t out_size);
int32_t game_cfg_get_int(const game_cfg_t *cfg, const char *key, int32_t fallback, int32_t min, int32_t max);

//hiscore.txt
bool game_high_score_load(const char *folder, int32_t *score);   // false = no file yet
bool game_high_score_save(const char *folder, int32_t score);

#endif
