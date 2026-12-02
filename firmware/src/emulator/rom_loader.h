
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
typedef struct
{
    char title[17];  //Game title + null terminator
    char manufacturer[5]; //manufacturer code +null terminator

    uint8_t cgb_flag; //Game Boy Color compatibility
    uint8_t sgb_flag;  //Super Game Boy support

    uint8_t cartridge_type; //memory controller type
    uint8_t rom_size_code;//ROM size header code
    uint8_t ram_size_code; //RAM size header code

    uint8_t rom_version; //cartridge revision

    uint32_t expected_rom_size;
    uint32_t actual_rom_size;
    uint32_t ram_size;
    uint16_t global_checksum;

    uint8_t header_checksum;
    uint8_t calculated_checksum;

    bool checksum_valid;
} gb_cartridge_header_t;

FRESULT rom_loader_read_header(rom_loader_t *loader,gb_cartridge_header_t *header);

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
