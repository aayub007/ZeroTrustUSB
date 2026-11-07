# Manual PORT2 passthrough test

The focused main.cpp now supports both routes. This is a manual diagnostic,
not an RFID/dashboard authorization system. Earlier PORT1-only validation in
fresh-usb-inspection.md describes the build before this extension.

Commands at115200 baud, followed by newline:

- START_INSPECTION: existing MAX3421E PORT1 inspection; descriptor budget500mA,
  enumeration deadline10seconds, total session30seconds.
- TEST_PORT2: explicit computer passthrough test, at most30seconds including
  the power-off/ramp stages. May end an active PORT1 session and hand over.
- STOP or STOP_INSPECTION: data off first, then power off; park S LOW.
- STATUS: state, actual GPIO readbacks, most recent voltage/time and reason.

Startup always commands OE14 HIGH, EN48 LOW, S15 LOW. No automatic Start or
PORT2 selection. Repeated active commands do not extend a deadline. STOP first
before returning from PORT2 to START_INSPECTION.

## PORT2 sequence

1. OE HIGH, EN LOW. Deinitialize MAX host before S changes. Installed TinyUSB
   hcd_deinit disables host interrupt handling and resets/powers down MAX3421E.
   No MAX host polling is performed on PORT2. Wait for boot communication
   diagnostic to finish before accepting either Start command.
2. Check INA219 and FLT; program only volatile MCP4561 wiper239 and verify it,
   unchanged NV wiper/TCON and valid status. Retain nominal500mA, not bench verified.
3. Arm the independent30second shutdown timer, select S HIGH, keep OE HIGH and
   EN LOW for1000ms, logging bus voltage. Fixed off time does not prove complete
   discharge or absence of alternate power feeds.
4. EN HIGH; data remains disabled. Require three100ms readings in4.40..5.40V
   within1500ms. Then OE LOW, S stays HIGH. Computer is the sole connected host.
5. Continue INA219 checks every100ms and limiter readback every500ms, including
   the ramp/off phases. FLT uses the existing native interrupt and polling path.
   Any fault or timeout disconnects data before disabling power. No automatic retry.

The ESP32 cannot observe computer enumeration or read descriptors through PORT2.
It reports data enabled/unverified, never computer enumeration success. The
computer's requested configuration current cannot be checked by MAX on PORT2;
physical nominal500mA setting and voltage/FLT/readback checks remain active.
PORT1 continues to check declared configuration current in software.

## Wiring and test procedure

User-confirmed topology: front USB device on common data pair, MAX on PORT1,
computer on PORT2. Computer cable VBUS/red is disconnected, D+/D-/GND retained.
Adafruit notes that its breakout connects VBUS pads together; disconnecting OE
only switches data. Do not reconnect computer VBUS to externally powered VBUS.
Keep common ground. Source: https://www.adafruit.com/product/5871
Switch truth table: https://www.ti.com/lit/ds/symlink/ts3usb30.pdf

For upload: external5V OFF, ESP32 powered by computer USB only. After upload,
open Serial Monitor115200. Confirm stopped outputs. Restore only the separate
limiter supply, with its external5V disconnected from ESP32 5Vin and computer
passthrough cable VBUS still disconnected. Connect a disposable USB test device
and send TEST_PORT2 plus Enter. Observe computer Device Manager for enumeration.
Use STOP to disconnect early; the session otherwise stops after30seconds. Avoid
writing to a flash drive: this timed diagnostic can interrupt it without ejecting.
No filesystem upload is needed.

4.40..5.40V are retained experimental thresholds, not USB compliance or device
ratings. USB's reference operating ceiling is5.25V. See usb-input-voltage-audit.md.
A changed threshold cannot establish device/board tolerance or correct wiring.

## Validation

Build succeeded in esp32-s3-devkitc-1 (Arduino ESP32 core2.0.17):
RAM31112bytes, flash363277bytes. Source review confirmed shutdown ordering,
host deinit before S HIGH, no host polling on PORT2, and no automatic Start.
Physical passthrough, power cycling, current limiting and fault injection remain
untested until a powered manual test. Build success is not hardware validation.

COM14 upload succeeded with user-confirmed external5V OFF/computer USB only.
Startup capture .pio/manual-port2-startup.log at115200 showed INA219 FOUND,
MCP4561 responding (boot volatile128, not programmed until manual Start),
MAX revision0x13 and OSCOK YES, FLT interrupt/timer READY. All captured outputs
remained EN48 LOW, OE14 HIGH, S15 LOW; FLT HIGH. Startup bus0.776V with external
off. No START_INSPECTION or TEST_PORT2 was sent. No powered or computer
passthrough result is claimed. Capture closed and released COM14.
