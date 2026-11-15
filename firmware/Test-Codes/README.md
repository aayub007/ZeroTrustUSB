# Isolated component tests

For the current disconnected/damaged-MAX setup, use [Power Route Check](Power-Route-Check/README.md), environment **`power_route_check`**. It keeps OE41 HIGH and EN6 LOW, reports read-only limiter settings and downstream INA readings, and blocks `power_on` while the physical current-limit configuration is unknown. It does not start a MAX host or expose active PC/host routes.

Available tests: [TPS2116](TPS2116/README.md), environment `tps2116` (still the default), and [Current Limit 5 Click](Current-Limit/README.md), environment `current_limit`. The latter uses SDA4/SCL5, EN6 and FLT7; select/upload it explicitly. Each environment compiles only its own `main.cpp`.

The [INA219 test](INA219/README.md), environment `ina219`, uses SDA4/SCL5 and the official Adafruit library. It starts with periodic reports stopped and accepts complete-line `scan`, `read`, `start`, `stop`, and `h` commands. Select/upload it explicitly; it initializes no other hardware.

The [VEML7700 test](VEML7700/README.md), environment `veml7700`, uses SDA4/SCL5 at 100 kHz. It reports lux and raw ALS/white counts, starts with reporting stopped, and accepts complete-line `scan`, `read`, `start`, `stop`, and `h` commands. Select/upload it explicitly.

The [RFID test](RFID/README.md), environment `rfid`, uses MOSI16/SCK17/MISO18, SS8 and RST9. It automatically polls for UID/type and accepts complete-line `version`, `start`, `stop`, and `h` commands. Remove and retap a card after each completed read. Select/upload it explicitly.

The [TFT test](TFT/README.md), environment `tft`, uses MOSI16/SCK17/MISO18, CS10/DC11 and no reset GPIO on Adafruit #2050. It runs colors then text and accepts complete-line `colors`, `text`, `rotate`, and `h` commands. Check the board's physical IM2 SPI-mode setting before testing.

The [MAX3421E test](MAX3421E/README.md), environment `max3421e`, uses MOSI16/SCK17/MISO18, CS12/IRQ13/RST14. It reports controller startup, real USB enumeration/removal and five-second status heartbeats; commands are `status` and `h`. Start with the FeatherWing USB-A socket empty. It reuses the existing bounded MAX host initialization script.

The [USB switch test](USB-Switch/README.md), environment `usb_switch`, uses OE41/S40 and starts disabled. Complete-line commands are `off`, `host`, `pc`, `s`, and `h`. USB-C/data pins remain disconnected; GPIO readbacks do not prove USB routing.

The [RGB ring test](RGB-Ring/README.md), environment `rgb_ring`, uses GPIO3 through 330 ohms and the project's recorded 16 GRB/800kHz format. Output starts disarmed; confirm external ring power with `power_on` before colors. Commands include `red`, `green`, `blue`, `white` (2-second limit), `chase`, `off`, `h`, and `power_off` to release DIN before disconnecting supply. Read its GPIO3 strapping and logic-level notes.

The [speaker test](Speaker/README.md), environment `speaker`, drives only GPIO15 through the existing 1 kohm resistor to PAM8302 A+. Startup is silent. Complete-line commands are `beep`, `sequence`, `stop`, and `h`. The 33 nF input filter capacitor is absent; no clean/quiet physical audio or complete-circuit verification is claimed.

The [power-chain test](Power-Chain/README.md), environment `power_chain`, integrates TPS2116, Current Limit 5 Click, INA219, VEML7700, RFID, HX8357 TFT and MAX3421E: PR1=21 HIGH/VIN1, ST47, SDA4/SCL5, EN6/FLT7. Output starts OFF; commands are `on`, `off`, `status`, `start`, `stop`, `h`. `stop` stops reports only; `off` disables output. The load is 1 kohm after INA219 VIN-, and the current-limit setting is untouched/unverified. Added commands: `rfid_start`, `rfid_stop`, `rfid_version`, `tft_redraw`, and `usb_status`. RFID/TFT/MAX share one transaction-guarded SPI bus. FeatherWing USB-A power comes separately from external 5V before TPS; limiter OFF does not cut USB power and INA219 does not measure the USB device current.

See the [component build and hardware test checklist](TEST-CHECKLIST.md).

Start with `TPS2116/`. Future tests should each have one `Test-Codes/<component>/main.cpp` and a short README. Add a matching PlatformIO environment with an explicit source filter; do not copy tests over the retained dashboard's `src/main.cpp`.

Filters are relative to the normal `src/` directory: the TPS environment uses `-<*> +<../Test-Codes/TPS2116/main.cpp>`. This selects that single file directly and keeps generated `.pio/` files outside PlatformIO's source-directory checksum.

From the firmware directory, use the PlatformIO terminal:

```powershell
pio run -e tps2116
pio device list
pio run -e tps2116 -t upload --upload-port COM14
pio device monitor -e tps2116 --port COM14 --baud 115200
```

`COM14` is the previously used ESP32 programming port; substitute the actual port shown by `pio device list`. If `pio` is not on PATH, replace it with:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e tps2116
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e tps2116 -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor -e tps2116 --port COM14 --baud 115200
```

Close any existing Serial Monitor before uploading. Once the monitor opens, press RESET to see startup. Send `h` for help, `s` for status, `1` to request VIN1 or `2` to request VIN2. Newline/CRLF is accepted but not required. Ctrl+C closes the terminal monitor. The default environment is TPS, so VS Code's generic build/upload also selects this test; always check the selected environment before uploading.

Only this test entry point is compiled. No Wi-Fi/dashboard, I2C/SPI, display, RFID, sensor, audio, ring, limiter or USB-host initialization occurs. No TPS input supply is enabled by this code; all other module pins remain untouched. Keep the other modules disconnected.

The dashboard is selected separately as `esp32-s3-devkitc-1`; see [retained dashboard](../docs/dashboard.md). Uploading either firmware replaces the other running program. No upload was performed as part of cleanup.
