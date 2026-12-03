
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

//convert ROM size header code into bytes.
static uint32_t get_rom_size(uint8_t code)
{
    if (code <= 8)
    {
        return 32768u << code;
    }
    switch (code)
    {
        case 0x52: return 72u * 16384u;
        case 0x53: return 80u * 16384u;
        case 0x54: return 96u * 16384u;
        default:   return 0;
    }
}
//Convert RAM size header code into bytes.
static uint32_t get_ram_size(uint8_t code)
{
    switch (code)
    {
        case 0x00: return 0;
        case 0x01: return 0;       
        case 0x02: return 8u * 1024u;
        case 0x03: return 32u * 1024u;
        case 0x04: return 128u * 1024u;
        case 0x05: return 64u * 1024u;
        default:  return 0;
    }
}

//read and interpret Game Boy cartridge header
FRESULT rom_loader_read_header(rom_loader_t *loader,gb_cartridge_header_t *header)
{
    if (loader == NULL ||header == NULL|| !loader->is_open)
    {
        return FR_INVALID_PARAMETER;
    }
    memset(header, 0, sizeof(*header));

    //all header fields are within this 512-byte cache block
    loader->io_error =false;

    //read Game Boy Color compatibility flag
    header->cgb_flag= rom_loader_read_byte(loader, 0x0143);

    //read game title
    //CGB cartridges use final title bytes for manufacturer code
    uint8_t title_length =(header->cgb_flag == 0x80|| header->cgb_flag ==0xC0)? 11 : 16;

    for (uint8_t i = 0; i < title_length; i++)
    {
        uint8_t character =rom_loader_read_byte(loader, 0x0134 + i);

        if (character == 0)
        {
            break;
        }
        //only accept printable ASCII characters
        if (character < 0x20 || character > 0x7E)
        {
            break;
        }
        header->title[i] = (char)character;
    }

    header->title[16]= '\0';

    //manufacturer code, mostly for newer cartridges
    if (header->cgb_flag == 0x80 || header->cgb_flag ==0xC0)
    {
        for (uint8_t i = 0; i < 4; i++)
        {
            uint8_t character =rom_loader_read_byte(loader,0x013F + i);

            if (character < 0x20 || character > 0x7E)
            {
                break;
            }
            header->manufacturer[i]= (char)character;
        }
    }

    header->manufacturer[4] = '\0';

    //read remaining cartridge info
    header->sgb_flag =rom_loader_read_byte(loader, 0x0146);

    header->cartridge_type =rom_loader_read_byte(loader, 0x0147);

    header->rom_size_code =rom_loader_read_byte(loader, 0x0148);
    header->ram_size_code = rom_loader_read_byte(loader, 0x0149);

    header->rom_version=rom_loader_read_byte(loader, 0x014C);

    header->header_checksum =  rom_loader_read_byte(loader, 0x014D);

    uint8_t checksum_high =rom_loader_read_byte(loader, 0x014E);
    uint8_t checksum_low= rom_loader_read_byte(loader, 0x014F);

    header->global_checksum = ((uint16_t)checksum_high << 8) | checksum_low;

    //convert size codes into actual byte counts
    header->expected_rom_size =get_rom_size(header->rom_size_code);
    header->ram_size = get_ram_size(header->ram_size_code);

    header->actual_rom_size = (uint32_t)loader->rom_size;

    //calc header checksum.
    uint8_t checksum =0;

    for (uint16_t address = 0x0134; address <= 0x014C;address++)
    {
        checksum = checksum- rom_loader_read_byte(loader, address)- 1;
    }

    header->calculated_checksum = checksum;
    header->checksum_valid = (checksum == header->header_checksum);

    //check whether any SD/FatFs reads failed
    if (loader->io_error)
    {
        return FR_DISK_ERR;
    }
    return FR_OK;
}
