# Project libraries

Open `pcb.kicad_pro`. Keep both schematic sheets, the PCB, the project library tables, and the local libraries together.

The board and both schematic sheets were copied unchanged from `ECE362PCBfiles (2).zip`. The ZIP did not include standalone custom libraries. `RPI_DB.kicad_sym`, `RPI - Power.kicad_sym`, and `RPI - BOM Directives.kicad_sym` were recovered from the schematic's embedded symbol definitions (23 symbols total). `RPI_COMPILED.pretty` contains the 13 footprint types recovered from the 47 RPI_COMPILED instances on the routed PCB. These are the project-used definitions, not the complete original Raspberry Pi libraries. For types with multiple instances, the first PCB instance supplies the library copy; instance properties and keepout coordinates can differ on the board. No board instance was updated from these libraries.

Existing TFT symbol, footprint, and STEP assets are retained. Both `myparts` (used by the imported project) and the existing `z_Devices` footprint aliases resolve to `TFT-320x240.pretty`. Local library paths use `${KIPRJMOD}`. The TFT library footprint's model path also uses `${KIPRJMOD}`. Project text variable `KICAD6_USER_3DMOD_DIR=${KIPRJMOD}` resolves the routed board's historical TFT model path without editing the PCB.

The ZIP references Raspberry Pi 3D models using `kicad-embed://` URLs, but contains no embedded model payloads or corresponding standalone STEP files. Those optional 3D models remain unavailable; symbol and footprint geometry is present. Original Raspberry Pi `file:///C:/rpi-pdb/...` datasheet links also remain as provenance, with no matching local datasheets supplied.

## Schematic status

The schematic is the maintained design; the PCB is no longer used and has not been updated from it. ERC passes with no errors or warnings. Its pin assignments match `firmware/include/pins.h`:

- The MPU-9250 is a 10-pin breakout board on header J8: VCC +3V3, GND, SCL GPIO37, SDA GPIO36, EDA/ECL not connected, AD0 GND (I2C address 0x68), INT GPIO34, nCS +3V3 (I2C mode), FSYNC GND. GPIO36/37 are I2C0. This replaces the on-board MPU-9250 (U101) that the old PCB used.
- D-pad SW103 is on GPIO4 (it was labelled GPIO31, which was not connected to the MCU).
- The TFT backlight (LED pin) is driven from GPIO9 through R116 (1k) instead of being tied to +3V3.
- The vibration motors, their flyback diodes and bulk capacitors run from VBUS. Two VBUS power symbols had the value `+3V3`, which silently put them on 3.3 V.
- J7, the microSD header on the back of the TFT module, is wired to SPI0: CS GPIO22, MOSI GPIO19, MISO GPIO16, SCK GPIO18. It is excluded from the board and BOM and has to be wired by hand. MISO moved off GPIO0, which the RP2350 core sheet reserves for the optional second flash chip-select.
- `tft_320x240.kicad_sym` was regenerated from the schematic's embedded copy, so the library and schematic symbols match.
