# I2C Board Bring-Up Checklist

Use this checklist when adding the ESP32-S3 and I2C devices to a new
protoboard or PCB revision. The goal is to isolate a shared bus problem from
a local connection problem.

## 1. Build the common I2C rail

- [ ] Solder 3.3 V from the ESP32-S3 to a clearly identified 3.3 V rail.
- [ ] Solder ESP32-S3 GND to a clearly identified GND rail.
- [ ] Solder SDA from ESP32-S3 GPIO8 to a clearly identified SDA rail.
- [ ] Solder SCL from ESP32-S3 GPIO9 to a clearly identified SCL rail.
- [ ] Use one common ground for the ESP32-S3 and every I2C board.
- [ ] Verify 3.3 V on the rail, not 5 V.
- [ ] Verify SDA and SCL have I2C pull-ups to 3.3 V.
- [ ] Check the effective pull-up resistance; multiple onboard breakout
      pull-ups are in parallel. Do not assume a single 4.7 kΩ resistor is
      present or required.
- [ ] Keep the first bring-up wiring short and route SDA and SCL away from
      high-current and switching supplies.

For this project:

| Signal | ESP32-S3 pin |
|---|---|
| SDA | GPIO8 |
| SCL | GPIO9 |

Wire color convention (fixed for this project — do not change mid-build):

| Signal | Color |
|---|---|
| 3.3 V | orange |
| 5 V | red |
| GND | black |
| SDA | yellow |
| SCL | green |

Use the same colors on every board so a swapped SDA/SCL or a missing ground
is visible at a glance.

## 2. Add and inspect the DS3231/AT24C32 board

- [ ] Connect DS3231 breakout VCC to the 3.3 V rail.
- [ ] Connect DS3231 breakout GND to the GND rail.
- [ ] Connect breakout SDA to the SDA rail.
- [ ] Connect breakout SCL to the SCL rail.
- [ ] Insert the CR2032 coin cell if clock retention testing is required.
- [ ] Check for solder bridges, cold joints, reversed pins, and bent headers.
- [ ] Verify that the DS3231 and EEPROM onboard pull-ups do not conflict with
      the central bus pull-ups.

Expected addresses:

| Device | Address |
|---|---|
| AT24C32 EEPROM | `0x57` |
| DS3231 RTC | `0x68` |

## 3. Add and inspect the ADS1115

- [ ] Connect ADS1115 VDD to 3.3 V.
- [ ] Connect ADS1115 GND to the common GND rail.
- [ ] Connect ADS1115 SDA to the common SDA rail.
- [ ] Connect ADS1115 SCL to the common SCL rail.
- [ ] Set and verify the address pins. The normal project addresses are
      `0x48` and `0x49`.
- [ ] Connect the ALERT/RDY lines only after the I2C bring-up passes:
      `0x48` normally uses GPIO21 and `0x49` normally uses GPIO7.

## 4. Enter DebugCLI

Flash and reboot the board. Within five seconds of boot, press `d` in the UART
monitor to enter the hardware DebugCLI.

Run these commands in order:

```text
i2c scan
i2c probe 57
i2c probe 68
eeprom test
rtc test
ads1115 test
```

The startup I2C scan is also a useful independent check, because it runs
before DebugCLI.

## 5. Interpret the results

### Shared SDA/SCL bus likely good

The ADS1115 test passes and `i2c scan` shows `0x48` or `0x49`.

This indicates that GPIO8, GPIO9, common power, common ground, and the shared
bus pull-ups are functioning. It is also evidence that the ESP32-S3 I2C master
is capable of register read/write operations.

Next, investigate local DS3231/AT24C32 wiring or the devices themselves.

### RTC and EEPROM fail, ADS1115 works

Possible local causes include:

- DS3231/AT24C32 breakout VCC or GND not connected.
- SDA or SCL swapped or soldered to the wrong breakout pin.
- A cold joint or solder bridge on the RTC board.
- A local pull-up or header jumper missing or incorrectly fitted.
- DS3231/AT24C32 chip failure.

Check continuity on the RTC board's SDA and SCL pins against the central SDA
and SCL rails. A logic analyzer or dual-channel oscilloscope can confirm that
signals reach the breakout and that the device returns ACKs.

### ADS1115 fails too

Possible shared-bus causes include:

- Missing or incorrect 3.3 V/GND connection.
- SDA/SCL wires reversed or on the wrong GPIO.
- GPIO8/SDA or GPIO9/SCL shorts.
- Pull-ups missing, to 5 V instead of 3.3 V, or effectively too weak/strong.
- Excessive wire length, poor breadboard contact, or a solder bridge.
- One device or breakout pulling SDA/SCL continuously low.

### ADS1115 and DS3231 both fail, EEPROM passes

This is not a complete bus-wide failure. It narrows the fault to separate
device addresses or local device behavior.

### Both RTC and EEPROM fail, but ADS1115 passes

This strongly narrows the fault to the RTC breakout rail or wiring, because
the DS3231 and AT24C32 share that physical board and local bus connections.
Check VCC, GND, SDA, SCL, header seating, and solder joints on that breakout.

## 6. A useful isolation sequence

1. Remove or disconnect any suspected failing peripheral only if the setup
   permits safe isolation.
2. Run the startup I2C scan.
3. Test ADS1115 address `0x48` or `0x49`.
4. Test AT24C32 address `0x57`.
5. Test DS3231 address `0x68`.
6. Repeat once after the board is reseated or powered from a fresh USB
   connection.

Do not interpret an address probe as a complete device test:

- `i2c probe` reports address-level ACK.
- `eeprom test` performs an AT24C32 register/data read at `0x0000`.
- `rtc test` reads DS3231 seconds twice and the status register.
- `ads1115 test` verifies ADS1115 configuration and conversion/ALERT behavior.

The following combination is decisive:

| Startup I2C scan | ADS1115 test | EEPROM test | RTC test | Likely area |
|---|---|---|---|---|
| ADS1115 found | Pass | Fail | Fail | RTC breakout board/wiring |
| ADS1115 missing | Fail | Fail | Fail | Common power, ground, GPIO8/9, or shared pull-ups |
| 0x57 and 0x68 found | Pass | Pass | Pass | Bring-up complete |
