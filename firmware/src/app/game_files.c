//Settings and high scores on the SD card (see game_files.h)

//include other files
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include "sd/fatfs/ff.h"
#include "game_files.h"


//"0:/snake" + "game.cfg" -> "0:/snake/game.cfg"
static bool make_path(char *path, const char *folder, const char *file)
{
    int length = snprintf(path, GAME_PATH_MAX_LEN, "%s/%s", folder, file);
    return length > 0 && length < GAME_PATH_MAX_LEN;
}

int game_file_read(const char *folder, const char *file, char *buffer, size_t buffer_size)
{
    char path[GAME_PATH_MAX_LEN];
    FIL handle;
    UINT bytes_read = 0;

    if (buffer_size == 0 || !make_path(path, folder, file))
    {
        return -1;
    }

    if (f_open(&handle, path, FA_READ) != FR_OK)
    {
        return -1;   // no card, or no such file
    }

    FSIZE_t size = f_size(&handle);
    if (size >= buffer_size)
    {
        f_close(&handle);
        return -1;
    }
    FRESULT result = f_read(&handle, buffer, (UINT)size, &bytes_read);
    FRESULT close_result = f_close(&handle);
    if (result != FR_OK || close_result != FR_OK || bytes_read != size)
    {
        return -1;
    }

    buffer[bytes_read] = '\0';
    return (int)bytes_read;
}

bool game_cfg_load(const char *folder, game_cfg_t *cfg)
{
    cfg->loaded = game_file_read(folder, "game.cfg", cfg->text, sizeof cfg->text) >= 0;

    if (!cfg->loaded)
    {
        cfg->text[0] = '\0';
    }

    return cfg->loaded;
}

//Find "key=value" on its own line and copy the value (spaces around it trimmed)
bool game_cfg_get_text(const game_cfg_t *cfg, const char *key, char *out, size_t out_size)
{
    size_t key_length = strlen(key);
    const char *line = cfg->text;

    while (*line != '\0')
    {
        const char *line_end = strchr(line, '\n');
        if (line_end == NULL)
        {
            line_end = line + strlen(line);
        }

        const char *start = line;
        while (start < line_end && isspace((unsigned char)*start))
        {
            start++;
        }

        if (*start != '#' && (size_t)(line_end - start) > key_length &&
            strncmp(start, key, key_length) == 0)
        {
            const char *equals = start + key_length;
            while (equals < line_end && (*equals == ' ' || *equals == '\t'))
            {
                equals++;
            }

            if (equals < line_end && *equals == '=')
            {
                const char *value = equals + 1;
                const char *value_end = line_end;

                while (value < value_end && isspace((unsigned char)*value))
                {
                    value++;
                }
                while (value_end > value && isspace((unsigned char)value_end[-1]))   // also drops '\r'
                {
                    value_end--;
                }

                size_t length = (size_t)(value_end - value);
                if (out_size == 0 || length == 0)
                {
                    return false;
                }
                if (length >= out_size)
                {
                    length = out_size - 1;
                }

                memcpy(out, value, length);
                out[length] = '\0';
                return true;
            }
        }

        line = (*line_end == '\n') ? line_end + 1 : line_end;
    }

    return false;
}

int32_t game_cfg_get_int(const game_cfg_t *cfg, const char *key, int32_t fallback, int32_t min, int32_t max)
{
    char text[16];
    char *end;

    if (!game_cfg_get_text(cfg, key, text, sizeof text))
    {
        return fallback;
    }

    long value = strtol(text, &end, 10);

    if (end == text || *end != '\0' || value < min || value > max)
    {
        return fallback;   // not a number, or out of range: keep the default
    }

    return (int32_t)value;
}

bool game_high_score_load(const char *folder, int32_t *score)
{
    char text[16];
    char *end;

    if (game_file_read(folder, "hiscore.txt", text, sizeof text) <= 0)
    {
        return false;
    }

    errno = 0;
    long value = strtol(text, &end, 10);

    if (end == text || errno == ERANGE || value < 0 || value > INT32_MAX)
    {
        return false;
    }

    while (isspace((unsigned char)*end)) end++;
    if (*end != '\0') return false;

    *score = (int32_t)value;
    return true;
}

bool game_high_score_save(const char *folder, int32_t score)
{
    char path[GAME_PATH_MAX_LEN];
    char text[16];
    FIL handle;
    UINT bytes_written = 0;

    if (!make_path(path, folder, "hiscore.txt"))
    {
        return false;
    }

    int length = snprintf(text, sizeof text, "%ld\n", (long)score);

    if (f_open(&handle, path, FA_WRITE | FA_OPEN_ALWAYS) != FR_OK)
    {
        return false;
    }

    FRESULT result = f_write(&handle, text, (UINT)length, &bytes_written);
    if (result == FR_OK && bytes_written == (UINT)length && f_tell(&handle) < f_size(&handle))
    {
        result = f_truncate(&handle);   // discard trailing bytes from an older, longer record
    }
    FRESULT close_result = f_close(&handle);   // f_close flushes it to the card

    return result == FR_OK && close_result == FR_OK && bytes_written == (UINT)length;
}
