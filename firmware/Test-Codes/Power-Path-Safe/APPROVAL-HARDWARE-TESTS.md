# Integrated ZeroTrustUSB hardware verification

Current integrated environment: `power_path_safe`. Build checks are not physical
test results. Checkpoint: `revisions/before-complete-integration-20261113.zip`.
No new firmware has been uploaded as part of this integration.

## Connections and unchanged settings

I2C SDA4/SCL5; limiter EN6/FLT7; TPS PR1=21/ST=47; TS3 S40/OE41;
SPI MOSI16/SCK17/MISO18; RFID CS8/RST9; TFT CS10/DC11/RST=-1,
rotation 1; MAX CS12/IRQ13/RST14; ring GPIO42, 12 GRB LEDs.
GPIO2 was unused and now reads the Omron NO contact (COM at GND).
GPIO15 belongs only to the speaker: 1 kΩ series into A+, 0.1 µF to
common GND after the resistor; A− at GND. Neither speaker output is grounded.

Voltage window remains 4.25–5.25 V. MCP4561 volatile WIPER0 remains
0xEA (provisional nominal 0.4 A, not bench verified); EEPROM unchanged.
INA219 calibration remains the library 32 V/2 A preset for 0.1 Ω.
Diagnostic m is still 30 seconds; inspection and admin-decision phases
are bounded at 120 seconds each. PC access ends manually after safe eject,
or immediately on removal/fault/tamper.

## Short staged test — complete one step before advancing

1. Boot with no USB inserted. Confirm OE41 HIGH, EN6 LOW, GPIO2 HIGH,
   no sound, dashboard connected. Press/release the empty insertion switch:
   only inserted/removed state may change; power must stay OFF.
2. Insert a drive. Confirm GPIO2 LOW after debounce automatically starts
   external VIN1/MAX inspection without a card tap;
   verified wiper, fresh INA/FLT checks still gate data.
3. Inspect the actual descriptors; pending state is yellow. An employee
   cannot approve. Tap an unknown card: rejected, wrong-card sound once,
   output OFF. Repeat inspection and deny from authenticated admin console:
   denied sound once, red, data OFF before power.
4. Repeat and approve the displayed insertion (configured admin card
   63:DE:5E:F6 or authenticated console). Confirm MAX data disconnect,
   output OFF during source change, VIN2 request, fresh checks, then PC route.
   Approved sound once; blue briefly then green. Verify Windows enumeration.
5. While PC is active, physically remove the drive. Confirm prompt OE HIGH
   before EN LOW, cleared approval, removal event, unexpected-removal audio
   once. Reinsert: old decision must fail and employee/inspection/admin
   decision must be repeated. Saved rules cannot bypass that decision.
6. Repeat removal during MAX inspection. Confirm OFF; no automatic restart.
   Test contact bounce and repeated drive changes: no repeated approved
   sounds or replay of an earlier insertion decision.
7. Leave an inspection/decision unanswered: timeout returns OFF. Reboot
   with the switch pressed: no route or session approval may resume.
8. Raise light above configured threshold (default 150 lux). Confirm
   tamper shutdown and one wrong-card/tamper sound; return light to safe
   level and use admin unlock. Restart still requires employee inspection.
9. In a controlled test fixture only, simulate FLT LOW or a failed/
   out-of-window INA sample. Confirm data-off-before-power and cleared
   approval. Never create a live short or overload to test this.
10. Normal PC shutdown: eject in Windows, then admin end-access confirmation.
    Test audio buttons independently: authorization and route must not change.
    Anonymous or expired-session sound/settings/approval requests must reject.
11. Check TFT readability during insertion/RFID/USB activity. Use Redraw TFT
    while OFF. Check lux, RGB, both INA graphs, graph gaps and stale state.

## Limitations

The mechanical switch must actually release between plugs to detect a swap.
A stuck/held contact does not establish physical device identity. Initial
contact opening fails safe immediately; insertion state debounces for 30 ms.
Card UIDs and configured VID/PID/manufacturer/product fields are copyable.
Every insertion starts fresh MAX inspection. A saved matching USB requires an
employee card; an unknown USB requires admin approval and is saved on approval.
HTTP/AP and a local admin session are prototype security, not cryptographic
device verification. Descriptor inspection performs no file/malware scanning.

Speaker uses the prior software sample timer, 8 kHz PCM, 156.25 kHz PWM,
low default 25% volume. Event queue has one prioritized slot; tamper/wrong
card takes priority. Hardware-timer ISR playback was not reintroduced.
The RC filter does not establish that audio noise is fixed.

## Automated checks

`node --test Test-Codes/Power-Path-Safe/tests/dashboard.test.cjs`
runs frontend behavior plus source-level integration assertions. The normal
firmware build compiles the constexpr insertion-policy regressions in
`insertion_policy.h`; these verify authorization predicates, not electrical timing.
Local screenshots use explicitly labelled synthetic fixtures, never MCU telemetry.
