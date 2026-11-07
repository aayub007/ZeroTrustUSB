# Click pin access, INA219 QT and rear cable passages

**APPROVED PCB HEADROOM APPLIED.** The case is now **150 x 120 x 85mm**, with **25mm protected above the entire 130 x 80mm PCB reference** for components, headers and wiring. Exact intersection checks found no modeled parts or mounts inside that space: Z=12.6..37.6mm. Footprint, PCB mounting height and the 8mm underside gap are retained. Only overhanging modules/mounts and their cable openings were raised. See [clearance proof](pcb-headroom-validation.json) and [applied parameters](headroom-applied.json). Actual populated-board dimensions and flexible wiring remain unverified.

Only the existing `ZeroTrustUSB_C15_Mechanical_Drawing` document was edited, with Capture Design History enabled. Electronics and firmware were preserved. The provisional PCB reference remains 130 x 80 x 1.6mm. Its actual outline/mounting pattern and populated heights remain unverified.

## Review files

- [Editable Fusion archive](ZeroTrustUSB_PinAccess_INA219_RearPassThroughs_EDITABLE.f3d)
- [Base mesh, provisional](ZeroTrustUSB_Base_PIN_ACCESS_INA219_REAR_PORTS_PROVISIONAL.stl)
- [Lid mesh, provisional](ZeroTrustUSB_Lid_PIN_ACCESS_INA219_REAR_PORTS_PROVISIONAL.stl)
- [Interior](open-interior.png), [both Click pin rows](click-open-pin-access.png), [INA219 frame](ina219-installed-frame.png), [outside rear openings](closed-rear-pass-throughs.png), [closed case](closed-assembly.png)
- [Backup with the original user lid position](Before_PinAccess_INA219_RearPorts.f3d)

The user-moved lid inspection position is restored in the saved document. Closed pictures temporarily capture the closed assembly. The lid has not been deleted. Saved version/status are in `delivery.json`.

## Current Limit holder

The hole-free board now uses open edge guides, a bare-margin bearing and a nominal 2.5mm nylon cable tie. Its previous washer clamps and printed bosses/pilots are suppressed/hidden. No holes were added to the board. Cradle and tie anchors print with the base; the tie is hardware, excluded from print meshes. Cut and replace the tie for removal. Its simplified loop does not model a purchased locking head.

Both header rows are open. The manufacturer pin tips have **15.3898mm to the inner wall**, versus less than 1mm previously. Tested connection windows extend 14.8mm behind the tips, leaving a small margin before the metal. Exact checks against current modeled geometry found no obstruction. Actual female sockets, wire bends and installed display headers/harness remain unverified.

All 67 manufacturer STEP body volumes are preserved. The source board was repositioned, not scaled or electrically modified. The holder is raised above the protected PCB space; the nominal tie's lowest point is Z=38.2mm, providing 25.6mm above the bare PCB.

## Adafruit #904

The user confirmed the **STEMMA QT version with four holes**. The [manufacturer STEP](https://github.com/adafruit/Adafruit_CAD_Parts/tree/main/904%20INA219%20Stemma) and [PCB CAD](https://github.com/adafruit/Adafruit-INA219-Current-Sensor-PCB) supply its geometry and mounting pattern. URLs, hashes, original manufacturer README and CAD license are retained here.

Source board: 25.4 x 20.32 x 1.57mm. Source mounting holes: diameter 2.5mm at (2.54, 2.54), (22.86, 2.54), (2.54, 17.78), and (22.86, 17.78)mm. All 20 original STEP solid volumes are preserved. The roughly 4.54mm source envelope omits the supplied terminal block. Its added approximation uses J1's source 7 x 7mm footprint and 3.5mm screw pitch; the 8.5mm terminal height, molding and detailed screw shapes are nominal. Delivered chip package and installed header heights remain unverified.

The integral front service-band frame uses four nominal M2 x 6 screws: 4.43mm engagement in 5mm blind pilots. Feet/columns avoid penetrating the PCB reference. Nominal 15mm QT approaches are clear on both sides. This frame is part of the base, not a separate print. The raised board starts at Z=38.5mm, providing 25.9mm above the bare PCB.

## Rear cable passages

The user confirmed **complete plugs pass through**. Sizes are editable assumptions, not certified fits for the actual cable housings.

| Purpose | Model X / Z centre | Opening | Radius |
| --- | --- | --- | --- |
| Cable to PC | 47 / 62mm | 18 x 10mm | 3mm |
| ESP32 USB-C programming | 110 / 62mm | 18 x 12mm | 3mm |
| External power | 110 / 45mm | 18 x 12mm | 3mm |

Rear wall: Y=120mm. In the outside-rear picture, PC is right, ESP32 upper-left, and power lower-left. The PC passage is raised to clear the female-adapter terminal block. Nominal 14 x 8mm plug-grip volumes with 25mm inside approaches passed targeted interference checks. Actual plugs, grommets and strain relief still require verification. Open passages need appropriate opaque seals if light-based opening detection is retained; firmware logic was not changed.

## Verification and printing

`access-validation.json` records seven pin, plug and QT service checks. `mount-validation.json` records changed-mount checks. `click-board-header-validation.json` maps/checks the original board and eight header solids, since Move features reset body names. `corrected-tie-validation.json` checks the seated tie. These tests found no interference in the tested interfaces; they do not certify the future populated PCB or flexible wiring.

Base and lid each remain one solid, with no feature error/warning messages. Print set: **base plus removable lid**. Models, hardware, cable tie and hidden source/history references are excluded from the meshes. No unrelated physical components, decoration or branding were added.

`pcb_overhead_clearance` and `pcb_keepout_top_z` drive the raised modules and case height. At the approved settings, the Click/INA219/host USB/entry USB/switch assembly minimum gaps above the bare PCB are approximately 25.6/25.9/30.4/26.4/26.4mm respectively. No physical keepout box or unrelated component was added. The closed base/lid fit and explicit 8mm-deep display-header allowances also passed (`lid-header-clearance-validation.json`); actual installed headers still need measurement.

Internal cantilevers/horizontal posts need slicer support review. Print base floor down; flip and lay the lid outside face down. Meshes retain native model coordinates. Printer/material, speaker-clip flex, hardware/pilots, PCB removal maneuver with the future populated board, and actual cable fits remain provisional. Keep the populated PCB and its wiring within the protected 25mm budget.
