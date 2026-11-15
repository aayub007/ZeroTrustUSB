# Wiring and assembly guide — verification gaps remain

This is a source audit, **not an electrically released wiring harness**. No schematic, net, GPIO or firmware was changed. The only available exported schematic is dated 2026-10-24. Live Electronics activation was rejected by automatic review under the prior mechanical-only restriction. The current board/schematic must therefore be compared before wiring or powering.

## Identified conflicts

- Old schematic `J_TPS2116_POWER` is 1=GND, 2=PC_USB_5V, 3=EXT_5V, 4=VOUT. Your requested current `J_TPS_POWER` is 1=VIN1, 2=GND, 3=VIN2, 4=VOUT. **Pins 1–3 conflict.**
- Old `J_TPS2116_CTRL` is 1=GND, 2=3V3, 3=PR1, 4=ST. Your requested `J_TPS_CTRL` is 1=MODE/3V3, 2=GND, 3=PR1, 4=ST. **Pins 1–2 conflict.**
- Current `src/main.cpp` uses I2C GPIO17/18, RFID SS8/RST7 and SPI12/11/13; ring GPIO42 with 16 LEDs. `src/speaker_feedback.cpp` uses audio GPIO16; `include/usb_switch_pins.h` uses OE14/select15. These differ from your supplied final-PCB GPIO baseline and the modeled #1643 12-LED ring. Firmware is preserved; do not wire the supplied baseline as if compatible with this build.
- ESP32 clone power source and physical header numbering are unresolved. Do not connect an assumed 5V or 3.3V pin. No official DevKit clone model is substituted.
- VEML7700 exact breakout, installed ESP32/header stack, microswitch configuration and final connector positions remain unverified. Existing mechanical models remain; missing models cannot be certified installed.
- The light-sensor firmware currently treats below 3 lux as tamper, which conflicts with the usual case-opening light-rise intent. No firmware edit was made. Rear cable holes and the open LED aperture also need an opaque sealing strategy if optical opening detection is required.

## Intended power and data diagram

`Electrical_Interconnection_Audit.svg` shows the user-specified intended architecture. The connector table labels every row from the available schematic and explicitly marks the conflicting TPS pin numbering. The generic cable cut allowances are provisional stock allowances, not measured routed lengths: current connector coordinates and installed plugs are missing.

External regulated5V -> TPS VIN1; PC USB VBUS -> TPS VIN2. On Pololu3729 usb09b, the USB-C VBUS is internally VIN2: do not add another independent supply there. TPS MODE=3V3, PR1=GPIO21 under the supplied baseline: HIGH selects VIN1 and LOW selects VIN2. ST is open-drain: existing 10kohm pull-up to3V3, HIGH/high-impedance=VIN1; LOW=VIN2 or shutdown. Verify that pull-up against the latest schematic.

TPS VOUT -> J_LIMIT_IN -> limiter -> J_LIMIT_OUT -> INA VIN+ -> INA VIN- -> monitored front USB VBUS and TS power. Common ground connects all logic/power modules. MAX host power remains separate from the switched front-port VBUS: do not tie the MAX socket VBUS to it.

Front D-/D+ -> TS common; TS HOST D-/D+ -> MAX data D-/D+; TS PC D-/D+ -> PC D-/D+. Preserve matched polarity, short paired routing and shielding/ground reference. Verify actual TS common/port1/port2 silkscreen and select truth table. Wire colour alone never establishes USB polarity.

RFID:3V3/GND/SS/RST/SCK/MOSI/MISO; TFT:documented supply/GND/CLK/MOSI/MISO/CS/DC; MAX:3V3/GND/MOSI/MISO/SCK/CS/IRQ/RST plus verified host-power input; VEML and INA logic:3V3/GND/SDA/SCL. Limiter:VIN/GND,VOUT/GND,3V3/GND/SDA/SCL/EN/FLT. PAM8302:VIN/GND/SD and filtered AUDIO->A+, A- input reference. Preserve the existing resistor/capacitor audio filter; do not bypass it. Speaker is OUT+ to OUT-; neither lead is ground. Ring:external5V/GND/DIN through existing330ohm resistor and0ohm jumper. Microswitch:existing signal/GND; verify COM/NO terminal choice.

## Pin-1 orientation

View PCB from component side with bottom-left origin, +X right,+Y up. Pin numbers in the table are schematic connector pin numbers, **not ESP32 physical header positions**. Locate pad1 using current board silk/square pad and an unpowered continuity check. The available old placement cannot establish current connector handedness; do not assign left/right wire order from this document. Module connections use silkscreen labels, not mirrored photo positions.

## Practical assembly sequence

1. Print/check the 1:1 template at actual size; confirm100mm scale line and all four actual PCB holes. Confirm8mm washers avoid copper, solder joints and nearby components.
2. Slice base floor-down, lid outer face-down; inspect every layer of thin skins, horizontal pilots and overhang supports. Remove supports before electronics. Try screws in spare material; do not force a pilot or split a boss.
3. Fit RFID, amplifier/speaker and the central PCB before elevated overhanging modules. PCB uses four nominalM3x8 screws with1mm-thick8mmOD washers; computed engagement5.4mm. Tighten evenly, just seated. No component should carry mounting force.
4. Install TPS on its two official-pattern M2 mounts, then elevated INA/Click/MAX/USB supports. Keep removable access. Remove these overhanging modules first when servicing the central PCB; a direct fully populated PCB lift is not established.
5. Assemble display and RGB into lid with existing retainers/hardware. Actual RGB ring revision must be resolved. Lid remains removable with four corner screws.
6. Before power, reconcile the wiring conflicts above against the current schematic/board. Label each cable at both ends with connector/pin and signal. Fit wiring with generous loose stock, then trim only after a physical dry fit.
7. Keep bundles out of screw cylinders, lid seam and antenna region; provide slack for lifting/disconnecting the lid. Do not force plugs into nominal passages. Add suitable strain relief and opaque seals after actual plug sizes are confirmed.
8. Check lid closes freely with all real headers, connectors and wires installed. Never use screws to compress an obstructed lid. Power tests and electrical validation are separate from CAD checks.

Sources: [Pololu3729](https://www.pololu.com/product/3729), [official mechanical resources](https://www.pololu.com/product/3729/resources), project schematic backup and unchanged firmware. Missing measurements and electrical conflicts prevent an unconditional ready-to-power claim.
