# One-shot automatic PORT2 diagnostic

Current src/main.cpp arms one PORT2 attempt per ESP32 reset, due at10000ms on
the Arduino millis clock. Startup holds EN48 LOW, OE14 HIGH, S15 LOW and logs
remaining whole seconds. STOP before the deadline cancels it. A manual Start
also consumes the pending auto attempt. The consumed flag is set before calling
startInspection, so a rejected start, voltage fault, FLT or timeout never retries
automatically during that boot. Reset/reboot arms a new attempt.

This reuses the existing TEST_PORT2 path: host stopped, volatile nominal500mA
wiper239 readback with NV unchanged, OE HIGH, S HIGH, EN LOW for1second, then
power ramp with INA219/FLT checks. Three100ms readings must be inside the
unchanged4.40..5.40V diagnostic window before OE LOW. Session deadline is30s
from the start attempt, including the power-off/ramp phases; therefore computer
data is enabled for less than30s. FLT, failed reads, voltage faults, changed
limiter readback, STOP or timeout command OE HIGH before EN LOW. S then parks
LOW with data disconnected. All state/voltage/fault logs remain available.

This is a user-requested passthrough diagnostic, NOT an authorization system.
Computer enumeration cannot be observed/confirmed by the ESP32 on PORT2.
Existing START_INSPECTION/TEST_PORT2/STOP/STATUS commands remain available.
Prior manual-only documentation describes the build before this extension.

Upload with external5V OFF, ESP32 computer USB only. To perform the powered
test, keep computer passthrough VBUS/red disconnected and retain common GND;
the separate limiter supply must not connect to ESP32 5Vin. Restore only that
supply and reset ESP32 when ready for the countdown. Every reset arms another
attempt. A flash drive may be disconnected without ejecting at timeout, so do
not write files during this test. See manual-port2-test.md for route wiring,
nominal limiter assumptions, voltage-rating limitations and manual controls.

Main backup: backups/before-auto-port2-20261030-191037/main.cpp.

Validation: esp32-s3-devkitc-1 build passed (RAM31128bytes, flash363741bytes).
Upload attempt to COM14 failed before writing: port not found. PlatformIO device
list showed only Bluetooth ports COM3/4/5/7, no ESP32 USB serial device.
Awaiting programming USB reconnection; no upload or runtime result claimed.

After reconnection, COM14 upload succeeded with external5V still OFF. Captured
25seconds at115200 in .pio/auto-port2-startup.log. Countdown10..1, one attempt
at10000ms, INA219 found, MAX0x13/OSCOK YES. Volatile wiper239 readback passed;
NV128 unchanged. S HIGH during power-off and ramp. Voltage remained about0.86V
with external5V OFF; ramp timed out with exact UNDERVOLTAGE reason at12639ms.
OE never went LOW. Stopped EN LOW/OE HIGH/S LOW afterwards, with no automatic
retry for the rest of the capture. Automated capture checks verified these
conditions. This validates the power-off rejection path, not powered passthrough,
physical current limit, FLT injection or the30second powered-session deadline.
Serial capture closed and released COM14.
