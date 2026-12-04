
#include "sd_card.h"

#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"

#include <string.h>

//clk speeds for SPI
#define SD_SPI_INIT_SPEED 400000
#define SD_SPI_DATA_SPEED 4000000

//commands
#define CMD0    0
#define CMD8    8
#define CMD9    9
#define CMD16   16
#define CMD17   17
#define CMD24   24
#define CMD55   55
#define CMD58   58
#define CMD_ACMD41 41

//data tokens
#define TOKEN_START_BLOCK 0xFE
#define TOKEN_DATA_ACCEPTED 0x05

//timeouts
#define SD_INIT_READY_MS   20
#define SD_INIT_TIMEOUT_MS 1000
#define SD_READ_TIMEOUT_MS 100
#define SD_WRITE_TIMEOUT_MS 250

//info
static bool card_initialized = false;
static bool card_high_capacity = false;
static uint32_t card_sector_count = 0;


//HELPER FUNCTIONS

// Send/receive 1 byte
static uint8_t sd_transfer(uint8_t data)
{
    uint8_t received;

    spi_write_read_blocking(SD_SPI_PORT,&data,&received,1);
    return received;
}


//select cad
static void sd_select(void)
{
    gpio_put(SD_PIN_CS,0);
}


//deselect card
static void sd_deselect(void)
{
    gpio_put(SD_PIN_CS, 1);
    sd_transfer( 0xFF);
}


//card ready waitime
static bool sd_wait_ready(uint32_t timeout_ms)
{
    absolute_time_t deadline = make_timeout_time_ms(timeout_ms);
    do {
        if (sd_transfer(0xFF) ==0xFF) {
            return 1;
        }
    } while (!time_reached(deadline));

    return false;
}


//SD COMMAND COMMS (W COMMS)

static uint8_t sd_send_command(uint8_t command,uint32_t argument, uint8_t crc)
{
    sd_select();

    if (command != CMD0 && !sd_wait_ready(card_initialized ? SD_WRITE_TIMEOUT_MS : SD_INIT_READY_MS)) {
        sd_deselect();
        return 0xFF;
    }

    //comands
    sd_transfer(0x40 | command);

    sd_transfer((argument >> 24) & 0xFF);
    sd_transfer((argument >> 16) & 0xFF);
    sd_transfer((argument >> 8) & 0xFF);
    sd_transfer(argument & 0xFF);

    sd_transfer(crc);

    //read response(R1)
    for (int i= 0; i <10; i++) {
        uint8_t response=sd_transfer(0xFF);

        if (!(response& 0x80)) {
            return response;
        }
    }
    return 0xFF;
}


//application-specifc command
static uint8_t sd_send_acmd(uint8_t command,uint32_t argument)
{
    uint8_t response;
    response = sd_send_command(CMD55, 0, 0x01);
    sd_deselect();

    if (response >1) {
        return response;
    }

    response=sd_send_command(command, argument, 0x01);
    return response;
}


//READ data from card

static bool sd_receive_data(uint8_t *buffer,uint16_t length)
{
    //wait for data start token
    absolute_time_t deadline = make_timeout_time_ms(SD_READ_TIMEOUT_MS);
    uint8_t token;

    do {
        token = sd_transfer(0xFF);
    } while (token == 0xFF && !time_reached(deadline));

    if (token !=TOKEN_START_BLOCK) {
        return false;
    }

    //receive data
    for (uint16_t i=0; i <length; i++) {
        buffer[i] =sd_transfer(0xFF);
    }
    //discard CRC bytess
    sd_transfer(0xFF);
    sd_transfer(0xFF);

    return 1;
}


//read card register and do calcs

static uint32_t sd_get_bits(const uint8_t *csd,uint8_t msb,uint8_t lsb)
{
    uint32_t result =0;

    for (int bit =msb; bit >=lsb; bit--) {
        uint8_t byte_index = 15 -(bit /8);
        uint8_t bit_index = bit % 8;

        result<<= 1;
        result |= (csd[byte_index]>> bit_index)& 1;
    }
    return result;
}


static bool sd_read_capacity(void)
{
    uint8_t csd[16];

    uint8_t response = sd_send_command(CMD9, 0, 0x01);
    if (response!= 0) {
        sd_deselect();
        return 0;
    }

    if (!sd_receive_data(csd,16)) {
        sd_deselect();
        return 0;
    }

    sd_deselect();

    uint8_t csd_structure =(csd[0] >> 6) &0x03;

    if (csd_structure ==1) {
        //SDHC/SDXC
        uint32_t c_size = sd_get_bits(csd, 69, 48);
        card_sector_count = (c_size + 1) * 1024;
    }
    else if (csd_structure==0) {
        // SDSC
        uint32_t c_size= sd_get_bits(csd, 73, 62);
        uint32_t c_size_mult = sd_get_bits(csd,49, 47);
        uint32_t read_bl_len =sd_get_bits(csd, 83,80);
       
        uint32_t block_length = 1U <<read_bl_len;
        uint32_t multiplier = 1U <<(c_size_mult +2);
        uint64_t capacity_bytes =(uint64_t)(c_size+ 1) * multiplier *block_length;
        card_sector_count= capacity_bytes /SD_SECTOR_SIZE;
    }
    else {
        return 0;
    }

    return card_sector_count >0;
}


//SD card init

sd_status_t sd_card_init(void)
{
    card_initialized = false;
    card_high_capacity = false;
    card_sector_count = 0;

    //config pins
    spi_init(SD_SPI_PORT, SD_SPI_INIT_SPEED);
    spi_set_format(SD_SPI_PORT,8, SPI_CPOL_0,SPI_CPHA_0,SPI_MSB_FIRST);

    gpio_set_function(SD_PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SD_PIN_MOSI,GPIO_FUNC_SPI);
    gpio_set_function(SD_PIN_MISO, GPIO_FUNC_SPI);

    //the card's DO line floats until the card is in SPI mode; the TFT module's slot may not have its own pull-up
    gpio_pull_up(SD_PIN_MISO);

    //config chip select
    gpio_init(SD_PIN_CS);
    gpio_put(SD_PIN_CS,1);
    gpio_set_dir(SD_PIN_CS, GPIO_OUT);
    

    //atleast 80 clock cycles w/ CS high
    for (int i = 0; i< 10; i++) {
        sd_transfer(0xFF);
    }

    //CMD0 Reset card into SPI mode
    uint8_t response = 0xFF;

    for (int i = 0; i <10; i++) {
        response = sd_send_command(CMD0,0, 0x95);
        sd_deselect();
        if (response== 0x01) {
            break;
        }
    }

    if (response != 0x01) {
        return SD_ERROR;
    }

    // CMD8 Check voltage range and SD version
    response = sd_send_command(CMD8, 0x000001AA, 0x87);
    bool version_2 =false;

    if (response ==0x01) {
        uint8_t r7[4];

        for (int i = 0; i< 4; i++) {
            r7[i] = sd_transfer(0xFF);
        }

        if (r7[2]!= 0x01 || r7[3] !=0xAA) {
            sd_deselect();
            return SD_ERROR;
        }

        version_2 = true;
    }
    else if (response ==0x05) {
        // Illegal command, older SD card
        version_2 =false;
    }
    else {
        sd_deselect();
        return SD_ERROR;
    }

    sd_deselect();

    // ACMD41 Initialize card
    bool initialized =false;

    absolute_time_t deadline = make_timeout_time_ms(SD_INIT_TIMEOUT_MS);
    while (!time_reached(deadline)) {

        uint32_t argument = version_2?0x40000000 : 0;

        response = sd_send_acmd(CMD_ACMD41, argument);
        sd_deselect();
        if (response == 0x00) {
            initialized = true;
            break;
        }
        if (response != 0x01) return SD_ERROR;
        sleep_ms(1);
    }

    if (!initialized) {
        return SD_TIMEOUT;
    }

    // CMD58 Read OCR reg
    response = sd_send_command(CMD58, 0,0x01);
    if (response != 0x00) {
        sd_deselect();
        return SD_ERROR;
    }

    uint8_t ocr[4];

    for (int i=0; i < 4; i++) {
        ocr[i] = sd_transfer(0xFF);
    }

    sd_deselect();

    // Check CCS bit(OCR bit 30)
    card_high_capacity = (ocr[0] & 0x40) !=0;

    //SDSC cards- 512-byte block length
    if (!card_high_capacity) {
        response = sd_send_command(CMD16,512, 0x01);
        sd_deselect();
        if (response!=0x00) {
            return SD_ERROR;
        }
    }

    //increase SPIspeed after init
    spi_set_baudrate(SD_SPI_PORT, SD_SPI_DATA_SPEED);

    //read card capacity
    if (!sd_read_capacity()) {
        return SD_ERROR;
    }

    card_initialized=true;

    return SD_OK;
}


//READ SECTORS
sd_status_t sd_card_read_blocks(uint8_t *buffer, uint32_t sector,uint32_t count)
{
    if (!card_initialized) {
        return SD_NOT_INITIALIZED;
    }
    if (buffer == NULL || count ==0 ||sector >=card_sector_count ||count> card_sector_count-sector) 
    {
        return SD_ERROR;
    }

    for (uint32_t i = 0; i< count; i++) {

        uint32_t address = card_high_capacity? sector + i: (sector +i) * SD_SECTOR_SIZE;
        uint8_t response = sd_send_command(CMD17,address,0x01);

        if (response!= 0x00) 
        {
            sd_deselect();
            return SD_ERROR;
        }
        if (!sd_receive_data(buffer + (i * SD_SECTOR_SIZE),SD_SECTOR_SIZE)) 
        {
            sd_deselect();
            return SD_TIMEOUT;
        }
        sd_deselect();
    }
    return SD_OK;
}


//WRITE SECTORSS
sd_status_t sd_card_write_blocks(const uint8_t *buffer,uint32_t sector,uint32_t count)
{
    if (!card_initialized) {
        return SD_NOT_INITIALIZED;
    }

    if (buffer == NULL || count == 0||sector >= card_sector_count ||count >card_sector_count - sector) 
    {
        return SD_ERROR;
    }

    for (uint32_t i = 0; i < count; i++) 
    {

        uint32_t address = card_high_capacity? sector + i: (sector + i) *SD_SECTOR_SIZE;
        uint8_t response = sd_send_command(CMD24,address,0x01);

        if (response != 0x00) 
        {
            sd_deselect();
            return SD_ERROR;
        }

        //start data block
        sd_transfer(TOKEN_START_BLOCK);

        //send 512
        const uint8_t *data =buffer + (i * SD_SECTOR_SIZE);
        for (uint16_t j = 0; j <SD_SECTOR_SIZE; j++) 
        {
            sd_transfer(data[j]);
        }

        //Dummy CRC
        sd_transfer(0xFF);
        sd_transfer(0xFF);

        //check data response
        response =sd_transfer(0xFF);

        if ((response &0x1F) !=TOKEN_DATA_ACCEPTED) 
        {
            sd_deselect();
            return SD_ERROR;
        }

        // Wait for write operation to finish
        if (!sd_wait_ready(SD_WRITE_TIMEOUT_MS))
        {
            sd_deselect();
            return SD_TIMEOUT;
        }
        sd_deselect();
    }

    return SD_OK;
}


//GETTING CARD INFO

uint32_t sd_card_get_sector_count(void)
{
    return card_sector_count;
}


bool sd_card_is_initialized(void)
{
    return card_initialized;
}
