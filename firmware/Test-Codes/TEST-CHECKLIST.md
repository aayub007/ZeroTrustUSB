# ZeroTrustUSB component and integration test checklist

Prepared for the team repository on 2026-11-07. Build checks and physical tests
are separate. No firmware upload, new electrical measurement, or physical test
was performed while preparing this commit. Check boxes below require an actual
hardware observation and supporting log/photo; compilation does not check them.

## Build verification

All **11 environments passed** on 2026-11-07 using the installed PlatformIO
ESP32-S3 / Arduino-ESP32 2.0.17 toolchain. Total sweep: 6 minutes 40.852 seconds.
The dashboard environment is preserved and was not rebuilt in this sweep.

| Environment | Build | Duration |
|---|---|---|
| `tps2116` | PASS | 00:00:30.686 |
| `current_limit` | PASS | 00:00:25.761 |
| `ina219` | PASS | 00:00:32.336 |
| `veml7700` | PASS | 00:00:51.618 |
| `rfid` | PASS | 00:00:32.155 |
| `tft` | PASS | 00:00:35.795 |
| `max3421e` | PASS | 00:01:29.600 |
| `usb_switch` | PASS | 00:00:27.988 |
| `rgb_ring` | PASS | 00:00:31.383 |
| `speaker` | PASS | 00:00:29.805 |
| `power_chain` | PASS | 00:00:13.726 |

## Physical tests to record

| Environment | Procedure and acceptance evidence | Result |
|---|---|---|
| `tps2116` | Follow TPS README; test manual input selection and raw ST against the powered wiring. ST LOW can be normal for VIN2. Record measured VOUT and requested/read-back PR1. | Awaiting recorded verification |
| `current_limit` | Start logic-only with EN OFF; scan expected MCP4561 0x2F; then use staged powered `on`/`off` test. ACK/raw FLT do not verify protection. No pot/EEPROM writes. | Awaiting recorded verification |
| `ina219` | Check address/configuration and preset readback; then use known supply/load and compare VIN- bus/shunt/current/power. Disconnected terminals are communication-only. | Awaiting recorded verification |
| `veml7700` | Initialize gain 1x / integration 100ms, allow settling, send `start`, cover/uncover sensor and record lux/raw ALS changes. Missing samples must be invalid. | Awaiting recorded verification |
| `rfid` | Record version (working 0xB2 is accepted), UID/type; remove/re-present card; verify `stop` and `start`. No card writes or role assignments. | Awaiting recorded verification |
| `tft` | Observe red/green/blue/white/black, readable text, borders/corners; try `colors`, `text`, `rotate`. Correct reset/IM2 arrangement is required. | Awaiting recorded verification |
| `max3421e` | Empty socket: revision/OSCOK/host heartbeat. Insert known Kingston/Verbatim device: VID/PID, successful SET_CONFIGURATION, completed class/MSC setup, actually retrieved strings. Remove: removal event. | Awaiting recorded verification |
| `usb_switch` | Starts OE HIGH; exercise `off`, `host`, `pc`, `s` with staged wiring. GPIO readback alone cannot verify data routing or USB traffic. | Awaiting recorded verification |
| `rgb_ring` | Confirm external ring power before `power_on`; test low-brightness colors/chase, bounded white and responsive `off`; `power_off` before removing ring power. GPIO3 is a strapping pin; 3.3V data to 5V LEDs is not guaranteed. | Awaiting recorded verification |
| `speaker` | Silent startup; check actual 40kHz/8-bit carrier initialization; test quiet `beep`, `sequence`, manual `tone`/volume and responsive `stop`. Missing 33nF filter means complete schematic/audio quality remains unverified. | Awaiting recorded verification |
| `power_chain` | EN6 starts OFF; verify `on`/`off` with 1k load; `start` updates INA/light; scan RFID while TFT redraws and MAX enumerates/removes storage; try `usb_status`, `rfid_version`, `tft_redraw`, and `off` concurrently. Record responsiveness/errors. | Awaiting recorded verification |

- [ ] Record individual component results with hardware revision, wiring, log and observation.
- [ ] Confirm integrated TFT orientation, live/stale/error fields and historical RFID labels.
- [ ] Confirm USB service remains responsive during RFID polling/TFT updates.
- [ ] Confirm `off` remains responsive with peripherals missing or producing errors.
- [ ] Record USB attach/configured/class-ready/removal independently; do not infer success from revision alone.

## Current integration boundaries

- `power_chain` is a Serial-only component integration, not an authorization system.
- Limiter EN6 controls the resistor load after INA219, not FeatherWing USB-A power.
- FeatherWing USB power comes from external 5V before TPS. INA219 does not measure that USB device's current or VBUS.
- No potentiometer/EEPROM writes, current-limit/overload verification, automatic card/light power control, storage writes, filesystem mount, or computer passthrough.
- Raw ST/FLT while upstream power is absent are not valid health checks.
- The source filter selects only the chosen test. The default remains `tps2116`; explicitly select `power_chain` for integration.
- Existing dashboard, credentials, individual environments and recovery archives are preserved. Local recovery ZIPs are not needed to build and need not be published.

## Build, upload and capture

From `firmware/`, with other Serial Monitors closed:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e power_chain
& $pio run -e power_chain -t upload --upload-port COM14
& $pio device monitor -e power_chain --port COM14 --baud 115200
```

Replace `power_chain` with the selected individual environment as needed. No
filesystem upload is required for these tests. Keep external +5V off ESP32
5Vin while computer USB powers the ESP32. Use each component README's staged
power/wiring instructions. Press RESET after opening the monitor for startup.

Record failures as observations with exact command, state, raw measurements and
log. Do not lower thresholds or mark hardware passed solely to clear a checklist.
