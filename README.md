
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

## First Game: Snake

Snake's code is built into the firmware; its level, settings and high score live on the microSD card. Without a card it still runs with a built-in bordered level and default settings.

### Controls

| Input | Menu | Snake |
|---|---|---|
| Joystick (left stick header) | move up/down | turn (turning straight back is ignored) |
| Tilt left/right/forward/back | | turn, when the joystick is centered |
| Tilt forward/back | | also speeds up / slows down |
| A (SW101, GPIO30) | play | start, resume, play again |
| B (SW102, GPIO29) | | pause, back to the menu |

SW101/SW102 (bottom-left pair) and the stick clicks are read but not used yet. There is no D-pad cross on the board.

### SD card

Format the card **FAT32** (exFAT is turned off in the firmware) and copy the contents of [`sdcard/`](sdcard/) onto it:

```text
SD card (FAT32)
├── snake/
│   ├── game.cfg       settings (key=value text, # = comment)
│   ├── level1.txt     the level, editable in any text editor
│   └── hiscore.txt    created by the game when a high score is beaten
└── games/             Game Boy ROMs (.gb), for the emulator (not in the menu yet)
```

File names must be 8.3 (`level1.txt`, `TETRIS.GB`): long file names are turned off in the firmware.

`game.cfg`:

```text
name=Snake            shown in the menu
start_speed_ms=150    ms per square at the start (20-1000)
speed_up_ms=5         how much faster per food (0-200)
min_speed_ms=60       fastest it can get (20-1000)
```

Missing or invalid values keep the built-in ones.

`level1.txt` is a 32 × 24 grid of characters (10 px squares fill the 320 × 240 screen): `#` = wall, `S` = where the head starts (the snake starts heading right, so the two squares left of `S` must be free), anything else = empty. Row 0 is always wall because it holds the score bar. If the file is missing or the start is blocked, Snake uses the built-in level.

### How it plays

- **Movement:** the snake moves one square every `start_speed_ms`, which gets `speed_up_ms` shorter each time it eats (down to `min_speed_ms`).
- **Tilt:** with the joystick centered, tilting the board steers the snake. Tilting forward also speeds it up and tilting back slows it down; level keeps the normal speed.
- **Eating:** grow by one, score goes up, short beep and a short buzz.
- **Game over:** hitting a wall or yourself plays a low tone and a long buzz, and saves `hiscore.txt` if the score was beaten. The menu shows the saved high score.

Only the squares that change (new head, old tail, food) are redrawn each step, so no full-screen frame buffer is needed.

## Building and Testing

```sh
pio run                              # build everything
pio run -e proton -t upload          # flash the console (menu + Snake)
pio run -e test_display -t upload    # screen only: colors, orientation, text
pio run -e test_sd -t upload         # SD card only (results on the serial monitor)
pio run -e test_input -t upload      # buttons, sticks, gyro, buzzer, motors (serial monitor)
pio device monitor                   # serial output, 115200 baud
```

Each test program checks one part of the hardware on its own, so a problem can be traced to one part.

## Firmware Structure

```text
platformio.ini             build settings (sources in firmware/src)
sdcard/                    copy its contents onto the microSD card
firmware/src/
├── main.c                 boot screen + 30 fps game loop (or a test program, see above)
├── pins.h                 every pin number (matches the KiCad schematic)
├── *.h                    all headers live here (chardisp.h and queue.h are old lab files, unused)
├── audio.c                buzzer (PWM)
├── buttons.c              switches + stick clicks, debounced
├── gyro.c                 MPU-9250 over I2C0, tilt as a stick
├── haptic.c               both vibration motors (PWM), haptic_pulse()
├── joystick.c             both sticks (ADC)
├── app/
│   ├── game.c             game table + menu <-> playing
│   ├── menu.c             game picker
│   └── game_files.c       game.cfg / hiscore.txt on the SD card
├── games/
│   └── snake/snake.c
├── drivers/display/
│   └── display.c          ILI9341 over SPI1: init, fill, rect, text
├── sd/
│   ├── sd_card.c          SD card over SPI0
│   └── fatfs/             FatFs R0.15 + diskio.c glue
├── game_library/          scans 0:/games for .gb ROMs (not in the menu yet)
├── emulator/              Peanut-GB + ROM loader (not hooked up yet)
└── tests/                 the hardware test programs
```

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
