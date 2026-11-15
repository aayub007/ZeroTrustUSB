# Validation — November 9, 2026

Software implementation completed in the existing firmware workspace. **No firmware/filesystem upload, live ESP32 API test or electrical test was performed for this dashboard change.** Browser test responses are explicit fixtures and all screenshots carry a fixture label.

| Check | Evidence / result |
| --- | --- |
| Production firmware | `pio run -e iot_dashboard`: PASS, Arduino-ESP32 2.0.17 / espressif32 7.1.3, ESP32-S3 DevKitC-1 N8 settings retained |
| Preserved integration firmware | `pio run -e power_chain`: PASS |
| New bundle | HTML/CSS/JS compressed into flash; gzip decompression and exact script CSP hash tested; no third-party scripts |
| Browser behavior | PASS: login, session expiry, online/offline/reconnect, initial connection timeout, last-known readings, sensor errors, controller reboot |
| Commands | PASS with explicit browser fixtures: pending, matching acknowledgement, rejection, missing-ack timeout; no synthetic production acknowledgement |
| Administration | PASS in browser fixtures: masked cards, pending enrollment, saved USB policy separate from live state, Employee console denial |
| Backend contracts | Source checks PASS for stored-session admin guard, origin/header checks, private credentials, role separation, fresh card confirmation, explicit provisioning, no arbitrary client role grant |
| Charts | PASS: V / mA units, null-data gaps, long-gap segmentation, 901-point/15-minute bound, clear-on-reboot |
| Desktop/mobile | Actual compressed page inspected in headless Chrome at 1440×1100 and 390×844; no page-wide horizontal overflow; Overview and Admin screenshots generated |
| Optional desktop proxy | PASS: local static assets, forwarded session/CSRF headers, cross-origin rejection, arbitrary-path rejection, preserved backend 403, honest 503 when unavailable |
| Preservation | Compared against pre-change archive: original `src/main.cpp`, `data/index.html`, and `voltage_window.h` byte-for-byte unchanged; default-mode power-chain source logic matches saved revision after removing new conditional dashboard hooks |
| USB unavailable interlock | MAX startup excluded in the new environment; route handler returns disabled; HTTP whitelist excludes USB inspection/routing; explicit monitored-branch power enabling is now supported |

Build output: `.pio/iot-production-build.log` and `.pio/iot-final-build.log`. Browser result log: `.pio/iot-browser-test.log`. Screenshots: `.pio/iot-browser/desktop-overview.png`, `desktop-admin.png`, `mobile-overview.png`, `mobile-admin.png`, `mobile-offline.png`. These local artifacts are ignored by Git.

Production firmware static RAM is approximately 61 KB of 320 KB and firmware flash approximately 861 KB of the existing 3.34 MB application partition. Runtime queues/tasks also allocate heap; build size does not prove runtime headroom. Compiled frame inspection found `stateJson` at 608 bytes and `dashboardWorker` at 528 bytes; the HTTP worker is allocated 16 KB. Actual task-watermark/long-duration stability testing remains a physical-controller check.

## Reproduce

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e iot_dashboard -e power_chain
node test/iot-contracts.cjs
node test/iot-proxy.cjs
node test/iot-dashboard.cjs
```

The browser test needs locally installed Chrome or `CHROME_PATH` set to Chromium/Edge. It does not install browser packages or publish fixtures. It uses the generated bundle from the preceding build. A private test profile is written under `.pio/iot-browser/`.

## Physical checks still required

1. Upload **only `iot_dashboard`** using the README command. Confirm startup EN6 LOW and OE41 HIGH, current wiring, damaged MAX disconnected, and existing login works at `192.168.4.1`.
2. Compare actual INA219 readings to the existing after-limiter measurement node and a multimeter. Confirm missing-sensor errors create gaps. Neither build nor fixtures verify calibration, current-limit performance or a USB device's current.
3. Confirm RFID/TFT/VEML stay responsive with Wi-Fi active. Present the real registered cards; verify actual saved names and separate roles. If no mappings exist, complete explicit first-admin setup and then enroll Employee deliberately.
4. Confirm ring supply/common ground and GPIO48, test ON/OFF acknowledgement, then independently observe the ring. Release DIN before removing its external supply. A software acknowledgement establishes a sent frame, not visible light.
5. Confirm output OFF ordering physically if needed. No dashboard action enables USB data. The separate MAX supply is outside the monitored branch and is not cut by limiter OFF.
6. After the MAX replacement, separately verify enumeration, switched data routing, power switching and the complete authorization workflow. They remain unavailable in this dashboard, even if a saved policy is enabled.

The original speaker test and audio files are preserved. The output-control extension initializes the verified GPIO15 tone driver (silent startup) and adds TFT content, RGB colour, and speaker volume/beep/stop controls. WAV playback is not enabled. No sound, power isolation, USB forwarding, overload protection or successful physical screen operation is claimed by these software checks.

Output-control extension: `iot_dashboard` and `power_chain` builds pass; the production-page browser suite passes the additional TFT message, RGB colour and speaker volume/beep/stop payload and acknowledgement tests. Evidence: `.pio/output-controls-build.log` and `.pio/output-controls-browser.log`. Production firmware is approximately 876 KB with 61 KB static RAM. The extension was not uploaded or physically tested. Settings are runtime-only: restart restores live TFT mode, unconfirmed ring state and silent speaker at 25%.

## GPIO48 / 5 V control update

The user-confirmed ring mapping is now GPIO48; the individual historical tests are retained. The dashboard styling was refined, and Overview/Admin now expose authenticated 5 V ON/OFF with Starting/Enabled/Fault acknowledgement states and separate INA live/waiting/error information. ON is limited to the monitored branch; USB data stays disabled and MAX remains unavailable. See README for the explicit startup acquisition/qualification delays and unchanged 4.75-5.25 V limits.

Both firmware environments compile. Browser regression tests include ON, Starting, voltage-qualified Enabled, OFF, missing-sensor ON rejection, and the existing output controls. Software fixtures do not verify real GPIO switching, INA accuracy, overcurrent performance, ring illumination or speaker audibility. No upload or physical test was performed. Logs: `.pio/gpio48-power-build.log`, `.pio/gpio48-power-browser.log`. Backup: `.pio/before-gpio48-power-control.zip`.
