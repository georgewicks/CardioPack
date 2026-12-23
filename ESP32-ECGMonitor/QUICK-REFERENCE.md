# Quick Reference

This page is the authoritative lookup page for frequently needed hardware and
firmware settings. When a broader design document conflicts with this page,
verify the source and update this page and the broader document together.

## I2C bus

| Item | Current setting |
|---|---|
| SDA | GPIO8 |
| SCL | GPIO9 |
| Voltage | 3.3 V |
| Firmware bus speed | 100 kHz |
| Pull-ups | 4.7 kΩ SDA and 4.7 kΩ SCL to 3.3 V |
| Pull-up placement | At the central/hub connection, not at every breakout |

Many breakout boards already include 10 kΩ pull-ups. Those onboard resistors
are in parallel with any 4.7 kΩ pair, which produces a stronger effective
pull-up. Do not add additional resistor pairs without checking the number of
already-installed pull-ups.

For a short breadboard or cable run, 4.7 kΩ per line is a practical starting
point at 100 kHz. For 400 kHz or higher, keep cables short and verify clean
rising edges with an oscilloscope or logic analyzer. Reduce or add pull-up
strength only based on measured bus behavior.

## I2C devices

| Device | Address |
|---|---|
| ADS1115 #1, ADDR to GND | `0x48` |
| ADS1115 #2, ADDR to VDD | `0x49` |
| PCF8574 | `0x27` in current firmware |
| DS3231 RTC | `0x68` |
| DS3231 AT24C32 EEPROM | `0x57` |
| MPU6050, AD0 to VDD | `0x69` |
| SSD1306 OLED | `0x3C` |

Run the I2C scanner after power-up. Missing addresses normally indicate power,
ground, SDA/SCL wiring, pull-up, or address-selection problems.

## SD card SPI

| Function | GPIO |
|---|---|
| MOSI | 17 |
| MISO | 15 |
| CLK | 18 |
| CS | 16 |

Use 10 kΩ pull-ups to 3.3 V on MISO, MOSI, and CS. MISO is especially
important; CLK and SD card sense pins do not need pull-ups unless a particular
adapter design calls for them.

## ADS1115 alert lines

| Signal | GPIO |
|---|---|
| ADS1115 #1 ALERT/RDY | GPIO21 |
| ADS1115 #2 ALERT/RDY | GPIO7 |

Both ALERT/RDY outputs are open-drain and active-low. GPIO21 and GPIO7 require
external or enabled pull-ups.

## Firmware troubleshooting checklist

1. Verify 3.3 V and ground at every board.
2. Verify SDA=GPIO8 and SCL=GPIO9.
3. Verify the I2C pull-ups are to 3.3 V, not 5 V.
4. Verify addresses with the I2C scanner.
5. If repeated reads fail, reduce the bus speed from 400 kHz or 1 MHz to
   100 kHz.
6. Shorten SDA/SCL wiring before changing device configuration.
7. Verify SD pull-ups on MISO, MOSI, and CS before investigating SPI code.

For a complete isolation checklist, including common-rail versus local-device
diagnosis, see [I2C Board Bring-Up Checklist](./docs/I2C-BOARD-BRINGUP.md).

## ESP-IDF build environment

The firmware builds with ESP-IDF v6.0.2, managed by the VS Code ESP-IDF
extension (Espressif Install Manager, "EIM"). Do not hand-create Python
virtual environments for ESP-IDF; the extension owns the toolchain and the
Python environment.

| Setting | Value |
|---|---|
| `idf.currentSetup` | `~/.espressif/v6.0.2/esp-idf` |
| ESP-IDF path (`IDF_PATH`) | `~/.espressif/v6.0.2/esp-idf` |
| Tools path (`IDF_TOOLS_PATH`) | `~/.espressif/tools` |
| Python env (`IDF_PYTHON_ENV_PATH`) | `~/.espressif/tools/python/v6.0.2/venv` |
| Target | `esp32s3` |

If the extension reports `Required dependency Python is missing`, the
workspace's stored ESP-IDF config is stale. Re-run **ESP-IDF: Configure
ESP-IDF Extension** → **Use Existing Setup** and reselect the paths above;
this regenerates `IDF_PYTHON_ENV_PATH` and `IDF_PATH`. Confirm the result
with **ESP-IDF: Doctor Command**.
