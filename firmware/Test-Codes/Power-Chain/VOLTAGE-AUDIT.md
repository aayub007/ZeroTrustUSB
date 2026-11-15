# INA219 voltage-gate diagnosis

**Revision note:** The locked-OE diagnosis-only mode described below is the preserved prior revision. The current [manual GPIO test](MANUAL-ROUTE-TEST.md) permits explicit route commands after full clean-window qualification. Its measurement pipeline, limits and calibration remain the same. See [bench results](BENCH-RESULTS.md) for actual observations.

This revision is a **diagnostic build**. Switch OE41 is forced HIGH at startup
and during service. `route_host`/`route_pc` explicitly reject enabling data.
Leave switch USB-C and D+/D- physically disconnected. `on` still powers the
resistor plus switch board; `off` requests OE HIGH before EN LOW without any
I2C read, conversion wait or logging before those GPIO writes. Direct MAX USB
power/data remains its separate existing path; this does not cut its VBUS.

The observed discrepancy is not declared resolved, and no upload or new physical
measurement was performed. Keep the fixed supply and probe INA219 VIN- relative
to the same common ground used by INA219, with the same load and power state.
A meter measurement at the adapter is not necessarily the same node/time.

## Inspection findings

- Installed library: Adafruit INA219 1.2.3. Its bus getter reads a big-endian
  16-bit word, shifts right three and multiplies by 4mV. This conversion is
  correct; CNVR/OVF must not be interpreted as voltage bits.
- 5.264V corresponds to count 1316, or a bus word of `0x2922` with CNVR set and
  OVF clear. 5.240V is count 1310: a difference of **24mV/six ADC steps**, about
  0.46%. That alone does not prove a software error or a noise spike.
- TI specifies 4mV bus resolution and finite measurement accuracy. Meter
  accuracy, INA219 grade/temperature, supply ripple, grounding and measurement
  location/time remain unverified. Averaging reduces some variation; it does
  not correct a systematic gain error, establish actual voltage, or justify an
  invented calibration offset.
- Previously status and routing called the bus getter separately, then read a
  different bus-register word for OVF. The logged voltage and flags could be
  from different conversions. No CNVR check established a newly completed
  conversion, and the routing sample was independent of the displayed value.
- **No concurrent I2C caller was found**: all Wire/INA/VEML accesses are in the
  main loop; USB/RFID/TFT workers use SPI or copied snapshots, not Wire. No new
  worker accesses I2C and no I2C mutex is needed with this ownership. The SPI
  mutex, host servicing, role-free RFID and unrelated pin assignments remain.

## ADC averaging and unchanged calibration

The installed header defines ADC averaging constants, but the public class has
no averaging setter. Its `setCalibration_32V_2A()` writes config `0x399F` and
calibration `0x1000`; bus and shunt are initially single 12-bit conversions.

Initialization still calls that preset and verifies its readback, then performs
a checked write of **only BADC bits 10:7** to the library's documented
`INA219_CONFIG_BADCRES_12BIT_16S_8510US` value. Expected config is now **0x3E1F**.
Readback of config and calibration is required. Bus range 32V, shunt gain/range,
single 12-bit shunt conversion, continuous shunt+bus mode and calibration
**0x1000** are unchanged. No MCP4561 payload or EEPROM writes occur.

Bus averaging: 16 samples, **8.51ms nominal**. Shunt: one 12-bit sample,
**0.532ms nominal**. Continuous cycle totals approximately **9.042ms nominal**;
these are datasheet timings, not a measured deadline. Initialization allows
20ms settling; the nonblocking sampler polls every 50ms and requires CNVR.
There is no busy-wait/sample-output loop or delay while holding I2C/SPI locks.

## One validated measurement source

Only `serviceVoltage()` reads INA measurement registers now. It checks config
and calibration, reads bus **once**, checks that same word's CNVR, OVF and
reserved bit, then reads shunt/current/power. Reading power last consumes CNVR
as specified in the register section. A missing CNVR does not create a sample
or refresh its timestamp. A stuck/not-ready converter ages into STALE.

The conversion is the unmodified integer `millivolts = (raw >> 3) * 4`.
Status, TFT, raw logging, window statistics and routing qualification all consume
the same accepted record/timestamp. They never invoke a separate bus getter or
substitute a clamped/rounded/zero voltage. Flags and bus value come from the same
word. The companion registers are sequential, not an atomic simultaneous
current/power/voltage snapshot; continuous conversions can advance between reads.
Preserved current/power scaling for CAL0x1000 is 0.1mA and 2mW per register count;
shunt scaling is 0.01mV. Runtime getters that rewrite calibration are no longer
called; config/CAL are checked each sample instead of silently repairing resets.

Any failed read, OVF, unexpected config/CAL/reserved bits invalidates the record,
resets the window and requests routing OFF. If power is requested ON, it uses
the existing communication-failure shutdown policy (OE HIGH, then EN LOW).
Automatic sensor recovery never enables power or a route. A record over **150ms**
old is rejected/reset, not relabelled fresh. UART/I2C scheduling is not zero
latency; an individual Wire transaction still has the existing 25ms timeout.

## Window, classification and filtering delay

- Limits remain **4.75–5.25V inclusive**. Integer comparisons use 4750/5250mV;
  the mean uses the exact integer sum/count comparison before display rounding.
  There is no calibration offset, clamping or widened threshold.
- A rolling **10-sample** window spans approximately **450ms** at 50ms polling.
  Every accepted raw word is retained in the statistics, including excursions.
  Logs include raw hex, ADC count, flags, voltage, timestamp/age, n, actual span,
  min, max and mean. Partial windows report their actual count/span, not a fake
  full-window average.
- A latest out-of-range value without sustained evidence is **TRANSIENT HIGH/LOW
  / HOLD**. Transient is an observation category, not proof it is electrical
  noise, and it never qualifies a new route. Incomplete windows also cannot
  qualify routing.
- **SUSTAINED HIGH/LOW** means either three consecutive same-side out-of-range
  readings (nominally **100ms from first to third**) or a complete ten-sample
  window mean outside the same limits. A consecutive excursion is not hidden
  by an otherwise in-range mean. Under nominal polling, a sustained change can
  take roughly 9ms ADC latency + up to 50ms to first poll + 100ms confirmation;
  a mean-based decision can take the window duration. Jitter adds delay; actual
  sample/window timestamps are logged. A gap >150ms discards the window.
- Failure/staleness bypasses this debounce. Recovery does not restore a route.
  In this build **no filter verdict ever lowers OE**, including IN RANGE.
- Off-state near-zero readings are expected if the rail is unpowered; an
  out-of-range classification then is not a claim of a powered-board fault.

The sampler always runs regardless of full-report `start`/`stop`. Raw/window
logging starts ON: `voltage_stop` reduces log volume without stopping sampling,
validation or safety interlocks. `voltage_start` resumes raw logs;
`voltage_status`, `status` and `route_status` show the same cached evidence.
Light start/stop behavior remains as before. Periodic `start` reports are now
compact (fresh cached INA/statistics, light and GPIO summary), rather than
repeating the large manual-status explanations every second. Full details remain
on manual `status`/`route_status`/`usb_status`. This reduces self-induced UART
backpressure. A long manual dump or slow/unread UART can still delay the main
loop; if evidence ages past 150ms, the window is deliberately reset instead of
pretending the samples remained fresh.

## Validation and next capture

Compile-time checks exercise the actual decode/classification functions: flag
masking and 5.264V conversion, gate boundaries, single excursion, three repeated
excursions with in-range mean, sustained mean, incomplete window, invalid and
stale records. Build validation is not physical ADC/filter timing verification.

After a manual upload, use Serial Monitor at 115200 and press RESET. Keep USB
switch data disconnected. Confirm OE HIGH and limiter initially OFF. With the
intended external supply and monitored load present, send `on`; leave route
commands rejected. Capture at least 10 seconds of `[voltage]` lines while the
meter probes INA VIN-/common GND. Send `voltage_status`, `status`, `route_status`,
then `off`. Record whether excursions are isolated, persistent bias, or sustained
changes; compare min/max/mean with the meter reading and actual node/load. Do
not conclude the issue is fixed without that capture.

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e power_chain
& $pio run -e power_chain -t upload --upload-port COM14
& $pio device monitor -e power_chain --port COM14 --baud 115200
```

No filesystem upload is needed. External +5V must not feed ESP32 5Vin while
computer USB powers the ESP32. Preserve the separate direct-MAX power path.

Sources: [TI INA219 datasheet, ADC Table 5 and bus-register section 8.6.3.2](https://www.ti.com/lit/ds/symlink/ina219.pdf),
installed `Adafruit INA219/Adafruit_INA219.h` and `.cpp`, version 1.2.3.
