
# ECE 362 Handheld Game Console

## Project Description

An RP2350-based handheld gaming console developed for Purdue University's ECE 362 Microprocessor Systems and Interfacing course.

The console features a 2.8-inch SPI TFT LCD, microSD card storage, motion controls, dual analog joysticks, a D-pad, action buttons, PWM haptic feedback, and audio output through a passive buzzer.

## Project Objectives

### 1. Game Display (SPI)
- Interface with a 2.8-inch ILI9341 TFT LCD (240 × 320).
- Display game graphics, menus, and user interfaces.
- Implement SPI communication for screen updates.

### 2. Game Storage (SPI)
- Interface with a microSD card for external storage.
- Implement file reading for game assets and data.

### 3. Motion Control (I2C)
- Interface with the MPU motion sensor using I2C.
- Read accelerometer and gyroscope data.
- Implement motion-based game controls.

### 4. Audio and Haptic Feedback (PWM)
- Generate sound effects using a passive buzzer.
- Control vibration motors using PWM.
- Implement adjustable vibration intensity for game events.

## Additional Features

- Dual analog joysticks
- D-pad and tactile action buttons
- Custom PCB designed using KiCad
- Modular firmware using the Raspberry Pi Pico SDK

## First Game: Snake (planned)

Snake's code is built into the firmware, but everything that defines the game lives on the microSD card: settings, levels, title image and high score. The main menu lists the game folders it finds on the card, and picking one loads its files. Adding another game later is mostly a new folder plus a little code.

### SD card layout

```text
SD card
└── snake/
    ├── game.cfg       settings (key=value text)
    ├── level1.txt     wall maps, editable in any text editor
    ├── level2.txt
    ├── hiscore.txt    written back by the game after a run
    └── title.bin      optional 320x240 title image (raw RGB565)
```

`game.cfg` example:

```text
name=Snake
start_speed_ms=150
speed_up_ms=5
min_speed_ms=60
```

Each `levelN.txt` is a 32 × 24 grid of characters (10 px squares fill the 320 × 240 screen): `#` = wall, `.` = empty, `S` = snake start.

```text
################################
#..............................#
#..........S...................#
#.........#########............#
...
```

### How it plays

- **Controls:** D-pad or left stick to turn. Turning straight back into yourself is ignored.
- **Movement:** the snake moves one square every `step_ms`, which gets shorter each time it eats.
- **Gyro speed control:** tilting the controller forward speeds the snake up, and tilting it back slows it down. The more you tilt, the bigger the change, and holding it level keeps the normal speed. Speed always stays between `min_speed_ms` and a slowest-speed limit so it never stops or gets unplayably fast.
- **Eating:** grow by one, score goes up, short beep and small buzz.
- **Game over:** hitting a wall or yourself plays a low tone and a long buzz, and saves the high score if it was beaten.
- **No SD card:** falls back to a built-in bordered level and default settings, so the game still runs.

Only the squares that change (new head, old tail, food) are redrawn each step, so no full-screen frame buffer is needed.

### Build order

1. Fix driver pins to match `pins.h`, set up the main loop in `main.c`, and add basic display drawing (fill rect + text).
2. Snake playable with the built-in level (no SD card yet).
3. SD card + FatFs: read `hiscore.txt` and `level1.txt`.
4. Menu that lists the game folders on the card, plus writing `hiscore.txt` back.
5. Extras: title image, more levels, settings from `game.cfg`.

## Firmware Structure

```text
firmware/
├── include/               all headers live here
│   ├── audio.h
│   ├── buttons.h
│   ├── display.h
│   ├── game.h             game_input_t + game_init / update / draw
│   ├── gyro.h
│   ├── haptic.h
│   ├── joystick.h
│   ├── menu.h
│   ├── pins.h             every pin number (matches the KiCad schematic)
│   ├── snake.h
│   ├── chardisp.h         (old lab file, unused)
│   └── queue.h            (old lab file, unused)
├── src/
│   ├── main.c             currently the gyro test program
│   ├── app/
│   │   ├── game.c         game table + MENU <-> PLAYING screens
│   │   └── menu.c         game picker
│   ├── games/
│   │   └── snake/
│   │       └── snake.c
│   ├── drivers/
│   │   └── display/
│   │       └── display.c  ILI9341: fill, rect, text
│   ├── audio.c
│   ├── buttons.c
│   ├── gyro.c
│   ├── haptic.c
│   ├── joystick.c
│   ├── sd/
│   │   ├── sd_card.c/.h   SD card over SPI
│   │   └── fatfs/         FatFs R0.15 + diskio.c glue
│   └── game_library/      scan the card for games (header only so far)
└── platformio.ini
```

*Some firmware modules are still under development.*

## Development Tools

- **Microcontroller:** Raspberry Pi RP2350
- **Programming Language:** C
- **Framework:** Raspberry Pi Pico SDK
- **Build System:** PlatformIO
- **PCB Design:** KiCad

## Team Members

- Pierson Darling
- Tejas Menmow
- Tristan Paul
- Alex Chen

## Project Status

In development — Fall 2026.
