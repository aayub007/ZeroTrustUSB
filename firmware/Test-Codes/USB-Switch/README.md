# Isolated Adafruit #5871 TS3USB30 control test

PlatformIO environment **`usb_switch`** compiles only `Test-Codes/USB-Switch/main.cpp`. The existing dashboard, credentials and component tests are preserved. Default remains `tps2116`. Board, memory, USB, upload and serial settings are unchanged. No Wi-Fi, USB host/device, I2C/SPI, filesystem or other module is initialized.

## Wiring and truth table

- Board **5V** to external regulated **5 V**; the Adafruit breakout has its own 3.3 V regulator. The bare TI chip is not supplied directly with 5 V.
- Board **GND** to common external-supply/ESP32 GND.
- **OE** to **GPIO41**, with the specified external **10 kohm pull-up to ESP32 3V3**.
- **S** to **GPIO40**.
- USB-C and all data pins remain disconnected for this test; all other modules disconnected.

Verified against TI TS3USB30 datasheet section 8.4, Table 1, and Adafruit's PORT1/PORT2 mapping:

| OE | S | Data-path request |
|---|---|---|
| HIGH | Either | Both disconnected / high impedance |
| LOW | LOW | Common D+/D- to PORT1 |
| LOW | HIGH | Common D+/D- to PORT2 |

The pull-up references ESP32 3V3, so it biases OE high while that rail is powered. It is not proof of the OE level if the ESP32's 3V3 rail is absent. Firmware establishes OE HIGH before initializing S or Serial, then sets S LOW. No automatic path cycling occurs. This board switches **data only**, not USB 5V power.

## Commands and sequencing

Enter complete command lines followed by Enter (LF, CR or CRLF accepted):

| Command | Action |
|---|---|
| `off` | OE HIGH, then S LOW; both data paths requested disconnected |
| `host` | OE HIGH first, S LOW, then OE LOW: PORT1 |
| `pc` | OE HIGH first, S HIGH, then OE LOW: PORT2 |
| `s` | Print requested state, expected levels and actual OE41/S40 GPIO readbacks |
| `h` | Help |

All state changes go through the disabled state. Two short 10-microsecond sequencing gaps allow GPIO settling; these are not a USB detach duration or a guarantee of re-enumeration. If the OE HIGH or S readback differs before enabling, the test skips the enable step and reports the mismatch. Invalid/overlong commands do not change the state.

**GPIO readback does not prove internal switch operation, data continuity, physical isolation or successful USB traffic.** The test has no feedback from the TS3USB30 data channels. With all USB data pins disconnected it can check only the requested control levels; `host` and `pc` do not initialize hosts or prove computer access.

## Build/upload/monitor

From the firmware directory in PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e usb_switch
& $pio run -e usb_switch -t upload --upload-port COM14
& $pio device monitor -e usb_switch --port COM14 --baud 115200
```

Close existing monitors before uploading. No filesystem upload is needed. Upload replaces the running firmware without formatting/erasing dashboard storage. Press RESET after opening the monitor to see startup. Ctrl+C closes the monitor. Opening Serial Monitor alone does not select/upload this firmware.

First confirm startup requests OFF with OE41 HIGH and S40 LOW. Send `s`, `host`, `s`, `pc`, `s`, then `off`. Expected final state: OE41 HIGH, S40 LOW. Keep USB-C/data pins disconnected during this control-only test. No physical USB traffic test has been performed or claimed.

Sources: [TI TS3USB30 datasheet, Table 1](https://www.ti.com/lit/ds/symlink/ts3usb30.pdf), [Adafruit #5871 description, port mapping and onboard regulator](https://www.adafruit.com/product/5871).
