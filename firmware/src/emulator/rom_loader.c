
#define PEANUT_GB_HEADER_ONLY
#include "peanut_gb.h"

#include "rom_loader.h"

#include <string.h>

//open gb ROM using Fat
FRESULT rom_loader_open(rom_loader_t *loader, const char *path)
{
    if (loader == NULL|| path == NULL)
    {
        return FR_INVALID_PARAMETER;
    }
    memset(loader, 0,sizeof(*loader));

    FRESULT result = f_open(&loader->file, path, FA_READ);

    if (result !=FR_OK)
    {
        return result;
    }
    loader->is_open= true;
    loader->rom_size =f_size(&loader->file);

    //Game Boy ROM must contain its cartridge header
    if (loader->rom_size< 0x150)
    {
        f_close(&loader->file);
        loader->is_open =false;
        return FR_INVALID_OBJECT;
    }

    return FR_OK;
}


//close ROM file
FRESULT rom_loader_close(rom_loader_t *loader)
{
    if (loader ==NULL)
    {
        return FR_INVALID_PARAMETER;
    }
    if (!loader->is_open)
    {
        return FR_OK;
    }
    FRESULT result =f_close(&loader->file);

    loader->is_open= false;
    loader->cache_valid = false;

    return result;
}


//return ROM's total size
FSIZE_t rom_loader_get_size(const rom_loader_t *loader)
{
    if (loader ==NULL || !loader->is_open)
    {
        return 0;
    }
    return loader->rom_size;
}



//Read one byte from the ROM
//uses a 512-byte cache to reduce SD card accesses

uint8_t rom_loader_read_byte(rom_loader_t *loader, uint_fast32_t address)
{
    if (loader ==NULL ||!loader->is_open)
    {
        return 0xFF;
    }
    //prevent reading outside ROM.
    if (address>= loader->rom_size)
    {
        return 0xFF;
    }
    //check whether requested byte is already cached
    if (loader->cache_valid &&address>= loader->cache_offset && address < loader->cache_offset + loader->cache_length)
    {
        return loader->cache[address - loader->cache_offset];
    }

    //calc the beginning of512-byte block.
    FSIZE_t block_start =(address/ ROM_CACHE_SIZE) *ROM_CACHE_SIZE;

    //move to requested block in ROM.
    FRESULT result= f_lseek(&loader->file, block_start);

    if (result !=FR_OK)
    {
        loader->cache_valid = false;
        loader->io_error =true;
        return 0xFF;
    }

    //determine how many bytes remain in the file.
    FSIZE_t remaining = loader->rom_size -block_start;

    UINT bytes_to_read =(remaining > ROM_CACHE_SIZE) ?ROM_CACHE_SIZE : (UINT)remaining;

    UINT bytes_read = 0;

    //read block into our cache
    result = f_read(&loader->file,loader->cache,bytes_to_read,&bytes_read);

    if(result!=FR_OK ||bytes_read== 0)
    {
        loader->cache_valid =false;
        loader->io_error =true;
        return 0xFF;
    }

    //update cache info
    loader->cache_offset = block_start;
    loader->cache_length =bytes_read;
    loader->cache_valid= true;

    //return requested byte.
    uint_fast32_t cache_index = address - block_start;
    if(cache_index >= loader->cache_length)
    {
        loader->io_error =true;
        return 0xFF;
    }

    return loader->cache[cache_index];
}


//P GB callback
uint8_t rom_loader_gb_read(struct gb_s *gb, const uint_fast32_t address)
{
    if(gb == NULL || gb->direct.priv == NULL)
    {
        return 0xFF;
    }
    rom_loader_t *loader =(rom_loader_t *)gb->direct.priv;

    return rom_loader_read_byte(loader, address);
}
