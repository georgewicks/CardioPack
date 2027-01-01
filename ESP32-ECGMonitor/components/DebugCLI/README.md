# DebugCLI - interactive shell for debugging peripheral devices, such as sensors, over I2C, over SPI, etc. 

We need to have a flexible mechanism to test and validate hardware subsystems. Once could be developing several new spins on boards, new additions, etc., and we may need to shake out new problems and fix them easily and quickly. By having an internal debugging package available during the boot up of the system, we can lessen the aggravation when problems emerge.

# Usage

At boot, press `d` over UART0 within five seconds to enter the hardware
DebugCLI. The normal application continues when no key is pressed or if the
console cannot start.

Available commands:

* `help`
* `i2c scan`
* `i2c probe <hex-address>`
* `oled probe`
* `rtc test`
* `eeprom test`
* `ads1115 test [count]`
* `ads1115 test2 [count]`
* `ads1115 trace [count]`
* `reboot`

The component is included by default. For release builds, disable
`ECG_DEBUG_CLI_ENABLED` under menuconfig:

`Hardware DebugCLI -> Enable UART hardware DebugCLI`

## DS3231 bring-up

Connect the DS3231 to 3.3 V, GND, SDA (GPIO8), and SCL (GPIO9), with
appropriate I2C pull-ups. At the `ecg-debug>` prompt, enter `rtc test`.
The command probes address `0x68`, reads the seconds register twice about
1.5 seconds apart, and reads the oscillator-stop flag. It reports `PASS` if
the reads succeed and the seconds advance, including across a minute rollover.
It does not check the accuracy of the date or time.

A warning about the oscillator-stop flag means the oscillator stopped at some
point and the stored time may be unreliable, even if it is advancing now.
The test does not set the clock or clear the flag. I2C read or probe failures,
invalid seconds, and a seconds value that does not advance are reported as
failures. No EEPROM is needed or tested.

# Candidate peripheral tests:

* ADS1115 test command implemented:
    * `ads1115 test [count]`
        * Scans for address `0x48`
        * Configures conversion-ready threshold registers
        * Starts single-shot conversions on AIN0/GND
        * Measures falling-edge events on GPIO21
        * Reads and prints raw, signed, and approximate voltage values
        * Cleans up the temporary I2C bus and GPIO ISR
    * `ads1115 test2 [count]`
        * Same test for the second ADS1115 at `0x49` (ADDR -> VDD)
        * Measures falling-edge events on GPIO7

Do the following for each I2C device
* Test ADS1115:
    * Init the I2C interface
    * Init the ADS1115 driver
    * Assume that the relevant source for the data read, and the ALERT pin has been setup.
    * Init the ALERT pin IRQ; Sample 10 16-bit values in xx time; Write data to UART in hex
    * De-install the ADS1115 driver
    * De-install the I2C interface

This came about because of the experimentation with the PCB Protoboard. It was inevitable that I would have soldering problems on the board as it was being worked on, particularly since this was brand new. This is a problem to be expected for a lot of people. Hence, it was important to create a generalized testing tool that can be expended upon.

# Can we also leverage the logic_analyzer component for drilling down on hard-to-debug serial protocols?

It would be great to possibly capture some basic read & write I2C transactions in a trace buffer of some type, and store it for review later. To be determined.


