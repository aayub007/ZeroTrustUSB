# GPIO21 routing investigation, 2026-10-28

Scope: ina219-diagnostic only, ESP32-S3 Arduino2.0.17. External5V OFF,
PR1 disconnected as instructed. No connected/loaded output test was performed.
Main firmware and all GPIO assignments are unchanged.

## Source audit

The environment compiles only src/ina219_diagnostic.cpp. The link map contains
that source and the Arduino framework loop entry, not the project's src/main.cpp,
USB inspector or speaker sources. The framework's own main.cpp.o is expected.
GPIO21 is configured only by the diagnostic's PR1 helper; there is no compiled
HIGH command. Test-Codes/TPS2116_POWER.cpp has an excluded historical HIGH command.
Wire is explicitly initialized SDA17/SCL18/100kHz. Adafruit BusIO calls Wire.begin
again, but installed Wire.cpp returns early when that controller is initialized;
it does not move that running bus to GPIO21. The board variant uses SDA8/SCL9
as defaults, Serial TX43/RX44 and RGB48; none aliases GPIO21.

## Driver behavior and limits of the old logs

Arduino pinMode calls gpio_config. ESP-IDF GPIO configuration selects digital
GPIO function, deinitializes RTC ownership on RTC-capable pins and configures
input/output and open-drain behavior. digitalWrite writes the output latch;
digitalRead reads the input path. Neither a LOW latch nor GPIO_ENABLE alone
establishes physical drive strength or a voltage at an external board connector.

Sources: installed Arduino esp32-hal-gpio.c, Wire.cpp, ESP32-S3 pins_arduino.h,
SDK GPIO/IO_MUX/RTC register headers, and upstream Espressif references:

- https://github.com/espressif/esp-idf/blob/v4.4.7/components/driver/gpio.c
- https://github.com/espressif/esp-idf/blob/v4.4.7/components/hal/esp32s3/include/hal/gpio_ll.h

## Captured baseline and change

PR1-MUX v3 first executes the previous v2-style setup and captures its state
before applying the explicit software-output routing. Startup capture:

| Field | v2-style baseline | v3 explicit routing |
| --- | --- | --- |
| IO_MUX raw | 0x00001A00 | 0x00001A00 |
| MCU_SEL | 1 (digital GPIO) | 1 |
| Input enable | 1 | 1 |
| Pull-up/down; sleep-select | 0/0; 0 | unchanged |
| Matrix raw | 0x00000100 | 0x00000500 |
| OUT_SEL | 256 (SIG_GPIO_OUT_IDX) | 256 |
| OUT inversion; OE inversion | 0; 0 | 0; 0 |
| OEN_SEL | 0 | 1 (software output-enable control) |
| RTC mux; hold | 0; 0 | 0; 0 |
| Open drain | 0 | 0 (push-pull) |
| GPIO_ENABLE21; OUT21; IN21 | 1; 0; 0 | 1; 0; 0 |

The OEN_SEL difference is a real omitted detail, not proof that baseline0 caused
the connected failure: baseline also read LOW here. No wrong peripheral signal,
inversion, RTC ownership, hold or other HIGH-writing code was observed in this
disconnected run. The reported connected HIGH/LOW-latch discrepancy remains
unreproduced under these constrained test conditions. Wiring, external drive,
ground reference and a damaged output cannot be distinguished from this capture.

## Implementation and validation

The helper explicitly configures push-pull input/output (input sensing alongside
output), normal GPIO routing, software OE selection, no inversion/pulls/hold,
and LOW latch. A full-state guard now checks mux, matrix, RTC ownership, hold,
sleep-select, input-enable, output-enable, open-drain and latch, logging the
snapshot BEFORE repairing a mismatch. An input HIGH alone is reported rather
than silently rewritten or treated as a valid VIN2 selection. Periodic snapshots
retain all fields along with INA219 and ST diagnostics.

Build/upload succeeded on COM14. Startup plus14 seconds of repeated readings
showed stable routing above, input LOW, latch LOW and OE enabled, including after
INA219 reinitializations. No conflict-restoration messages occurred. INA219 was
FOUND/config0x399F; observed bus0.008..0.016V, ST HIGH with external power off.
Raw capture: .pio/tps-pr1-mux-audit.log. Serial capture closed and COM14 released.

Keep external5V OFF and PR1 disconnected. No output-current, analog-voltage,
connected PR1 or powered TPS selection verification is claimed.
