# Isolated Adafruit #2050 HX8357D TFT test

Environment `tft` selects only this directory's `main.cpp`. Dashboard, credentials, previous component tests and existing environment settings are preserved. The default environment remains `tps2116`. No touch, SD, Wi-Fi or other module is initialized.

| Display pin | ESP32 |
|---|---|
| VIN | 3V3 |
| GND | GND |
| MOSI | GPIO16 |
| SCK / CLK | GPIO17 |
| MISO | GPIO18 |
| CS | GPIO10 |
| D/C | GPIO11 |
| RST | No ESP32 GPIO connection |

Disconnect all other modules, touch and SD. Use the display's SPI header/pins.

## Physical reset and SPI-mode requirements

Adafruit documents **onboard auto-reset circuitry on #2050**, with RST optional for SPI wiring. Therefore this test uses reset `-1`, relying on that board circuitry plus the HX8357D initialization's software reset. It does not invent an ESP32 reset wire. This assumption is specific to the stated Adafruit board; another board without equivalent circuitry may need a physical reset connection. Initialization commands returning does not prove physical reset or panel operation.

**SPI mode also requires IM2 set high:** close the board's IM2 solder jumper, or connect IM2 to the breakout's **3Vo** pin as documented by Adafruit. Do not tie it to 5 V. This physical configuration is not established by firmware and must be checked if not already done. Do not permanently ground RST; that holds the panel in reset.

Verified API: hardware SPI constructor `Adafruit_HX8357(&SPI, 10, 11, -1, HX8357D)`, explicit `SPI.begin(17, 18, 16, 10)`, and `tft.begin(4000000)`. `begin` accepts a SPI frequency and returns **void**, not a hardware success result. The driver is selected as HX8357D in the constructor. Official libraries are pinned to HX8357 1.2.0 and GFX 1.13.0. Requested SPI speed is a conservative **4 MHz**, mode 0. Framework/library internals may call SPI begin again; the already initialized hardware bus retains the explicit pins.

## Build, upload and inspect

Run from the firmware directory in PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e tft
& $pio run -e tft -t upload --upload-port COM14
& $pio device monitor -e tft --port COM14 --baud 115200
```

Close existing monitors before upload. No filesystem upload is needed. Upload replaces the running firmware without formatting/erasing dashboard storage. Opening Serial Monitor alone does not flash/select firmware. Press RESET after opening it to capture startup; Ctrl+C closes the monitor.

Startup prints the wiring/reset/mode assumptions and sends display initialization. It then fills the entire screen red, green, blue, white and black, holding each **1.5 seconds after the fill completes**. Finally it draws:

- `ZeroTrustUSB`
- `Aayush & Shreya`
- `TFT TEST`
- `ABCDEF 0123456789`

The text screen includes outer/inner borders, four distinct colored corner markers with TL/TR/BL/BR labels, logical dimensions and rotation. Startup rotation is 1 (landscape, logical 480x320); all four rotations fit the text. Color dwell scheduling uses millis rather than long delays; individual SPI fills/draws are synchronous. The startup sequence runs once.

Send complete command lines followed by Enter (LF, CR or CRLF accepted):

| Command | Action |
|---|---|
| `colors` | Restart five-color sequence, then return to text |
| `text` | Cancel color sequence and show text immediately |
| `rotate` | Advance rotation through 0..3 and redraw text |
| `h` | Help |

Visually inspect actual colors, lettering, all four markers and both borders. A blank/white display with normal Serial output is **not a pass**. Check physical SPI mode, wiring, power and board identity; a full display power cycle can help isolate reset problems. No physical operation has been verified merely by compiling or sending initialization.

Sources: [Adafruit #2050 SPI-mode/reset wiring](https://learn.adafruit.com/adafruit-3-5-color-320x480-tft-touchscreen-breakout/spi-wiring-and-test), [pinouts and auto-reset circuitry](https://learn.adafruit.com/adafruit-3-5-color-320x480-tft-touchscreen-breakout/pinouts), [HX8357 API](https://github.com/adafruit/Adafruit_HX8357_Library/blob/master/Adafruit_HX8357.h), [HX8357D software-reset initialization](https://github.com/adafruit/Adafruit_HX8357_Library/blob/master/Adafruit_HX8357.cpp).
