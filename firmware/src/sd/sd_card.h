
#ifndef SD_CARD_H
#define SD_CARD_H

#include <stdint.h>
#include <stdbool.h>

#include "pins.h"

// spi (SPI0) config - the card slot on the back of the TFT module, wired by hand.
// SPI1 belongs to the screen, so the card gets its own bus.
#define SD_SPI_PORT spi0

#define SD_PIN_SCK  SD_SCK_PIN    // GPIO18 (SPI0 SCK)
#define SD_PIN_MOSI SD_MOSI_PIN   // GPIO19 (SPI0 TX)
#define SD_PIN_MISO SD_MISO_PIN   // GPIO16 (SPI0 RX)
#define SD_PIN_CS   SD_CS_PIN     // GPIO22 (plain GPIO, driven by the driver)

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
