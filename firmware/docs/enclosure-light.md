# Enclosure light: VEML7700

The ESP32 reads the actual VEML7700 on the shared Wire bus: VIN to 3V3,
GND to GND, SDA to GPIO17, SCL to GPIO18. Existing GPIO assignments,
AP credentials, RFID/RGB, demo LED, authentication and dashboard controls
are preserved. A valid reading strictly below 5.00 lux now latches a TAMPERED alarm and blocks USB requests by firmware policy. Physical USB power/data cutoff is not integrated; no physical isolation is claimed.

The Adafruit VEML7700 dependency already exists in platformio.ini. The driver
uses Adafruit initialization and its default gain of 1/8 with 100 ms integration.
Normal samples and reconnection attempts run on a millis() schedule every 500 ms.
Conversion settling is a separate scheduled cycle. No delay(500) or auto-ranging
wait is used. Adafruit's one-time begin() itself has a short initialization wait;
it is not called for subsequent reconnects (the installed library also allocates
register helpers on every begin()). Failed bus transfers have a 20 ms timeout.
Other I2C devices must use the same Wire bus on 17/18; do not reinitialize it on
different pins. Only the VEML7700's address, 0x10, is configured by this driver.

Adafruit readLux() does not report failed I2C transfers. To distinguish a failed
read from actual darkness, enclosure_light.h checks the configuration and reads
both ALS bytes with checked Wire transactions. It uses the same gain/integration
resolution and high-light correction as the installed Adafruit implementation.
The sensor continuously measures; normal polling does not wait for conversion.
Missing devices, short reads, configuration mismatches and saturation yield
`lux: null` and "Sensor unavailable." A successful raw zero remains valid darkness.
No fallback values or simulated data are used in the firmware or dashboard.

The existing authenticated GET /api/state response includes:

```json
"sensors": {
  "integrated": true,
  "powerIntegrated": true,
  "lightIntegrated": true,
  "voltage": null,
  "current": null,
  "lightConnected": true,
  "lightStatus": "Connected",
  "lux": 46.08,
  "lightSampleId": 1,
  "lightSampledAtMs": 1000
}
```

This example illustrates the light fields, not a fallback reading. INA219 integration now adds real power fields; see ina219.md. The aggregate `integrated` flag is true because both sensor drivers are integrated, regardless of individual connection status. Serial
prints each successful sample's ID, boot uptime and lux to two decimals at 115200
baud. Connection changes go into the activity log; individual readings do not
displace RFID events. The dashboard polls its existing API every second, so it
shows the latest 500 ms sample rather than every Serial line. Match sample IDs
and timestamps to compare identical readings. Missing fields, null/invalid lux,
old samples and failed API polls show "Sensor unavailable."

## Build and upload from PowerShell

Run these commands from the firmware directory. Before connecting the computer's
USB cable, disconnect external power from 5Vin. Leave external 5Vin disconnected
through both uploads and all computer USB/Serial Monitor testing.

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio device list
$port = 'COM5' # Replace COM5 with the ESP32 port reported above.
& $pio run -e esp32-s3-devkitc-1
& $pio run -e esp32-s3-devkitc-1 --target upload --upload-port $port
& $pio run -e esp32-s3-devkitc-1 --target uploadfs --upload-port $port
& $pio device monitor --port $port --baud 115200
```

Both firmware and filesystem uploads are required. The existing pre-build script
regenerates index.html.gz and dashboard.csp from index.html. Upload the whole
LittleFS image so the page, compressed copy and script security hash agree.
Close any open Serial Monitor before uploading. Press RESET after both uploads
if needed; Ctrl+C closes the monitor. Nothing is uploaded automatically by this
change.

## Hardware acceptance checks

1. Open Serial Monitor at 115200. Allow about 1-2 seconds after boot for the
   sensor to configure and settle. Expect VEML7700 connected and repeated
   `Enclosure light: ... lux` lines with sample IDs and uptime.
2. On the phone, join the existing ESP32 AP using the unchanged Wi-Fi credentials.
   Accept the phone's "no Internet" / "stay connected" prompt. Open
   http://192.168.4.1 and sign in with the existing dashboard credentials. The
   System state panel contains Enclosure light, Light sensor and Light sample.
3. Cover the sensor: lux should decrease. Shine light on it: lux should increase.
   Use moderate light; saturation intentionally reports Sensor unavailable.
   Compare the dashboard's sample number, uptime and two-decimal lux with that
   exact Serial line (the dashboard may skip intermediate samples).
4. Temporarily remove only SDA from GPIO17 while leaving the sensor powered.
   Serial and the dashboard should show "Sensor unavailable." rather than zero.
   Restore SDA to GPIO17: readings should resume after configuration and settling,
   without resetting the ESP32. Also test boot with the sensor absent.
5. Below 5.00 lux, expect TAMPERED, a red ring and an activity/Serial alert. USB requests must report blocked_tamper. Missing readings report Sensor unavailable and block new USB requests by policy. Restore light to at least 5.00 lux: the alarm stays latched until a signed-in admin selects Clear tamper. Reset must never approve USB. Check existing RFID and Stop demo controls still work. The tamper latch persists in NVS across reboots; if its storage fails, the current lock remains active. This is an uncalibrated light rule, not proof of physical tampering. No USB data/power switch is driven yet. Notifications are on the dashboard and Serial/activity log; no email or phone push is sent.
6. Close Serial Monitor and disconnect the computer USB cable completely. Only
   then apply the project's external supply to 5Vin. Rejoin the ESP32 AP from
   the phone, reload the dashboard, sign in and repeat the cover/light test.
   This tests autonomous AP hosting and LittleFS; no laptop server or Internet
   is needed. Disconnect external 5Vin again before reconnecting computer USB.

## Automated checks

```powershell
& $pio run -e esp32-s3-devkitc-1 --target buildfs
node test/dashboard-browser.cjs
```

The browser suite uses a local mock API only for testing: it covers missing fields,
cover/light changes, valid zero, invalid/absent/stale readings, recovery and the
existing login, controls and desktop/mobile layouts. Firmware compilation,
filesystem generation and mock browser tests cannot verify wiring or physical
sensor behavior; complete the hardware acceptance checks above after uploading.

Reference: https://learn.adafruit.com/adafruit-veml7700/adjusting-for-different-light-levels

## USB cutoff simulation (only VEML7700 hardware required)

The dashboard System state panel includes a USB protection demo marked SIMULATION.
Only light readings are real. USB data connection and power ON/OFF are firmware
simulation states; no USB data or power control pins are driven by the simulation.
Existing RFID/RGB code remains unchanged and is not supplied with fabricated scans.

1. Restore light to at least 5.00 lux and sign in. If TAMPERED is latched, select
   Clear tamper first.
2. Select Request simulated device, then Approve simulated USB. Expect Connected (simulation) and ON (simulation).
3. Cover VEML7700 until lux falls below 5.00. Expect TAMPERED, a Serial/activity
   alert, Disconnected (simulation), and OFF (simulation). No real USB port is cut.
4. Uncover the sensor. The tamper latch remains. Clear tamper as admin; the
   simulated USB stays disconnected until a device is requested and Approve simulated USB is selected again.
5. Stop USB simulation manually if desired. Sensor failure also disconnects the
   simulation, showing Sensor unavailable without inventing a zero reading.

Both firmware and filesystem must be uploaded after this change. Notifications
are local dashboard and Serial/activity-log alerts, not email or phone push.

## Future physical cutoff

The corrected TS3USB30 wiring is OE=GPIO14 (HIGH disables USB data) and S=GPIO15 (LOW selects PORT1). Firmware and the standalone test share include/usb_switch_pins.h. The current bench firmware holds OE HIGH and S LOW. Load EN GPIO48 starts LOW and can be enabled only by the manual TEST_LIMITER command for a bounded no-load test. Existing USB_CS on GPIO10 is a chip-select, not a USB cutoff. Firmware output commands do not prove physical disconnection. Historical backups retain their original wiring and must not be uploaded without applying the corrected pin header.

INA219 is now supported on the same shared bus. See [INA219 power telemetry](ina219.md) for measurement wiring, API fields and testing. USB cutoff remains a labeled simulation.
