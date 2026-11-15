# Updated speaker and lower/side cable access

This revision supersedes the previous print ZIP. **Print only PRINT_Base_mm.stl and PRINT_Lid_mm.stl.** All replacement-speaker guides, shoes and retaining fingers are part of the base's single connected body. The removable lid is still its own part. No separate speaker bracket or printed stand is required.

## Changes requested and completed

- Replaced the old15 x10 x3.5mm mini-speaker reference with **uxcell ASIN B0D9QXMKWG, SKU a24060400ux0326**. Listing dimensions:31 x31mm square body,44mm total tab span,15mm depth,100mm supplied lead;3W/4ohm.
- The replacement model is **source-based simplified geometry**, not an exact manufacturer STEP. Cosmetic diaphragm dimensions and tab silhouette/thickness are labelled nominal. Published tab-hole diameters and centres were not available; no holes were invented or used to attach it.
- Integral low frame guides and two floor-rooted back retaining fingers grip the body away from the front diaphragm. The central lower wire exit remains open. Nominal body fit is0.3mm, with0.8mm between the speaker front and the inner rear wall. Actual frame/tab shape and PLA clip flex must be checked physically.
- Replaced the five old small sound slots with seven slots sized for the larger speaker. Old speaker/wire visuals and obsolete supports are hidden/suppressed in editable history.
- Moved the ESP32 USB-C **cable pass-through** to the MAX3421E side, under its mounting panel. This does not assert alignment with the unverified clone's on-board connector.
- Moved both remaining rear cable openings down near the speaker. Removed the former rear ESP32 opening by suppressing its cut and corner-fillets.
- Preserved enclosure dimensions, PCB mount coordinates, lid/display/ring, amplifier, TPS/INA/Click/MAX/USB switch and their logical electrical connections. Electronics and firmware were not edited.

## Cable openings

All are rounded rectangular, nominalR3, for complete plugs to pass through. Actual plug bodies and strain relief remain unmeasured.

| Purpose | Wall | Centre mm | Opening mm |
| --- | --- | --- | --- |
| ESP32 USB-C | MAX side, X150 | Y47 / Z23 | 18 x12 |
| PC USB | Rear, Y120 | X46 / Z23 | 18 x10 |
| External power | Rear, Y120 | X111 / Z23 | 18 x12 |

The side opening is below the MAX3421E board; the two rear openings are beside the speaker. They are cable passages, not printed or modelled electrical sockets.

## Important for your PCB, which is not built yet

The base still uses the130 x80mm PCB reference and the four asymmetric mounting coordinates you supplied. The mounting template is for designing/checking the future PCB, not evidence that an actual board was tested.

The lower plugs use part of the existing25mm header/wiring budget. Reserve these zones in the **future PCB layout**, measured TOP/component view from its bottom-left origin(+X right,+Y up):

| Cable access | PCB-local rectangle mm | Simple maximum component height underneath |
| --- | --- | --- |
| PC USB | X29..43 / Y75..80 | 6mm |
| External power | X94..108 / Y75..80 | 6mm |
| ESP32 USB-C | X115..130 / Y20..34 | 6mm |

These derive from nominal14 x8mm plug grips and25mm inward approaches. Actual components, solder and wires may require larger zones. Do not place tall headers/components or permanent wire loops through these plug approaches or over the PCB mounting screws. Disconnect the cables before servicing the PCB. Switchable non-print CAD clearance references show the reserved volumes; they are excluded from STLs.

## Printing

Case remains **150 x120 x76mm**. Both files are already oriented in millimetres for the supplied127 x215.9 x203.2mm printer envelope, with150mm along the longer bed axis.

| File | Oriented X xY xZ mm | CAD solid volume mm3 |
| --- | --- | --- |
| PRINT_Base_mm.stl | 120.0 x 150.0 x 75.0 | 80070.673 |
| PRINT_Lid_mm.stl | 120.0 x 150.0 x 7.0 | 16458.262 |

Combined solid part volume: **96528.934mm3**; limit98,322.384mm3. Support/brim/purge material is additional. Grey PLA,0.4mm nozzle. The previous thin skins remain:0.8mm walls/floor and1mm lid. Review thin-wall paths, local supports, horizontal pilots and flexible catches in the slicer. This is not a physically strength-tested or demonstrated support-free design. Print the base floor-down and the lid outside-face-down, in separate jobs. No electronics, wire references or hardware belongs in the print files.

## Validation and remaining gaps

See final-delivery.json, cable-and-speaker-access.json, validation-fit.json, validation-mounts.json and mesh-verification.json. Geometry was checked against the available component models, not an actual populated PCB. Exact speaker tabs/holes, supplied connector dimensions, actual USB plugs, clone ESP32 stack/antenna position and print tolerances remain unverified. No physical print was performed. Pre-existing GPIO/pin-order and ring-version conflicts in the separate wiring audit remain unresolved; the wiring table is not an electrical release. Speaker connects only across PAM8302 OUT+ and OUT-; neither is ground. The suppliedJST-PH2.0 connector does not directly mate with the amplifier screw terminal.

Use the new editable Fusion archive and these updated STLs, not the older ZIP. F3D is editable Fusion; STEP is neutral geometry; neither is a native SolidWorks document. A pre-change editable backup is retained as BEFORE_Speaker_Port_Changes_v122.f3d.

Speaker source: https://www.harfington.com/en-au/products/p-1535048 . The exact SKU's published dimension/detail images are included. No dimension was measured from an unscaled photograph and claimed accurate.
