# Controlled PORT1 USB inspection

This supersedes the blocked-only stage in usb-inspection-test.md. Startup keeps
OE14 HIGH, S15 LOW and EN48 LOW. There is no automatic power/data start and no
computer access, USB approval or PORT2 selection. Existing dashboard credentials,
card records and working peripherals are preserved. Serial TEST_LIMITER is disabled.

## Nominal limiter target, not bench verification

[Mikroe v101 schematic](https://download.mikroe.com/documents/add-on-boards/click/Current_Limit_5_click/Current_Limit_5_click_v101_Schematic.PDF)
shows MCP4561T-502E/MF (nominal 5 kohm), A via R7=0 to MIC2099 ILIMIT, B/W grounded.
[MIC2099 Table 2, page 18](https://download.mikroe.com/documents/datasheets/MIC2099_datasheet.pdf)
gives nominal 500 mA at 412 ohm. Its stated 0.5 A row spans 0.369..0.638 A for
the MIC2099 alone, before pot tolerances. This is not a guaranteed 500 mA ceiling.

Using the documented ladder model in limiter-readonly.md with RAB=5000 ohm,
Rw=75 ohm typical gives the closest integer code N=239 and Rlimit≈405.845 ohm.
The target is approximately nominal 500 mA, not exact calibration. Actual pot
value/tolerance, supply, temperature and wiring are unverified.

After the initial read-only diagnostics, firmware sends only volatile wiper0
WRITE command 0x00 followed by 0xEF. It verifies code 239 and reads saved wiper0
before/after to confirm its value is unchanged. STATUS/TCON must already be
suitable; it does not unlock protection or alter TCON. No EEPROM, WiperLock,
write-protection or increment/decrement command is sent. It repeats this volatile
readback check before each Start and monitors volatile wiper/TCON during inspection.
[MCP4561 command documentation](https://ww1.microchip.com/downloads/en/DeviceDoc/22107B.pdf).
Readback matching is reported separately from bench verification, which stays false.

## Design voltage thresholds

The design window is 4.40..5.25 V at INA219 VIN-, intended to sense switched VBUS.
It retains the existing 4.40..5.25 V design interval for this 500mA test. The cited
4.40 V interval describes low-power USB; retaining it does not establish 500mA USB compliance. It is not measured calibration or a USB compliance
claim. Source: [Analog Devices, USB Battery Charging Overview, Table 1](https://www.analog.com/en/resources/technical-articles/usb-battery-charging-overview--maxim-integrated.html).
The newer [USB-IF drop/droop document, page 6](https://www.usb.org/sites/default/files/USB20_32_BC12_Drop_Droop_1_4_1.pdf)
allows up to 5.5 V; this test deliberately retains a stricter 5.25 V design ceiling.
The reported 4.740V now falls inside this low-power test window. Failed INA219
reads remain faults and are distinguished from out-of-range measured voltages.

Intended wiring: limiter VOUT+ -> INA219 VIN+; VIN- -> front USB VBUS and TS3USB30
5V. Continuity and absence of alternate VBUS/backfeed paths are not meter-verified.
GPIO commands and ADC readings alone cannot prove physical isolation/protection.

## Start / Stop sequence

Both dashboard POST endpoints require the existing authenticated admin session and
same-origin checks. Start also requires current bootId and rejects repeated starts
without extending the deadline. It verifies prerequisites and volatile settings,
arms a 30-second shutoff timer, keeps OE HIGH/S LOW, then enables EN.

The nonblocking power ramp allows at most 1500 ms, requiring three voltage samples
100 ms apart within the design window and FLT HIGH. Overvoltage or invalid reads
abort. Once stable it initializes the bounded MAX3421E host, rechecks voltage and
FLT, then sets OE LOW for PORT1. Host traffic uses shared SPI mode 0 at 4 MHz,
CS10, IRQ9, existing hardware reset4, and holds TFT6/RFID8 deselected.

The host prints device VID/PID/class, configuration/interface descriptors and
available manufacturer/product/serial strings (non-ASCII rendered as '?'). No
browser/device content is executed. Hubs, multiple devices and configurations
requesting over 500 mA are rejected; the budget is not raised dynamically.
Polling runs on the main loop, not a background SPI interrupt.

Stop/fault/timeout commands OE HIGH before EN LOW, then deinitialize the host.
The FLT ISR does the same output order directly; software has finite latency and
is not a replacement for hardware protection. Voltage is sampled every 100 ms;
readback loss or drift aborts. Enumeration has a 10-second deadline, and the whole
powered session a 30-second maximum independent of normal loop polling. No fault
automatically resumes. VID/PID and the last specific failure are kept for review.

## Upload and test

Close Serial Monitor and switch external 5 V OFF for both uploads. With ESP32 on computer USB, keep external +5 V away from
ESP32 5Vin. The limiter's separate supply must share ground.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t uploadfs --upload-port COM14
```

Connect to ZeroTrustUSB, open http://192.168.4.1, log in and use Start Inspection /
Stop inspection. Startup must report volatile readback matched before Start can
succeed. Plug in a low-power test device only for this controlled test; peripherals
with startup surges or >500 mA requests may fail, and the exact cause is reported.
Seeing a VID/PID is descriptor evidence, not cryptographic identity or authorization.

The host now samples read-only HIRQ, HIEN, MODE and HRSL every 500 ms while
running. Serial and dashboard retain the last bus snapshot across shutdown,
including J/K status, IRQ9 and whether TinyUSB reported an attach event. Timeout
distinguishes no attach, attach without a device descriptor, and incomplete
configuration after a device descriptor. Line bits are a snapshot, not proof of
continuity or a specific wiring failure. These diagnostics do not change the
current budget, voltage window, routing or protection behavior.

Live capture exposed a software deadline bug: PORT1 enabled at 77997 ms and
timeout logged at 78020 ms. The loop's pre-initialization timestamp was older
than the new stage's start, so unsigned subtraction wrapped. The deadline now
uses a fresh timestamp and a signed elapsed guard. Compile-time regression
checks cover that exact 23 ms case, true expiration and millis rollover.

After uploading the deadline fix, a live test captured a real attach event and
device descriptor VID=0951, PID=1666, bcdUSB=0210. The configuration descriptor
reported 32 bytes, one interface and bMaxPower corresponding to 300 mA. Firmware
rejected that configuration against the nominal 100mA test budget and ended with
EN=0, OE=1, S=0. This verifies descriptor communication, not successful mounting,
stable power, bench-calibrated limiting or computer access. An earlier attempt in
the same capture stopped on a measured 3.988V undervoltage. Raw capture is in
.pio/usb-bus-live.log (local generated diagnostic artifact).

## Nominal 500mA update

Shared include/inspection_budget.h supplies both the volatile wiper and USB descriptor budget.
Rbottom = 5000*N/256; Rlimit = 5000-Rbottom + (Rbottom || 75 ohm).
Codes 238/239/240 model 425.372/405.845/386.319 ohm; 239 is closest to the
MIC2099 table's 412 ohm target. RAB is nominal and 75 ohm is a typical wiper
assumption, not a measurement at this board's supply/temperature. Neither
readback nor this calculation validates physical protection.

INA219 voltage and current are logged every 100ms during inspection and after
host initialization. Current assumes the existing R100/0.1 ohm shunt calibration.
Failed samples are unavailable, not zero. Stop logs retain the exact reason and
last sample timestamp; they do not misrepresent a pre-shutdown reading as live.
FLT shutdown, the existing 4.40..5.25V design thresholds, deadlines and PORT1-only
routing are preserved. The previous 300mA rejection above is historical evidence,
not the new budget. Powered enumeration must be retested by the user.

### Build/upload capture, 2026-10-28

Default environment esp32-s3-devkitc-1 built successfully: RAM 64416/327680,
flash 922213/3342336 bytes. Mock dashboard browser regression passed, including
500mA display, current values, guarded Start/Stop and disabled USB approvals.
Firmware and LittleFS uploaded successfully on COM14 with external 5V confirmed
OFF. LittleFS remains 1572864 bytes at 0x670000; dashboard/audio files retained.

Post-upload startup capture in .pio/controlled-inspection-startup.log reports:
volatile wiper 239, saved wiper 128 unchanged; MAX revision 0x13 and OSCOK YES;
inspection ready, EN=0 OE=1 S=0; INA219 and VEML7700 found; Wi-Fi AP and existing
LittleFS dashboard ready. RFID currently reports version 0x00/unavailable despite
its unchanged code. ST is HIGH with external power OFF; no powered TPS2116
source-selection verification is claimed. TFT startup was logged, not visually
verified. No powered enumeration or physical current-limit verification ran.

After uploading, restore only the separate external supply to the existing
power circuit (never external +5V to ESP32 5Vin alongside computer USB). Refresh
http://192.168.4.1, plug in the test device and press Start Inspection. Check the
live voltage/current, descriptor result and exact stop reason. Stop returns
OE HIGH then EN LOW. PORT2/computer passthrough remains unused.

### INA219 diagnostic extension

Dashboard inspection now logs bus voltage (VIN- relative to ground), signed
shunt voltage (VIN+ minus VIN-, in mV), and signed current every power sample.
These are sequential register reads, not simultaneous samples. Failed reads are
reported as unavailable with per-register OK/FAILED diagnostics and stop the
inspection. Every stop/fault log includes the exact reason, last bus/shunt/current
values and their sample timestamp, after commanding data off then load off.
Current retains the library's existing assumed R100/0.1 ohm calibration.

This logging change preserves volatile wiper 239, the nominal 500mA descriptor
budget, FLT shutdown, existing 4.40..5.25V voltage checks and inspection deadlines.
No automatic power enable, threshold change, EEPROM write or PORT2 use is added.
Only firmware upload is needed; dashboard/filesystem content is unchanged.

This extension built and uploaded successfully on COM14 with external 5V OFF.
Startup capture .pio/ina219-diagnostic-startup.log confirms INA219 found, MAX
revision 0x13/OSCOK YES, volatile wiper239 with saved128 unchanged, and ready
state EN=0/OE=1/S=0. No powered inspection was started during validation.
