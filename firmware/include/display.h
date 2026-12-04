#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <stdbool.h>

#define DISPLAY_WIDTH   320
#define DISPLAY_HEIGHT  240

//RGB565 colors
#define COLOR_BLACK     0x0000
#define COLOR_WHITE     0xFFFF
#define COLOR_GRAY      0x7BEF
#define COLOR_BLUE      0x001F
#define COLOR_GREEN     0x07E0
#define COLOR_RED       0xF800

void display_init(void);                                   // SPI1 + ILI9341 setup, clears the screen
void display_fill_screen(uint16_t color);
void display_fill_rect(int x, int y, int w, int h, uint16_t color);
void display_draw_text(int x, int y, const char *text,     // 5x7 font, each char is 6x8 px
                       uint16_t fg, uint16_t bg, uint8_t scale);

#endif
