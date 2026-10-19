# NeoPixel RGB ring on GPIO42

NeoPixel DIN now uses GPIO42 to match the previously working test sketch.
The separate single-LED blink on GPIO4 remains disabled. The compatibility demo-stop
API remains available but never writes to the ring data pin. Other SPI/I2C pins
and sensor functionality are preserved.

| Ring | ESP32 |
| --- | --- |
| VCC / 5V | 3V3 for the user's temporary low-brightness test only |
| GND | GND |
| DIN / IN | GPIO42 through 330 ohms, preferably near DIN |

Use DIN, not DOUT. The firmware assumes a GRB 800 kHz RGB NeoPixel ring, brightness
20/255, and 16 pixels. The round shape does not establish the pixel count: set
RGB_LED_COUNT in src/main.cpp to the actual number of LEDs. Pixel count and GPIO
are reported in the dashboard. Low brightness reduces demand but does not
guarantee a 5 V ring will operate reliably on 3V3 or that a board's regulator can
power it. Do not raise brightness for this temporary test. See Adafruit's power
and data wiring guidance:
https://learn.adafruit.com/adafruit-neopixel-uberguide/powering-neopixels

## Physical ring and matching dashboard states

| Condition | Colour |
| --- | --- |
| Startup / no USB connected, regardless of last card | Red |
| New USB awaiting admin approval | Yellow |
| Approved USB reconnected, employee ID required | Yellow |
| Card being processed with an attached USB | Yellow for about300ms, except denial stays red |
| Employee tries to enroll new USB | Red; admin rights required |
| Admin successfully approves attached USB | Blue |
| Employee successfully authorizes approved USB | Green |
| Unknown or disabled card with an attached USB | Red |
| Tamper latch, missing light measurement, or reader unavailable | Red override |

Ring state is cleared on USB removal. A stale card scan does not grant a newly
attached device access. Admin approval saves eligible USB fingerprints; an
employee card is accepted only for an approved device. Devices without a usable
USB serial need admin approval on each attachment. Cards never create browser
login sessions. Reader, sensor and tamper faults override the USB colours to red. A tamper latch must
be cleared by the existing admin action after valid light >=5.00 lux is restored.

The dashboard displays actual reported colour, reason, GPIO and configured pixel
count; it does not infer ring colour solely from the last card role. The ring is
real hardware. USB data/power switching remains explicitly simulated.

## Simulated device approval demo

1. Restore valid light, clear any tamper latch and sign in to the dashboard.
2. Select Request simulated device. The separate browser simulation is pending;
   the ring remains red without an actual USB attachment.
3. Select Reject simulated device: simulated USB off.
4. Request again and select Approve simulated USB. Only the authenticated admin
   action with the current request ID enables this legacy browser simulation.
   These actions cannot enroll or authorize an actual USB device.
5. Stop USB simulation. Covering VEML7700 also latches tamper and turns red.

## Upload and test

Upload BOTH firmware and LittleFS filesystem. Disconnect external ESP32 5Vin
power before connecting computer USB; never connect both supplies together in
this setup. No hardware upload is performed automatically.

Verify red with no USB, yellow for a new USB, red when an employee attempts new
device enrollment, blue after admin approval, red on unplug, yellow/employee-ID
prompt on reconnect, and green after an enabled employee card. Compare the ring,
TFT, dashboard and Serial; test unknown/disabled cards and fault overrides.
Normal scans, INA219 current graph and VEML7700 should remain responsive. Hardware
colour order, power reliability and actual pixel count require physical testing;
the build and mock browser tests cannot verify them.

## If the ring stays dark

- Upload firmware as well as LittleFS: the previous integration used GPIO4. Serial should
  print `NeoPixel output: DIN=GPIO42` on reset. Dashboard pin information is now
  marked unknown if older firmware does not report it.
- Power down before checking connections. Ensure GPIO42 reaches DIN/IN through
  330 ohms, not DOUT/OUT; ring ground must connect to ESP32 ground. The old single-LED blink on GPIO4 remains disabled.
- The firmware refreshes the current colour about once per second, so a ring that
  misses the first boot message can receive it later. Logs only record colour
  changes. This does not diagnose or correct insufficient supply voltage.
- A dark ring on temporary 3V3 may need its specified supply and suitable data
  logic levels. Confirm the actual ring model and wiring before changing power.
  The dashboard shows the commanded output; there is no electrical LED feedback.
