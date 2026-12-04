//include other files
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include "gyro.h"
#include "pins.h"
 
 
//Global constants kept in one place so they are quick to change
 
//Pins and bus
#define GYRO_I2C       i2c0
#define GYRO_SDA_PIN   MPU_SDA_PIN   // GPIO36 (I2C0 SDA)
#define GYRO_SCL_PIN   MPU_SCL_PIN   // GPIO37 (I2C0 SCL)
#define GYRO_I2C_HZ    400000  // MPU-6050 max is 400 kHz (RP2350 max could do 1 MHz)
 
//MPU Registers (names kept the same as the MPU-6050 register map)
#define MPU_ADDR          0x68     // AD0 low. Use 0x69 if AD0 is tied high.
#define REG_SMPLRT_DIV    0x19
#define REG_CONFIG        0x1A
#define REG_GYRO_CONFIG   0x1B
#define REG_ACCEL_CONFIG  0x1C
#define REG_ACCEL_CONFIG2 0x1D     // MPU-9250/6500 only: accelerometer low-pass filter
#define REG_ACCEL_XOUT_H  0x3B     // start of 14-byte block: accel(6) temp(2) gyro(6)
#define REG_PWR_MGMT_1    0x6B
#define REG_WHO_AM_I      0x75
 
//Unit conversions (the datasheet calls these "LSB per unit")
#define ACCEL_COUNTS_PER_G    16384.0f  // +-2 g full scale
#define GYRO_COUNTS_PER_DPS   131.0f    // +-250 deg/s full scale
#define RAD_TO_DEG            57.29578f
#define I2C_TIMEOUT_US        2000      // don't hang forever if a wire falls out
 
//Tuning
#define FILTER_GYRO_WEIGHT  0.98f  // complementary filter: how much to trust the gyro
#define MAX_TILT_DEG        30.0f  // degrees of tilt that counts as "full stick"
#define DEADZONE_DEG        3.0f   // degrees around level that count as "no tilt"
#define LEVEL_CAL_SAMPLES   100    // samples averaged when setting the plane (~1 s)
#define READ_PERIOD_MS      10     // 100 Hz update rate
#define STICK_MAX           127    // largest stick value in either direction
#define MIN_CAL_SAMPLES     80     // require at least 80 of the 100 calibration reads
#define MAX_SAMPLE_AGE_US   100000

//Steering sensitivity (smaller = more sensitive). Was ~16 degrees before.
#define GYRO_TURN_DEG          8.0f   // tilt past this many degrees = turn that way
#define GYRO_RELEASE_FRACTION  0.6f   // must drop under 60% of that (~5 deg) to let go
#define GYRO_SWITCH_DEG        4.0f   // a new direction must beat the old one by this much
#define GYRO_MIN_TURN_DEG      3.0f   // gyro_set_turn_angle won't go lower (noise starts here)
#define GYRO_MAX_TURN_DEG      30.0f

//Which way is which (depends on how the GY-521 is mounted in the controller).
//Turn on GYRO_DEBUG, tilt the board, and fix these until the printed direction matches.
#define TILT_SWAP_AXES      1      // 1 if tilting forward shows up as LEFT/RIGHT
#define TILT_RIGHT_SIGN     1      // -1 if tilting the right side down shows LEFT
#define TILT_FORWARD_SIGN  -1      // -1 if tilting forward (away from you) shows DOWN
 
//Shared state (extern'd in gyro.h)
gyro_data_t gyro;                         // latest sensor values and tilt
volatile int8_t stick_left_right   = 0;   // -127..127, + = right side down
volatile int8_t stick_forward_back = 0;   // -127..127, + = tilted forward
volatile float gyro_turn_deg = GYRO_TURN_DEG;   // live steering threshold, change with gyro_set_turn_angle()

//Private state
static float rate_x_offset_dps, rate_y_offset_dps, rate_z_offset_dps;  // gyro error measured while still
static float level_roll_deg, level_pitch_deg;          // the "level plane" captured at startup
static float filtered_roll_deg, filtered_pitch_deg;    // filtered absolute angles
static uint64_t last_read_time_us;                     // when gyro_read last ran
static bool gyro_configured = false;                   // gyro_set found the sensor
static bool sample_valid;
static bool steering_on = true;                        // tilt steers the snake
 
 
//I2C Helper functions
static bool mpu_write(uint8_t reg_addr, uint8_t value)
{
    uint8_t packet[2] = { reg_addr, value };   // register first, then the data byte
    return i2c_write_timeout_us(GYRO_I2C, MPU_ADDR, packet, 2, false, I2C_TIMEOUT_US) == 2;
}
 
static bool mpu_read(uint8_t reg_addr, uint8_t *read_buf, size_t num_bytes)
{
    // Send the register address, keep the bus (nostop = true -> repeated start),
    // then read num_bytes. The MPU-6050 auto-increments the register address.
    if (i2c_write_timeout_us(GYRO_I2C, MPU_ADDR, &reg_addr, 1, true, I2C_TIMEOUT_US) != 1)
    {
        return false;
    }
    return i2c_read_timeout_us(GYRO_I2C, MPU_ADDR, read_buf, num_bytes, false, I2C_TIMEOUT_US) == (int)num_bytes;
}
 
// Reads all 6 axes in one burst so accel and gyro come from the same instant.
static bool mpu_read_raw(int16_t accel_raw[3], int16_t rate_raw[3])
{
    uint8_t raw_bytes[14];
    if (!mpu_read(REG_ACCEL_XOUT_H, raw_bytes, 14))
    {
        return false;
    }
 
    for (int axis = 0; axis < 3; axis++)
    {
        // Data is big-endian: high byte first
        accel_raw[axis] = (int16_t)((raw_bytes[2 * axis]     << 8) | raw_bytes[2 * axis + 1]);
        rate_raw[axis]  = (int16_t)((raw_bytes[8 + 2 * axis] << 8) | raw_bytes[9 + 2 * axis]);  // skip temp (bytes 6, 7)
    }
 
    return true;
}
 
// Tilt from gravity alone (accurate long-term, noisy short-term)
static void accel_angles(float accel_x_g, float accel_y_g, float accel_z_g, float *roll_deg, float *pitch_deg)
{
    *roll_deg  = atan2f(accel_y_g, accel_z_g) * RAD_TO_DEG;
    *pitch_deg = atan2f(-accel_x_g, sqrtf(accel_y_g * accel_y_g + accel_z_g * accel_z_g)) * RAD_TO_DEG;
}
 
//Setup the GY-521
bool gyro_set(void)
{
    //start from "not working" so a failed setup can't look like a good one
    gyro_configured = false;
    sample_valid = false;
    stick_left_right = stick_forward_back = 0;
    gyro.tilt_dir   = DIR_NONE;

    //set pins
    i2c_init(GYRO_I2C, GYRO_I2C_HZ);
    gpio_set_function(GYRO_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(GYRO_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(GYRO_SDA_PIN);
    gpio_pull_up(GYRO_SCL_PIN);
 
    //check for sensor (This is used for testing and debugging)
    uint8_t who_am_i = 0;
 
    if (!mpu_read(REG_WHO_AM_I, &who_am_i, 1))
    {
        printf("GY-521: no response at 0x%02X - check wiring/AD0\n", MPU_ADDR);
        return false;
    }
 
    //0x68 = MPU-6050, 0x71 = MPU-9250, 0x73 = MPU-9255, 0x70 = MPU-6500 (all use the same registers here)
    bool is_9250_family = (who_am_i == 0x71 || who_am_i == 0x73 || who_am_i == 0x70);

    if (who_am_i != 0x68 && !is_9250_family)
    {
        printf("gyro: unsupported WHO_AM_I 0x%02X\n", who_am_i);
        return false;
    }
    if (!mpu_write(REG_PWR_MGMT_1, 0x80)) {
        printf("gyro: reset write failed\n");
        return false;
    }
    sleep_ms(100);
    if (!mpu_write(REG_PWR_MGMT_1, 0x01) ||
        !mpu_write(REG_CONFIG, 0x03) ||
        !mpu_write(REG_SMPLRT_DIV, 9) ||
        !mpu_write(REG_GYRO_CONFIG, 0) ||
        !mpu_write(REG_ACCEL_CONFIG, 0) ||
        (is_9250_family && !mpu_write(REG_ACCEL_CONFIG2, 0x03))) {
        printf("gyro: configuration write failed\n");
        return false;
    }
    sleep_ms(50);
    gyro_configured = gyro_set_plane();
    return gyro_configured;
}

//Hold the controller still while this runs (~1 s). That position becomes "level".
bool gyro_set_plane(void)
{
    int16_t accel_raw[3], rate_raw[3];
    float rate_sum[3]  = {0};
    float accel_sum[3] = {0};
    int good_samples = 0;
 
    for (int sample = 0; sample < LEVEL_CAL_SAMPLES; sample++)
    {
        if (mpu_read_raw(accel_raw, rate_raw))
        {
            for (int axis = 0; axis < 3; axis++)
            {
                rate_sum[axis]  += rate_raw[axis];
                accel_sum[axis] += accel_raw[axis];
            }
 
            good_samples++;
        }
 
        sleep_ms(READ_PERIOD_MS);
    }
 
    sample_valid = false;
    gyro.tilt_dir = DIR_NONE;
    stick_left_right = stick_forward_back = 0;
    if (good_samples < MIN_CAL_SAMPLES)
    {
        printf("gyro: only %d/%d calibration samples\n", good_samples, LEVEL_CAL_SAMPLES);
        gyro_configured = false;
        return false;
    }
 
    //a still gyro should read 0, so whatever it reads is error to subtract later
    rate_x_offset_dps = rate_sum[0] / good_samples / GYRO_COUNTS_PER_DPS;
    rate_y_offset_dps = rate_sum[1] / good_samples / GYRO_COUNTS_PER_DPS;
    rate_z_offset_dps = rate_sum[2] / good_samples / GYRO_COUNTS_PER_DPS;
 
    accel_angles(accel_sum[0] / good_samples / ACCEL_COUNTS_PER_G,
                 accel_sum[1] / good_samples / ACCEL_COUNTS_PER_G,
                 accel_sum[2] / good_samples / ACCEL_COUNTS_PER_G,
                 &level_roll_deg, &level_pitch_deg);
 
    filtered_roll_deg  = level_roll_deg;
    filtered_pitch_deg = level_pitch_deg;
    last_read_time_us  = time_us_64();
    return true;
}
 
//Have it read any inputs
bool gyro_read(void)
{
    //get sample
    int16_t accel_raw[3], rate_raw[3];
    if (!gyro_configured || !mpu_read_raw(accel_raw, rate_raw))
    {
        sample_valid = false;
        gyro.tilt_dir = DIR_NONE;
        stick_left_right = stick_forward_back = 0;
        return false;
    }

    uint64_t now_us = time_us_64();
    uint64_t age_us = now_us - last_read_time_us;
    float elapsed_s = age_us / 1e6f;
    bool restart_filter = !sample_valid || age_us > MAX_SAMPLE_AGE_US;
    last_read_time_us = now_us;

    //convert raw counts to real units
    gyro.accel_x_g  = accel_raw[0] / ACCEL_COUNTS_PER_G;
    gyro.accel_y_g  = accel_raw[1] / ACCEL_COUNTS_PER_G;
    gyro.accel_z_g  = accel_raw[2] / ACCEL_COUNTS_PER_G;
    gyro.rate_x_dps = rate_raw[0] / GYRO_COUNTS_PER_DPS - rate_x_offset_dps;
    gyro.rate_y_dps = rate_raw[1] / GYRO_COUNTS_PER_DPS - rate_y_offset_dps;
    gyro.rate_z_dps = rate_raw[2] / GYRO_COUNTS_PER_DPS - rate_z_offset_dps;
 
    //update information based on accelerometer
    float accel_roll_deg;
    float accel_pitch_deg;
 
    accel_angles(gyro.accel_x_g, gyro.accel_y_g, gyro.accel_z_g, &accel_roll_deg, &accel_pitch_deg);
 
    //extra, this helps with possible drifting
    if (restart_filter) {
        filtered_roll_deg = accel_roll_deg;
        filtered_pitch_deg = accel_pitch_deg;
    } else {
        filtered_roll_deg  = FILTER_GYRO_WEIGHT * (filtered_roll_deg  + gyro.rate_x_dps * elapsed_s)
                           + (1.0f - FILTER_GYRO_WEIGHT) * accel_roll_deg;
        filtered_pitch_deg = FILTER_GYRO_WEIGHT * (filtered_pitch_deg + gyro.rate_y_dps * elapsed_s)
                           + (1.0f - FILTER_GYRO_WEIGHT) * accel_pitch_deg;
    }
    sample_valid = true;

    gyro.roll_deg  = filtered_roll_deg  - level_roll_deg;
    gyro.pitch_deg = filtered_pitch_deg - level_pitch_deg;
    return true;
}
 
//helper function for reaction
static int8_t tilt_to_stick(float tilt_deg)
{
    float tilt_size = fabsf(tilt_deg);
 
    if (tilt_size < DEADZONE_DEG)
    {
        return 0;
    }
 
    float stick_fraction = (tilt_size - DEADZONE_DEG) / (MAX_TILT_DEG - DEADZONE_DEG);  // 0..1
 
    if (stick_fraction > 1.0f)
    {
        stick_fraction = 1.0f;
    }
 
    int stick_value = (int)(stick_fraction * STICK_MAX);
    return (int8_t)(tilt_deg < 0 ? -stick_value : stick_value);
}
 
//helper: tilt angles -> one direction, same idea as the joystick's D-pad
//(+right = right side down, +forward = tilted away from you)
static direction_t tilt_to_direction(direction_t current, float right_deg, float forward_deg)
{
    float turn_deg    = gyro_turn_deg;
    float release_deg = turn_deg * GYRO_RELEASE_FRACTION;

    //strongest tilt right now
    direction_t strongest;
    float strongest_deg;

    if (fabsf(right_deg) >= fabsf(forward_deg))
    {
        strongest     = (right_deg > 0) ? DIR_RIGHT : DIR_LEFT;
        strongest_deg = fabsf(right_deg);
    }
    else
    {
        strongest     = (forward_deg > 0) ? DIR_UP : DIR_DOWN;
        strongest_deg = fabsf(forward_deg);
    }

    //how far it's still tilted the way we're already going
    float current_deg = 0.0f;

    switch (current)
    {
        case DIR_UP:    current_deg =  forward_deg; break;
        case DIR_DOWN:  current_deg = -forward_deg; break;
        case DIR_RIGHT: current_deg =  right_deg;   break;
        case DIR_LEFT:  current_deg = -right_deg;   break;
        default:        break;
    }

    if (current != DIR_NONE && current_deg >= release_deg)
    {
        //still tilted this way: only switch if another way is clearly stronger
        if (strongest != current &&
            strongest_deg >= turn_deg &&
            strongest_deg >= current_deg + GYRO_SWITCH_DEG)
        {
            return strongest;
        }

        return current;
    }

    return (strongest_deg >= turn_deg) ? strongest : DIR_NONE;
}

//React to any changes and send information out
void gyro_react(void)
{
    #if TILT_SWAP_AXES
    float right_tilt_deg   = gyro.pitch_deg;
    float forward_tilt_deg = gyro.roll_deg;
    #else
    float right_tilt_deg   = gyro.roll_deg;
    float forward_tilt_deg = gyro.pitch_deg;
    #endif

    //left or right
    stick_left_right = (int8_t)(tilt_to_stick(right_tilt_deg) * TILT_RIGHT_SIGN);

    //forward or back
    stick_forward_back = (int8_t)(tilt_to_stick(forward_tilt_deg) * TILT_FORWARD_SIGN);

    //steering direction straight from the angles, using the gyro's own threshold
    //(the joystick's thresholds were too strict for tilting)
    gyro.tilt_dir = tilt_to_direction(gyro.tilt_dir,
                                      right_tilt_deg   * TILT_RIGHT_SIGN,
                                      forward_tilt_deg * TILT_FORWARD_SIGN);
}

//Change how far you have to tilt to turn, while the game is running.
//e.g. gyro_set_turn_angle(6.0f) = more sensitive, gyro_set_turn_angle(12.0f) = less
void gyro_set_turn_angle(float turn_deg)
{
    if (turn_deg < GYRO_MIN_TURN_DEG) turn_deg = GYRO_MIN_TURN_DEG;
    if (turn_deg > GYRO_MAX_TURN_DEG) turn_deg = GYRO_MAX_TURN_DEG;

    gyro_turn_deg = turn_deg;
}

//Is the gyro working right now?
bool gyro_is_ok(void)
{
    return gyro_configured && sample_valid && time_us_64() - last_read_time_us <= MAX_SAMPLE_AGE_US;
}

//Turn tilt-steering on or off (e.g. off while in the menu, if tilting moves it too much)
void gyro_set_steering(bool on)
{
    steering_on = on;
}

//Send information out: called by main.c once per frame, AFTER joystick_send.
//  - tilt_x / tilt_y get the tilt as a stick (what game.h asks for)
//  - if the joystick is centered, the tilt direction steers through left_x / left_y,
//    so the snake (and menu) follow the tilt with no changes to their code.
//    The joystick always wins when it's pushed.
void gyro_send(game_input_t *in)
{
    if (!gyro_is_ok())
    {
        in->tilt_x  = 0;
        in->tilt_y  = 0;
        in->gyro_ok = false;
        return;
    }

    in->tilt_x  = stick_left_right;
    in->tilt_y  = stick_forward_back;
    in->gyro_ok = true;

    bool joystick_centered = (in->left_x == 0 && in->left_y == 0);

    if (steering_on && joystick_centered)
    {
        dpad_to_stick(gyro.tilt_dir, &in->left_x, &in->left_y);
    }
}
 
//function to have the GY-521 constantly read information while the controller is used.
void gyro_task(void)
{
    absolute_time_t next_read_time = get_absolute_time();

    #ifdef GYRO_DEBUG
    static const char *dir_names[] = { "-", "UP", "DOWN", "LEFT", "RIGHT" };
    int reads_since_print = 0;
    #endif

    for (;;)
    {
        if (gyro_read())
        {
            gyro_react();

            //debug to help for later
            #ifdef GYRO_DEBUG
            if (++reads_since_print >= 10)   // print ~10 times/second
            {
                reads_since_print = 0;
                printf("roll %6.1f  pitch %6.1f  |  right %4d  fwd %4d  ->  %s\r\n",
                       gyro.roll_deg, gyro.pitch_deg,
                       stick_left_right, stick_forward_back, dir_names[gyro.tilt_dir]);
            }
            #endif
        }

        next_read_time = delayed_by_ms(next_read_time, READ_PERIOD_MS);
        sleep_until(next_read_time);
    }
}
