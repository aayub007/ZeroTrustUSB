# TPS2116 no-load manual test

Board: **Pololu #3729, usb09b**. MODE is hardwired HIGH at 3.3 V. PR1 HIGH requests VIN1; LOW requests VIN2. Startup deliberately requests **VIN2 / GPIO21 LOW**, with no automatic alternation. ST is open drain: HIGH is consistent with VIN1 selection; LOW can mean VIN2 or shutdown, not automatically a fault. These behaviours and the board input range of 1.6–5.5 V are documented by [Pololu](https://www.pololu.com/product/3729) and [TI](https://www.ti.com/lit/ds/symlink/tps2116.pdf).

| Signal | Connection |
|---|---|
| MODE | ESP32 3V3, hardwired; no MODE GPIO |
| PR1 | ESP32 GPIO21 |
| ST | ESP32 GPIO47, input only |
| ST pull-up | Existing external 10 kΩ between ST and MODE/3V3 |
| GND | ESP32/common GND |

The test initializes only Serial 115200, PR1 and ST. ST uses `INPUT`, preserving the external pull-up. Commands: `1` requests VIN1; `2` requests VIN2; `s` prints requested source, actual PR1 digital readback and raw ST; `h` prints help. A PR1 readback mismatch is reported. Neither a requested source nor a GPIO readback is a voltage measurement.

## 1. Current setup: ESP32 USB power only

Keep TPS VIN1/VIN2 **unpowered**, VOUT **unloaded**, and all other modules disconnected. With power off, verify the control wiring above, then power only the ESP32 through its programming USB cable. Use the [build/upload/monitor commands](../README.md), then press RESET with the monitor open. Expect the defined VIN2 request and PR1 LOW. Send `h`, `s`, `1`, `s`, `2`, `s` to exercise the controls.

The ESP32's USB cable does **not** power the TPS VIN1/VIN2 inputs. ST is not valid evidence of successful source switching while those inputs are unpowered; the external pull-up can produce a HIGH even with no working power path. No VIN1, VIN2 or VOUT voltage is measured by firmware. MODE/PR1/ST are control/status wires only.

## 2. Add VIN1 with power off during wiring

Turn the external supply OFF and disconnect ESP32 USB before changing wires. Use a regulated supply within the documented input range (normally regulated 5 V for this check). Connect its positive to TPS **VIN1**, negative to TPS **GND/common GND**. Keep VIN2 unpowered and VOUT connected only to the meter when measuring. Do not connect VOUT or external +5 V to ESP32 5Vin while its computer USB is connected.

Restore ESP32 USB, then enable the VIN1 supply. Send `1`, wait briefly, then `s`. VIN1 has actually been supplied only when the external source is connected and on; code cannot verify that fact.

## 3. Measure VIN1 and VOUT

Set the multimeter to **DC volts** with probes in COM and V/Ω jacks, not the current jack. Put black on common GND; touch red to VIN1 and record it. Then move red to VOUT and record it after requesting VIN1. Record the ST reading from `s`. Under no load, VOUT should be close to the selected powered input; measured voltages, wiring and status must be assessed together. Avoid bridging adjacent pins with the probe. Requesting an unpowered VIN2 is not a useful success test.

## 4. Add VIN2 later

Turn supplies off and disconnect ESP32 USB before wiring. Connect the second appropriately regulated source to **VIN2/GND**, **or** use the carrier's USB-C power connector for VIN2. **On Pololu #3729 the USB-C VBUS is internally connected to VIN2: never connect independent supplies to USB-C and VIN2 simultaneously.** Keep VIN1 and VIN2 positive rails separate except through the mux; share GND. This is confirmed by the [Pololu pinout](https://www.pololu.com/product/3729).

Power the ESP32 and both intended TPS inputs, keeping VOUT unloaded. Measure each input to common GND. Send `1`, then `s` and measure VOUT; repeat with `2`. Record status after settling. A powered VIN1 request should be consistent with ST HIGH; VIN2 is consistent with ST LOW, but LOW alone does not establish an operating output. Unexpected results require checking actual input/output voltages, MODE and PR1 wiring rather than calling every LOW a fault.

## 5. Record results

| Condition / command | Measured VIN1 (V) | Measured VIN2 (V) | Measured VOUT (V) | Requested source / PR1 readback | ST | Load |
|---|---|---|---|---|---|---|
| ESP32 USB only / startup | | | | VIN2 / LOW | | None |
| VIN1 powered / `1` | | | | | | None |
| Both inputs powered / `1` | | | | | | None |
| Both inputs powered / `2` | | | | | | None |

This is a **no-load functional check**. A loaded test needs a deliberate load and checks for voltage drop, current and heating; it is not part of this first test. A multimeter shows steady DC readings and does not verify seamless switching transients; that requires suitable time-resolved measurement. No physical test or upload is claimed by this repository cleanup.
