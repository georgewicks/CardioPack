# ESP32 ECG Monitor documentation

Use this page as the entry point for hardware, firmware, testing, and design
information.

## Start here

- [Quick Reference](./QUICK-REFERENCE.md) - pins, I2C addresses, pull-ups,
  bus settings, and SD wiring
- [Test Session Walkthrough](./docs/TEST-WALKTHROUGH.md) - repeatable hardware
  bring-up and recording checklist
- [README](./README.md) - project overview and processing flow
- [I2C Principles](./I2C-Theprincipleway.md) - I2C concepts for this monitor

## Hardware

- [Soldering basics and rules](./docs/SOLDERING-BasicsNRules.md)
- [Qwiic/STEMMA QT I2C](./docs/Using-Qwiic-STEMMA-QT-for-I2C.md)
- [Test and verification checklist](./docs/TEST-WALKTHROUGH.md)
- [Unipolar 12-lead design](./docs/UNIPOLAR-12-LEAD.md)
- [Power-supply noise guide](./docs/Power-Supply-Noise-Guide.md)
- [Logic analyzer guide](./docs/LOGIC-ANALYZER.md)

## Firmware and signal processing

- [ECG DSP overview](./ECG_DSP.md)
- [Basics of DSP](./BasicsOfDSP.md)
- [CMakeLists tutorial](./docs/HOW-TO-MAKE-CMAKELISTS.md)
- [Design notes](./docs/DESIGN.md)

## Historical material

Raw serial captures are retained in
[docs/history-logs/](./docs/history-logs/). Older chat transcripts are under
`docs/PreviousSessions/` at the repository level. Historical logs and
conversation transcripts are reference material; use the Quick Reference and
test walkthrough for current settings.
