# Isolated RGB ring test

PlatformIO environment **`rgb_ring`** selects only `Test-Codes/RGB-Ring/main.cpp`. No Wi-Fi, dashboard, other sensors, USB host or other module is initialized. Existing firmware, credentials, previous component tests and existing environment settings remain unchanged. Default remains `tps2116`; select this environment explicitly.

## Configuration evidence

The retained `src/main.cpp` explicitly records `Verified ring: 16 GRB pixels` and constructs `Adafruit_NeoPixel statusRing(16,42,NEO_GRB+NEO_KHZ800)`. That is the existing project evidence for **16 RGB pixels, GRB byte order, 800 kHz**. This test preserves those recorded settings while using the **new schematic's GPIO3**. It does not drive GPIO42 or the board's onboard LED.

Named constants in this test are `RING_LED_COUNT=16`, `RING_PIXEL_FORMAT=NEO_GRB`, `RING_PIXEL_RATE=NEO_KHZ800`, `RING_DATA_GPIO=3`, and `RING_BRIGHTNESS=26` (approximately 10% of 255). Adafruit NeoPixel **1.15.5** is pinned. No RGBW format is assumed. The exact pixel chip/model and whether the physically attached ring is the same recorded ring have not been independently confirmed in this session. If you replaced the ring, recheck its count/format rather than treating the recorded values as new physical proof.

## Wiring and GPIO3

- Ring **5V** to external regulated **+5 V**.
- Ring **GND** to common external-supply/ESP32 **GND**.
- **GPIO3 -> existing 330 ohm series resistor -> DIN**.
- No level shifter installed. DOUT unused; all other modules disconnected.

GPIO3 remains **GPIO3**. On ESP32-S3 it is a **strapping pin for JTAG signal-source selection**, sampled during early boot. Its effect depends on `EFUSE_STRAP_JTAG_SEL`, `EFUSE_DIS_USB_JTAG` and `EFUSE_DIS_PAD_JTAG`. The default JTAG selection can ignore GPIO3; do not assume that every board has identical eFuses. GPIO3 has no internal reset-time pull resistor. External loading can affect the sampled strap where enabled; firmware cannot set its startup pin mode before ROM sampling. No eFuses, JTAG configuration, boot flags or USB settings are changed by this test. Do not apply 5 V to GPIO3.

**Direct 3.3 V DIN with a ring powered at 5 V is a physical test configuration, not a guaranteed logic-level match.** If colors fail or flicker, check power/common ground/DIN direction, recorded count/format and signal-level compatibility before declaring the ring defective. Adafruit recommends an appropriate 5 V-powered logic buffer such as 74AHCT125/74HCT245 when level conversion is needed. None is assumed to be installed here.

## Power gating and startup OFF

There is **no power-sense connection**, so firmware cannot detect whether the external ring supply is present or unexpectedly disappears. It would be incorrect to promise automatic prevention of DIN drive after arbitrary external power loss.

At startup the pixel buffer is all OFF, the NeoPixel output pin is unassigned (`-1`), and GPIO3 is INPUT with no internal pulls. No frames are transmitted. Before enabling output, power the ring with regulated +5 V and common ground, then send **`power_on`**. This is your explicit confirmation that ring power is present, **not a voltage measurement**. It initializes GPIO3 and sends all LEDs OFF as the first frame. Only then are color/chase commands accepted.

For normal shutdown while the ring is still powered: **`off`**, then **`power_off`**, then disconnect the ring supply. `off` sends black but leaves the output armed; `power_off` cancels animation and releases GPIO3 to high impedance **without sending a frame**, so it can also be used if ring power is already absent. `power_off` alone does not clear any color still latched in a powered ring. After disarming, confirm power again with `power_on` before more tests. If power disappears unexpectedly, stop output with `power_off`; this software gate is not a hardware power interlock.

A powered ring left displaying a stale color from earlier firmware cannot be guaranteed visually OFF at ESP32 startup without transmitting a frame. The test prioritizes not driving an unconfirmed/unpowered DIN: first confirmed-power transmission is OFF. Neither initialization nor a log proves actual LEDs changed.

## Build/upload/monitor

Run from the firmware directory in PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e rgb_ring
& $pio run -e rgb_ring -t upload --upload-port COM14
& $pio device monitor -e rgb_ring --port COM14 --baud 115200
```

Close existing monitors before upload. No filesystem upload is needed. Upload replaces the running program without formatting/erasing dashboard storage. Opening the monitor alone does not flash/select firmware. Press RESET after opening it to see startup; Ctrl+C closes it. Keep external +5 V off ESP32 5Vin while it is powered by computer USB; ring power is separate with shared ground.

Complete lines followed by Enter (CR, LF or CRLF accepted):

| Command | Behavior |
|---|---|
| `power_on` | You confirm powered ring/common ground; arm GPIO3, first frame OFF |
| `red` | All pixels red at configured low brightness |
| `green` | All pixels green |
| `blue` | All pixels blue |
| `white` | All RGB channels on, **maximum 2 seconds**, then OFF; repeated white does not extend the active deadline |
| `chase` | One green pixel advances every 100 ms using `millis()` |
| `off` | Cancel chase/white immediately and request all OFF; no frame if disarmed |
| `power_off` | Cancel output and release DIN without a frame; use before supply removal |
| `h` | Help |

Chase uses no animation loop/delays; each iteration handles Serial before animation, so `off`/`power_off` take priority. Individual NeoPixel frames are synchronous library calls. Invalid/overlong commands are ignored.

First test: power the ring, send `power_on`, then `red`, `green`, `blue`, `white`. Confirm white returns to OFF within two seconds. Send `chase` and then `off` to check cancellation. Finish with `power_off` before removing external ring power. Physical colors, timing, count and signal integrity still require observation; a build cannot verify them.

Sources: [ESP32-S3 datasheet, JTAG signal-source strapping](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf), [Adafruit NeoPixel connections and level shifting](https://learn.adafruit.com/adafruit-neopixel-uberguide/basic-connections), [NeoPixel power guidance](https://learn.adafruit.com/adafruit-neopixel-uberguide/powering-neopixels), [official NeoPixel API](https://github.com/adafruit/Adafruit_NeoPixel/blob/master/Adafruit_NeoPixel.h).
