# Isolated MFRC522 / RC522 RFID test

Environment `rfid` compiles only `Test-Codes/RFID/main.cpp`. The dashboard, credentials, saved role records and existing component tests remain unchanged. Default environment remains `tps2116`; select `rfid` explicitly. No Wi-Fi, dashboard, I2C or other module initialization occurs.

| RC522 pin | ESP32 |
|---|---|
| 3.3V | 3V3 |
| GND | GND |
| MOSI | GPIO16 |
| SCK | GPIO17 |
| MISO | GPIO18 |
| SDA / SS | GPIO8 |
| RST | GPIO9 |
| IRQ | Unconnected |

Disconnect all other modules. SDA on this reader is **SPI chip-select**, not I2C SDA. SPI is initialized explicitly with `SPI.begin(17, 18, 16, 8)`. MFRC522 1.4.12 is pinned; this environment selects 1 MHz SPI, MSB-first, mode 0. The library handles SPI transactions and chip select.

The verified library APIs used are `PCD_Init`, `PCD_ReadRegister(VersionReg)`, `PICC_IsNewCardPresent`, `PICC_ReadCardSerial`, `PICC_GetType`, `PICC_GetTypeName`, `PICC_HaltA` and `PCD_StopCrypto1`. Startup prints wiring and raw hexadecimal reader version. `0x00`/`0xFF` are reported as communication/power problems. Other unknown versions are labelled unknown without declaring the module defective; card polling is still attempted for those versions. A version response alone does not verify RF performance or chip authenticity.

From the firmware directory, use PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e rfid
& $pio run -e rfid -t upload --upload-port COM14
& $pio device monitor -e rfid --port COM14 --baud 115200
```

Close existing monitors before upload. No filesystem upload is needed. Upload replaces the running firmware, without formatting/erasing dashboard storage. Press RESET after opening the monitor to capture startup; Ctrl+C closes it. Opening a monitor alone does not select or upload a firmware environment.

Polling is requested automatically at startup. Present one supported **13.56 MHz ISO/IEC 14443A** card near the reader. The test prints its hexadecimal UID, UID length, SAK and library-reported PICC/card type. No sector authentication, memory reads/dumps, card writes, erasure, enrollment or access-permission changes are performed. UID/type detection is not authentication; UIDs can be copied. Other tag protocols/frequencies are not supported by this test.

After every successful selection/read, the test calls `PICC_HaltA()` and `PCD_StopCrypto1()`. Normal new-card polling uses REQA and ignores halted cards: **remove the card fully from the RF field, then present it again** for a fresh read. The test does not repeatedly wake a held card. If RF contact is unstable or the card loses power, it can appear again; this is not an authorization/event-debounce system. Present cards individually.

Complete-line commands (press Enter; LF/CR/CRLF accepted):

| Command | Action |
|---|---|
| `version` | Print raw version and interpretation again |
| `start` | Resume polling; retry reader initialization if the last version was 0x00/0xFF |
| `stop` | Pause card polling; antenna remains on; does not erase/change the card |
| `h` | Help |

For a 0x00/0xFF result, correct wiring/power, then send `start` to reinitialize without reuploading. After stop/start, remove and retap a previously halted card. Successful compilation does not establish physical reader/card operation.

Sources: [MFRC522 public API](https://github.com/miguelbalboa/rfid/blob/master/src/MFRC522.h), [library implementation, version mapping and new-card/HALT behavior](https://github.com/miguelbalboa/rfid/blob/master/src/MFRC522.cpp). The library's full dump example is intentionally not used because this test only requests UID/type.
