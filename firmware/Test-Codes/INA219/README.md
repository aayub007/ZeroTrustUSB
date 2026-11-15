# Isolated INA219 test

Environment: `ina219`. Only this directory's `main.cpp` is selected; the retained application, TPS2116 and Current Limit tests are unchanged. Default environment remains `tps2116`. No Wi-Fi, other peripherals or power controls are initialized.

Connect INA219 logic VCC to ESP32 3V3, GND to common GND, SDA to GPIO4 and SCL to GPIO5. Keep other modules disconnected. Leave VIN+ and VIN- disconnected for this first communication check. I2C runs at 100 kHz.

The configured seven-bit address is `0x40` in `main.cpp`. On the standard Adafruit board, soldering A0 selects `0x41`, A1 selects `0x44`, and both select `0x45`; change the constant only to match actual jumpers. An address ACK alone does not establish device identity.

The test uses official Adafruit INA219 1.2.3 and explicitly selects `setCalibration_32V_2A()` for the standard **0.1 ohm shunt**. Configuration and calibration registers are read back (expected `0x399F` and `0x1000`). This is a library preset, not measured calibration or a declaration that an arbitrary board supports 32 V input. No limiter or EEPROM settings are written.

From the firmware directory in PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e ina219
& $pio run -e ina219 -t upload --upload-port COM14
& $pio device monitor -e ina219 --port COM14 --baud 115200
```

Close existing monitors before uploading. No filesystem upload is needed. Uploading replaces the running firmware but does not erase saved dashboard/role records or filesystem assets. Opening a monitor alone does not select/flash firmware. Press RESET after opening the monitor to see startup; Ctrl+C closes it.

Startup prints an I2C scan and initialization success/failure separately, then waits with periodic reporting **stopped**. Send one complete command line followed by Enter (LF, CR or CRLF accepted):

| Command | Action |
|---|---|
| `scan` | Scan nonreserved I2C addresses; report ACKs and bus errors |
| `read` | Print one set of bus voltage (V), shunt voltage (mV), current (mA) and power (mW); retry initialization if needed |
| `start` | Enable reports every second |
| `stop` | Stop periodic reports; does not power down the sensor |
| `h` | Help |

First confirm ACK at the configured address and successful library initialization/preset readback. Send `read`, then optionally `start` and `stop`. Floating/disconnected VIN terminals can produce arbitrary or near-zero values: **these readings do not validate voltage/current accuracy, output power or USB power**. Failed readings are reported as errors, never substituted with zero; periodic reports stop on read failure. Fix wiring and use `read` or `start` to retry. External supply/load testing is a later step; do not connect a supply during this communication-only check.

Sources: [Adafruit pinouts and address jumpers](https://learn.adafruit.com/adafruit-ina219-current-sensor-breakout/pinouts), [official library calibration and measurement implementation](https://github.com/adafruit/Adafruit_INA219/blob/master/Adafruit_INA219.cpp).
