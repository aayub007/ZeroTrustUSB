# Current TFT / VEML7700 / RFID dashboard

The current `src/main.cpp` runs the working incremental tests plus a local Wi-Fi
dashboard. It does not reactivate the backed-up integrated USB/audio/protection
firmware. Existing credentials, GPIO assignments, RFID SPI at 1 MHz, and the
working TFT initialization are preserved. Saved NVS card/USB records are not
read, rewritten, erased or implicitly re-enrolled by this bench build.

Connect a phone to the configured **ZeroTrustUSB** access point and open
http://192.168.4.1/. Sign in using the existing dashboard credentials. No Internet
or laptop web server is required. The UI polls authenticated `/api/state` and
uses the same cached light sample and card UID that appear on TFT and Serial.

The **Component test status** table distinguishes:

- **Working:** valid current VEML7700 readings, or an RFID UID actually received
  during the current reader connection. SPI register response alone is unverified.
- **Unverified:** the RFID reader responds, but no UID has been received yet.
- **Output active:** TFT initialization returned and drawing is enabled. The
  screen has previously been checked manually; firmware cannot detect whether
  text is physically visible or the panel is later unplugged.
- **Unavailable:** implemented hardware is not responding or samples are invalid.
- **Stale:** dashboard updates stopped; previous results are not shown as live.
- **Not implemented:** INA219, RGB, MAX3421E enumeration, computer passthrough,
  USB authorization, RFID role management, audio, source monitoring and physical
  protection are not active in this incremental build.

Unsupported controls are disabled in the page. Authenticated unsupported API
commands also return HTTP 501; they cannot grant USB access or change saved roles.
Scans identify UIDs only. There is no active lux threshold or automatic USB cutoff.
Light data uses real samples about every 500 ms, with unavailable values reported
as null rather than fake zero. The dashboard's values are rounded to the same two
decimal places as the TFT and Serial. Events use milliseconds since boot and the
latest 32 events are held in RAM. Missing reads do not erase the last scanned UID.

Both firmware and LittleFS updates are required when deploying this dashboard:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t uploadfs
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload
```

The filesystem retains the existing dashboard/audio assets and partition layout;
mounting uses `LittleFS.begin(false)` and never auto-formats. Keep external power
disconnected from ESP32 5Vin during computer-USB uploads/Serial testing. A new
reader scan is required after a firmware reboot before RFID becomes Working.

Validation: firmware/FS builds and Chrome mock-API tests cover component labels,
SPI-only unverified status, unavailable/stale telemetry, disabled controls, login,
and the existing dashboard behavior. Real board verification is reported separately;
a browser mock is not a sensor or physical display test.
