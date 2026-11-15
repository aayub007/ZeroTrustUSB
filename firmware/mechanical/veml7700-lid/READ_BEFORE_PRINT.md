# VEML7700 lid mount and RGB light shielding — 2026-11-06

This package supersedes the prior speaker/port ZIP. **Print only PRINT_Base_mm.stl and PRINT_Lid_mm.stl**, in separate jobs. The sensor hood, four mounting bosses and seam light channel are integral with the lid. A small mating occluder/ramp is integral with the base. There is no separate printed sensor bracket or cap.

## Sensor and source geometry

The modeled board is **Adafruit #4162 standard/top-view VEML7700 STEMMA QT**, matching the linked guide's default board and the user's description of two QT sockets and a five-pin row. The distinct right-angle #5378 is not substituted as the installed board. Confirm the physical sensing-window direction before printing; connector count alone does not distinguish them.

- PCB25.4 x17.78mm, modeled1.57mm thick. Four source mounting holesD2.5 at(2.54,2.54),(22.86,2.54),(2.54,15.24),(22.86,15.24)mm.
- Native PCB outline, drill pattern and sensor XY come from Adafruit's4162 PCB CAD. Common connector/passive STEP bodies are reused without scaling from Adafruit's5378 CAD only where their package and XY match4162. The5378 PCB and its right-angle sensor body are excluded.
- The4162 sensing package is a simplified source-footprint6.8 x3mm box with a conservative3mm height; this is **not a complete manufacturer4162 STEP** or a measured optical window. Installed headers/connector revision remain unverified.
- Four nominalM2x6 screws,1.6mm pilots5mm deep, nominal4.43mm engagement. Screw heads are underneath the board; actual printed pilot fit/hardware must be checked.

## How the optical chamber works

The sensor is on the **inside of the lid**, with its sensing face looking into an opaque chamber toward a rear-seam light channel. There is no permanent external sensor window. In the nominal closed position, the rear wall and base occluder block outside light. Lifting the lid opens the seam light path. The channel floor stops before the fixed tongue so the lid is not mechanically trapped.

The complete board is shrouded because the real QT sockets and nearby components leave inadequate room for a reliable sensor-only printed wall. The PCB backside/perimeter and cable entries must therefore be made opaque. The board's own green ON LED is inside the chamber and must be covered, not electrically modified.

**Required optical consumables, excluded from print STLs:**

1. Nonconductive opaque cover over the board LED labelledON. Leave the VEML7700 sensing window uncovered. Do not cut the LED jumper or change the circuit.
2. Opaque formed backing/perimeter closure below the PCB and its screw heads. This blocks PCB/via/header-hole light leaks and case reflections. Its thin CAD shape is a nominal tape/foam reference, not a printable part or verified material specification.
3. Opaque blank over the unused right QT opening. Use the left QT connection, away from the RGB ring, and seal around its actual wire bundle after plugging in. Peel/remove the cable seal to unplug; never force a connector through the small sealed wire opening.
4. Opaque matte-black chamber lining and light seals around the mating rear occluder as required by the actual print. Thin grey PLA can transmit light and FDM gaps can leak; an unlined print alone is not demonstrated to reject RGB light.

The backing and masking use tape/foam consumables, not extra printed parts. Actual material opacity, thickness, electrical insulation, fit and adhesive suitability must be verified. Avoid conductive material on the PCB and do not cover the sensor window. The formed back reference assumes ordinary short solder tails; adapt/seal around actual installed headers if they protrude farther. The9.5mm component-side space contains only a nominal8.5mm straight-header allowance; tall female housings are not verified.

## Verification evidence and limits

- No active timeline errors/warnings. Base and lid each remain one solid; Capture Design History and real modeling features retained.
-94 targeted initial interference/access/lid-lift checks found no intersections for the tested geometry. Four sensor mounting axes have0.000mm nominal error. See mechanical-validation.json and mount-alignment.json.
- Sensor service withdrawal is checked separately: remove the lid, peel the backing/cable seals, unplug QT and remove4screws before withdrawing the board. Do not bend the PCB or press on the optical package.
- 90 sampled geometric direct rays from the modeled RGB ring, LCD and own board LED are blocked by the modeled hood and **required opaque masks**. A representative external ambient ray is blocked closed and clear with a modeled3mm lid lift. These are analytic line-of-sight checks, **not optical simulation, measured lux, reflection/scattering/transmission tests or a guarantee of RGB immunity**.
- After printing/sealing, measure the real closed-lid baseline while changing RGB colour/brightness and display on/off, then test small lid openings under intended room lighting. Calibrate a stable margin/hysteresis against those measurements. A light-only system cannot establish opening in complete darkness.

## Firmware conflict — preserved, not fixed

No code, GPIO assignment, schematic net or PCB design was changed. Current src/main.cpp treats **lux below3 as tamper**, while this chamber is intended to become brighter when opened. The new mechanical mount alone does not correct that opposite trigger direction. Do not describe light-rise tamper detection as working until the firmware is deliberately reconciled and tested. Other previously documented GPIO/ring/PCB identification gaps remain in PREVIOUS_SPEAKER_PORT_AND_PCB_NOTES.md.

## Print files and dimensions

Enclosure remains150 x120 x76mm. The source PCB reference remains130 x80 x1.6mm with the prior asymmetric mounting pattern. User lid inspection pose was restored after closed previews.

| File | Oriented X xY xZ mm | CAD solid volume mm3 |
| --- | --- | --- |
| PRINT_Base_mm.stl | 120.0 x 150.0 x 75.0 | 80143.161 |
| PRINT_Lid_mm.stl | 120.0 x 150.0 x 12.17 | 17878.897 |

Combined part solid volume **98022.058mm3**, under98,322.384mm3. Support/brim/purge material is additional. Both oriented parts fit strictly within127 x215.9 x203.2mm, with150mm along the longer bed axis. Grey PLA,0.4mm nozzle; retain the previous thin-wall/support review. Base floor-down; lid outside-face-down. Hood walls rise from the plate; the small channel bridges4mm and the base occluder has a45degree underside ramp. Slicer/physical strength and fit are not certified. No G-code supplied without the actual printer profile.

## Files and assembly

- ZeroTrustUSB_VEML7700_Lid_EDITABLE.f3d is the editable existing Fusion design with real history. Neutral STEP exports are not native SolidWorks files.
- BEFORE_VEML7700_Lid.f3d preserves the pre-change mechanical assembly. Electronics documents were not saved or edited.
- VEML7700_Source_Board_Model.png shows the source-based board, not an unverified right-angle substitution.
- Lid_Integral_Hood_And_Seam_Channel.png shows printed geometry without the board; Lid_Underside_Sealed_Sensor.png shows the backing installed. Peel that backing to access the sensor screws. Install the sensor before applying the opaque closure, with QT lead slack sufficient to lift and disconnect the lid without pulling its socket.
- The manufacturer README/license and source records are retained. See sensor-model.json for exact provenance and stated assumptions.

Sources: [Adafruit guide](https://learn.adafruit.com/adafruit-veml7700), [4162 PCB CAD](https://github.com/adafruit/Adafruit-VEML7700-PCB), [shared-part5378 CAD](https://github.com/adafruit/Adafruit_CAD_Parts/tree/main/5378%20VEML7700%20Lux%20Sensor), [Vishay package data](https://www.vishay.com/docs/84286/veml7700.pdf).
