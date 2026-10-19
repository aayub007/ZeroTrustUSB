# Live RFID / RGB integration

Current ring wiring and colour rules: see [NeoPixel ring](neopixel-ring.md). It now uses GPIO42, and the old GPIO46/blink references below are historical.

Set RGB_LED_COUNT in src/main.cpp to the actual number of pixels. The current 16 is only a configurable placeholder. Pins and the GPIO46 demo blink are preserved.

The original dashboard layout has been restored: sidebar, summary cards, power chart, controls, activity log, decision history and administration tabs remain. Live RFID and RGB status are integrated into the existing authorization panel. Stop demo / live RFID & RGB in Controls stops the GPIO46 blink until reboot without hiding the dashboard. It preserves card recognition and pending USB approval; yellow remains while pending. Reset last scan is available in the RFID panel. Both write actions require firmware login.

The registry starts with 63 DE 5E F6 = admin-Aayush / Admin and 83 96 62 19 = Shreya / Employee. Authenticated browser admins can add, rename, enable/disable and remove cards in the original RFID cards tab. The registry holds up to 32 cards and is saved atomically as an NVS Preferences blob, independent of LittleFS. Saved changes survive normal reboots, firmware updates and filesystem uploads; a full flash erase clears NVS. Unregistered, removed and disabled complete UIDs are unrecognized on their next tap. Card roles do not authenticate browsers or approve USB devices. USB policy editing remains disabled.

The insertion switch (GPIO2 to GND when inserted) creates an awaiting_approval request after 40 ms debounce. This is a switch-derived request, not a detected or inspected USB device. Pending approval takes RGB priority (yellow). The separate card colour remains blue, green or red in /api/state. Neither card changes USB authorization or browser authentication. Releasing the switch clears the request; an authenticated admin can reject request metadata. USB approval, routing and power are unavailable.

No loop delay is used. RFID is polled every 120 ms using WUPA and selection, then halted. A held UID is not logged again until four consecutive absence polls (about 0.5 seconds) or a different UID. Keep one card in the field at a time. Last scan/result remains after card removal. An explicit admin reset clears only the visible result and preserves the held-card latch.

/api/state is public, read-only, no-store JSON. Browser polling is once per second after each completed request, with a 4 second timeout. /api/cards, /api/cards/add, /api/cards/update, /api/cards/remove, /api/card/reset and /api/usb/reject enforce firmware session/role checks. Dashboard login uses DASHBOARD_USERNAME and DASHBOARD_PASSWORD in include/secrets.h, an HttpOnly SameSite cookie, an eight-hour session and login rate limiting. Local HTTP is not TLS. Card UID recognition is not secure authentication. Logs are the latest 32 real firmware events, RAM only.

Existing platformio.ini already has Arduino, LittleFS, MFRC522, NeoPixel and the dashboard compression pre-script; no configuration changes are required. Keep include/secrets.h outside data/ and ignored by Git. It must define AP_SSID, AP_PASSWORD, DASHBOARD_USERNAME and DASHBOARD_PASSWORD. The AP password must be valid for WPA (8-63 characters). No credential values are embedded in HTML or exported state.

## Upload from PowerShell in the firmware directory

Close any serial monitor before uploading. Use your actual COM port in place of COM5:

```powershell
& "$env:USERPROFILE/.platformio/penv/Scripts/platformio.exe" device list
& "$env:USERPROFILE/.platformio/penv/Scripts/platformio.exe" run -e esp32-s3-devkitc-1 --target upload --upload-port COM5
& "$env:USERPROFILE/.platformio/penv/Scripts/platformio.exe" run -e esp32-s3-devkitc-1 --target uploadfs --upload-port COM5
& "$env:USERPROFILE/.platformio/penv/Scripts/platformio.exe" device monitor --port COM5 --baud 115200
```

Restart the board after both uploads. Connect directly to AP_SSID using AP_PASSWORD, remain connected despite the no-internet message, and open http://192.168.4.1. Sign in only for administration. No external server is used at runtime.

## Hardware checklist

- With switch released, tap admin: full UID 63 DE 5E F6, admin-Aayush, Admin, admin recognized, blue ring. A second unsigned browser must remain unsigned.
- Remove for at least 0.5 seconds, tap employee: full UID 83 96 62 19, Shreya, Employee, employee recognized, green ring. No USB approval occurs.
- Tap another card: actual full UID, Unrecognized, access denied, red ring. Check a longer UID or matching prefix is not accepted.
- Hold each card on reader for several seconds: only one RFID event, unchanged scan count/time. Remove card: last result persists. Retap after removal: one new event.
- Activate insertion switch: awaiting approval, new request ID, yellow ring. Tap employee, admin and unknown individually: RFID results update while USB request stays pending and ring yellow.
- Release switch: request clears and ring returns to retained card colour. Reactivate: new request ID. Sign in and reject: request denied, no routing or power command.
- Open two browsers: scan changes, RGB and logs update automatically. Stop Wi-Fi: stale state message appears and write controls disable. Reconnect: live state resumes.
- Incorrect login fails. Unsigned reset/reject calls return 401; unsupported approve/route/power calls return 404; unauthenticated card mutations return 401. Admin scan does not bypass these checks.
- Signed-in reset clears last scan. If card is still held, it is not immediately scanned again. If request is pending, yellow remains.
- USB descriptors and sensor readings remain Not integrated; no scripted RFID events appear while idle.

## Validation

Firmware build and LittleFS image build succeeded. Run node test/dashboard-live.cjs for mocked frontend polling/authentication/state tests. Hardware checks must be performed on the connected reader and ring; those were not verified by the build or mock test. The restored dashboard also passes test/dashboard-login.cjs and test/dashboard-browser.cjs, including mocked live RFID/RGB updates and desktop/mobile layout checks.

## Card management checks

- Upload BOTH firmware and filesystem; log in using dashboard admin credentials. Add, Rename, Enable/Disable and Remove should be available when the live registry is loaded.
- Scan an unknown card, copy the full UID into the existing card form, enter a name, select Admin or Employee and add it. Remove and retap: expect blue for Admin or green for Employee, unless approval is pending (yellow).
- Add the same UID using different separators: expect duplicate rejection and no extra record. Invalid UID lengths or names must be rejected.
- Rename or disable the card, remove and retap; the saved name should change or access should be denied. Remove it, retap: access denied. The prior scan remains historical until retap/reset.
- Restart the ESP32: saved additions/removals must survive. Open another signed-in browser: registry changes refresh automatically. Empty registries must remain empty after reboot.
- A browser without firmware login cannot mutate the registry. Removing the RFID admin card does not remove the independent dashboard credential login.
- Storage errors must report failure without applying unsaved mutations. Physical persistence/recognition checks require the real board.
