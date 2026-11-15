# Isolated VEML7700 test

Environment `veml7700` compiles only this directory's `main.cpp`. The dashboard, credentials, existing component environments and default `tps2116` selection are preserved. No Wi-Fi, other modules or power controls are initialized.

Connect VIN/VCC to ESP32 3V3, GND to GND, SDA to GPIO4 and SCL to GPIO5. Disconnect other modules. I2C runs at 100 kHz; expected seven-bit address is `0x10`. An address ACK is not device identification.

Official Adafruit VEML7700 Library **2.1.6** is pinned. Its current API was checked: `begin(&Wire)`, `setGain(VEML7700_GAIN_1)`, `setIntegrationTime(VEML7700_IT_100MS, false)`, `enable(true)` and `powerSaveEnable(false)`. Startup reports initialization and verifies settings readback: gain **1x**, integration **100 ms**, power saving off. A 200 ms settling period is scheduled before the first sample after initialization.

Adafruit's raw/lux getters do not expose transaction success. This test reads the ALS and white registers with explicit I2C error checks and computes linear lux from that same raw ALS sample using the library's formula: `0.0036 * (800 / integration_ms) * (2 / gain)`, or **0.0576 lux/count** for this configuration. This is normal linear lux, without auto-ranging/nonlinear correction or measured calibration. Saturation is reported; failed reads are never substituted with zero.

From the firmware directory in PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e veml7700
& $pio run -e veml7700 -t upload --upload-port COM14
& $pio device monitor -e veml7700 --port COM14 --baud 115200
```

Close existing monitors before upload. No filesystem upload is required. Upload replaces the running firmware; dashboard/role storage is not formatted or erased. Opening a monitor alone does not flash/select firmware. Press RESET after opening the monitor to see startup. Ctrl+C closes it.

Startup scans and initializes, with periodic reporting stopped. Send complete lines followed by Enter; CR, LF and CRLF are accepted:

| Command | Action |
|---|---|
| `scan` | Scan nonreserved I2C addresses and report ACKs/errors |
| `read` | One lux, raw ALS count and raw white count sample; retries initialization if needed |
| `start` | Retry initialization if needed and report once per second |
| `stop` | Cancel periodic/pending one-shot reports; sensor remains enabled |
| `h` | Help |

Check for an ACK at `0x10` and a separate initialization-success message. Send `read`, then `start`. Cover the sensor: lux/ALS should decrease. Uncover it or shine light on it: they should increase. Send `stop`. If missing or a read fails, the test reports the error and stops reporting; after correcting wiring/power, send `read` or `start` without reuploading. Hardware operation has not been verified by the firmware build.

Sources: [official Adafruit API header](https://github.com/adafruit/Adafruit_VEML7700/blob/master/Adafruit_VEML7700.h), [initialization and lux conversion implementation](https://github.com/adafruit/Adafruit_VEML7700/blob/master/Adafruit_VEML7700.cpp), [library version](https://github.com/adafruit/Adafruit_VEML7700/blob/master/library.properties).
