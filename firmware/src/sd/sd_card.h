
#ifndef SD_CARD_H
#define SD_CARD_H

#include <stdint.h>
#include <stdbool.h>

// spi (SPI1) config
#define SD_SPI_PORT spi1

#define SD_PIN_SCK  10
#define SD_PIN_MOSI 11
#define SD_PIN_MISO 12
#define SD_PIN_CS   13

#define SD_SECTOR_SIZE 512

//initialization
typedef enum {
    SD_OK = 0,
    SD_ERROR,
    SD_TIMEOUT,
    SD_NOT_INITIALIZED
} sd_status_t;


sd_status_t sd_card_init(void);

// Read one or more sectors (512byte)
sd_status_t sd_card_read_blocks(uint8_t *buffer,uint32_t sector,uint32_t count);

//write one or more sectors (512byte)
sd_status_t sd_card_write_blocks(const uint8_t *buffer,uint32_t sector,uint32_t count);

//gettotal number of sectors
uint32_t sd_card_get_sector_count(void);

// Check if the card is initialized
bool sd_card_is_initialized(void);

#endif
