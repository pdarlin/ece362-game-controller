
#include "diskio.h"
#include "../sd_card.h"
#include <stddef.h>
#include <stdint.h>

/*
 * We currently support one SD card:
 * Physical drive 0.
 */

DSTATUS disk_initialize(BYTE pdrv)
{
    if (pdrv != 0)
        return STA_NOINIT;

    if (sd_card_is_initialized())
        return 0;

    if (sd_card_init() == SD_OK)
        return 0;

    return STA_NOINIT;
}


DSTATUS disk_status(BYTE pdrv)
{
    if (pdrv != 0)
        return STA_NOINIT;

    if (!sd_card_is_initialized())
        return STA_NOINIT;

    return 0;
}


DRESULT disk_read(
    BYTE pdrv,
    BYTE *buff,
    LBA_t sector,
    UINT count
)
{
    if (pdrv != 0 || buff ==NULL || count == 0)
        return RES_PARERR;

    if (!sd_card_is_initialized())
        return RES_NOTRDY;

#if FF_LBA64
    if (sector > UINT32_MAX)
        return RES_PARERR;
#endif

    uint32_t capacity = sd_card_get_sector_count();

    if (sector >= capacity || count > capacity - sector)
        return RES_PARERR;

    if (sd_card_read_blocks(buff, (uint32_t)sector, count) == SD_OK)
        return RES_OK;

    return RES_ERROR;
}


DRESULT disk_write(
    BYTE pdrv,
    const BYTE *buff,
    LBA_t sector,
    UINT count
)
{
    if (pdrv != 0 || buff == NULL || count == 0)
        return RES_PARERR;

    if (!sd_card_is_initialized())
        return RES_NOTRDY;

#if FF_LBA64
    if (sector > UINT32_MAX)
        return RES_PARERR;
#endif

    uint32_t capacity = sd_card_get_sector_count();

    if (sector >= capacity || count > capacity - sector)
        return RES_PARERR;

    if (sd_card_write_blocks(buff, (uint32_t)sector, count) == SD_OK)
        return RES_OK;

    return RES_ERROR;
}


DRESULT disk_ioctl(BYTE pdrv,BYTE cmd,void *buff)
{
    if (pdrv != 0)
        return RES_PARERR;

    if (!sd_card_is_initialized())
        return RES_NOTRDY;

    switch (cmd)
    {
        case CTRL_SYNC:
            // Writes complete synchronously in our SD driver.
            return RES_OK;

        case GET_SECTOR_COUNT:
            if (buff == NULL)
                return RES_PARERR;

            *(LBA_t *)buff = sd_card_get_sector_count();
            return RES_OK;

        case GET_SECTOR_SIZE:
            if (buff == NULL)
                return RES_PARERR;

            *(WORD *)buff = SD_SECTOR_SIZE;
            return RES_OK;

        case GET_BLOCK_SIZE:
            if (buff == NULL)
                return RES_PARERR;

            // Erase block size is not currently reported.
            *(DWORD *)buff = 1;
            return RES_OK;

        case CTRL_TRIM:
            // No trim operation is implemented by our SD driver.
            return RES_PARERR; //changed from RES_OK

        default:
            return RES_PARERR;
    }
}


/*
 * Return a default timestamp:
 * January 1, 1980, at midnight.
 */
DWORD get_fattime(void)
{
    return ((DWORD)1 << 21) | ((DWORD)1 << 16);
}
