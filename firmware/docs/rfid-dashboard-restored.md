# Restored RFID roles, dashboard and audio/light test

Connect a phone or computer to **ZeroTrustUSB**, then open **http://192.168.4.1**. Use the existing dashboard username/password from your private `include/secrets.h`. Credentials and partition layout were preserved. The original dashboard layout and login screen are restored; audio buttons operate the physical speaker.

## Card tests and administration

1. Tap a saved admin or employee card. The dashboard shows its UID, name, role and active/disabled status. Remove the card for about a second before tapping again. Recognition by itself does not grant USB access.
2. In Administration, scan a prospective card to obtain its UID, then deliberately request Add, Disable, Enable or Remove. Confirm that staged action with a fresh registered admin-card tap within 60 seconds. An employee or unknown card cannot confirm it. The last active admin cannot be removed or disabled through ordinary management.
3. If no active admin exists, use the explicitly labelled **first-admin setup** control while logged in as dashboard administrator. Supply the intended UID/name and confirm the staged operation by physically tapping that exact card within 60 seconds. Scanning an unknown card alone never enrolls it. Existing saved roles are reused; invalid storage fails closed.

Admin and employee records are stored separately in versioned NVS snapshots, with an active marker committed last. The prior combined registry remains readable for migration. No storage formatting or automatic default-card enrollment occurs. Card-management changes revoke a currently granted USB session and require a new insertion.

## USB policy and present hardware limitation

Only actual MAX3421E enumeration callbacks create a USB insertion. There is no simulated insertion endpoint. An unknown device requires an existing admin RFID card or authenticated dashboard admin approval. Approval is persisted before granting that insertion. A later approved insertion requires an active employee card; an admin card is not employee verification. Invalid cards, denial, timeout and light faults block authorization. Dashboard decisions carry a boot/insertion token to reject stale requests.

The dashboard administrator can add, enable, disable or remove saved USB approval records. Manual addition requires the complete descriptor fingerprint; it does not create a device or an access event. For RFID denial, deliberately arm **next admin card denies**, then tap an existing admin card for that pending insertion.

USB matching uses SHA-256 over the raw device descriptor (including VID/PID), complete captured configuration descriptor and lossless serial-string descriptor. Available manufacturer/product strings are displayed as metadata. A usable serial and configuration are required for persistent approval. Descriptors and RFID UIDs can be copied; this is not cryptographic device/card identity.

**This build never enables front USB power/data or computer passthrough.** EN48 stays LOW, OE14 stays HIGH and S15 stays LOW (PORT1). GPIO21/47 are untouched. MAX communication/host polling is separate from proof of VBUS or physical USB routing. With no real enumerated device, USB state is **unavailable** and approval controls stay blocked. PORT2, TPS2116, electrical protection and computer access are not verified by this test. The implemented authorization transitions are tested in software; this does not demonstrate physical computer access.

## Light and speaker

The physical NeoPixel ring is restored on GPIO42: the previously tested 16 GRB pixels at 800 kHz, brightness 20/255. It updates on colour changes and refreshes once per second so external ring power can start after the ESP32. It uses the ESP32 RMT driver independently of audio LEDC. Tamper has first priority (RED), followed by sensor/session faults or denial (RED). With a real identified MAX3421E device, pending admin/employee verification is YELLOW; successful admin approval is BLUE for the state machine's 900 ms acknowledgement then GREEN; successful employee verification is GREEN. Card recognition alone never produces a USB approval colour. Idle/unavailable stays RED. The dashboard consumes the firmware's ring state and reason; it does not invent hardware success. Ring initialization/commands do not prove that the LEDs physically illuminated.

INA219 detection now reads configuration register 0x00 at address 0x40 every two seconds on the same SDA17/SCL18 bus, without resetting the bus or writing sensor/limiter configuration. Dashboard and Serial report INA219 CONNECTED or SENSOR ERROR, including Serial I2C errors. This is communication detection only, not a chip-ID or measurement accuracy check. VIN+/VIN− are disconnected: voltage/current/power remain JSON null and are labelled "not connected"; no current graph is generated. Failed reads clear connection status and later successful reads recover it.

VEML7700 uses shared SDA17/SCL18. A valid reading below 3 lux enters TAMPER DETECTED and plays Fah once. A valid reading at least 3 lux returns NORMAL and rearms the next alert, silently. Missing/failed readings show SENSOR ERROR and JSON null rather than fake zero lux. Light faults cannot be overridden by approval, and recovery does not automatically restore granted access. This is an experimental threshold, not calibrated enclosure security.

Speaker PWM settings remain GPIO16, actual configured 78125 Hz carrier, 10-bit LEDC, mono signed PCM16 at 16000 Hz, initially 25% PCM gain. Dashboard volume/mute/manual test controls remain available. Granted access plays Approved once; denial plays Nope. No claim is made that playback static is fixed.

The user-supplied replacement approved.wav was stereo 44100 Hz. Its exact source was archived as `audio-originals/approved-user-1548ba6caa33.wav`, and the uploaded copy converted to mono PCM16/16000 Hz (1.855 s). Fah and Nope remain unchanged. Conversion evidence is in `audio-originals/approved-user-conversion.json`. The existing 1.5 MiB LittleFS partition was retained.

## Rebuild/upload

Close Serial Monitor first. For uploads, keep external 5 V off/disconnected from ESP32 5Vin and the USB load circuit; computer USB powers the ESP32. The amplifier may use its separate supply with common ground.

From this firmware directory in PowerShell:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t uploadfs --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor --port COM14 --baud 115200
```

Use the default environment above; old historical diagnostic environments are not the integrated build. Firmware and filesystem were both uploaded for this change. Source backups are under `backups/before-rfid-roles-20261031-235707/`; a private NVS backup is in ignored `.pio/nvs-before-role-integration.bin`. Do not publish that binary or private credentials.

## Validation

PlatformIO firmware and LittleFS builds passed. Native authorization tests cover role separation, unknown/approved insertions, stale tokens, denial, fault override and timeouts. Native WAV parsing and conversion checks passed. Mock dashboard tests cover login expiry, live-role rendering, unavailable USB controls, sensor errors, volume and deliberate card management. Compiled registry stack-frame and audio ISR-placement checks passed. These software checks do not replace real card taps, listening tests or physical USB/routing validation.

Actual post-upload startup capture: `.pio/restored-rfid-roles-startup.log`. AP started, LittleFS mounted without formatting, two saved cards loaded with one active admin, RC522 SPI revision was 0xB2, and light settled at approximately 61 lux NORMAL. No reset occurred during the 25-second capture. MAX3421E returned revision 0x00/SPI unavailable, so real USB approval and employee-verification tests remain blocked. No physical card taps were captured. This computer could not reach 192.168.4.1 during the check, so real browser/login testing remains for a device connected to the ESP32 AP; mock page tests passed. No existing role data was changed by testing.

Changed integration files: `src/main.cpp`, `src/usb_inspector.cpp`, `include/usb_inspector.h`, `platformio.ini`, `data/index.html` and generated gzip/CSP, audio conversion/archive files, `scripts/prepare_audio.py`, `test/restored-roles-dashboard.cjs`, `test/registry-stack.py`, and this guide. Existing speaker implementation/settings were preserved.
