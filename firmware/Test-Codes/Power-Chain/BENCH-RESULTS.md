# Observed bench results ? 2026-11-07

**Final GPIO-only test: PASS, 18/18 host checks. On-device isolated policy checks:
PASS 15/15.** Build and upload succeeded for `power_chain` only, COM14 at 115200.
No filesystem upload, format, storage write, short or overload test occurred.

## Observed readbacks

| Step | OE41 | S40 | EN6 | Result |
|---|---|---|---|---|
| Startup | HIGH | LOW | LOW | Disabled |
| `route_host` while power OFF | HIGH | LOW | LOW | Correctly rejected |
| First `on`, full qualification | HIGH | LOW | HIGH | Route stays OFF |
| `route_host` | LOW | LOW | HIGH | HOST GPIO request/readbacks PASS |
| `route_status` after ~0.8s | LOW | LOW | HIGH | HOST remains requested |
| `route_off` | HIGH | LOW | HIGH | Data-path disable requested |
| `route_pc` | LOW | HIGH | HIGH | PC GPIO request/readbacks PASS |
| `route_status` after ~0.8s | LOW | HIGH | HIGH | PC remains requested |
| `route_off` | HIGH | HIGH | HIGH | S retained, OE disabled |
| `off` | HIGH before EN LOW | HIGH | LOW | Power shutdown sequence PASS |
| `route_pc` while OFF | HIGH | HIGH | LOW | Correctly rejected |
| Second `on`, full qualification | HIGH | HIGH | HIGH | No automatic route restoration |
| HOST, then direct `off` | HIGH before EN LOW | LOW | LOW | Active-route shutdown sequence PASS |
| End of runner | HIGH | LOW | LOW | Limiter OFF, port closed |

These are actual ESP32 GPIO readbacks and software write ordering, not measured
internal-switch continuity, physical timing, isolation or successful USB traffic.
Host-observed OFF-command-to-sequence-log intervals were 15?31ms; these include
UART/USB/host scheduling and are not physical OE/EN timing measurements. The
runner's 156ms capture interval includes its deliberate 140ms post-response drain
and must not be presented as GPIO shutdown latency.

## Actual ADC evidence

- User meter readings: external rail **4.95V**, Click VEXT+ **4.94V**.
- Later live Serial status before final test: VIN- **4.884V**, raw `0x262A`,
  EN6 HIGH, FLT7 HIGH; no fabricated/clamped reading.
- Final powered raw samples captured: **4.860?4.944V**.
- First clean window: n10/span450ms, min4.860/max4.940/mean4.8968V.
- Second clean window: n10/span449ms, min4.876/max4.944/mean4.9064V.
- Both cycles reported STARTUP QUALIFICATION before READY. Manual on-to-READY
  log acknowledgements were approximately 0.45?0.47s; UART scheduling applies.
- The earlier 2.600V startup observation was **not reproduced in this final
  hardware run**. The on-device isolated policy fixture verified that such a
  sample is retained in min/max/mean, blocks startup qualification, and rolls
  out normally before a new route can qualify. It is not substituted into live data.
- Limits remain 4.75?5.25V. CAL0x1000/config0x3E1F and the validated CNVR/raw
  source, stale rejection and active-route sustained-fault policy are retained.

Earlier captures did show EN6 HIGH with actual raw bus `0x0002`/0.000V for 12s.
Those runs correctly blocked routes and returned power OFF. After the input
measurements, the unchanged uploaded firmware measured 4.884V and both final
power cycles qualified. The cause of the temporary zero branch voltage is not
established; retain those logs if it recurs. They were not bypassed or relabelled
successful (`.pio/zero-voltage-manual-route-*`, `.pio/second-zero-manual-route-*`).

## Direct MAX USB evidence

Controller REVISION0x13, OSCOK observed and host initialized. The final run
actually completed Kingston VID0951/PID1666, manufacturer Kingston, product
DataTraveler 3.0, SET_CONFIGURATION result0, all-class-ready1 and MSC-ready1.
The drive remained attached across GPIO route changes and limiter OFF, consistent
with the disconnected switch data pins and separately powered direct MAX path.
USB log status: dropped total0/events0/routine0, trace-suppressed49.

This does **not** verify switched USB routing, computer passthrough, flash-drive
power cutoff, flash-drive current or current-limit performance. INA measures
the resistor/switch branch. TFT initialization commands/reader startup are logged;
physical display appearance or a new RFID tap was not inferred from them.

## Files/evidence

- `.pio/manual-route-upload.log`: successful selected-environment upload and hash verification.
- `.pio/manual-route-serial.log`: complete timestamped final hardware capture.
- `.pio/manual-route-results.json`: 18 check results with actual response lines.
- `run_gpio_test.py`: explicit, repeatable bench runner; leaves output OFF in finally.
- `MANUAL-ROUTE-TEST.md`: code behavior and exact next PORT1 data-interposer wiring test.

The first isolated test fixture used `word`, colliding with Arduino's word(...)
macro. It failed before power was requested. Renaming it encodeSample, rebuilding
and uploading produced PASS15/15 on every subsequent run. That failed-run log is
preserved in `.pio/first-attempt-manual-route-*`; no live samples were simulated.

No hardware fault was deliberately injected. Stale/invalid/high/low/startup/gap/
rollover behavior was checked on the ESP32 using isolated local-window fixtures.
Real active-route electrical-fault timing/protection remains unverified.

### Selected final serial evidence

```text
   0.812s [route] Requested=OFF | OE41=HIGH S40=LOW (actual GPIO readbacks) | limiter power requested=OFF EN6=LOW
   1.297s [MSC] Discovery complete | address=1 | MSC-ready=1 | LUN count=1 | no filesystem mounted
   1.312s [USB] ENUMERATION SUCCESS / ALL CLASS SETUP COMPLETE | address=1 | USB-configured=1 MSC-ready=1
   3.484s [output sequence] OE41_before_EN_LOW=HIGH | OE41_after=HIGH EN6_after=LOW | GPIO readbacks, not measured isolation
   3.641s [policy_test] PASS 15/15 | isolated synthetic math fixtures; live ADC/GPIO/I2C untouched
   3.812s [route] Requested=OFF | OE41=HIGH S40=LOW (actual GPIO readbacks) | limiter power requested=OFF EN6=LOW
   4.812s [qualification] READY: 10/10 fresh samples within 4.75..5.25 V; route stays OFF until explicit command
   5.453s [route] Requested=OFF | OE41=HIGH S40=LOW (actual GPIO readbacks) | limiter power requested=ON EN6=HIGH
   5.625s [route sequence] OE41_before_S=HIGH -> S40=LOW -> OE41=LOW | explicit HOST/PORT1 request, GPIO ONLY
   5.641s [route] Requested=HOST/PORT1 | OE41=LOW S40=LOW (actual GPIO readbacks) | limiter power requested=ON EN6=HIGH
   6.625s [route] Requested=HOST/PORT1 | OE41=LOW S40=LOW (actual GPIO readbacks) | limiter power requested=ON EN6=HIGH
   6.797s [route] Requested=OFF | OE41=HIGH S40=LOW (actual GPIO readbacks) | limiter power requested=ON EN6=HIGH
   6.937s [route sequence] OE41_before_S=HIGH -> S40=HIGH -> OE41=LOW | explicit PC/PORT2 request, GPIO ONLY
   6.953s [route] Requested=PC/PORT2 | OE41=LOW S40=HIGH (actual GPIO readbacks) | limiter power requested=ON EN6=HIGH
   7.937s [route] Requested=PC/PORT2 | OE41=LOW S40=HIGH (actual GPIO readbacks) | limiter power requested=ON EN6=HIGH
   8.109s [route] Requested=OFF | OE41=HIGH S40=HIGH (actual GPIO readbacks) | limiter power requested=ON EN6=HIGH
   8.266s [output sequence] OE41_before_EN_LOW=HIGH | OE41_after=HIGH EN6_after=LOW | GPIO readbacks, not measured isolation
   8.437s [route] Requested=OFF | OE41=HIGH S40=HIGH (actual GPIO readbacks) | limiter power requested=OFF EN6=LOW
   9.437s [qualification] READY: 10/10 fresh samples within 4.75..5.25 V; route stays OFF until explicit command
  10.062s [route] Requested=OFF | OE41=HIGH S40=HIGH (actual GPIO readbacks) | limiter power requested=ON EN6=HIGH
  10.234s [route sequence] OE41_before_S=HIGH -> S40=LOW -> OE41=LOW | explicit HOST/PORT1 request, GPIO ONLY
  10.234s [route] Requested=HOST/PORT1 | OE41=LOW S40=LOW (actual GPIO readbacks) | limiter power requested=ON EN6=HIGH
  10.391s [output sequence] OE41_before_EN_LOW=HIGH | OE41_after=HIGH EN6_after=LOW | GPIO readbacks, not measured isolation
  10.547s [route] Requested=OFF | OE41=HIGH S40=LOW (actual GPIO readbacks) | limiter power requested=OFF EN6=LOW
  10.734s [address 1] connected=1 USB-configured=1 all-class-ready=1 MSC-expected=1 MSC-ready=1 enum-failure-reported=0 SET_CONFIG-result=0x00 (FF=not observed) | age=9482 ms
  10.750s [USB descriptor address=1] VID=0951 PID=1666 | manufacturer=Kingston | product=DataTraveler 3.0
  10.797s [USB logs] dropped total=0 events=0 routine=0 | trace suppressed=49 (not queued); no authorization success claimed
  12.750s [output sequence] OE41_before_EN_LOW=HIGH | OE41_after=HIGH EN6_after=LOW | GPIO readbacks, not measured isolation
```
