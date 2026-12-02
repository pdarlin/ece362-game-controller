#ifndef SDCARD_H
#define SDCARD_H

#include <stdint.h>
#include <stdbool.h>

bool sdcard_init(void);     // SPI0 + card setup + mount; false if no card

#endif
