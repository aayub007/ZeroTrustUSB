# Working baseline — 2026-11-12

This record identifies the current `power_path_safe` firmware as the working
baseline. It is a hardware-test record, not a replacement for the source.

## Firmware identity

- Entry point: `Test-Codes/Power-Path-Safe/main.cpp`
- PlatformIO environment: `power_path_safe`
- Source SHA-256: `9B92F5638B36D01A42B9C528070A053D03769E7C51BF2009B28486209A13A041`
- Build: passed locally on 2026-11-12; no upload was performed while recording
  this baseline.

## Observed hardware results (reported by the operator)

- With TPS VIN1 selected from the external adapter, the MAX3421E PORT1 route
  detected the USB drive.
- With TPS VIN2 selected for the PC path, TS3 PORT2 mounted the drive in
  Windows.
- The ESP32 access-point dashboard ran from the external adapter with the
  programming USB-C cable unplugged.

These observations are specific to the tested hardware and wiring at the time
of recording. They do not prove every USB drive, voltage condition, or future
wiring change will behave identically.

## Preservation note

Do not overwrite `main.cpp` for exploratory changes. Create a new dated
baseline record before replacing this source, and compare its SHA-256 with the
value above when restoring this tested revision.
