# Power-chain test with VEML7700 and RC522 observation


**Current build: MANUAL GPIO route test.** Explicit routes require ten clean fresh voltage samples; startup evidence is labelled separately from active-route faults. USB switch data/USB-C remain physically disconnected. See [manual-route procedure](MANUAL-ROUTE-TEST.md) and [observed bench results](BENCH-RESULTS.md). The single INA pipeline, 4.75?5.25V limits and calibration are unchanged.
Environment **`power_chain`** compiles only `Test-Codes/Power-Chain/main.cpp`. It combines initialization from the preserved `tps2116`, `current_limit`, `ina219`, `veml7700` and `rfid` tests, with this test's actual wiring below. Dashboard, credentials, saved role data and all individual tests remain unchanged. Default remains `tps2116`; explicitly select `power_chain`. No Wi-Fi, dashboard, USB host, display, ring, speaker or filesystem initialization occurs. SPI is initialized only for the RC522 reader.

The previous working **power-chain + light** revision is preserved in [before-rfid-20261107T195210Z.zip](revisions/before-rfid-20261107T195210Z.zip). It contains the exact preceding main.cpp, README and platformio.ini, with SHA-256 manifest and verified ZIP CRC/file hashes. No credential files are included. Extract to a separate location and selectively restore the power-chain code/configuration, rather than overwriting newer unrelated settings. Prior revision archives are also retained and excluded from compilation.

The previous working power-chain revision is preserved in [before-veml7700-20261107T192013Z.zip](revisions/before-veml7700-20261107T192013Z.zip). It contains the exact previous `main.cpp`, README and `platformio.ini`, with SHA-256 manifest and ZIP CRC/hash verification performed before editing. It contains no credential files. Extract to a separate location first; restore the old power-chain environment block selectively rather than overwriting future unrelated configuration. The ZIP is excluded from compilation by the existing explicit source filter.

## Actual wiring

| Module | Connection |
|---|---|
| TPS MODE | ESP32 3V3 |
| TPS PR1 | GPIO21, OUTPUT HIGH to request VIN1 |
| TPS ST | GPIO47 INPUT, external 10 kohm pull-up to 3V3 |
| TPS VIN1 | External regulated 5 V |
| TPS VIN2 / USB-C | VIN2 disconnected; USB-C unplugged |
| TPS VOUT | Click VEXT+ |
| Click logic / jumpers | 3V3; VCC SEL=3V3; VIN SEL=EXT |
| Click SDA / SCL | GPIO4 / GPIO5 |
| Click EN / FLT | GPIO6 OUTPUT / GPIO7 INPUT |
| Click VEXT- / VOUT- | Common GND |
| Click VOUT+ | INA219 VIN+ |
| Click mikroBUS 5V | Unconnected |
| INA219 VCC / SDA / SCL | 3V3 / GPIO4 / GPIO5 |
| INA219 VIN- | 1 kohm resistor to common GND |
| VEML7700 VIN/VCC / GND | ESP32 3V3 / common GND |
| VEML7700 SDA / SCL | GPIO4 / GPIO5, shared with INA219 and MCP4561 |
| RC522 supply / GND | ESP32 3V3 / common GND |
| RC522 MOSI / SCK / MISO | GPIO16 / GPIO17 / GPIO18 |
| RC522 SDA/SS / RST | GPIO8 / GPIO9; SDA here is SPI chip-select, not I2C |
| RC522 IRQ | Unconnected |
| Ground | All modules, ESP32 and external supply negative common |

Only these five modules are connected. The INA219 has the standard **0.1 ohm onboard shunt**. The existing 1 kohm load stays connected. Do not run the retained dashboard firmware against these test GPIO assignments.

## Added RFID observation

Official MFRC522 **1.4.12** uses explicit `SPI.begin(17,18,16,8)` and the same **`-DMFRC522_SPICLOCK=1000000`** setting as the working individual test. The library manages mode-0/MSB-first SPI transactions. Reader initialization reuses `PCD_Init()` and the individual test's extra settling interval. The raw VersionReg is printed. **0xB2 is accepted as an unknown, previously working version**; it is not rejected or declared defective. Other unknown nonzero/non-0xFF versions are likewise allowed for polling. 0x00/0xFF are communication/power errors, not successful card operation.

Polling is requested automatically after startup and checks for new cards every 50 ms. Successful selection prints a freshly obtained hexadecimal UID and library-reported PICC/card type/SAK. UID length must be 4, 7 or 10 bytes. UID storage is cleared before a new read, and failed selections never print previous UID data. After each completed read, the test calls `PICC_HaltA()` and `PCD_StopCrypto1()`, even if reporting was cancelled mid-read. REQA polling ignores halted cards: **remove the card fully from the RF field and present it again**. No WakeupA loop or repeated healthy-reader reset is used to rescan a held card. Present one supported 13.56 MHz ISO14443A card at a time.

The MFRC522 library contains synchronous reset delays (up to approximately 150 ms) and individual RF-transfer timeouts (up to approximately 36 ms, with selection possibly using multiple transfers). Calling these directly in the power loop would delay `off`. This integration runs **all reader/SPI operations in one dedicated core-0 FreeRTOS task**, priority 1, 6144-byte stack, with a bounded 12-event log queue. The main loop never waits for an RFID read, initialization/retry or event-queue space. It parses Serial first, then prints at most one queued RFID event per iteration. All EN/PR1/I2C operations remain in the original main loop. Queue/task initialization failure disables only RFID and logs the error.

`off` still directly requests EN LOW without consulting RFID or waiting for its task. Existing Serial transmission and bounded I2C operations retain their original latency; this is not a claim of zero-latency or hardware-interrupt shutdown. Reader errors are rate-limited, version checks/recovery occur on a two-second schedule while polling is requested, and `rfid_start` can request a recovery attempt without reuploading. `rfid_version` requests a fresh asynchronous version read; status shows the last probe's timestamp and explicitly labels it historical rather than a current card result.

`rfid_stop`/`rfid_start` invalidate in-flight/queued card results from the previous polling session. Queued card events older than 1.5 seconds are not presented as fresh scans. Log queue overflow drops events instead of blocking power control, with a dropped-event count in `status`. RFID stop leaves the antenna powered; a previously halted card still needs removal/re-presentation after restart.

**RFID is observation only.** Its task never enables/disables the limiter, enrolls cards/users, assigns roles or approves access. No sector authentication, card-memory dump, card writes, storage writes or Wi-Fi is performed. `start`/`stop` still control periodic sensor reports only; the separate RFID commands control polling. Light readings likewise remain observational only.

## Added light observation

Startup reports all three expected I2C responses: **0x10 VEML7700**, **0x2F MCP4561**, **0x40 INA219**. Address ACK alone is not chip identification. VEML7700 uses official Adafruit library **2.1.6** and the successful individual test's **gain 1x / integration 100 ms**, with sensor enabled and power saving/interrupts off. Settings are read back. Initialization allows **200 ms settling** before any reading, using elapsed time rather than an added blocking integration delay. The library's own begin/enable initialization contains short internal delays as in the individual test.

Both `status` and the existing one-second `start` reports include **Enclosure light (lux)** and **raw ALS counts**. Checked little-endian register reads reject I2C failures; lux is computed from that same fresh ALS sample using the existing test/library's normal linear conversion **0.0576 lux/count** at 1x/100 ms. No auto-ranging/nonlinear correction is claimed. Full-scale ALS=65535 is labelled saturated/lux invalid. Missing sensors and failed reads show SENSOR ERROR/INVALID; initial settling shows WAITING. No stale sample or substitute zero is printed. Initialization retries with the existing two-second schedule and on `status` when needed; successful driver allocation is reused.

Light is **observational only**: it is not a tamper threshold or enable interlock. A light-only initialization/read failure does not change requested output or stop periodic reporting. `on` still requires only the existing MCP ACK, INA readiness and PR1 checks. Actual shared-bus failure can make the required MCP/INA unavailable and invoke the unchanged power-chain communication interlock. No automatic enabling or current-limit/EEPROM writes were added.

## Startup, initialization and retry behavior

1. Establish **Click EN6 OUTPUT LOW before any other initialization**. It stays off until a valid manual `on` command.
2. Set **PR1 GPIO21 OUTPUT HIGH**, requesting TPS VIN1 with MODE tied to 3V3. GPIO47 and GPIO7 are inputs only: ST uses the external pull-up, FLT the Click's existing onboard pull-up. No extra internal pull-ups are enabled.
3. Start Serial at **115200** and shared I2C on **SDA4/SCL5, 100 kHz**, with a 25 ms I2C timeout.
4. Probe expected seven-bit addresses **MCP4561 0x2F** and **INA219 0x40**. MCP is **address ACK only**, not unique chip identification, resistance verification or protection validation. It receives no payload, register-pointer command, potentiometer write or EEPROM operation.
5. Use official Adafruit INA219 **1.2.3**, `begin(&Wire)`, and the existing **`setCalibration_32V_2A()`** preset. Verify configuration **0x399F** and calibration **0x1000**, as in the working individual test. These are INA219 configuration/calibration writes, not Click current-limit changes. This is a library calibration assuming 0.1 ohm, not bench calibration.
6. Start with periodic reporting **stopped**. Recheck expected addresses every two seconds and retry missing sensor initialization without blocking in a retry loop. `on` rechecks the two power-chain devices immediately, as before. `status` also refreshes readiness before fresh samples. Recovery never automatically enables the output.

If a required I2C device disappears or a requested INA sample is invalid, the test requests EN LOW and reports the specific reason. This is a communication interlock, not current/voltage overload protection; address checks occur every two seconds, not with zero latency. Sensor conversions are sampled only for startup/status/periodic reports. No ST/FLT-based software trip or invented voltage/current threshold is applied in this diagnostic. `off` directly requests EN LOW without waiting for I2C; any currently executing bounded I2C operation must return before a newly received Serial command can be parsed.

## What the readings mean

**INA219 bus voltage measures VIN- relative to common GND**, after the limiter and INA shunt, at the top of the 1 kohm load. It is not a direct measurement of TPS VIN1, TPS VOUT or every power-chain node. Shunt voltage is across INA VIN+/VIN-; current uses the assumed 0.1 ohm shunt calibration; power is the INA219 result. They are printed with V, mV, mA and mW units. Each library getter's transaction-success state is checked immediately, and the bus register's math-overflow flag is also checked. Any invalid sample is labelled INVALID with no stale values or substitute zero.

The four measurements are sequential, not an atomic snapshot. Immediately after `on`, allow switching/conversion settling before assessing `status` or the next one-second report. A valid I2C sample is not proof of calibrated accuracy or correct upstream wiring. At a nominal 5 V, a 1 kohm load draws approximately **5 mA** and dissipates **25 mW**; those figures are calculated expectations, not measured results. Small-current quantization/offset and resistor/supply tolerances can affect the comparison.

**ST and FLT are raw pin readbacks only.** ST HIGH can be consistent with VIN1 selection when TPS inputs are powered; ST LOW is not automatically a fault. FLT HIGH does not prove the limiter functional. When TPS input/Click VEXT is unpowered, neither raw pin is a valid health check. The downstream INA reading cannot independently establish that upstream input supplies are present while EN is off. GPIO readbacks do not prove physical selection or isolation.

The Click's current-limit setting remains **UNVERIFIED and UNCHANGED**. This small-load test checks end-to-end switching and voltage/current observations, **not current limiting, overload, thermal protection, USB authorization or calibrated electrical protection**.

## Power-sequencing limitation

The existing individual Click documentation notes the MIC2099's EN/FLT voltage limits relative to VIN, while the Click pulls FLT up to logic VCC. Logic powered with VEXT absent is therefore not automatically a qualified operating state; raw pin readings cannot validate it. The external 5 V/TPS VIN1 supply is not sensed independently by this firmware. Only send `on` after the intended external supply is present. Keep Click mikroBUS 5V unconnected, TPS USB-C unplugged and VIN2 disconnected as wired. Do not connect external +5 V to ESP32 5Vin while computer USB powers the ESP32. See the preserved [Current Limit test's documented supply caveat](../Current-Limit/README.md).

## Build, upload and monitor

From the firmware directory, close other monitors, then use PowerShell:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e power_chain
& $pio run -e power_chain -t upload --upload-port COM14
& $pio device monitor -e power_chain --port COM14 --baud 115200
```

No filesystem upload is required. Upload replaces the running firmware without formatting/erasing dashboard storage. Opening a monitor alone does not select/upload the environment. Press RESET after opening it to capture startup; Ctrl+C closes it. No automatic upload or physical switching test was performed as part of implementation.

## Complete-line Serial commands

Press Enter after each command (LF, CR or CRLF accepted):

| Command | Action |
|---|---|
| `on` | Recheck MCP ACK/INA readiness, check PR1 request readback, then request EN HIGH |
| `off` | Directly request EN LOW, regardless of sensor availability |
| `status` | Print requested state, PR1/raw ST/EN/raw FLT, fresh INA readings and lux/raw ALS, or explicit invalid/waiting state |
| `start` | Enable once-per-second status reports; does not enable/disable output |
| `stop` | Stop periodic reports; **does not disable output** |
| `h` | Help |
| `rfid_start` | Request/resume RFID polling; retry initialization if last reader probe failed |
| `rfid_stop` | Stop polling and discard pending card results; output request unchanged |
| `rfid_version` | Queue a fresh reader version read and print the result asynchronously |

First confirm startup EN6 LOW, PR1 HIGH, MCP ACK at 0x2F and INA initialization success. With the intended external supply present and only the 1 kohm load connected, send `start`, then `on`. Observe fresh downstream bus/current/shunt/power readings; compare to the small-load expectations without claiming accuracy/protection verification. Send `off` and observe the output response. Reporting may continue; use `stop` only when you want to stop reports. Firmware retry does not cycle the load. All physical switching and measurement outcomes remain to be observed.

Initialization provenance: [TPS individual test](../TPS2116/main.cpp), [Click individual test](../Current-Limit/main.cpp), [INA219 individual test](../INA219/main.cpp). Their source files remain unchanged.

Light initialization provenance: [VEML7700 individual test](../VEML7700/main.cpp), also unchanged. After upload, leave output OFF, wait at least 200 ms after sensor initialization, then send `status` or `start`. Cover/uncover the VEML7700 and compare lux/raw ALS while confirming the power-chain request remains unchanged. The previous `on`/`off` small-load procedure still applies. No hardware upload, lux response or power-chain switching result is claimed by the build alone.

RFID initialization provenance: [working RFID individual test](../RFID/main.cpp), unchanged. For the added test, leave the limiter OFF, check the version log (0xB2 accepted), scan a card, remove/re-present and check another UID event. Send `rfid_stop`, `rfid_version`, then `rfid_start`. Confirm card scans do not change EN6. Use `start` to observe power/light reports alongside RFID and `off` to disable output independently. A successful build does not prove physical RFID reads or responsiveness on your hardware; no upload has been performed automatically.


## Shared HX8357 TFT integration

Added Adafruit #2050 HX8357D using the unchanged individual TFT test settings:
VIN 3V3, common GND, MOSI16/SCK17/MISO18, CS10/DC11, reset -1,
landscape rotation 3 (flipped 180 degrees), 4 MHz. The board's existing auto-reset arrangement and
SPI-mode IM2 arrangement must remain as in the working individual test; no
new reset wiring is assumed. Touch and SD remain unused.

Both CS8 (RFID) and CS10 (TFT) are HIGH before the single explicit SPI.begin.
RFID retains its 1 MHz MODE0 setting and worker. The environment-scoped
`../../scripts/power_chain_spi.py` build middleware compiles generated copies
of pinned MFRC522 1.4.12 and GFX 1.13.0 source: every hardware transaction
acquires the same FreeRTOS mutex before configuring SPI/selecting a device,
then releases after deselection and transaction end. This covers reset/init,
version registers, card polling and all TFT commands/drawing. RFID reset/RF
waits and HX8357 reset/sleep-out delays occur outside transactions, so they
hold no SPI mutex. GFX's implicit SPI.begin is suppressed for this environment
only. The script checks expected source patterns and fails if the pinned API
changes. Installed libraries and all other environments remain unmodified.

TFT initialization/drawing runs in its own worker, independently of Serial
power control. Main-loop snapshots use a length-one overwrite queue with no
wait. Full redraw uses two-pixel bands with yields, then only changed text
fields update, at most four times per second. The main loop never waits for
TFT SPI ownership. `off` still writes EN LOW before logging and uses no SPI
or I2C. Existing bounded Serial/I2C work can still delay command parsing; no
zero-latency claim is made. Worker/allocation failures disable display work
without disabling Serial controls. HX8357 begin has no physical-success return:
its startup message reports commands sent, not verified display operation.

The screen shows requested limiter ON/OFF (not physical isolation proof),
valid INA VIN- voltage/current, lux, reader errors and historical UID/type with
observation timestamp. It does not authorize cards. Existing sampling behavior
is preserved: `status` samples once and `start` enables 1 Hz sampling/reports;
`stop` pauses reporting/sampling without changing output. Values older than
three seconds show STALE. Unavailable/invalid samples show errors or waiting,
never a substituted zero. RFID history remains history even after reader errors.
Use `tft_redraw` to request an asynchronous full redraw.

A recoverable pre-TFT main.cpp, README and platformio.ini plus SHA256 manifest
are stored in `revisions/before-tft-20261107T201743Z.zip`. Existing individual
tests, dashboard and credentials are preserved. No MCP pot/EEPROM writes,
new power interlock, automatic output enabling, authorization, or unrelated
peripheral initialization was added.

After uploading with the existing commands above, open Serial Monitor, press
RESET, and check TFT init-command and RFID-version logs. Confirm limiter request
OFF. Send `start`, scan/remove/re-present a card, and compare Serial sensor
samples with the display. Send `off` while the screen updates; requested state
must become OFF. Exercise `rfid_stop`, `rfid_start`, `rfid_version`, `stop`,
`status`, and `tft_redraw`. Physical display operation and responsiveness need
confirmation on the actual hardware. No automatic upload is performed.


## MAX3421E shared-bus extension

Pre-USB working sources/configuration and checksum manifest are recoverable from
`revisions/before-max3421e-20261107T204443Z.zip`. The individual MAX test,
all other individual tests, dashboard, secrets and saved storage are untouched.
The integration retains landscape rotation 3 and existing Serial sampling/power
semantics. `start` is still needed for live INA/light sampling, independently of
USB service, which runs continuously even when reporting is stopped.

MAX wiring: 3Vo to ESP32 3V3, common GND, MOSI16/SCK17/MISO18,
CS12/IRQ13/RST14. Top-edge USB power pad connects to external regulated +5V
**before TPS**. BAT, EN, GPX and centre booster-enable 5V pad are unconnected.
The USB switch control-only extension below adds the switch with data pins disconnected. Start with the FeatherWing USB-A socket empty.

**Two power paths:** EN6 controls only the Click/INA219/1k resistor + USB-switch-board load.
The FeatherWing USB-A VBUS has its own external supply path. Limiter OFF does
not remove power from a device in that USB-A socket. INA219 measures the
resistor plus switch-board path, not that USB device's current or VBUS. USB descriptors and
configuration are observations, not authorization, device safety or computer
passthrough. Cards/light never change output. MCP4561 receives no payload writes.

`usb_host.h` integrates the current working individual MAX source, including
separate stack-configured/all-class-ready/MSC-ready counters, asynchronous
language/manufacturer/product descriptor retrieval, descriptor diagnostics and
non-destructive mass-storage discovery. Adafruit TinyUSB stays pinned at 3.7.7
with the same ESP32 configuration (`CFG_TUH_MSC=1`). Both existing build scripts
are reused unchanged: `bounded_max3421.py` (bounded OSCOK/reset handling) and
`Test-Codes/MAX3421E/trace_enumeration.py` (including the corrected synthetic
kickoff handling that avoids reading uninitialized setup/length fields).
Controller, host-init and complete enumeration success remain distinct.
GET_MAX_LUN/TEST UNIT READY/REQUEST SENSE/READ CAPACITY class discovery is
retained, with no application block writes, filesystem mount or keyboard execution.
The installed host/MSC/HCD/configuration sources were compared byte-for-byte
with the working individual environment. No earlier stalled implementation was
substituted and no success callbacks are fabricated.

All three CS outputs are HIGH before the **single** explicit SPI.begin on
SCK17/MISO18/MOSI16. RFID remains 1MHz MODE0, TFT 4MHz MODE0 and MAX
4MHz MODE0. The same bus mutex guards direct MAX revision/PINCTL transactions
and TinyUSB's `tuh_max3421_spi_cs_api` hook, from CS assertion through transfer
and deselection. The HCD calls this hook for register and FIFO accesses; locking
only `tuh_task` would be insufficient. HCD-private mutex acquisition precedes
our bus mutex, and neither TFT nor RFID acquires the HCD mutex. USB APIs are
owned by one worker; no application outer lock wraps TinyUSB calls. This avoids
recursive acquisition and lock-order cycles.

IRQ13 is polled as active-low level; **no GPIO ISR is installed**. The retained
`tuh_int_handler(1,false)` and nonblocking `tuh_task_ext(0,false)` execute in
the USB worker, including all driver SPI callbacks. TinyUSB's int-enable hook
only sets the worker-owned polling gate; it never starts SPI from an interrupt.
Physical reset waits and bounded oscillator polling do not hold the shared
mutex across delays. Controller-init failure leaves the worker alive for status
and does not block Serial or prevent limiter OFF. USB runs at priority 2 on
core 0; RFID/TFT remain priority 1. Display clearing uses two-pixel bands and
text yields between four-character bursts, reducing bus occupancy; runtime
service latency still needs observation on hardware.

USB callbacks never draw. They update short text snapshots under a critical
section; main copies these into the existing length-one display queue. USB
logs use separate bounded event/routine queues and main drains at most three lines per loop after
Serial command processing. If logs overflow they are counted rather than
blocking USB; drop changes are reported, and `usb_status` reports counts/current state. Retrieved
strings and VID/PID are retained for later status queries. Existing bounded
I2C/Serial work can still delay command parsing; no zero-latency guarantee.
The expanded 12-row status screen keeps historical RFID info and adds USB
state, VID/PID, a retrieved string, and both power-path labels. No constant
full-screen clears or direct driver-context drawing are added.

New complete-line command: **`usb_status`** requests controller/configuration/
class/MSC state asynchronously from the USB worker. A compact heartbeat runs every
30 seconds; full diagnostics are requested using `usb_status`. Existing power, reporting, RFID and TFT commands remain available.

Build/upload/monitor commands remain:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e power_chain
& $pio run -e power_chain -t upload --upload-port COM14
& $pio device monitor -e power_chain --port COM14 --baud 115200
```

Close other monitors before upload; no filesystem upload is needed. Keep
external +5V disconnected from ESP32 5Vin while computer USB powers it.
After upload/reset with socket empty, check revision, OSCOK, initialization and
alive/host-service counters. Then insert a known working Kingston/Verbatim drive
into FeatherWing USB-A, look for attach, real VID/PID, SET_CONFIG result zero,
MSC ready and actual complete-enumeration callback. Strings print only when
retrieved; missing strings are labelled. Remove and confirm removal. Try
`usb_status`, `start`, RFID scan/removal, `tft_redraw` and `off` concurrently;
`off` controls the resistor plus switch board only. No hardware upload, storage write,
physical USB enumeration or timing verification is claimed by build success.


## TS3USB30 control-only extension (current wiring)

Recoverable working revision: `revisions/before-usb-switch-20261107T212038Z.zip`
contains main.cpp, usb_host.h, this README, platformio.ini, SPI build hook and
SHA256 manifest. Individual tests/dashboard/credentials and build settings are
unchanged. No automatic upload or GitHub publication is performed by this change.

Switch #5871 5V is now connected to **INA219 VIN- after the limiter/shunt**;
its GND is common. OE=GPIO41 with external 10k pull-up to ESP32 3V3; S=GPIO40.
The 1k resistor stays across that same monitored output. USB-C and every data
pin are disconnected, with no other source connected to the board's shared
5V rail. MAX USB-A power remains separate, before TPS. Thus INA219 measures
**resistor plus USB-switch board**, not the direct MAX device. `off` should
extinguish the switch power LED after rail discharge and `on` should light it
if the LED is enabled; this is an observation to make, not firmware proof.
A lit switch LED after OFF requires checking alternate supply/backfeed/wiring;
OE GPIO readback cannot explain or prove power isolation.

Official sources checked for this extension:
- [TI TS3USB30 datasheet, section 8.4/Table 1](https://www.ti.com/lit/ds/symlink/ts3usb30.pdf): OE HIGH disconnects both, OE LOW/S LOW selects D1/PORT1, OE LOW/S HIGH selects D2/PORT2.
- [Adafruit #5871 product documentation](https://www.adafruit.com/product/5871): PORT1/PORT2 mapping and onboard 3.3V regulator from the board's 5V input. The bare chip VCC rating is not the breakout 5V input rating.

Startup establishes OE41 HIGH, then EN6 LOW, then S40 LOW, before peripheral
initialization. The external OE pull-up is retained. Existing `on`/`off` remain
power commands; `on` always leaves route OFF and never restores a prior route.
`off` and all existing INA/I2C communication shutdown paths write OE HIGH
**before** EN LOW, without I2C/SPI waits before either GPIO write.

| New command | Action |
|---|---|
| `route_off` | OE HIGH; keep last S value; limiter request unchanged |
| `route_host` | OE HIGH, fresh voltage/power checks, 10us gap, S LOW, 10us gap, OE LOW |
| `route_pc` | OE HIGH, fresh voltage/power checks, 10us gap, S HIGH, 10us gap, OE LOW |
| `route_status` | Requested route, actual OE/S/EN GPIO readbacks, power request and last valid gate sample/age |

The disabled-first sequence/readback checks and short settling gaps reuse the
individual switch test. It checks OE HIGH before changing S and confirms S
before attempting OE LOW; final OE LOW mismatch returns to OFF. A 10us gap
is GPIO sequencing, not a USB detach/re-enumeration guarantee.

Route enable requires limiter power requested ON, EN reading HIGH, MCP ACK,
INA initialized, and a **fresh** valid bus-voltage read in **4.75?5.25V inclusive**.
This is an explicitly chosen nominal-5V +/-5% **design gate**, not a sourced
minimum/maximum limit of the regulator, USB certification, bench calibration or
proof that the board's regulated chip supply is correct. The board/chip are
not individually voltage-sensed. Invalid reads do not become zero or authorize
a route; route commands with power OFF are rejected. A high no-load supply
(e.g. 5.27V) will reject routing under this conservative policy.

While a route is enabled it checks the output bus every 250ms even if periodic
Serial reporting is stopped. Out-of-window voltage disables **routing only**,
leaving the power request unchanged. An invalid INA read uses the existing
communication-failure shutdown policy (OE HIGH, then EN LOW). Missing power/
required-device state or a route GPIO mismatch also cancels routing. No recovery
automatically enables power or restores a route. Physical/Serial/I2C latency is
not zero; no new FLT/current-limit/overload protection is claimed. ST and FLT
retain their existing raw diagnostic behavior. Light/RFID still never control power.

TFT adds requested route + OE/S GPIO readbacks explicitly labelled GPIO only.
It retains all existing sensor/RFID/USB rows, landscape rotation 3, modest
changed-field updates and the shared SPI mutex/USB worker. Footer and Serial
now distinguish resistor+switch consumption from separate MAX USB power.

### Quieter USB diagnostics

Keep all enumeration/MSC behavior and fixes unchanged. Routine per-control/bulk
trace messages update stored progress/counters without filling the print queue.
Successful completion and errors are emitted; repeated errors are limited to
one trace per second, with the latest exact error/arguments/timestamp retained
for `usb_status`. Suppressed trace/error counts are cumulative and separate
from actual queue drops. Attachment/removal, initialization, completion, strings
and error messages use a reserved 16-line event queue; ordinary detail uses a
24-line routine queue. Main drains up to three lines per loop, events first,
after parsing Serial commands. No blocking enqueue or unbounded sound/log queue.

Only a compact heartbeat is automatic, every 30s. `usb_status` still requests
full current diagnostics. Queue loss is never concealed: cumulative total,
event and routine drops appear in status/heartbeat and a direct overflow notice
(on changes, at most once/second). Finite queues still cannot promise zero loss
under arbitrary event floods. The firmware retains recent state/counters rather
than treating a missing print line as device success/failure.

### Staged test after manual upload

Use the existing COM14 PowerShell upload/115200 monitor commands above. Keep
switch USB-C/data pins disconnected and preserve the two separate power paths.
After RESET verify EN6 LOW/OE41 HIGH/S40 LOW; switch power LED should be off.
`route_host` while power is OFF must reject. With intended external supply
present, send `on`, then `status`/`route_status`; the switch LED should turn on
and route stay OFF. Send `route_host`, `route_pc`, `route_off`, checking GPIO
levels. Values outside the design gate reject without relaxing the gate.
Send `off` while a route is requested; OE must be requested HIGH before EN LOW.
Send `on` again: route must still be OFF until a new route command.
Use `start`, scan/remove RFID, `tft_redraw` and `usb_status` alongside direct MAX
attach/removal. Record any drops and actual responsiveness. Neither route
command switches the current USB drive because data wires are disconnected;
limiter OFF does not remove power from that direct MAX device.
