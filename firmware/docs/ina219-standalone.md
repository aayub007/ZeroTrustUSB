# Standalone INA219 communication diagnostic

Latest main.cpp is now the user-requested manual no-load Current Limit5/INA219
test. TPS2116 is removed; GPIO21/47 are not configured/read. See
manual-limiter-no-load.md for the current commands, wiring and upload steps.
All INA219/TPS stages below are historical, not the current test instructions.

## Current stage: bus voltage and TPS2116 ST, 2026-10-30

The test now lives directly in src/main.cpp, at the user's request. Both
esp32-s3-devkitc-1 and ina219-diagnostic compile that same main.cpp. The separate
src/ina219_diagnostic.cpp was backed up and removed from src. Previous sources
and config are saved in backups/before-diagnostic-to-main-20261030-114110/.
Serial115200; SDA17/SCL18 at100kHz; INA2190x40. Logs bus voltage (VIN- to common
GND) and GPIO47 ST every second, including ST when voltage reads fail. GPIO47
uses INPUT_PULLUP. GPIO21 remains unconfigured and PR1 stays disconnected.
No load/power outputs, Wi-Fi, display, RGB, RFID or USB host are initialized.
ST is logged independently and is not treated as a fault. The existing
two-second INA219 communication/config checks and explicit read errors remain.
No current measurement or power-protection verification is claimed.

The earlier integrated firmware remains backed up. No filesystem upload is
required for this test. Moving the diagnostic into main.cpp was build-checked;
no new upload occurred for that source move.

Build and COM14 upload succeeded. Read-only Serial capture is saved in
.pio/ina219-st-verification.log; it shows ST HIGH, INA219 FOUND/config0x399F,
successful bus readings0.028..0.036V and recurring Wire read failures (Error263).
No reliable voltage or powered TPS selection is claimed from this capture.
COM14 was released after capture. Main SHA256 before/after was
A008B3D2549C8E5DDCE77CF6D8653350EC9CA8CF82B01D3E29407D1D94100F0F.

## Earlier stages (historical)

Latest stage: INA219 PR1 VOLTAGE SENSE. VIN- is temporarily connected to TPS2116
PR1, ESP32 GPIO21 is disconnected from PR1 and is not configured by this build.
VIN+ remains unconnected and sensing is relative to common GND. SDA17/SCL18
at100kHz, Serial115200 and address0x40 remain unchanged. getBusVoltage_V() runs
every second alongside two-second communication/config checks. No current or
other peripheral/power control is initialized. Failed reads are explicit errors,
not substituted zeros. Main firmware is untouched.

Build/upload succeeded; Serial capture .pio/logs/device-monitor-261028-212840.log
shows FOUND0x40/config0x399F and successful bus readings0.068..0.072V. Alternate
one-second samples report Wire requestFrom/i2cWriteReadNonStop Error-1 and Bus
voltage READ FAILED. These readings must not be presented as reliable validation
of PR1 voltage until the communication errors are resolved.

## Previous communication-only stage

Current requested build: ina219-diagnostic compiles only src/ina219_diagnostic.cpp.
Serial115200; I2C SDA17/SCL18 at100kHz; INA219 address0x40. Every two seconds,
scan I2C, report FOUND/NOT FOUND, initialize INA219 and print raw config register0.
I2C errors include numeric status and a descriptive name; failed reads print
unavailable rather than a substitute value. VIN+ and VIN- disconnected.
There are no TPS GPIO calls, power controls, Wi-Fi or voltage/current samples.
The main project is preserved; no filesystem upload is needed.

Build and upload to COM14 succeeded. Serial Monitor at115200 captured repeated
FOUND0x40, initializationOK and config0x399F. Occasional scan status5/timeout at
address0x01 was also recorded; do not describe the entire scan as error-free.
Capture: .pio/logs/device-monitor-261028-211348.log. Main source SHA256 remained
91B02C9613E4B2DCDB3644FD990835C4A8914E7A6FFFB5BE56A22A394538E5C3.
Previous standalone TPS source was copied to backups/standalone-tps before editing.

## Historical stages below (not the current wiring or firmware)

Previous investigation: PR1-MUX v3. Keep external5V OFF and PR1 disconnected.
See tps-pr1-mux-audit.md for baseline/readback details and the explicit matrix
software-OE selection change. Earlier powered-test wiring below is historical
context, not an instruction to reconnect during this disconnected investigation.

PR1-LOW v2 explicitly writes LOW before and after output configuration. The
GPIO remains driven as an output with its input path enabled for actual pad
readback. Logs distinguish the actual pad level, output latch, output-enable
bit, direction-configuration result and ST. A loop guard restores LOW/output
if the output latch or output-enable bit changes, including after INA219 checks.
No HIGH command or serial source-selection command is compiled in this build.
Test-Codes/TPS2116_POWER.cpp contains a historical serial HIGH command but is
excluded by this environment's source filter and is preserved separately.
Actual HIGH with LOW latch/output enabled is reported as a mismatch, not a
successful VIN2 selection; inspect wiring/external drive if that occurs.

PR1-LOW v2 built and uploaded to COM14 successfully with external5V OFF.
Post-upload capture .pio/tps-pr1-low-verification.log repeatedly shows actual
LOW, latch LOW, output enabled YES and direction config OK across INA219 checks.
INA219 remains FOUND/config0x399F, bus0.012..0.016V, ST HIGH in this capture.
This confirms the GPIO readback under the upload setup, not powered TPS selection.
Serial capture exited and released COM14 after verification.

Current stage: src/ina219_diagnostic.cpp now also sets TPS2116 PR1 GPIO21
OUTPUT LOW at startup and ST GPIO47 INPUT_PULLUP. MODE must be physically tied
to 3V3 for PR1 LOW to request VIN2. It logs PR1/ST and INA219 bus voltage every
second and retains the two-second I2C scan/config readback. ST is not a fault
input and no automatic verdict about power validity is made from ST alone.
No limiter EN, USB OE/S, Wi-Fi or other peripherals are initialized.

For a powered TPS output measurement, power everything OFF, remove INA219 VIN-
from its previous GND connection, then connect VIN- to TPS2116 OUT. Keep VIN+
unconnected, INA219 VCC on ESP32 3V3 and both boards' grounds common. Keep all
downstream loads isolated. Never connect TPS OUT to GND through the old test
wire. Keep external 5V OFF for upload; do not feed ESP32 5Vin alongside USB.
The earlier 0V instructions/results below are historical, not current TPS wiring.

Environment: ina219-diagnostic. Source: src/ina219_diagnostic.cpp.
The default main firmware environment and src/main.cpp are unchanged.
External load power must stay OFF: this diagnostic does not configure EN/OE
or provide the main firmware's load shutdown behavior.

ESP32 powered by computer USB. INA219 VCC to 3V3, GND to common GND,
SDA17/SCL18. VIN- tied only to ESP32 GND; VIN+ unconnected.
VIN- must first be disconnected from USB VBUS and TS3USB30 5V.
Serial 115200, I2C 100kHz.
Startup and every two seconds scan I2C, check address 0x40, initialize it with
Adafruit INA219 1.2.3 and print the raw 16-bit configuration register (MSB first).
Adafruit initialization writes only the INA219's normal volatile configuration
and calibration. Every second getBusVoltage_V() reads VIN- relative to GND,
expected near 0V. No current is read. Failed/unavailable reads are never replaced
with zero. ACK/config readback
is communication evidence, not proof of measurement accuracy or power protection.
No other peripheral, Wi-Fi, filesystem or power-control GPIO is initialized.

From the firmware directory, with external 5V OFF:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e ina219-diagnostic -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor --port COM14 --baud 115200 --dtr 0 --rts 0
```

No filesystem upload is needed. Exit monitor with Ctrl+C before uploading.
Restore the main firmware (external 5V still OFF) with:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
```

Existing dashboard files remain in the filesystem.

Validation on 2026-10-28: build and COM14 upload succeeded. RAM 19264 bytes,
flash 301949 bytes. PlatformIO Serial Monitor opened at 115200 with DTR/RTS
inactive. Repeated scans at 12181, 14181, 16181, 18181 and 20181ms reported
zero responding addresses and INA219 NOT FOUND at 0x40, configuration unavailable.
No communication or measurement success is claimed for this hardware setup.

The preceding validation records the initial communication-only stage. A later
repeat found address0x40 and configuration0x399F consistently. The current source
adds the separate one-second grounded-input bus-voltage check described above.

0V-stage build and COM14 upload succeeded with external5V OFF and VIN- ground-only
confirmed by the user. Serial Monitor showed bus readings 0.012..0.016V at
one-second intervals (19222..27222ms), with address0x40 FOUND and raw config0x399F
on two-second communication checks. These observed near-zero readings are not
a calibration, current test or validation of loaded USB VBUS measurements.
