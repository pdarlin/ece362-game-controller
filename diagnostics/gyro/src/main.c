#include <stdint.h>
#include <stdio.h>

#include "hardware/i2c.h"
#include "pico/stdlib.h"

#ifndef DIAG_SDA
#define DIAG_SDA 36
#endif
#ifndef DIAG_SCL
#define DIAG_SCL 37
#endif
#ifndef DIAG_I2C_HZ
#define DIAG_I2C_HZ 400000
#endif

#define BUS i2c0
#define TIMEOUT_US 3000
#define WHO_AM_I 0x75
#define PWR_MGMT_1 0x6B
#define ACCEL_XOUT_H 0x3B

static bool read_registers(uint8_t address, uint8_t reg, uint8_t *data, size_t length)
{
    return i2c_write_timeout_us(BUS, address, &reg, 1, true, TIMEOUT_US) == 1 &&
           i2c_read_timeout_us(BUS, address, data, length, false, TIMEOUT_US) == (int)length;
}

static int16_t signed_word(const uint8_t *bytes)
{
    return (int16_t)((uint16_t)bytes[0] << 8 | bytes[1]);
}

int main(void)
{
    stdio_init_all();
    uint baud = i2c_init(BUS, DIAG_I2C_HZ);
    gpio_set_function(DIAG_SDA, GPIO_FUNC_I2C);
    gpio_set_function(DIAG_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(DIAG_SDA);
    gpio_pull_up(DIAG_SCL);
    sleep_ms(2000);

    for (;;) {
        printf("\nI2C0 at %u Hz, SDA GPIO%d, SCL GPIO%d\n", baud, DIAG_SDA, DIAG_SCL);
        printf("Idle levels: SDA=%d SCL=%d\n", gpio_get(DIAG_SDA), gpio_get(DIAG_SCL));
        printf("Scan ACKs:");
        bool found = false;
        for (uint8_t address = 0x08; address <= 0x77; ++address) {
            uint8_t byte;
            if (i2c_read_timeout_us(BUS, address, &byte, 1, false, TIMEOUT_US) == 1) {
                printf(" 0x%02X", address);
                found = true;
            }
        }
        puts(found ? "" : " none");

        uint8_t selected = 0;
        for (uint8_t address = 0x68; address <= 0x69; ++address) {
            uint8_t id;
            if (!read_registers(address, WHO_AM_I, &id, 1)) {
                printf("0x%02X: WHO_AM_I read failed\n", address);
                continue;
            }
            bool known = id == 0x68 || id == 0x70 || id == 0x71 || id == 0x73;
            printf("0x%02X: WHO_AM_I=0x%02X (%s)\n",
                   address, id, known ? "known MPU ID" : "unexpected ID");
            if (known && selected == 0) {
                selected = address;
            }
        }
        if (selected == 0) {
            sleep_ms(2000);
            continue;
        }

        const uint8_t wake[] = { PWR_MGMT_1, 0x01 };
        if (i2c_write_timeout_us(BUS, selected, wake, sizeof wake, false, TIMEOUT_US) != (int)sizeof wake) {
            puts("Wake write failed");
            sleep_ms(1000);
            continue;
        }
        sleep_ms(100);

        printf("Raw samples from 0x%02X (signed counts)\n", selected);
        for (;;) {
            uint8_t data[14];
            if (!read_registers(selected, ACCEL_XOUT_H, data, sizeof data)) {
                puts("Raw burst read failed; rescanning");
                sleep_ms(1000);
                break;
            }
            printf("accel %6d %6d %6d   gyro %6d %6d %6d\n",
                   signed_word(data), signed_word(data + 2), signed_word(data + 4),
                   signed_word(data + 8), signed_word(data + 10), signed_word(data + 12));
            sleep_ms(200);
        }
    }
}
