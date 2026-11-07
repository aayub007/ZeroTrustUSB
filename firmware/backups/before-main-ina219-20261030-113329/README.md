# Before INA219-only main

Saved main.cpp and platformio.ini before the user-requested simple INA219-only
replacement on 2026-10-30. Restore both files together to restore the previous
integrated build configuration. All other firmware/dashboard files remain in place.

Run from the firmware directory only when ready to restore:

```powershell
Copy-Item -LiteralPath backups/before-main-ina219-20261030-113329/main.cpp -Destination src/main.cpp
Copy-Item -LiteralPath backups/before-main-ina219-20261030-113329/platformio.ini -Destination platformio.ini
```

The INA219-only main does not drive load EN or USB OE. Keep external load power
off while using it. It measures only bus voltage relative to INA219 GND, not
current or tamper/protection performance. No hardware upload occurred when it
was prepared.
