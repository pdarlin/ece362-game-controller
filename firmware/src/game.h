#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <stdbool.h>

//One snapshot of every input, built by main.c once per frame
typedef struct {
    uint16_t held;              // BUTTON_BIT(BTN_...) masks, see buttons.h
    uint16_t pressed;           // every press since the last frame (none get lost)
    uint16_t released;
    int8_t left_x,  left_y;     // -127..127, 0 = centered
    int8_t right_x, right_y;    // -127..127, 0 = centered
    int8_t tilt_x,  tilt_y;     // gyro tilt as a stick, 0 if no gyro
    bool   gyro_ok;
} game_input_t;

void game_init(void);                                       // once, after all drivers
void game_update(const game_input_t *in, uint32_t dt_ms);   // ~30 times/second
void game_draw(void);                                       // right after game_update

#endif
