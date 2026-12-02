//TODO:
//get the microSD card working over SPI0 so we can read/write files

//include other files
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "pins.h"
#include "sdcard.h"


//Setup the SD card. Returns false if no card is found, so the game can run without it.
bool sdcard_init(void)
{
    //TODO:
    //start spi0 slow (400 kHz max, cards need that), set up the SCK/MOSI/MISO pins (pull-up on MISO)
    //and make CS a normal output that starts high. send 80+ clocks with CS high, then
    //CMD0 -> CMD8 -> ACMD41 (keep trying till it's ready) -> CMD58. then speed SPI up (~12.5 MHz)
    //and mount the filesystem with FatFs.
    return false;
}

//TODO:
//once the card works, add a read file function (levels/assets) and a write file one (high scores)
