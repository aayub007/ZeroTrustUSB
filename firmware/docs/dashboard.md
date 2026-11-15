# Retained dashboard

For the new simplified product dashboard using the **latest integrated pin map**, use the `iot_dashboard` environment and [dashboard/README.md](../dashboard/README.md). It provides Overview/Admin Console, real after-limiter charts, and explicitly unavailable damaged-MAX status. The legacy environment described below is preserved and uses older wiring. Do not substitute it on the current integrated setup.

`src/main.cpp`, `src/speaker_feedback.cpp`, `src/usb_inspector.cpp`, their referenced headers, vendored PWM driver and required libraries are retained to preserve the existing dashboard's authentication, saved-role management, live hardware and audio functionality. The existing HTML/design and credentials are unchanged. They are excluded from the default isolated TPS build.

**Do not run this environment with the TPS-only wiring.** It is the existing integrated application and initializes Wi-Fi, sensors, RFID, display, ring and USB host. Select it explicitly only when returning to the integrated setup:

```powershell
pio run -e esp32-s3-devkitc-1
pio run -e esp32-s3-devkitc-1 -t buildfs
pio run -e esp32-s3-devkitc-1 -t uploadfs --upload-port COM14
pio run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
pio device monitor -e esp32-s3-devkitc-1 --port COM14 --baud 115200
```

Connect to the existing ESP32 access point and visit **http://192.168.4.1** with existing login credentials. Values remain in private `include/secrets.h`; they are never copied into `data/`. TPS firmware does not run this server. Uploading TPS firmware does not itself erase saved NVS roles or the LittleFS dashboard; returning to dashboard firmware restores its server. No formatting or erasure is included in cleanup.

The existing LittleFS and board partition configuration is retained. `scripts/compress_dashboard.py` regenerates `data/index.html.gz` and matching `data/dashboard.csp` from the HTML when this environment builds. Keep those generated files together in a filesystem image. The three WAV files remain required by physical speaker controls. Their current source WAVs and `scripts/prepare_audio.py` remain for reproducible conversions. `scripts/bounded_max3421.py` is required by the retained MAX host startup implementation.

`node test/restored-roles-dashboard.cjs` checks the current page's login/session behaviour, role rendering, management, tamper, INA219 communication-only fields and ring status using explicit test fixtures. Old tests and preview code targeting a different dashboard API were removed. These mocks do not verify physical hardware or a browser's actual network connection. Native policy/WAV tests, audio ISR placement and registry stack checks are retained; see `test/README.md`.

Computer passthrough/power cutoff and TPS switching are not established by dashboard colours or software authorization. The isolated TPS test uses only the latest GPIO21/47 wiring and never starts this application.
