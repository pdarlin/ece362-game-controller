//SD card test (serial output only, doesn't need the screen)
//Build/flash with:  pio run -e test_sd -t upload   then   pio device monitor
//
//Checks, in order: card init over SPI0, FatFs mount, list the root folder,
//write a file, read it back, delete it. Prints PASS/FAIL for each step.

//include other files
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "sd/sd_card.h"
#include "sd/fatfs/ff.h"
#include "tests.h"

#define TEST_FILE   "0:/sdtest.txt"
#define TEST_TEXT   "ECE362 SD card test\n"

static int failures;

static void report(const char *step, bool ok, int code)
{
    printf("[%s] %s", ok ? "PASS" : "FAIL", step);

    if (!ok)
    {
        printf(" (code %d)", code);
        failures++;
    }

    printf("\n");
}

//Print every entry in one folder (8.3 names, LFN is off in ffconf.h)
static void list_folder(const char *path)
{
    DIR dir;
    FILINFO info;

    FRESULT result = f_opendir(&dir, path);
    if (result != FR_OK)
    {
        printf("  (can't open %s: %d)\n", path, result);
        return;
    }

    printf("  %s:\n", path);
    while (f_readdir(&dir, &info) == FR_OK && info.fname[0] != '\0')
    {
        if (info.fattrib & AM_DIR)
        {
            printf("    %-12s <DIR>\n", info.fname);
        }
        else
        {
            printf("    %-12s %lu bytes\n", info.fname, (unsigned long)info.fsize);
        }
    }

    f_closedir(&dir);
}

void test_sd_run(void)
{
    static FATFS fs;   // static: FATFS holds a 512-byte sector buffer
    FIL file;
    UINT count;
    char buffer[64];

    tests_wait_for_monitor();   // output goes over USB: wait for a serial monitor
    printf("\n=== SD card test (SPI0: SCK %d, MOSI %d, MISO %d, CS %d) ===\n",
           SD_PIN_SCK, SD_PIN_MOSI, SD_PIN_MISO, SD_PIN_CS);

    //1. raw card init
    sd_status_t status = sd_card_init();
    report("card init", status == SD_OK, status);
    if (status != SD_OK)
    {
        printf("Check: card inserted, wiring to the pins above, card powered from 3.3V.\n");
        goto done;
    }

    uint32_t sectors = sd_card_get_sector_count();
    printf("  %lu sectors = %lu MB\n", (unsigned long)sectors, (unsigned long)(sectors / 2048));

    //2. mount
    FRESULT result = f_mount(&fs, "0:", 1);
    report("FatFs mount", result == FR_OK, result);
    if (result != FR_OK)
    {
        printf("Check: card is formatted FAT32 (exFAT is turned off in ffconf.h).\n");
        goto done;
    }

    //3. list what's on the card
    list_folder("0:/");
    list_folder("0:/games");
    list_folder("0:/snake");

    //4. write a file
    result = f_open(&file, TEST_FILE, FA_WRITE | FA_CREATE_ALWAYS);
    report("open for write", result == FR_OK, result);
    if (result == FR_OK)
    {
        result = f_write(&file, TEST_TEXT, strlen(TEST_TEXT), &count);
        report("write", result == FR_OK && count == strlen(TEST_TEXT), result);
        result = f_close(&file);
        report("close after write", result == FR_OK, result);
    }

    //5. read it back
    result = f_open(&file, TEST_FILE, FA_READ);
    report("open for read", result == FR_OK, result);
    if (result == FR_OK)
    {
        memset(buffer, 0, sizeof buffer);
        result = f_read(&file, buffer, sizeof buffer - 1, &count);
        report("read back matches", result == FR_OK && strcmp(buffer, TEST_TEXT) == 0, result);
        f_close(&file);
    }

    //6. clean up
    result = f_unlink(TEST_FILE);
    report("delete test file", result == FR_OK, result);

    f_unmount("0:");

done:
    printf("=== SD test done: %s (%d failed) ===\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);

    while (true)
    {
        sleep_ms(1000);
    }
}
