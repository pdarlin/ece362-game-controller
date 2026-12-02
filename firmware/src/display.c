//TODO:
//get the ILI9341 screen talking over SPI1 and drawing stuff

//include other files
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "pins.h"
#include "display.h"


//Setup the display
void display_init(void)
{
    //TODO:
    //set up spi1 and the SCK/MOSI pins, then make CS, DC and RST normal outputs (CS starts high).
    //reset the screen (RST low for ~10 ms, then high and wait ~120 ms), send the ILI9341 startup
    //commands (16-bit color, landscape 320x240, display on), and clear it to black.
}

//TODO:
//once the screen turns on, add drawing stuff like fill rect, draw pixel, draw a bitmap and draw text
