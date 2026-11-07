# Incremental RGB component test

Normal firmware now adds a 16-pixel GRB 800 kHz ring on GPIO42 at brightness
20/255. The speaker driver is excluded and GPIO16 stays LOW. The separate
speaker diagnostic remains saved, but is not built in the default environment.

Power off before wiring: ring V+ to separate regulated 5 V, GND to common ground,
DIN through 330 ohms to GPIO42, DOUT disconnected. Keep external positive 5 V
away from ESP32 5Vin while computer USB powers the ESP32. For reliable final
5 V ring wiring use a suitable 3.3-to-5 V data level shifter such as 74AHCT125;
direct 3.3 V data is a temporary test and may not meet the ring's input threshold.

Red means idle. A fresh RFID read starts yellow for 300 ms, then blue for an
enabled saved admin or green for an enabled saved employee for 2.5 seconds.
Unknown/disabled cards stay red. Held-card debounce uses the preserved RFID
polling. These colors indicate identification only, never USB approval. No
MAX3421E enumeration, USB routing or fault protection is enabled in this test.
The full authorization workflow remains preserved in the integrated backup.

Saved role records are loaded read-only from the existing ztusb-rfid namespace,
including the separate a/e blobs and legacy registry. Invalid or absent records
fail closed: no roles are recognized. There is no automatic enrollment or
provisioning, and NVS records are never modified. Storage buffers are static.

The dashboard reports live RGB color/reason and keeps role identification
separate from USB access. Physical illumination needs user confirmation.

Close Serial Monitor, then upload firmware and dashboard:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t uploadfs --upload-port COM14
```

Connect to the unchanged ESP32 AP and open http://192.168.4.1. Check red at idle,
yellow then the appropriate role color on a deliberate tap, return to red, and
no repeated event while holding the card. Unknown cards must never become roles.
