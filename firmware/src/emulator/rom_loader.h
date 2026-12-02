
#ifndef ROM_LOADER_H
#define ROM_LOADER_H

#include <stdint.h>
#include <stdbool.h>

#include "../sd/fatfs/ff.h"
#include "peanut_gb.h"

#define ROM_CACHE_SIZE 512

typedef struct
{
    FIL file;
    FSIZE_t rom_size;
    uint8_t cache[ROM_CACHE_SIZE];
    FSIZE_t cache_offset;
    UINT cache_length;

    bool cache_valid;
    bool is_open;
    bool io_error;

} rom_loader_t;


//open file
FRESULT rom_loader_open(rom_loader_t *loader, const char *path);

//close currently open file
FRESULT rom_loader_close(rom_loader_t *loader);

// Get ROM file size
FSIZE_t rom_loader_get_size(const rom_loader_t *loader);

//read one byte from ROM
uint8_t rom_loader_read_byte(rom_loader_t *loader, uint_fast32_t address);

//Peanut-GB ROM read callback
uint8_t rom_loader_gb_read(struct gb_s *gb, const uint_fast32_t address);
#endif
