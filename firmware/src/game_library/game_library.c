

#include "game_library.h"
#include <stdio.h>
#include <string.h>

//stores all discovered games
static game_info_t games[GAME_LIBRARY_MAX_GAMES];

//# of games currently stored
static uint32_t game_count = 0;
//checks whether a filename ends in .gb (case-insensitive)
static bool has_gb_extension(const char *filename)
{
    size_t length =strlen(filename);

    if (length < 3)
    {
        return false;
    }
    const char *extension= filename + length - 3;

    return extension[0] == '.' && (extension[1] == 'g' ||extension[1] =='G') &&(extension[2] == 'b' || extension[2] == 'B');
}


//opens a ROM, read its header and adds it to the library
static bool add_game(const char *filename, const char *path)
{
    if (game_count >=GAME_LIBRARY_MAX_GAMES)
    {
        return false;
    }
    rom_loader_t loader;
    gb_cartridge_header_t header;

    //open ROM file
    if (rom_loader_open(&loader, path) != FR_OK)
    {
        return false;
    }
    // Extract the cartridge header
    FRESULT result =rom_loader_read_header(&loader, &header);

    //close the ROM file
    FRESULT close_result =rom_loader_close(&loader);

    if (result != FR_OK || close_result != FR_OK)
    {
        return false;
    }
    //prepare a new game entry
    game_info_t *game = &games[game_count];
    memset(game, 0, sizeof(*game));

    //use cartridge title as the display name
    if (header.title[0] !='\0')
    {
        snprintf(game->name, sizeof(game->name),"%s", header.title);
    }
    
    
    else
    {
        //if cartridge title is empty, use the filename
        size_t length =strlen(filename);

        snprintf(game->name, sizeof(game->name),"%.*s", (int)(length - 3), filename);
    }

    //save the ROM path
    snprintf(game->directory, sizeof(game->directory),"%s", path);

    //store the cartridge metadata
    game->cartridge = header;

    //successfully added a game
    game_count++;

    return true;
}


//clears the game library
void game_library_clear(void)
{
    game_count = 0;
}


//returns the #of games in the library
uint32_t game_library_count(void)
{
    return game_count;
}


//returns pointer to a game entry
const game_info_t *game_library_get(uint32_t index)
{
    if (index >=game_count)
    {
        return NULL;
    }
    return &games[index];
}


//scans the SD card's games directory
FRESULT game_library_scan(void)
{
    DIR directory;
    FILINFO file_info;

    //start with an empty library
    game_library_clear();

    //open the games directory
    FRESULT result = f_opendir(&directory, "0:/games");

    if (result != FR_OK)
    {
        return result;
    }
    //read directory entries until the end is reached
    while (game_count < GAME_LIBRARY_MAX_GAMES)
    {
        result =f_readdir(&directory,&file_info);

        if (result !=FR_OK)
        {
            break;
        }
        // empty filename means there are no more entries
        if (file_info.fname[0] =='\0')
        {
            break;
        }
        //sskip directories
        if(file_info.fattrib & AM_DIR)
        {
            continue;
        }
        // Skip files that are not .gb ROMs
        if(!has_gb_extension(file_info.fname))
        {
            continue;
        }
        // Construct the full path to the ROM
        char path[GAME_PATH_MAX];

        int path_length = snprintf(path, sizeof(path),"0:/games/%s", file_info.fname);

        // Skip paths that are too long
        if (path_length < 0 || path_length >= sizeof(path))
        {
            continue;
        }
        //attempt to add this ROM to the library
        add_game(file_info.fname, path);
    }

    //always close the director
    FRESULT close_result =f_closedir(&directory);
    if (result != FR_OK)
    {
        return result;
    }
    return close_result;
}

