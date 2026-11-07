# HX8357D live demo display

The display is integrated in `src/main.cpp`; the other peripherals and dashboard remain active. Dependencies are declared in the existing default `esp32-s3-devkitc-1` PlatformIO environment.

Wiring: SPI SCK12/MOSI11/MISO13, TFT CS6/DC5/RST disconnected (-1); RFID CS8 and MAX3421E CS10 share the same SPI bus. There is one explicit `SPI.begin(12,13,11,8)` in setup. Installed GFX calls an internal no-argument SPI.begin(), but Arduino-ESP32 2.0.17 returns immediately on an initialized bus, preserving the established pins. HX8357D is selected in the constructor; the library's begin() argument is a frequency (4 MHz), not HX8357D's numeric panel-type value.

TFT initialization runs only at startup, with RFID/MAX deselected. Live rendering uses Adafruit SPI transactions; CS8/CS10 stay HIGH during display transfers and CS6 is released after each stripe. All three SPI users run sequentially on the main loop. Display updates send one 480x2-pixel stripe per loop and repaint only changed text rows, giving RFID, USB, sensors and HTTP processing time between transfers. This is bounded synchronous SPI work, not zero-duration or asynchronous DMA drawing. The first completed frame logs the longest observed stripe time. Audio keeps its existing buffered worker and PWM settings.

The 480x320 landscape layout uses large 3x text for authorization, tamper and light readings; other lines use readable 2x text. Displayed states derive from the existing authorization machine and actual MAX descriptors: admin required, employee required, blue admin acknowledgement, green software approval, denial, and sensor/authorization faults. Tamper preempts lower-priority drawing. VID/PID, product/serial information and the last RFID role/name are displayed when available.

INA219 currently provides communication detection only. The screen therefore matches the dashboard: CONNECTED or SENSOR ERROR, with voltage/current labelled **not connected**. No fake VBUS/current reading or graph is generated. VEML7700 lux remains live; missing readings are SENSOR ERROR, never zero.

The permanent footer states **PC/power cutoff unavailable**. The current USB stick is identified directly through MAX3421E. Software authorization or a red display does not establish computer forwarding, physical power switching or actual power cutoff.

Build/upload firmware with:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload --upload-port COM14
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor --port COM14 --baud 115200
```

This change does not alter dashboard files or require another filesystem upload. Close Serial Monitor before uploading. Keep external 5 V disconnected from ESP32 5Vin while computer USB powers the ESP32. Separate amplifier/ring supplies can share GND as previously wired.

On the real panel, confirm readable text (SPI does not provide a presence acknowledgement), then compare against the dashboard: actual USB VID/PID, wrong-role waiting, admin acknowledgement/approval, employee verification on reinsertion, and below-3-lux tamper overriding pending/granted states. Audio and physical display readability require listening/visual confirmation. No card registry or saved USB approval is changed by boot or display drawing.

Actual build/upload succeeded on COM14. The startup capture `.pio/hx8357-live-startup.log` reports TFT driver initialization and first-frame drawing completion; maximum observed stripe time was 4180 microseconds. RC522 responded at 0xB2, MAX3421E responded at 0x13 and started its host/oscillator, INA219 config 0x399F was readable, light was approximately 71–72 lux NORMAL, the AP started, and two saved cards (one active admin) loaded. Existing audio format/carrier/gain were unchanged. No crash or SPI runtime error was logged during the 18-second capture. No actual USB device descriptors or physical card taps were captured. The existing SdFat/TinyUSB dependency emitted its prior FS.h compile warning; there were no compilation errors. Audio ISR-placement and compiled registry stack-frame checks passed. Panel text visibility, real USB authorization and playback audibility remain physical checks.
