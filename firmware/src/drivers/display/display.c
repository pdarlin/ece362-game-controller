//ILI9341 320x240 TFT over SPI1 (pins in pins.h)

//include other files
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "pins.h"
#include "display.h"


//SPI bus (GP10 / GP11 are SPI1's pins)
#define TFT_SPI         spi1
#define TFT_SPI_HZ      25000000   // 150 MHz / 6 exactly; drop to 10 MHz if the picture is garbled

//Screen orientation (MADCTL register): MV swaps x/y for landscape, MX + MY turn it 180 degrees
//(the panel is mounted upside down on our board), BGR because the color filter is blue-green-red.
//0xE8 = MY | MX | MV | BGR. If the picture is ever upside down again, use 0x28 (MV | BGR).
#define TFT_MADCTL      0xE8

//ILI9341 commands used by the drawing helpers
#define ILI9341_CASET   0x2A    // column address set (x range)
#define ILI9341_PASET   0x2B    // page address set (y range)
#define ILI9341_RAMWR   0x2C    // memory write (pixels follow)
#define ILI9341_SWRESET 0x01    // software reset
#define ILI9341_SLPOUT  0x11    // wake up from sleep
#define ILI9341_DISPON  0x29    // turn the picture on
#define ILI9341_MADCTL  0x36    // memory access control (orientation)
#define ILI9341_PIXFMT  0x3A    // pixel format

//Font: 5x7 dots, drawn in a 6x8 cell so characters and lines don't touch
#define FONT_FIRST      ' '     // first character in the table
#define FONT_LAST       '~'     // last character in the table
#define CHAR_COLS       6
#define CHAR_ROWS       8
#define MAX_TEXT_SCALE  8       // biggest scale display_draw_text allows
#define FILL_CHUNK_PX   128     // pixels sent per SPI write when filling

//Classic 5x7 ASCII font. Each character is 5 columns, left to right.
//Bit 0 of a column is the top dot, bit 6 is the bottom dot.
static const uint8_t font5x7[FONT_LAST - FONT_FIRST + 1][5] =
{
    {0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x00,0x00,0x5F,0x00,0x00}, // !
    {0x00,0x07,0x00,0x07,0x00}, // "
    {0x14,0x7F,0x14,0x7F,0x14}, // #
    {0x24,0x2A,0x7F,0x2A,0x12}, // $
    {0x23,0x13,0x08,0x64,0x62}, // %
    {0x36,0x49,0x55,0x22,0x50}, // &
    {0x00,0x05,0x03,0x00,0x00}, // '
    {0x00,0x1C,0x22,0x41,0x00}, // (
    {0x00,0x41,0x22,0x1C,0x00}, // )
    {0x08,0x2A,0x1C,0x2A,0x08}, // *
    {0x08,0x08,0x3E,0x08,0x08}, // +
    {0x00,0x50,0x30,0x00,0x00}, // ,
    {0x08,0x08,0x08,0x08,0x08}, // -
    {0x00,0x60,0x60,0x00,0x00}, // .
    {0x20,0x10,0x08,0x04,0x02}, // /
    {0x3E,0x51,0x49,0x45,0x3E}, // 0
    {0x00,0x42,0x7F,0x40,0x00}, // 1
    {0x42,0x61,0x51,0x49,0x46}, // 2
    {0x21,0x41,0x45,0x4B,0x31}, // 3
    {0x18,0x14,0x12,0x7F,0x10}, // 4
    {0x27,0x45,0x45,0x45,0x39}, // 5
    {0x3C,0x4A,0x49,0x49,0x30}, // 6
    {0x01,0x71,0x09,0x05,0x03}, // 7
    {0x36,0x49,0x49,0x49,0x36}, // 8
    {0x06,0x49,0x49,0x29,0x1E}, // 9
    {0x00,0x36,0x36,0x00,0x00}, // :
    {0x00,0x56,0x36,0x00,0x00}, // ;
    {0x08,0x14,0x22,0x41,0x00}, // <
    {0x14,0x14,0x14,0x14,0x14}, // =
    {0x00,0x41,0x22,0x14,0x08}, // >
    {0x02,0x01,0x51,0x09,0x06}, // ?
    {0x32,0x49,0x79,0x41,0x3E}, // @
    {0x7E,0x11,0x11,0x11,0x7E}, // A
    {0x7F,0x49,0x49,0x49,0x36}, // B
    {0x3E,0x41,0x41,0x41,0x22}, // C
    {0x7F,0x41,0x41,0x22,0x1C}, // D
    {0x7F,0x49,0x49,0x49,0x41}, // E
    {0x7F,0x09,0x09,0x01,0x01}, // F
    {0x3E,0x41,0x41,0x51,0x32}, // G
    {0x7F,0x08,0x08,0x08,0x7F}, // H
    {0x00,0x41,0x7F,0x41,0x00}, // I
    {0x20,0x40,0x41,0x3F,0x01}, // J
    {0x7F,0x08,0x14,0x22,0x41}, // K
    {0x7F,0x40,0x40,0x40,0x40}, // L
    {0x7F,0x02,0x04,0x02,0x7F}, // M
    {0x7F,0x04,0x08,0x10,0x7F}, // N
    {0x3E,0x41,0x41,0x41,0x3E}, // O
    {0x7F,0x09,0x09,0x09,0x06}, // P
    {0x3E,0x41,0x51,0x21,0x5E}, // Q
    {0x7F,0x09,0x19,0x29,0x46}, // R
    {0x46,0x49,0x49,0x49,0x31}, // S
    {0x01,0x01,0x7F,0x01,0x01}, // T
    {0x3F,0x40,0x40,0x40,0x3F}, // U
    {0x1F,0x20,0x40,0x20,0x1F}, // V
    {0x7F,0x20,0x18,0x20,0x7F}, // W
    {0x63,0x14,0x08,0x14,0x63}, // X
    {0x03,0x04,0x78,0x04,0x03}, // Y
    {0x61,0x51,0x49,0x45,0x43}, // Z
    {0x00,0x7F,0x41,0x41,0x00}, // [
    {0x02,0x04,0x08,0x10,0x20}, // backslash
    {0x00,0x41,0x41,0x7F,0x00}, // ]
    {0x04,0x02,0x01,0x02,0x04}, // ^
    {0x40,0x40,0x40,0x40,0x40}, // _
    {0x00,0x01,0x02,0x04,0x00}, // `
    {0x20,0x54,0x54,0x54,0x78}, // a
    {0x7F,0x48,0x44,0x44,0x38}, // b
    {0x38,0x44,0x44,0x44,0x20}, // c
    {0x38,0x44,0x44,0x48,0x7F}, // d
    {0x38,0x54,0x54,0x54,0x18}, // e
    {0x08,0x7E,0x09,0x01,0x02}, // f
    {0x0C,0x52,0x52,0x52,0x3E}, // g
    {0x7F,0x08,0x04,0x04,0x78}, // h
    {0x00,0x44,0x7D,0x40,0x00}, // i
    {0x20,0x40,0x44,0x3D,0x00}, // j
    {0x7F,0x10,0x28,0x44,0x00}, // k
    {0x00,0x41,0x7F,0x40,0x00}, // l
    {0x7C,0x04,0x18,0x04,0x78}, // m
    {0x7C,0x08,0x04,0x04,0x78}, // n
    {0x38,0x44,0x44,0x44,0x38}, // o
    {0x7C,0x14,0x14,0x14,0x08}, // p
    {0x08,0x14,0x14,0x18,0x7C}, // q
    {0x7C,0x08,0x04,0x04,0x08}, // r
    {0x48,0x54,0x54,0x54,0x20}, // s
    {0x04,0x3F,0x44,0x40,0x20}, // t
    {0x3C,0x40,0x40,0x20,0x7C}, // u
    {0x1C,0x20,0x40,0x20,0x1C}, // v
    {0x3C,0x40,0x30,0x40,0x3C}, // w
    {0x44,0x28,0x10,0x28,0x44}, // x
    {0x0C,0x50,0x50,0x50,0x3C}, // y
    {0x44,0x64,0x54,0x4C,0x44}, // z
    {0x00,0x08,0x36,0x41,0x00}, // {
    {0x00,0x00,0x7F,0x00,0x00}, // |
    {0x00,0x41,0x36,0x08,0x00}, // }
    {0x08,0x04,0x08,0x10,0x08}, // ~
};


//SPI helpers
static void tft_select(void)
{
    gpio_put(TFT_CS_PIN, 0);   // CS low = screen listens
}

static void tft_deselect(void)
{
    gpio_put(TFT_CS_PIN, 1);
}

//DC low = the byte is a command, DC high = the bytes are data
static void tft_write_command(uint8_t command)
{
    gpio_put(TFT_DC_PIN, 0);
    spi_write_blocking(TFT_SPI, &command, 1);   // returns once the byte has fully shifted out
    gpio_put(TFT_DC_PIN, 1);
}

static void tft_write_data(const uint8_t *data, size_t num_bytes)
{
    spi_write_blocking(TFT_SPI, data, num_bytes);
}

//Pick the rectangle the next pixels go into (inclusive corners), then start writing
static void tft_set_window(int x0, int y0, int x1, int y1)
{
    uint8_t columns[4] = { (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1 };
    uint8_t rows[4]    = { (uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1 };

    tft_write_command(ILI9341_CASET);
    tft_write_data(columns, 4);
    tft_write_command(ILI9341_PASET);
    tft_write_data(rows, 4);
    tft_write_command(ILI9341_RAMWR);
}

//Send the same color num_pixels times, a chunk at a time
static void tft_write_color_repeat(uint16_t color, uint32_t num_pixels)
{
    static uint8_t chunk[FILL_CHUNK_PX * 2];

    for (int pixel = 0; pixel < FILL_CHUNK_PX; pixel++)
    {
        chunk[2 * pixel]     = (uint8_t)(color >> 8);   // high byte first
        chunk[2 * pixel + 1] = (uint8_t)color;
    }

    while (num_pixels > 0)
    {
        uint32_t pixels_now = (num_pixels > FILL_CHUNK_PX) ? FILL_CHUNK_PX : num_pixels;
        tft_write_data(chunk, pixels_now * 2);
        num_pixels -= pixels_now;
    }
}

//Draw one character cell (6x8 dots, each dot scale x scale pixels)
static void draw_char(int x, int y, unsigned char character, uint16_t fg, uint16_t bg, uint8_t scale)
{
    int cell_w = CHAR_COLS * scale;
    int cell_h = CHAR_ROWS * scale;

    //only draw characters that fit on screen completely
    if (x < 0 || y < 0 || x + cell_w > DISPLAY_WIDTH || y + cell_h > DISPLAY_HEIGHT)
    {
        return;
    }

    if (character < FONT_FIRST || character > FONT_LAST)
    {
        character = '?';
    }

    const uint8_t *glyph = font5x7[character - FONT_FIRST];
    uint8_t line[CHAR_COLS * MAX_TEXT_SCALE * 2];   // one row of pixels

    tft_select();
    tft_set_window(x, y, x + cell_w - 1, y + cell_h - 1);

    for (int row = 0; row < CHAR_ROWS; row++)
    {
        int num_bytes = 0;

        for (int col = 0; col < CHAR_COLS; col++)
        {
            bool dot = (col < 5) && ((glyph[col] >> row) & 1);   // column 5 is the gap
            uint16_t color = dot ? fg : bg;

            for (int repeat = 0; repeat < scale; repeat++)
            {
                line[num_bytes++] = (uint8_t)(color >> 8);
                line[num_bytes++] = (uint8_t)color;
            }
        }

        for (int repeat = 0; repeat < scale; repeat++)   // each dot row is scale pixels tall
        {
            tft_write_data(line, num_bytes);
        }
    }

    tft_deselect();
}


//ILI9341 startup commands: command, number of data bytes, data bytes...
//Power, VCOM and gamma values are the common ILI9341 module settings.
static const uint8_t init_commands[] =
{
    0xEF, 3, 0x03, 0x80, 0x02,
    0xCF, 3, 0x00, 0xC1, 0x30,                    // power control B
    0xED, 4, 0x64, 0x03, 0x12, 0x81,              // power on sequence
    0xE8, 3, 0x85, 0x00, 0x78,                    // driver timing A
    0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,        // power control A
    0xF7, 1, 0x20,                                // pump ratio
    0xEA, 2, 0x00, 0x00,                          // driver timing B
    0xC0, 1, 0x23,                                // power control 1
    0xC1, 1, 0x10,                                // power control 2
    0xC5, 2, 0x3E, 0x28,                          // VCOM control 1
    0xC7, 1, 0x86,                                // VCOM control 2
    ILI9341_MADCTL, 1, TFT_MADCTL,                // landscape 320x240
    0x37, 2, 0x00, 0x00,                          // vertical scroll start = 0
    ILI9341_PIXFMT, 1, 0x55,                      // 16 bits per pixel (RGB565)
    0xB1, 2, 0x00, 0x18,                          // frame rate ~79 Hz
    0xB6, 3, 0x08, 0x82, 0x27,                    // display function control
    0xF2, 1, 0x00,                                // 3-gamma off
    0x26, 1, 0x01,                                // gamma curve 1
    0xE0, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1,
              0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,   // positive gamma
    0xE1, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1,
              0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,   // negative gamma
};

//Setup the display
void display_init(void)
{
    //SPI1: mode 0, 8-bit. Only SCK and MOSI; the screen never sends anything back.
    spi_init(TFT_SPI, TFT_SPI_HZ);
    spi_set_format(TFT_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(TFT_SCK_PIN, GPIO_FUNC_SPI);
    gpio_set_function(TFT_MOSI_PIN, GPIO_FUNC_SPI);

    //CS, DC, RST and the backlight are plain outputs
    gpio_init(TFT_CS_PIN);
    gpio_put(TFT_CS_PIN, 1);          // not selected yet
    gpio_set_dir(TFT_CS_PIN, GPIO_OUT);

    gpio_init(TFT_DC_PIN);
    gpio_put(TFT_DC_PIN, 1);
    gpio_set_dir(TFT_DC_PIN, GPIO_OUT);

    gpio_init(TFT_RST_PIN);
    gpio_put(TFT_RST_PIN, 1);
    gpio_set_dir(TFT_RST_PIN, GPIO_OUT);

    gpio_init(TFT_BL_PIN);
    gpio_put(TFT_BL_PIN, 0);          // backlight off until the screen is cleared
    gpio_set_dir(TFT_BL_PIN, GPIO_OUT);

    //hardware reset: RST low 10 ms, then the chip needs 120 ms before it takes commands
    sleep_ms(5);
    gpio_put(TFT_RST_PIN, 0);
    sleep_ms(10);
    gpio_put(TFT_RST_PIN, 1);
    sleep_ms(120);

    tft_select();

    tft_write_command(ILI9341_SWRESET);   // in case RST isn't wired, start from a known state
    sleep_ms(150);

    for (size_t i = 0; i < sizeof init_commands; )
    {
        uint8_t command = init_commands[i++];
        uint8_t num_bytes = init_commands[i++];

        tft_write_command(command);
        tft_write_data(&init_commands[i], num_bytes);
        i += num_bytes;
    }

    tft_write_command(ILI9341_SLPOUT);    // wake up; needs 120 ms before the next command
    sleep_ms(120);
    tft_write_command(ILI9341_DISPON);
    sleep_ms(20);

    tft_deselect();

    //clear the random power-on pixels, then light it up
    display_fill_screen(COLOR_BLACK);
    gpio_put(TFT_BL_PIN, 1);
}

//Fill the whole screen with one color
void display_fill_screen(uint16_t color)
{
    display_fill_rect(0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT, color);
}

//Fill a rectangle with one color (anything off screen is cut off)
void display_fill_rect(int x, int y, int w, int h, uint16_t color)
{
    //clip to the screen
    if (x < 0)
    {
        w += x;
        x = 0;
    }

    if (y < 0)
    {
        h += y;
        y = 0;
    }

    if (x + w > DISPLAY_WIDTH)
    {
        w = DISPLAY_WIDTH - x;
    }

    if (y + h > DISPLAY_HEIGHT)
    {
        h = DISPLAY_HEIGHT - y;
    }

    if (w <= 0 || h <= 0)
    {
        return;   // nothing left on screen
    }

    tft_select();
    tft_set_window(x, y, x + w - 1, y + h - 1);
    tft_write_color_repeat(color, (uint32_t)w * (uint32_t)h);
    tft_deselect();
}

//Draw text with the 5x7 font. Each character takes 6*scale px across and 8*scale px down.
//'\n' starts a new line. Characters that would go off screen are skipped.
void display_draw_text(int x, int y, const char *text, uint16_t fg, uint16_t bg, uint8_t scale)
{
    if (text == NULL)
    {
        return;
    }

    if (scale < 1)
    {
        scale = 1;
    }

    if (scale > MAX_TEXT_SCALE)
    {
        scale = MAX_TEXT_SCALE;
    }

    int cursor_x = x;
    int cursor_y = y;

    for (const char *next = text; *next != '\0'; next++)
    {
        if (*next == '\n')
        {
            cursor_x = x;
            cursor_y += CHAR_ROWS * scale;
            continue;
        }

        draw_char(cursor_x, cursor_y, (unsigned char)*next, fg, bg, scale);
        cursor_x += CHAR_COLS * scale;
    }
}

//TODO:
//add draw pixel and draw bitmap (title.bin) when a game needs them
