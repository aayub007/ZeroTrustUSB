# MFRC522 reader alongside both sensors

The existing reader integration matches this wiring. No GPIO reassignment or
replacement of the dashboard is needed.

| MFRC522 | ESP32 |
| --- | --- |
| 3.3V | 3V3 |
| GND | GND |
| SCK | GPIO12 |
| MOSI | GPIO11 |
| MISO | GPIO13 |
| SDA / SS | GPIO8 |
| RST | GPIO7 |
| IRQ | Unconnected |

SDA on this module is SPI chip select. It does not go to GPIO17. Keep VEML7700
and INA219 connected to the separate shared I2C bus (SDA17/SCL18). Power MFRC522
from 3V3, not 5V.

Firmware initializes SPI with the above pins and scans real cards every 120 ms.
Serial at 115200 reports reader status/version and each new scan's UID, name,
role and recognition result. The existing authenticated API delivers the same
information to the existing RFID recognition & RGB dashboard panel. Reader
connection checks now run every second; 0x00/0xFF version responses are unavailable.
An attached/recovered reader is reinitialized. The MFRC522 library includes a
short reset wait on that connection transition, not on each normal scan.

The dashboard displays reader connection status and version, full card UID,
registered name/role, recognition result, scan count and activity log. A
disconnected reader retains the last scan as history; failed dashboard polls
label reader status/version as last known. Repeated held-card scans remain
suppressed. Unknown cards show Access denied; register their displayed UIDs
using the existing RFID cards administration tab if desired. Card recognition
does not sign in the browser or approve a USB device. VEML7700 tamper and USB
simulation stay independent; the tamper latch can override ring colour to red.

## Upload and acceptance check

1. With external ESP32 5Vin power disconnected, connect computer USB. Upload
   firmware and Upload Filesystem Image using PlatformIO. The existing build
   script regenerates dashboard gzip and its matching CSP. No upload is run
   automatically by this change.
2. Reset the ESP32. Serial Monitor at 115200 should show the SPI wiring and a
   reader version (commonly 0x91/0x92). Join the existing AP, open
   http://192.168.4.1 and sign in. Check the RFID panel's reader status/version.
3. Tap a card. Compare the full UID and recognition result with Serial. Remove
   it for at least half a second and retap: scan count should increment once.
   Keep it held: the count should not increase repeatedly.
4. Check VEML7700 lux and INA219 measurements still update while tapping cards.
5. Test startup without a reader and recovery when attached; also verify the
   unavailable state if the reader's SPI connection is lost. Power down before
   changing power wiring. Actual connection/recovery needs hardware verification.
6. To test external operation, unplug computer USB completely, then apply
   external power to ESP32 5Vin. Rejoin the AP and repeat the card/sensor test.

Firmware and filesystem builds plus mock browser tests validate compilation and
UI behavior. They cannot confirm physical wiring, card recognition or radio range.
