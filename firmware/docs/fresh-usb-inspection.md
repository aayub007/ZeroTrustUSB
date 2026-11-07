> PORT2 extension: current main.cpp also supports explicit TEST_PORT2. See [manual test instructions](manual-port2-test.md). PORT1-only statements below describe the earlier build.

# Focused USB inspection in main.cpp (2026-10-30)

The previous main.cpp and platformio.ini are preserved in
backups/before-fresh-usb-inspection-20261030-170820/. The new main deliberately
contains only inspection/safety/Serial control. Existing usb_inspection_host.cpp,
MAX communication diagnostic and bounded-host build middleware are reused;
unrelated dashboard/peripheral sources and files are preserved, not initialized.
No GPIO21/47 access. TPS2116 is removed. No computer passthrough is implemented.

## Wiring and stopped state

- Shared I2C SDA17/SCL18 at100kHz; INA2190x40, MCP4561 candidate0x2F.
- Limiter EN48 active HIGH, FLT1 INPUT_PULLUP active LOW.
- TS3USB30 OE14 HIGH disconnects data; S15 LOW selects PORT1. S is never HIGH.
- MAX SPI SCK12/MOSI11/MISO13, CS10/IRQ9/RST4. SPI begins only once; controller
  startup checks revision and OSCOK without powering a USB device. The existing
  adapter deselects unused TFT/RFID CS6/8 but does not initialize those devices.

EN LOW/OE HIGH/S LOW are commanded first at startup. FLT interrupt and the
independent30s timer disconnect OE before dropping EN, as do manual stops and
polled faults. Shutdown has finite software/interrupt latency, not zero latency.
GPIO commands do not prove electrical isolation. Ensure no alternate/front USB
VBUS feed or MAX FeatherWing boost source bypasses EN. Never tie two VBUS sources
together or external5V to ESP32 5Vin alongside computer USB.

## Physical limiter programming and verification

Retains the existing nominal500mA budget in include/inspection_budget.h for both
hardware programming and software USB configuration acceptance. It is NOT bench
verified and is not a guaranteed500mA protection ceiling.

[Current Limit5 Click v101 schematic](https://download.mikroe.com/documents/add-on-boards/click/Current_Limit_5_click/Current_Limit_5_click_v101_Schematic.PDF):
MCP4561T-502E/MF nominal5kohm, P0A to MIC2099 ILIMIT through R7=0, P0B/P0W
grounded. [MIC2099 Table2 p18](https://download.mikroe.com/documents/datasheets/MIC2099_datasheet.pdf)
gives nominal500mA at412ohm, with IC-only limits369..638mA before pot tolerances.
Assumed RAB5000ohm/Rw75ohm typical; for N239, Rbottom=5000*N/256 and
Rlimit=5000-Rbottom+(Rbottom parallel75)=405.845ohm. N238/240 give425.372/386.319ohm,
so239 is the closest integer code. Board variant, resistance and real current
limit are unmeasured. No universal215V factor is assumed for this500mA target.

On each explicit Start, while EN/OE remain disabled, read STATUS/TCON/NV wiper
and require unlocked, idle and connected terminal settings. Send only volatile
wiper0 WRITE opcode0x00 plus0xEF, then verify volatile239, unchanged NV wiper,
unchanged TCON and suitable STATUS. No EEPROM/TCON writes or unlock commands.
All command encodings follow the
[MCP4561 documentation](https://ww1.microchip.com/downloads/en/DeviceDoc/22107B.pdf).
During the USB stage, recheck wiper/TCON/STATUS every500ms; failure/drift stops.
Startup only reads the current wiper, without changing it or claiming verification.

## Voltage cutoffs and sequence

The requested diagnostic window is now4.40..5.40V, without debounce/averaging
or a calibration/certification claim. 5.27V is inside this experimental window;
above5.40V causes OVERVOLTAGE. Failed reads are unavailable, not zero. See
[the rail-specific voltage audit](usb-input-voltage-audit.md) for lower logic
limits, the USB5.25V operating ceiling and unverified whole-board/device ratings.
Source for
the original window: [ADI Table1](https://www.analog.com/en/resources/technical-articles/usb-battery-charging-overview--maxim-integrated.html),
which describes4.40V for a low-power port and4.75V for a high-power port. Retaining
4.40V with this nominal500mA experimental budget is not USB compliance validation.

INA219 VIN- must measure switched front USB VBUS relative to common GND, not
GND/TPS PR1 from earlier diagnostics. Intended positive path: separate regulated
5V -> limiter input (existing EXT selection) -> limiter VOUT+ -> INA219 VIN+ ->
INA219 VIN- -> front VBUS/TS3USB30 5V. INA219 VCC remains3V3. No TPS in that path.

Serial START_INSPECTION rechecks INA219/MAX prerequisites, pre-enable VBUS
overvoltage, FLT, and limiter programming/readback before EN HIGH. Data stays off
during the maximum1500ms ramp, requiring three100ms samples in range. Any measured
overvoltage or FLT stops immediately through its applicable software/ISR path;
ramp undervoltage prevents data enable and times out. After bounded host startup,
recheck voltage and FLT, then connect PORT1 with OE LOW. During enumeration/active
inspection, an out-of-window sample stops without filtering. Native FLT remains
independent of I2C/Serial polling. Session cutoff30s; enumeration cutoff10s uses
fresh timestamps after host initialization and rollover-safe elapsed checks.

VID/PID and descriptor logs distinguish device-descriptor receipt from actual
configured/mounted state. The host rejects hubs/multiple devices, malformed or
unsupported descriptors and configurations declaring more than500mA. Descriptor
values are spoofable and do not imply cryptographic identity or authorization.
Faults/stops never auto-resume. No PORT2 or computer grant occurs.

## Upload and use

External5V OFF, computer USB powering ESP32, close Serial Monitor:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor --port COM14 --baud 115200 --dtr 0 --rts 0
```

No filesystem upload. After verifying wiring/source isolation, restore only the
separate limiter supply, retaining common GND. Use these exact commands + newline:

- STATUS: show state, outputs, FLT and last sampled voltage/time.
- START_INSPECTION: one bounded power/data session; active repeats cannot extend it.
- STOP_INSPECTION: disconnect data, then power, and keep PORT1 selected.

Startup capture is performed with external5V OFF and no Start sent. It cannot
establish powered enumeration, actual current protection or off-state physical
isolation. Any adapter/output reading above5.40V remains an overvoltage blocker;
do not treat a successful build or MAX revision read as clearance to bypass it.

## Previous validation (5.25 V build, before this update)

Default environment build passed (RAM31104 bytes, flash360409 bytes). COM14
upload succeeded with the user-confirmed external5V OFF/computer USB only.
Startup capture .pio/fresh-usb-inspection-startup.log shows INA219 FOUND at0x40,
MCP4561 responding at0x2F with startup volatile wiper128 (read only, not yet
configured), MAX revision0x13 and OSCOK YES, and FLT interrupt/session timer READY.
Every status sample remained stopped: EN48 LOW, OE14 HIGH, S15 LOW, FLT1 HIGH.
Startup INA219 bus reading was0.768V with external5V OFF; it does not establish
a valid5V rail or prove electrical isolation. No Start, limiter programming,
powered enumeration,5.27V physical test or physical FLT test was performed.
Compile-time checks reject5.27V and cover the prior immediate-timeout regression.
Source inspection confirms no GPIO21/47 use, only volatile pot0x00 writes, and
no S HIGH write. Serial capture ended and released COM14.


## Recorded validation: 5.40 V diagnostic update

Build and COM14 upload succeeded with external5V confirmed OFF and computer USB
only. RAM31104 bytes; flash361689 bytes. Capture:
.pio/usb-inspection-540-startup.log (115200 baud,15 seconds after reset).
INA219 FOUND0x40; MCP4561 responded0x2F, startup volatile wiper239 read only;
MAX3421E revision0x13, OSCOK YES. FLT interrupt and session timer READY.
All captured statuses: stopped, EN48 LOW, OE14 HIGH, S15 LOW, FLT1 HIGH.
Startup bus reading0.776V with external power off is not a powered VBUS test.
The voltage audit and4.40..5.40 diagnostic thresholds appeared in startup output.
No Start was sent; no limiter writes, powered enumeration, physical FLT test or
physical voltage-trip test occurred. COM14 was released after capture.
Compile-time boundary checks cover4.399/4.40/5.27/5.40/5.401V.
The USB5.25V operating ceiling and unknown device/whole-board tolerance remain
limitations; changing software thresholds cannot establish physical ratings.

