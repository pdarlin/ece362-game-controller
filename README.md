# ECE 362 Handheld Game Console

The demo runs native Snake on a Purdue RP2350 Proton development board with breadboard wiring. One KY-023 joystick steers, two buttons control the game, and an optional MPU adds tilt control. The console reads the level and settings from a microSD card and writes the best score there. A built-in level also works with the card removed. The KiCad files describe a separate board design.

## Breadboard wiring

GPIO numbers are Proton GPIO labels. Power the Proton through its USB connector and connect the breadboard ground rails to Proton GND. Use 3.3 V logic throughout. The TFT and its card slot have separate SPI signal headers.

| Peripheral | Proton GPIO → peripheral | Power, ground and other connections |
|---|---|---|
| KY-023 joystick | 40 → VRx (ADC0), 41 → VRy (ADC1) | VCC → 3V3, GND → GND. Leave SW open. Keep the stick centered at boot. |
| A button | 4 → one switch contact | Opposite switched contact → GND. Firmware enables the pull-up. |
| B button | 1 → one switch contact | Opposite switched contact → GND. Both buttons close to ground when pressed. |
| MPU breakout, I2C0 | 36 → SDA, 37 → SCL | VCC → 3V3, GND → GND, AD0 → GND for address 0x68. On an SPI-capable MPU, nCS → 3V3 for I2C. Use bus pull-ups to 3V3. INT is unused. The bench sensor returned WHO_AM_I 0x70. |
| ILI9341 TFT, SPI1 | 10 → SCK, 11 → SDI/MOSI, 15 → CS, 12 → D/C, 14 → RESET, 9 → backlight control | Module VCC → 3V3, GND → GND. The design drives LED through 1 kΩ from GPIO9. If using a higher-current backlight, use its driver enable. Touch and LCD SDO are unused. |
| TFT microSD socket, SPI0 | 18 → SD_SCK, 19 → SD_MOSI/DI, 16 ← SD_MISO/DO, 22 → SD_CS | The onboard socket shares the TFT module supply and GND. A separate 3.3 V socket module needs its own 3V3 and common GND connections. |
| Passive buzzer | 23 → 100 Ω → positive terminal of a GPIO-compatible passive piezo | Negative terminal → GND. If using a powered driver module, connect GPIO23 to its logic input and power it according to its label. |
| One 1027 coin motor | 21 → 100 Ω → logic-level NMOS gate. GPIO25 mirrors the haptic output and can stay open. | Motor + → rated 3.0–3.3 V supply sized for startup current, motor − → drain, source → common GND. Use a 100 kΩ gate pull-down and a flyback diode across the motor, stripe toward motor +. |
| USB / debug probe | Proton USB for power and serial. Optional Picoprobe SWDIO → SWDIO, SWCLK → SWCLK | Probe GND → Proton GND. Use the Proton USB serial port at 115200 for logs. |

Before powering the feedback circuit, check that the motor wire previously moved to GPIO23 has been returned to the **GPIO21 driver input**. Only the buzzer channel should use GPIO23. The motor supply for this breadboard is the rated motor voltage, including at full PWM duty. A second stick, stick clicks, and extra switches can all be left disconnected. [TFT module guide](https://shillehtek.com/blogs/shillehtek-product-manuals/2-8-spi-tft-lcd-touch-screen-module-240x320-ili9341-for-arduino-manual) · [Motor wiring guide](https://shillehtek.com/blogs/shillehtek-product-manuals/coin-vibration-motor-1027-arduino-esp32-manual)

## Playing Snake

Keep the board still and level during the one-second gyro calibration. Press **A** to select Snake, then release and press **A** again to start. Move the joystick to turn. With the stick centered, tilt can steer. Forward/back tilt also changes speed. **B** pauses, **A** resumes, and **B** from pause returns to the menu. After a crash, **A** plays again and **B** returns to the menu. A food pickup and the end of a round trigger the existing PWM sound and motor patterns. A failed gyro setup leaves joystick control available.

## Prepare the microSD card

1. Back up the card before formatting. Use a single FAT32 partition on an MBR-partitioned card. A 4–32 GB SDHC card is convenient. Long filenames and exFAT are disabled in this build.
2. Copy the **contents** of the repository's `sdcard/` directory to the root of the FAT32 volume. Check for the following paths, with no extra `sdcard` directory at the root.

   ```text
   snake/
     game.cfg
     level1.txt
     hiscore.txt     (optional; created after the first positive record)
   ```

3. Use plain ASCII text and 8.3 filenames. Put each setting on its own line in `game.cfg`; put comments on separate lines beginning with `#`. The supplied settings are:

   ```ini
   name=Snake
   start_speed_ms=150
   speed_up_ms=5
   min_speed_ms=60
   ```

4. Use 24 rows of 32 characters in `level1.txt`. Use `#` for a wall, `.` for open space and `S` for the head. Row zero is the score bar. Leave two clear squares immediately left of the head for its body and at least one additional empty square for food. LF and CRLF line endings both work.
5. Eject the card from the computer, insert it in the TFT socket with the Proton off, then power up. The console mounts it once at boot. After inserting or changing a card, reset the Proton. A failed mount selects the built-in fallback for that boot.

## Demonstrate SPI reads and writes

1. On a demo copy of the card, change `name=Snake` to `name=Demo Snake` and `start_speed_ms=150` to `start_speed_ms=250`. Boot with the card inserted. Show **SD card OK**, the changed menu name, and the interior walls in the supplied map. The built-in level only has a border. USB serial also reports `snake: loaded level1.txt` when the game starts.
2. Begin with no `hiscore.txt` on the demo copy, or a file containing `0`. Collect food and finish the round. The game writes the record at **round end**. Return to the menu and show the new HI value. USB serial prints the saved score and filename after the write and close succeed.
3. Power-cycle and show the same HI in the menu **before playing again**. Power off, move the card to the computer, and open `snake/hiscore.txt` to show the same decimal value. A missing card should instead boot to **Snake** and the bordered fallback level. File timestamps come from a fixed firmware date, so compare the contents.
4. For a predictable one-apple write demo, use a spare copy of the level. Fill all 24 rows with 32 walls each. On the second row replace columns 2–5 (counting from 1) with `..S.`. The only food square is immediately right of the head. Keep the board level and start the round. The first step earns and saves a score of 1 if the previous record was zero. Restore the supplied map for normal play.

## Build and final hardware check

Build all four environments locally with `pio run -e proton -e test_display -e test_input -e test_sd`. Each test environment produces a separate firmware image. After an approved upload, select the Proton's own USB port in the serial monitor. For the test images, open it within 15 seconds of reset to catch startup output.

- **Display** — `test_display` should show the color, text, and orientation patterns.
- **Input and feedback** — `test_input` should log independent A/B presses and releases, stick directions, and tilt. Listen for the startup beep and feel the motor pulse. A serial message alone cannot verify either actuator.
- **Storage** — reserve `sdtest.txt` in the card root for `test_sd`. It creates or overwrites that scratch file, reads it back, then deletes it. Expect a capacity, a successful mount and matching readback.
- **Console** — run the SPI demonstration above with `proton`. Check start, steering, pause, resume, pickup, crash, and score after power-cycle. Separately boot with the card removed and with the gyro disconnected to check fallback play.

## Team

Pierson Darling, Tejas Menmow, Tristan Paul, and Alex Chen — Purdue ECE 362, Fall 2026.
