# ZeroTrustUSB product dashboard

Two areas: **Overview** for a few live statuses and separate voltage/current charts; **Admin Console** for enrolled cards, saved USB policy and recent activity. Responsive vanilla HTML/CSS/JavaScript, served by the existing ESP32 HTTP stack. No cloud service, npm packages or chart CDN is needed.

**USB inspection unavailable — module damaged; replacement pending.** The new `iot_dashboard` firmware never starts the MAX host and rejects routing requests, including Serial route commands. Saved policy is never presented as a live inspection or an enforced access decision.

## Run on the ESP32

From the firmware directory in PowerShell:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e iot_dashboard
# Close any Serial Monitor before this upload:
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e iot_dashboard -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor -e iot_dashboard --port COM14 --baud 115200
```

The page is compressed and embedded in this firmware. **No filesystem upload, storage formatting or partition change is needed.** Existing LittleFS dashboard/audio contents remain intact. The default environment is still `tps2116`; select `iot_dashboard` explicitly. The retained `esp32-s3-devkitc-1` dashboard environment uses legacy wiring; do not substitute it for `iot_dashboard` on the current integrated pin map.

Join the existing access point and open **http://192.168.4.1**. Wi-Fi and dashboard login values remain in the existing private `include/secrets.h` (`AP_SSID`, `AP_PASSWORD`, `DASHBOARD_USERNAME`, `DASHBOARD_PASSWORD`). No credentials were replaced or copied into browser assets. If configuring another checkout, use the existing `include/secrets.example.h`. Do not commit `secrets.h` or firmware binaries containing credentials.

This implementation was built, **not uploaded or physically tested** during this change. The commands above install it. Keep the damaged MAX disconnected. Do not connect external 5 V to ESP32 5Vin while computer USB powers the ESP32. The user-confirmed dashboard ring DIN is **GPIO48** (updated from the earlier GPIO3 test); GPIO6 remains the limiter EN.

## Optional desktop viewer

Node 22 is already available in this workspace. No install step is required:

```powershell
$env:CONTROLLER_URL = "http://192.168.4.1"
node dashboard/serve.cjs
```

Open **http://127.0.0.1:8787** while connected to the controller's Wi-Fi and running `iot_dashboard`. This is a same-origin proxy to the same firmware API, not another authorization database. Login still uses the controller's credentials. If no controller URL is supplied, it honestly reports offline; it supplies no sample data. Set `HOST`/`PORT` if needed (defaults `127.0.0.1`/`8787`).

Alternatively, copy `dashboard/.env.example` to `dashboard/.env`, edit connection settings, then run:

```powershell
node --env-file=dashboard/.env dashboard/serve.cjs
```

## Hardware and preserved behavior

The new environment extends the current `power_chain` entry point with an opt-in compile flag. The default individual tests, original dashboard source/data, credentials, power-chain source revision, SPI middleware and voltage policy are preserved. The local pre-change archive is `.pio/before-iot-dashboard.zip`.

| Hardware | Pins / configuration |
| --- | --- |
| Shared I²C | SDA4, SCL5, 100 kHz |
| INA219 / MCP4561 / VEML7700 | 0x40 / 0x2F / 0x10 |
| Limiter / TPS | EN6, FLT7 / PR1=21, ST47 |
| USB switch | OE41, SELECT40; OE held HIGH |
| Shared SPI | MOSI16, SCK17, MISO18; initialized once |
| RFID | CS8, RST9, 1 MHz transactions, removal required for another tap |
| TFT | CS10, DC11, reset -1, existing rotation3/4 MHz and SPI mutex |
| MAX | CS12, IRQ13, RST14 retained; host startup disabled |
| RGB ring | User-confirmed GPIO48; 16 GRB pixels, 800 kHz, brightness26/255. Historical individual test remains unchanged. |
| Speaker | GPIO15; verified 40 kHz / 8-bit driver, starts silent; volume/beep/stop controls |

The network worker owns HTTP/authentication/NVS. The main loop remains the sole I²C/control owner. Bounded queues exchange timestamped telemetry, card presentations and commands; network waits never hold the SPI mutex. RFID/TFT retain their existing worker tasks and transaction hooks. A card presentation cannot become a browser login or change power.

INA219 uses the existing 32 V/2 A calibration for a 0.1 Ω shunt (`CAL=0x1000`), bus ADC16x configuration and validated register pipeline. There is no offset, clamping, new current-limit setting, pot write or EEPROM write. The existing **4.75–5.25 V** route limits and freshness policy are unchanged. No physical protection performance is claimed.

The INA219 measures **VIN− after the limiter**, presently the resistor/switch branch. It does not measure source voltage or a separately powered MAX/flash drive. Zero volts with the branch off can be a real reading; failed/disconnected/stale sensor data is `null` and creates chart gaps.

Authenticated **Turn 5 V on / off** controls are now available for the monitored resistor/switch branch. Startup remains OFF and USB data remains disabled throughout. ON rechecks MCP address acknowledgement, INA initialization and PR1 readback using the existing enable path. It then reports Starting until 10 fresh samples qualify within 4.75-5.25 V. A maximum 1.5-second qualification window preserves raw low startup readings without pretending that power is already qualified. A stale/invalid read after a 200 ms initial acquisition allowance, an I2C failure, active FLT LOW, EN mismatch, startup overvoltage, qualification timeout or sustained out-of-range qualified voltage shuts the output down (OE HIGH before EN LOW). Existing 150 ms stale detection is retained; no thresholds were relaxed. Faults never automatically re-enable the output. OFF cancels older queued ON requests. These are software checks with finite polling/I2C latency, not bench verification of the limiter or physical isolation. The potentiometer/EEPROM settings are unchanged and unverified. ST remains raw source-selection telemetry; an unpowered FLT is not used as a health check.

An output that is off may correctly measure approximately 0 V. The UI distinguishes a live zero from a waiting/stale/missing INA reading. ON requires working sensor communication; it is not a bypass for a missing INA219. Use the actual shared SDA4/SCL5 bus, 3V3/common GND, INA address 0x40, and the existing VIN+ / VIN- monitored branch wiring. No physical measurement result is claimed for this change.

The ring starts with DIN high impedance and state **Unknown**. Indicator ON requires explicit confirmation that external ring 5 V/common GND are present, then queues a low-brightness blue frame on GPIO48. OFF sends an off frame only after power confirmation. **Release indicator data pin** before removing its supply. The existing 3.3 V data/5 V ring arrangement is not a guaranteed logic-level match. No level-shifter/filter or wiring change was invented. Speaker and individual RGB tests remain available separately. The dashboard now initializes the verified speaker tone driver on GPIO15, with initial volume 25%, no automatic sound, capped modulation and a nonblocking 150 ms test beep. It does not load WAV files or the legacy GPIO16 voice driver.

## RFID administration

Card taps also update the physical GPIO48 ring automatically: active Admin = blue, active Employee = green, unknown or disabled card = red. The latest fresh tap is sent to the main loop through a bounded mailbox; the network worker never drives NeoPixel hardware. This is recognition feedback only and cannot enable power or authorize USB. Keep the ring's external supply/common ground connected. **Release indicator data pin** pauses automatic colour output until a manual Indicator On/Apply Colour action confirms power again. The ring stays high impedance at boot until a card tap or manual light command.

Saved NVS role records (`ztusb-rfid`) retain their exact binary layouts, legacy migration and double-buffered role blobs. If saved mappings identify Aayush/Admin and Shreya/Employee, those are displayed; **no UID or name-to-card mapping is invented**.

1. Sign in with the existing administrator username/password. An Employee RFID card does not grant administrator API access.
2. Present the card to enroll, then choose **Use last scanned card** in Admin Console. This only copies its actual UID into the draft.
3. Enter its owner's name and select Admin or Employee. Choose **Add card** explicitly.
4. Remove and tap an existing active admin card within 60 seconds to commit the staged change. Edit, disable and remove use the same confirmation. The last active administrator cannot be removed.
5. If there is no active saved admin, open **Explicit first-admin setup**, enter/copy the intended real card's UID/name, arm setup, then remove and retap that exact card within 60 seconds. The authenticated dashboard session is required; a random first scan never enrolls anyone.

Unknown cards stay Unknown. Most recent user is historical recognition, not current authentication or USB access. Ordinary lists mask UIDs; full values are available only in authenticated management drafts/API responses. The bounded activity list records actual management and recognition events. It uses controller uptime translated to browser-local time; no hardware RTC/NTP timestamp is claimed. Dropped card/log-event counts are exposed.

Saved USB records are loaded separately from `ztusb-usb`, including enabled/disabled policy. Admins can enable/disable existing records without claiming hardware enforcement. New-device discovery and live approve/reject actions are unavailable. No storage is formatted or silently seeded. Descriptor fingerprints/VID/PID/serial strings are copyable, not cryptographic proof.

## Integration contract and validation

`/api/login`, `/api/session`, `/api/logout` reuse the existing random HttpOnly/SameSite cookie and credential checks. All state, card, policy and control endpoints enforce backend administrator authorization and origin/custom-header checks. Requests cannot assign themselves an admin role. Card edits additionally need fresh RFID confirmation. Sessions expire after eight hours; login failures are rate-limited. The existing project has administrator browser accounts only; Employee is a saved RFID role, not an invented employee web password.

`GET /api/state` supplies timestamped real samples and acknowledgement IDs. `POST /api/control` accepts `indicator_on`, `indicator_off`, `indicator_release`, `power_on`, `power_off`, and the documented display/audio controls with the current `bootId`; indicator ON also needs `powerConfirmed=true`. IDs are acknowledged only after the main loop handles the command. Commands expire after two seconds in the queue; the page reports a five-second acknowledgement timeout. OFF is prioritized. Requests never enable a USB data route or approve a USB device. The 5 V control affects the monitored branch only.

The page polls about once per second with request timeouts. It marks disconnected telemetry offline after four seconds, disables controls and labels retained values last known. Firmware INA freshness remains 150 ms; lux expires after three seconds. Charts retain at most 901 observations/15 minutes in browser memory, preserve gaps and reset on controller reboot/sign-out. A long sampling gap also starts a new line segment. No history is silently replaced with a simulator.

```powershell
node --check dashboard/app.js
node test/iot-contracts.cjs
node test/iot-proxy.cjs
node test/iot-dashboard.cjs
```

The browser test uses the **actual compressed production page and CSP** in headless Chrome with explicit local test fixtures. It checks online/offline/stale/error rendering, acknowledgement success/rejection/timeout, session expiry, Employee console denial, masked cards, staged enrollment, graph units/null gaps/bounds and desktop/mobile overflow. Screenshots in `.pio/iot-browser/` are visibly marked **BROWSER TEST · FIXTURE DATA**. These are software tests, not ESP32 HTTP or electrical tests. The contract check audits backend guards and pin/safety integration; it does not claim runtime hardware authentication was exercised.

Both `iot_dashboard` and preserved `power_chain` builds pass. The original `data/index.html` and `src/main.cpp` are unchanged by this work. See [VALIDATION.md](VALIDATION.md) for evidence and remaining physical checks.

## TFT, RGB colour and speaker controls

Open **Admin Console ? Display, colour & sound** after signing in:

- **TFT content**: choose live status, a custom message (up to 78 printable English characters), or blank. Update display submits a main-loop command and uses the existing SPI-protected TFT worker. Custom messages are explicitly labelled as messages, with USB unavailable retained; blank clears text only, not the unwired backlight power.
- **RGB colour**: select a colour and Apply ring colour; confirm the ring's separate 5 V/common ground. The acknowledged RGB value is shown separately from the draft picker. Black sends an off frame. No physical colour-feedback sensor is present.
- **Speaker**: select 0/25/50/75/100% and Set volume. The conservative 8-bit modulation has five coarse levels, not a calibrated sound-pressure percentage. Test beep plays once for 150 ms; Stop sound is prioritized and cancels older queued beeps. Startup and volume-only changes are silent. GPIO15 uses the verified individual test's 40 kHz/8-bit carrier and timer-task sine generation. No WAV/filesystem playback is enabled. The missing 33 nF reconstruction capacitor can still affect sound quality.

All commands use the existing authenticated `/api/control` endpoint, current boot ID, input validation and matching main-loop acknowledgement. `display_set` takes `mode`/`message`; `indicator_color` takes `colour=#RRGGBB` and `powerConfirmed=true`; `speaker_volume` takes `volume=0..100`; `speaker_beep` and `speaker_stop` are bounded-playback controls. The individual tests, credentials and USB-unavailable interlock are unchanged. No firmware upload or physical output verification was performed for this extension; rebuild/upload `iot_dashboard` with the commands above.
