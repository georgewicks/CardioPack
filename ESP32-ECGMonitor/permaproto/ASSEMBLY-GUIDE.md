# Perma-Proto Assembly Guide

How to populate the Adafruit Perma-Proto Full-size board with the ECG monitor's
peripheral boards, and wire them to the ESP32-S3.

Visual references (same folder):

- [`permaproto-assembly.svg`](permaproto-assembly.svg) — printable 2-D layout
- [`permaproto-assembly.png`](permaproto-assembly.png) — 3-D top view

## Parts list

| Qty | Part |
|---|---|
| 1 | Adafruit Perma-Proto Full-size breadboard PCB (157 × 51 mm) |
| 2 | ADS1115 16-bit ADC breakout (10-pin, "16Bit I2C ADC+PGA") |
| 1 | DS3231 RTC module (ZS-042, with AT24C32 EEPROM + coin cell) |
| 1 | SSD1306 OLED 0.96" I2C display (4-pin) |
| 1 | MicroSD SPI adapter (6-pin) |
| 1 | ESP32-S3-WROOM-1 on a DevKit base (separate board — not mounted here) |
| 2 | 1×10 pin header, 2.54 mm |
| 2 | 1×06 pin header, 2.54 mm |
| 1 | 1×04 pin header, 2.54 mm |
| — | Stranded hookup wire (rails, SPI, alert lines) |
| 2 | 4.7 kΩ resistor (I2C pull-ups: SDA, SCL) |
| 3 | 10 kΩ resistor (SPI pull-ups: MISO, MOSI, CS) |

## Board layout (bird's-eye view)

The Perma-Proto is laid out like a full-size breadboard: **columns 1–60**,
**rows A–J**, and four power rails (two at the top, two at the bottom).

**Rail assignment**

| Rail | Signal |
|---|---|
| Top, outer (marked +) | 3V3 |
| Top, inner (marked −) | GND |
| Bottom, inner (marked −) | SDA |
| Bottom, outer (marked +) | SCL |

> Verify the +/− markings on your physical board before wiring.

**Component placement**

| Ref | Component | Header row | Columns |
|---|---|---|---|
| J1 | ADS1115 #1 (0x48) | A | 51–60 |
| J2 | ADS1115 #2 (0x49) | A | 39–48 |
| J3 | DS3231 RTC | A | 30–35 |
| J4 | SSD1306 OLED | J | 31–34 |
| J5 | MicroSD adapter | J | 23–28 |

Header pin order (pin 1 = leftmost column):

- **ADS1115 (10-pin):** VDD, GND, SCL, SDA, ADDR, ALRT, A0, A1, A2, A3
- **DS3231 (6-pin):** 32K, SQW, SCL, SDA, VCC, GND
- **OLED (4-pin):** VCC, GND, SCL, SDA
- **MicroSD (6-pin):** 3V3, CS, MOSI, CLK, MISO, GND

## Assembly steps

1. Solder a pin header into each breakout board first, pins pointing **down**
   (away from the components).
2. Insert each breakout's header into the Perma-Proto at the columns/row listed
   above.
3. Hold in place (masking tape or a helping-hand).
4. Flip the Perma-Proto over and **solder the header pins on the bottom side**.
5. Wire the rails and the SPI/alert lines to the ESP32-S3 DevKit using the table
   below.

## Wiring to the ESP32-S3 DevKit

| From (Perma-Proto) | To (ESP32-S3 DevKit) |
|---|---|
| 3V3 rail | 3V3 |
| GND rail | GND |
| SDA rail | GPIO8 |
| SCL rail | GPIO9 |
| J5 MicroSD CS | GPIO16 |
| J5 MicroSD MOSI | GPIO17 |
| J5 MicroSD MISO | GPIO15 |
| J5 MicroSD CLK | GPIO18 |
| J1 ADS1115 ALRT | GPIO21 |
| J2 ADS1115 ALRT | GPIO7 |

## I2C addresses

| Device | Address |
|---|---|
| ADS1115 #1 (ADDR → GND) | 0x48 |
| ADS1115 #2 (ADDR → VDD) | 0x49 |
| DS3231 RTC | 0x68 |
| DS3231 AT24C32 EEPROM | 0x57 |
| SSD1306 OLED | 0x3C |

## Pull-ups

- **I2C:** 4.7 kΩ on SDA and SCL to 3.3 V, placed at the central hub.
- **SPI:** 10 kΩ on MISO, MOSI, and CS to 3.3 V (MISO is the important one).

Authoritative wiring reference: [`../QUICK-REFERENCE.md`](../QUICK-REFERENCE.md)
