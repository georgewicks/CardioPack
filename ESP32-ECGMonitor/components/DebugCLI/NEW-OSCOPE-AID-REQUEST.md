# New Debugging aid: Use Rigol DS1102E digital oscilloscope to help debug a problem with the ADS1115 ADC board.

As of 2026-12-02, there is a problem with the initialization of the ADS1115 16-bit ADC board from the ESP32S3 processor (ESP32-S3-WROOM DevKit). The I2C Scanner does find the board using the standard I2C scan procedure. A scanning probe is a very tiny I2C transaction. Picture it like a teacher taking attendance, to make sure that all of the devices on the I2C bus have been accounted for. Other read/write I2C operations more thoroughly exercise the use the SCL (clock) and SDA (data) lines. 

It is during the ADS1115 test function, the device initialization of the chip indicates that an I2C bus transaction has failed. This is a golden opportunity to see how well we can develop a human-AI workflow to accomplish the root cause, which looks like we have to make use of a digital oscilloscope that can trigger and capture a dual trace of the SDA & SCL lines, and that trace will be stored on the RIGOL box, but transferred via serial or USB to the Ubuntu system for analysis.

The outline of the proposal:
* Need to produce a basic procedure for setting up the RIGOL 1102E, along with the logging system for storing dual traces. There should be some publicly available information that can be used for this. 
* This is going to center around a real issue that is currently being dealt with: the soldering job that was done on the PCB protoboard was indeed sloppy - the metal eyelets around some PCB traces on the protoboard were partially destroyed. That will definitely cause problems. So, one of the goals of this particular project is show cause-and-effect, that some firmware issues can be rooted in bad hardware technique and software technique. Again, this is probably something of value for a basic lab quide.
* In specific, we'll want a procedure like:
    * In the ADS1115 test function, have the DebugCLI module cause the driver init to issue a small but repeatable data transfer - maybe it's just the internal driver init call. Something where we would see a basic I2C transaction occur. 
    * At the time when this occurs, we might need to issue a GPIO output that can be used as the oscope trigger, thus providing basic syncing. 
    * We'll have setup the logging functionality on the RIGOL box so that an adequate trace file will have been collected.
    * A procedure for transferring the file from the RIGOL box will then be executed. This will transfer the trace file to the project filesystem (? maybe docs/DebugCLI ?). Image file format for the trace TBD.
    * Are there any image recognition algorithms for interpreting oscope traces? There probably are, so, an analysis of the trace should be done, maybe via python script of some kind?
We will now have Euler take the wheels on this, please.

## Implementation status

- DebugCLI now provides `ads1115 trace [count]`.
- GPIO38 is pulsed 20 microseconds before each repeatable I2C sequence.
- The sequence performs threshold writes, AIN0/GND configuration, and conversion
  register readback.
- The host utility `scripts/capture_rigol.py` transfers CH1/CH2 waveform data
  over USBTMC and writes CSV and JSON metadata.
- See
  [RIGOL-DS1102E-I2C-TRACE.md](../../docs/DebugCLI/RIGOL-DS1102E-I2C-TRACE.md)
  for wiring and capture procedure.
