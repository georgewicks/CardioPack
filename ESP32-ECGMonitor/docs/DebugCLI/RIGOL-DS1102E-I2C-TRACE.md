# Rigol DS1102E I2C Trace Procedure

This procedure captures SDA and SCL around a repeatable ADS1115 I2C
transaction. GPIO38 is an external 20 microsecond pulse used only to trigger
the oscilloscope; it is not an I2C signal.

## Equipment

- Rigol DS1102E
- One 10x oscilloscope probe for SDA
- One 10x oscilloscope probe for SCL
- Optional external trigger lead for GPIO38
- Ground clip at the ESP32-S3 ground
- USB cable for the Rigol

## Scope setup

1. Probe SDA (GPIO4) on CH1.
2. Probe SCL (GPIO5) on CH2.
3. Set both channels to 3.3 V/div or another range that keeps the 3.3 V idle
   level visible.
4. Set ground references to the same common circuit ground.
5. Set the timebase to approximately 20 microseconds/div or slower until the
   complete transaction is visible.
6. If GPIO38 is connected to the external trigger input, trigger on rising edge
   with a small positive threshold. Otherwise trigger on a SCL rising edge.
7. Set normal trigger mode and stop on trigger.

Do not connect USB scope ground to mains-earth-sensitive patient circuitry.
For the ECG hardware, keep the setup bench-level and battery-powered where
possible.

## Capture

1. Enter the DebugCLI with `d`.
2. Run:

   ```text
   ads1115 trace 1
   ```

3. The firmware raises GPIO38 for 20 microseconds before and then executes
   repeated threshold writes, an ADS1115 configuration write, and conversion
   register readback.
4. Record the waveform as CH1=SDA and CH2=SCL.
5. Repeat once with `ads1115 trace 10` to capture a representative timing
   pattern.

## Expected transaction

A successful ADS1115 transaction should show:

- SDA idle high
- SCL idle high
- a START condition (SDA falls before SCL falls)
- address `0x48`, write bit 0, and ACK pulses
- register/address and ACK pulses
- data bytes and ACK pulses
- a STOP condition (SDA rises while SCL is high)

The trigger pulse should appear before the first SCL/SDA activity. If SCL is
flat or SDA never changes, start with wiring, pull-ups, ground, and the 3.3 V
rail before debugging the ADS1115 configuration.

## Transfer

Use the host capture script:

```bash
python3 scripts/capture_rigol.py --device /dev/usbtmc0 \
  --output docs/DebugCLI/captures
```

The script creates:

- A CSV file with time and CH1/CH2 voltages
- A JSON metadata file containing the instrument identity and waveform scales

Install USB permissions or create the appropriate udev rule if
`/dev/usbtmc0` is not present. Do not treat screen-image OCR as the primary
decoder; numeric sample data is more reliable.
