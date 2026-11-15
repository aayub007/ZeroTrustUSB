# Manual GPIO route-control bench test

Current mode: `VOLTAGE_DIAGNOSTIC_ONLY=false`, **MANUAL GPIO**. This is not the
dashboard firmware. `power_chain` selects this directory's `main.cpp` only.
Switch USB-C and every data connection remain physically disconnected during
the GPIO test. No computer passthrough, device power cutoff, traffic routing,
authorization or current-limit performance is established by these tests.

## Qualification and failure behavior

- Startup OE41 HIGH, S40 LOW, EN6 LOW. `on` requests power and clears route
  qualification; it never enables a route, including after a prior fault.
- The same validated INA219 pipeline, CAL0x1000, bus16x ADC averaging and
  unchanged 4.75–5.25V limits are retained. It polls every 50ms; evidence older
  than 150ms is stale. INA/I2C failure still disables OE before EN.
- A new route needs ten consecutive fresh in-range samples: all ten values
  in the rolling window must be inside the limits. An in-range latest sample
  or mean alone cannot authorize a new route. There is no fixed settling delay
  that discards startup samples.
- Raw startup samples stay in the min/max/mean until normal rollover. For
  example, 2.600V followed by nine 4.892V samples has out-of-range mean evidence,
  but is reported as **STARTUP QUALIFICATION**, not an active-route fault.
  The next clean sample completes a ten-clean-sample window. GPIO OE remains
  HIGH until an explicit, successful route command.
- Phase text distinguishes POWER OFF, STARTUP QUALIFICATION, QUALIFIED/ROUTE
  OFF, ACTIVE ROUTE MONITOR, REQUALIFY and ROUTE FAULT/MANUAL RETRY. Raw evidence
  (including SUSTAINED LOW) remains visible separately from the phase.
- Once enabled, an active route retains the documented transient debounce:
  three same-side out-of-range samples or a full-window out-of-range mean
  disables routing. Stale/invalid evidence and GPIO mismatch fail closed.
  Fault recovery never automatically restores a route. A manual retry still
  needs a complete clean window. Power-off raw zero readings are not labelled
  a powered-device fault.
- Route commands request OE HIGH, check disabled readback, select S, check S,
  then request OE LOW, with the individual test's 10us gaps. Sequence logs
  record actual GPIO readbacks. Power-off captures OE readback before writing
  EN LOW, then reports final OE/EN readbacks. This is not a physical timing or
  isolation measurement.

Pins remain EN6/FLT7, PR1=21/ST47, SDA4/SCL5; OE41/S40; SPI SCK17/MISO18/
MOSI16, RFID CS8/RST9, TFT CS10/DC11 with verified reset -1, MAX CS12/IRQ13/
RST14. The dashboard's other pin mapping is not used.

## Repeatable test runner

`policy_test` runs 15 isolated local-window software checks on the ESP32. It
does not modify live readings, I2C registers, GPIOs or the real voltage window.
It covers startup-low retention, clean-window qualification, dirty-window
rejection, transient/sustained evidence, stale/invalid rejection, long gaps
and millis rollover. It is rejected while a route is active. No electrical
short, overload or simulated live sensor sample is used.

The Python runner opens COM14 at 115200, resets for startup capture, runs the
policy checks, verifies rejection while power is OFF, then requests `on` and
waits up to 12 seconds for actual qualification. It aborts without enabling a
route if that fails. It executes HOST/OFF/PC/OFF/OFF and a second power-on/active
HOST/OFF cycle to check no automatic restoration and OFF sequencing. A `finally`
block requests power OFF and closes COM14 on success or failure.

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
$python = "$env:USERPROFILE\.platformio\penv\Scripts\python.exe"
& $pio run -e power_chain
& $pio run -e power_chain -t upload --upload-port COM14
& $python Test-Codes/Power-Chain/run_gpio_test.py --execute --port COM14 --baud 115200
```

Close other monitors first. No filesystem upload is needed. The runner defaults
to `.pio/manual-route-serial.log` and `.pio/manual-route-results.json`; use
`--log`/`--result` to preserve another run. It refuses to execute without the
explicit `--execute` flag. Ensure the documented GPIO-only wiring before use.
External +5V must not feed ESP32 5Vin while computer USB powers the ESP32.

## Evidence and remaining limits

The final observed result is recorded separately in `BENCH-RESULTS.md`. Build
success and policy-test success are separate from actual GPIO readbacks. A
failed qualification is not a reason to bypass the gate. The resistor/switch
branch must actually receive supported voltage before route testing can proceed.

The original pre-change sources/configuration/README/audit and SHA256 manifest
are recoverable in `revisions/before-manual-route-20261107T221415Z.zip`.
Individual tests, dashboard, credentials, USB host implementation, pot/EEPROM
settings and PlatformIO environment configuration are preserved.

## Next test for actual USB data routing

Use a **data-only insertion into the existing MAX-to-drive connection**, with
all power OFF while wiring. Break the direct D+/D- connection; do not parallel
the switch across an existing direct data path. Connect:

| Connection | Destination |
|---|---|
| MAX host D+ / D- through a breakout/data interposer | Switch PORT1 D1+ / D1- |
| Switch common D+ / D- | USB device socket D+ / D- |
| MAX USB VBUS and common GND | Device VBUS/GND directly, preserving its separate power path |
| Switch board 5V | Remains INA219 VIN-; do not connect MAX VBUS to this rail |
| Switch PORT2 and USB-C | Leave disconnected for the first data test |

The interposer must separate data and power conductors so it does not join the
MAX's separately powered VBUS to the switch's monitored shared 5V rail. Keep
the switched D+/D- wiring short. Use the existing drive as the only peripheral.
After power/qualification, `route_host` should produce a real MAX attachment
and completed enumeration; `route_off` should produce removal while drive VBUS
remains powered. That test establishes the PORT1 data path only, not PORT2,
computer access, flash-drive current measurement or protection. Do not connect
a computer/PORT2 until this staged PORT1 path and VBUS isolation are checked.
