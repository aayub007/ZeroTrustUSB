# Manual no-load limiter test in main.cpp

Historical stage: main.cpp now contains the requested focused USB inspection
test; see fresh-usb-inspection.md. The manual no-load main/config are backed up
in backups/before-fresh-usb-inspection-20261030-170820/.

TPS2116 removed. No GPIO21/47 configuration or reads. No Wi-Fi, USB host,
display, RFID, RGB or USB data switching is initialized. USB data and all loads
must remain physically disconnected; floating/unconfigured switch pins are not
proof of isolation. Keep any MAX3421E VBUS source disconnected from this test.

Connections (power OFF before wiring): INA219 VCC to ESP32 3V3, GND common,
SDA17/SCL18. Limiter EN48, FLT1 (INPUT_PULLUP). INA219 bus sensing is VIN- relative
to common GND. For output monitoring: limiter VOUT+ to INA219 VIN+, INA219 VIN-
as the unloaded output node; no USB socket/device/TS3USB30 load on that node.
Limiter VOUT- to common GND. Use the limiter's existing external supply input
selection/wiring; do not change its jumpers or current-limit setting for this test.
Do not leave INA219 VIN- grounded or connected to TPS PR1 from earlier tests.

Startup drives EN48 LOW before Serial/I2C. TEST_LIMITER followed by newline
enables EN only if FLT is HIGH, INA219 is available, and the FLT interrupt and
shutoff timer initialized successfully. Repeated TEST_LIMITER while active is
rejected without extending the deadline. STOP_LIMITER stops early. No automatic
enable, repeated test, fault retry or serial command prefix matching is used.
Overlong commands are discarded until newline, not executed from a suffix.

A native IRAM falling-edge FLT handler clears EN48 directly, and polling also
checks the active-low input. A separate esp_timer clears EN after the five-second
deadline independent of main-loop I2C/Serial work; elapsed-time polling backs it
up. These mechanisms have finite interrupt/task latency, not zero-latency hardware
protection. INA219 bus voltage and FLT are logged every250ms while active; read
failure stops EN rather than printing a substituted voltage. No voltage/current
threshold is invented. FLT HIGH alone does not prove correct limiter operation.

No MCP4561/current-limit registers or EEPROM are written. Only the INA219 receives
its library's normal volatile initialization. This checks output switching only,
not current-limit performance, USB compliance or loaded operation.

Build passed in esp32-s3-devkitc-1 (RAM19312 bytes, flash305157 bytes).
No upload or physical test was performed. Build command:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1
```

Upload: external5V OFF/disconnected, ESP32 computer USB only; close Serial Monitor.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor --port COM14 --baud 115200 --dtr 0 --rts 0
```

No filesystem upload. If the port number changes, use the actual ESP32 port.
Once wiring and no-load isolation are confirmed, power the limiter from its
separate regulated external supply with common GND. Never connect external+5V
to ESP32 5Vin alongside computer USB. EN stays LOW until TEST_LIMITER is sent.
Send TEST_LIMITER then Enter (newline); observe bus voltage/FLT and automatic
STOP at five seconds or earlier on FLT/read failure. Do not short the output to
test protection. Hardware switching/FLT response is not verified merely by build.

Before editing, main.cpp/config were backed up under
backups/before-manual-limiter-20261030-141703/. Earlier integrated project backups
remain available. The ina219-diagnostic compatibility environment also uses this
main.cpp; use the default environment above for these instructions.
