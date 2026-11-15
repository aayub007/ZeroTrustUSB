# Current Limit 5 Click: isolated logic/I2C test

Hardware: **MikroE MIKROE-4999**, official schematic **v101**. Select PlatformIO environment **`current_limit`** explicitly; the default remains the unchanged `tps2116` environment. Its single entry point is `Test-Codes/Current-Limit/main.cpp`. The dashboard and TPS sources/configuration are preserved and excluded from this test.

## Verified schematic and datasheet details

- U1 is **MIC2099-1YMT-TR**, not the active-low `-2` variant. GPIO6 LOW disables it; HIGH requests enable. The schematic routes EN to mikroBUS CS and includes **R2=10 kΩ from EN to GND**. Firmware establishes LOW before Serial or I2C initialization. This does not promise GPIO drive before firmware starts.
- MIC2099 FAULT is **active-low, open-drain**, reporting current limiting or thermal shutdown when the switch is powered and operating. The board routes it to mikroBUS INT. **R3=10 kΩ pulls FLT to VCC**; R4=10 kΩ is in the fault-LED branch. GPIO7 uses **INPUT**, with no additional internal pull-up and no output drive.
- U2 is **MCP4561T-502E/MF**. The v101 schematic ties **A0 directly to VCC**. Microchip DS22107B Table 6-2 gives MCP45X1 address `010111` followed by A0: **seven-bit `0x2F`** with this wiring. `0x5E/0x5F` are the shifted write/read address bytes, not addresses to pass to Arduino Wire. A0 is latched at power-on/brownout. A modified A0-low board could instead respond at `0x2E`; this test reports every scanned acknowledgement without changing any address/configuration.
- R5/R6 provide **10 kΩ SDA/SCL pull-ups to VCC**. With **VCC SEL=3V3**, the logic/pull-up rail is 3.3 V. **VIN SEL=EXT** routes VEXT to the MIC2099 input separately from the MCP4561 logic supply. ESP32 USB/3.3 V logic power does not establish a powered VEXT output path.

Primary references, visually checked for A0 and pull-up routing:

1. [Official MIKROE-4999 v101 schematic](https://download.mikroe.com/documents/add-on-boards/click/Current_Limit_5_click/Current_Limit_5_click_v101_Schematic.PDF).
2. [Microchip MIC2095/2097/2098/2099 datasheet](https://ww1.microchip.com/downloads/en/DeviceDoc/mic2095.pdf), ordering table and pin descriptions, pages 2–4; Enable/Fault sections, page 17.
3. [Microchip MCP454X/456X/464X/466X DS22107B](https://ww1.microchip.com/downloads/en/DeviceDoc/22107B.pdf), section 6.1.3 and Table 6-2, pages 47 and 50.
4. [MikroE product pinout/jumpers](https://www.mikroe.com/current-limit-5-click).

### Power-sequencing caveat from those documents

The MIC2099 datasheet limits **EN and FLT voltages to VIN**, and says the FLT pull-up supply must be no higher than VIN. The Click schematic pulls FLT to logic VCC even when VIN SEL selects EXT. Consequently, **VCC on with VEXT disconnected is not a documented fully rated MIC2099 operating condition**; raw FLT can be affected by the unpowered device and must not be used as a health check. The onboard pull-up remains present even if GPIO7 is disconnected; firmware cannot remove it. Confirm this independent-rail power sequence with MikroE before treating a prolonged logic-only power state as manufacturer-qualified.

Keep **EN LOW** for the present I2C-only investigation. **Do not send `on` with VEXT unpowered**: that would additionally drive EN to 3.3 V without an established VIN supply. The implemented `on` command is for the later powered test, with the external voltage verified to satisfy the control-pin limits. The program has no voltage input and cannot verify supply presence or enforce that requirement. It does not silently change your jumpers or configure the pot to work around power issues.

## Wiring for this test only

| Click signal | ESP32-S3 |
|---|---|
| SDA | GPIO4 |
| SCL | GPIO5 |
| EN / CS | GPIO6 |
| FLT / INT | GPIO7, input only |
| 3V3 logic | ESP32 3V3 |
| GND | Common GND |
| VCC SEL | 3V3 |
| VIN SEL | EXT |
| VEXT / VOUT | Disconnected for the current stage |

Other modules stay disconnected. These test pins differ from the retained integrated dashboard firmware; do not run that environment with this test wiring. No Wi-Fi, dashboard, TPS, SPI, other sensors, LEDs, audio or USB host are initialized.

## Build, upload and monitor

From the firmware directory in PowerShell, close an existing Serial Monitor before uploading:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e current_limit
& $pio run -e current_limit -t upload --upload-port COM14
& $pio device monitor -e current_limit --port COM14 --baud 115200
```

Upload and Monitor are separate commands. Opening a monitor with `-e current_limit` does not flash that test over the program already running on the ESP32. Press RESET after the monitor opens to see the initial scan. No filesystem upload is required. This change was built only; it was not uploaded automatically.

## Commands

Send **one command per line and press Enter** (CR, LF or CRLF accepted; uppercase also accepted):

| Command | Action |
|---|---|
| `scan` | Scan nonreserved seven-bit addresses 0x08–0x77 at 100 kHz; preserve EN request |
| `on` | Explicitly request EN HIGH; reserved for the later correctly powered VEXT test |
| `off` | Request EN LOW |
| `s` | Print requested state, actual EN digital readback and raw FLT |
| `h` | Help and test limitations |

Startup is **requested OFF / EN GPIO6 LOW**, followed by help/status and one scan. Nothing cycles automatically. Scans send only START/address/STOP with no register payload. No pot-driver initialization, register read/write commands, potentiometer writes, EEPROM operations or current-limit changes are implemented. Timeout/bus errors are reported separately from normal address NACK; a bus error aborts the scan instead of declaring untested addresses absent.

## Build verification performed

`pio run -e current_limit` passed with Arduino-ESP32 2.0.17; Wire was the only dependency. The built image uses 19,224 bytes RAM and 293,949 bytes flash. Inspection confirmed one project object (`Test-Codes/Current-Limit/main.cpp.o`) and no dashboard/Wi-Fi/SPI/audio/Adafruit application symbols. Hash/config checks confirmed the retained dashboard, private credentials, TPS source/README and every previous PlatformIO section are unchanged. No hardware upload, serial session, device ACK, voltage measurement or protection test was performed.

## First logic-only I2C check

1. With power off, verify the exact logic wiring/jumpers above, common GND and disconnected VEXT/VOUT. Read the independent-rail caveat above; this diagnostic does not certify that power sequence. Keep the other modules disconnected.
2. For the current logic-only observation, use only ESP32 programming USB and the module's 3.3 V logic connection; leave EN requested OFF. Upload explicitly using the commands above, open Serial Monitor at 115200, and press RESET. Check the banner says **Current Limit 5 Click ONLY**, not the TPS or dashboard banner.
3. Expect an initial scan. A line **ACK at 0x2F (expected MCP4561 address)** means that address acknowledged. It is consistent with the official schematic, **not confirmed chip identity, output switching or functional current-limit protection**. Record all responding addresses and any I2C errors. No physical detection result is claimed before you run it.
4. Send `scan`, `s`, then `off`, each followed by Enter. EN should read LOW; report a readback mismatch if printed. Treat FLT as a raw pin only, regardless of whether HIGH or LOW. Do not send `on` in this unpowered-VEXT stage.
5. If 0x2F does not acknowledge, remove power before checking 3.3 V/GND, SDA4/SCL5 and VCC SEL. Do not guess a new current-limit setting or write EEPROM to obtain an ACK. Firmware does not measure VEXT, VOUT, voltage or current. We will use a multimeter for voltage and connect VEXT for a separate later output-switching test.
