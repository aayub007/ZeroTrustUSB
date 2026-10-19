# Local TFT dashboard

The on-device screen uses the same HX8357D profile as Test-Codes/Display.cpp:
480 x 320 landscape, Adafruit HX8357/GFX, hardware SPI at an explicit4MHz.
The controller remains HX8357D, as in the working test; the lower clock is a
troubleshooting setting for the shared bus and jumper wires, not proof that
signal timing caused a white screen. The existing
PlatformIO environment already includes both libraries. This is a native GFX
screen, not an HTML browser, and it needs no laptop server or Internet.

| TFT | ESP32 |
| --- | --- |
| VIN / 3-5V | 3V3 for this test, as supplied in the wiring table |
| GND | GND |
| CLK | GPIO12 |
| MOSI | GPIO11 |
| MISO | GPIO13 |
| CS | GPIO6 |
| D/C | GPIO5 |

No TFT reset pin was provided; the driver uses -1 and the module's existing reset
circuit, matching the test sketch. The controller profile must match the actual
display. Driver initialization is not proof of physical presence or a working
backlight. API `panelVerified:false` explicitly reports that no physical panel
response has been verified; `driverInitialized` only means driver setup returned.
Verify module ratings/backlight requirements before changing power.

MFRC522 shares CLK/MOSI/MISO but retains its own SS on GPIO8 and RST on GPIO7.
During TFT drawing, RFID SS8 and USB host CS10 are HIGH. During RFID activity,
TFT CS6 and USB host CS10 are HIGH. Both drivers use SPI transactions on the
single main loop, so they do not render/scan concurrently. SPI.begin uses TFT CS6
as the default SS, matching Display.cpp; the reader retains its explicit SS8.
I2C remains SDA17/
SCL18 for VEML7700 and INA219. The NeoPixel ring remains on GPIO42.

## Screen contents

- ZeroTrustUSB title and a prominent banner matching the current ring status.
  TAMPERED takes priority, followed by the existing hardware faults and
  request/recognition indications. USB data/power is explicitly labeled SIMULATION.
- Reader connection/version, full card UID and registered name/role. Names are
  clipped to the panel width; unsupported font characters display as question marks.
- Real enclosure lux, INA219 bus volts, current in mA, and power in mW. Missing
  or stale samples show Sensor unavailable, never fake zeros.
- Current sparkline with recent minimum/peak and actual sampled duration. It
  retains up to 60 distinct INA219 samples (about 30 seconds at 500 ms sampling).
  The phone dashboard retains its own received-sample history, so its window can
  differ. Gaps, invalid data and resets clear the TFT trend.
- Sensor sample IDs to compare with Serial, AP address/client count, simulated
  USB ON/OFF and boot uptime. Passwords and dashboard login secrets are never shown.

Rendering is scheduled every 200 ms and draws changed text/regions. Unchanged
panels are not cleared, and the whole screen is filled only at initialization.
Rendering reads the existing cached state rather than polling sensors again.
Normal display updates do not add delay calls; SPI transfers still take finite
time. TFT initialization is deferred until at least 1500 ms after boot, matching
the standalone test's power-settling interval. The web loop runs during that
wait. The driver then runs its one-time startup sequence after Wi-Fi AP setup.

The screen is read-only: no touch input was wired or enabled. Administration,
tamper reset and simulated USB approval remain on the authenticated Wi-Fi page.
The API reports display.driverInitialized plus the configured controller and
dimensions; it deliberately does not report a physical connected/healthy flag.

## Upload and hardware checks

1. Disconnect external ESP32 5Vin before connecting computer USB. Upload firmware
   and LittleFS to include the updated dashboard description. No upload is run
   automatically. Existing PlatformIO PowerShell commands are in ina219.md.
2. Reset. Expect the title, status banner, and sensor cards. Serial at 115200
   reports HX8357D driver initialization. If the screen is blank/white, check
   the actual controller, CS6/DC5, shared SPI wiring, reset and backlight.
3. Tap admin, employee and unknown cards. Compare UID/role, ring reason and
   displayed status with Serial and the phone dashboard. Pending simulated
   device approval should show yellow; a rejection should show red.
4. Cover VEML7700 below 5 lux: TAMPERED should remain prominent until the existing
   admin reset succeeds after light recovery. Lux should keep changing while
   the alarm is latched.
5. With a correctly wired INA219 measured load, vary current. Confirm live mA,
   mW and trend change, matching sample IDs with Serial. Remove a sensor's data
   connection at the sensor module: its unavailable state should appear without
   disabling the other sensor or the Wi-Fi dashboard.
6. Scan cards repeatedly while viewing the phone current graph and TFT. Check
   for display corruption, reader failures or stalled web controls; this tests
   the shared hardware bus under actual load.
7. Disconnect computer USB completely before applying external ESP32 5Vin. The
   TFT and AP dashboard should work autonomously. Disconnect external 5Vin again
   before reconnecting computer USB.

Firmware/FS builds and mock browser tests cannot prove physical display operation
or shared-bus electrical compatibility. Complete these checks on the actual board.

## White-screen comparison with the working test

If Display.cpp works on this same screen, the integration now matches its
SPI pin/default-SS routing, begin(HX8357D), rotation and 1500 ms settling interval.
This addresses startup differences, not a confirmed electrical diagnosis. Serial
prints a scheduled-start message, Starting HX8357D, and initialization returned.
The last message only confirms the code returned, not that the display received
the commands. Report whether the white screen changes to a dark background/title.
If it remains white, check whether the standalone test still works with the same
full wiring and power arrangement; the shared peripherals and supply load remain
hardware differences that a local compile cannot verify.
