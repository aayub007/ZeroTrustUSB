# ZeroTrustUSB firmware

The default firmware is now the isolated, serial-only TPS2116 test. Only one entry point is compiled per environment; no copying into `src/main.cpp` is needed.

| Environment | Sources | Use |
|---|---|---|
| `tps2116` (default) | `Test-Codes/TPS2116/main.cpp` | ESP32 Serial, PR1 GPIO21, ST GPIO47 only |
| `current_limit` | `Test-Codes/Current-Limit/main.cpp` | Serial + SDA4/SCL5 I2C address scan, EN6 and raw FLT7 only |
| `ina219` | `Test-Codes/INA219/main.cpp` | Serial + SDA4/SCL5 INA219 scan/read; reporting initially stopped; [instructions](Test-Codes/INA219/README.md) |
| `veml7700` | `Test-Codes/VEML7700/main.cpp` | Serial + SDA4/SCL5 lux/raw readings; reporting initially stopped; [instructions](Test-Codes/VEML7700/README.md) |
| `rfid` | `Test-Codes/RFID/main.cpp` | Serial + RC522 UID/type; MOSI16/SCK17/MISO18, SS8/RST9; [instructions](Test-Codes/RFID/README.md) |
| `tft` | `Test-Codes/TFT/main.cpp` | HX8357D colors/text; MOSI16/SCK17/MISO18, CS10/DC11, RST=-1; [instructions](Test-Codes/TFT/README.md) |
| `max3421e` | `Test-Codes/MAX3421E/main.cpp` | FeatherWing controller/enumeration; MOSI16/SCK17/MISO18, CS12/IRQ13/RST14; [instructions](Test-Codes/MAX3421E/README.md) |
| `usb_switch` | `Test-Codes/USB-Switch/main.cpp` | TS3USB30 control-only; OE41/S40, startup disabled; [instructions](Test-Codes/USB-Switch/README.md) |
| `rgb_ring` | `Test-Codes/RGB-Ring/main.cpp` | GPIO3, recorded 16 GRB pixels; low brightness, manual power confirmation; [instructions](Test-Codes/RGB-Ring/README.md) |
| `speaker` | `Test-Codes/Speaker/main.cpp` | PAM8302 GPIO15 only; silent startup, short manual tones; [instructions](Test-Codes/Speaker/README.md) |
| `power_chain` | `Test-Codes/Power-Chain/main.cpp` | TPS + Click + INA219 + VEML7700 + shared-SPI RFID/TFT/MAX3421E; manual small-load switching and USB discovery; [instructions](Test-Codes/Power-Chain/README.md) |
| `esp32-s3-devkitc-1` | `src/main.cpp`, `src/speaker_feedback.cpp`, `src/usb_inspector.cpp` | Retained Wi-Fi dashboard/application, explicitly selected |

The existing ESP32-S3 board/framework, serial speed, dashboard build flags, LittleFS and implicit board partition/memory/upload defaults are retained. There are no added flash/PSRAM/USB/upload overrides. The TPS environment has no dashboard/hardware libraries and excludes the project PWM-audio library. **The dashboard environment is the existing integrated application and initializes its peripherals; do not select it for isolated TPS testing.** The TPS image does not host Wi-Fi. Existing dashboard files remain on disk and on the device until explicitly replaced, but their server needs dashboard firmware running.

```text
firmware/
  platformio.ini
  README.md
  Test-Codes/
    README.md
    Current-Limit/
      main.cpp
      README.md
    INA219/
      main.cpp
      README.md
    TPS2116/
      main.cpp
      README.md
    RFID/
      main.cpp
      README.md
    TFT/
      main.cpp
      README.md
    MAX3421E/
      main.cpp
      README.md
    USB-Switch/
      main.cpp
      README.md
    RGB-Ring/
      main.cpp
      README.md
    Speaker/
      main.cpp
      README.md
    Power-Chain/
      main.cpp
      README.md
    VEML7700/
      main.cpp
      README.md
  src/                 retained dashboard/application backend
  include/             its referenced headers and private credentials
  data/                existing dashboard, CSP/gzip and audio assets
  lib/esp_pwm_audio/   retained audio driver, licence and provenance
  scripts/             dashboard compression, MAX driver patch, audio conversion
  test/                current dashboard/policy/audio checks
  audio-originals/     originals required to reproduce current audio assets
  docs/dashboard.md
  mechanical/          protected design files, untouched
  electronics/         protected design files, untouched
```

`.pio/` is regenerated build output; `.vscode/extensions.json` is retained. [Component test instructions](Test-Codes/README.md) include exact build/upload/monitor commands. [TPS wiring and staged measurements](Test-Codes/TPS2116/README.md) start with your current ESP32-USB-only setup. [Dashboard restoration](docs/dashboard.md) describes its separate build. Nothing is uploaded automatically by cleanup or verification.

Private credential values and dashboard HTML were preserved byte-for-byte. Never publish `include/secrets.h`. No storage formatting, NVS erasure or credential substitution was performed.

## Component test tracking

See [the test checklist](Test-Codes/TEST-CHECKLIST.md) for build results, staged physical tests, and limitations. Hardware tests are not automatically marked passed from compilation.

## Cleanup and recovery

Before deleting anything, a complete 8,355-file firmware snapshot was archived and every file hash plus ZIP CRC was verified:

`C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-firmware-backup-20261106T205508Z.zip`

The single external archive includes ignored/private files, old `.pio` artifacts, modified/untracked work, staged/unstaged Git patches, Git status and the repository README. **It contains private credentials; keep it private.** To recover a file, extract it from the archive's `firmware/` tree; `manifest.json` records its size and SHA-256. Extract into a separate recovery directory first instead of overwriting new work blindly.

Removed: the three obsolete diagnostic environments; old component demos/CircuitQuest; obsolete source wrappers and unused hardware headers; old in-project backup folders; generated build/library caches and accidental PowerShell cache; outdated dashboard mock/preview scripts; boilerplate and superseded component documentation; superseded audio originals/manifests. Current dashboard tests, current WAV originals, licences and required build scripts remain. Mechanical/electronics design work and the parent repository README were not cleaned or changed. Git staging was not reset or rewritten.

## Verification performed

- `tps2116` firmware build passed: one TPS project object, no application/peripheral library symbols and no dependencies. Startup code requests VIN2 / PR1 LOW; this has not been measured on hardware.
- The retained dashboard firmware and LittleFS builds passed. Both firmware outputs persist after the filesystem build, and the final PlatformIO source checksum is stable.
- The entire original dashboard environment configuration is unchanged. TPS and dashboard partition binaries match the pre-cleanup partition binary.
- Current mock dashboard regression, audio conversion/hash checks, compiled registry stack-frame checks and PWM ISR-placement checks passed. Generated gzip/CSP match the unchanged HTML.
- Hashes verified unchanged for private/example credentials, dashboard HTML/audio/application sources, all 679 mechanical files, all 15 electronics files, and the parent README. The external ZIP was fully CRC/hash verified before deletion.
- COM14 was detected as USB-Enhanced-SERIAL CH343. No firmware/filesystem upload, serial reset, physical switching test or voltage measurement was performed. No build blockers remain; the physical TPS test is still pending.
