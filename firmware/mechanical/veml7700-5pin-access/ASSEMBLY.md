# ZeroTrustUSB — VEML7700 underside five-pin access

Revision: 6 November 2026. Mechanical document only: ZeroTrustUSB_C15_Mechanical_Drawing, ID `urn:adsk.wipprod:dm.lineage:HuNoXnpKRzaUNEx4vQy8gQ`.

The user confirmed the standard broad-face Adafruit #4162. The sensing face points into the lid's opaque chamber; the five-pin header is installed on the opposite, underside face, pointing down into the enclosure. Both STEMMA QT sockets are unused and require opaque port blanks. The backing has an opening around the male header's plastic strip, sealed with a soft nonconductive opaque collar. The collar must leave the pin ends and female-plug insertion face clear.

## Source dimensions and nominal hardware

The source PCB is 25.4 × 17.78 mm with four 2.5 mm holes at local coordinates (2.54,2.54), (22.86,2.54), (2.54,15.24), (22.86,15.24) mm. The five source header drills are on 2.54 mm pitch. PCB thickness 1.57 mm is a stack assumption. Source: [Adafruit PCB CAD](https://github.com/adafruit/Adafruit-VEML7700-PCB). Chip dimensions: [Vishay mechanical data](https://www.vishay.com/docs/84286/veml7700.pdf). This is a source-based hybrid model, not a complete manufacturer #4162 STEP assembly; matching common connector/passive bodies were reused from the manufacturer #5378 model, without that board or its right-angle sensor.

The downward header and mating plug are editable nominal references, not exact purchased connector models: strip 12.7 × 2.54 × 2.54 mm, square pins 0.64 mm, exposed mating length 6 mm; female plug housing 12.7 × 3 × 14 mm. The backing opening is 13.3 × 3.2 mm. A 13.7 × 4 × 19 mm envelope below the strip reserves nominal plug and wire-turn space. Check actual connector dimensions, header soldering and wire bend radius. Turn the wires away from the nearby TS3USB30 carrier rather than forcing them straight down through it.

Component-side/top view, with source +X right and +Y up, the row is **VIN, 3Vo, GND, SCL, SDA** from left to right. Looking directly at the underside reverses that visual order. 3Vo is the breakout regulator output; do not treat it as an additional power input. This revision makes no electrical connections or firmware changes; follow the project's existing wiring/netlist.

The source PCB origin moves to X44.5, Y91 mm to clear existing hardware under the downward plug. The four sensor bosses use a 4 mm outside diameter and 1.6 mm pilot, avoiding the nearby power-LED mask. Their nominal M2 screw cylinders intentionally penetrate the smaller pilot walls to represent thread engagement. The sensor's Z position, base/lid dimensions and four screw coordinates remain unchanged. The whole sensor/header/plug assembly follows the removable lid. Lift the lid before unplugging; allow an 8 mm straight withdrawal to disengage the nominal 6 mm pins. Remove the opaque backing as required to reach the four M2 screws for board service.

## Printing and optical limits

Print only `PRINT_Base_mm.stl` and `PRINT_Lid_mm.stl`, in millimetres at 100% scale. They are separate removable parts; the two can share a printer build plate if its usable area permits. Sensor, pins, sockets, screws, tape and foam are purchased hardware and must not be printed. Existing thin-wall/material constraints remain provisional and require slicer and physical checks.

Use nonconductive matte opaque lining, opaque backing/collar and both QT blanks; mask the breakout's own power LED without changing its electrical jumper. A grey printed hood alone does not establish optical isolation. CAD checks are geometric clearance/direct sightline checks, not measured lux or a guarantee against RGB reflections, light transmission, tolerances or leaks. Test with the RGB at every intended brightness and colour, and with the lid closed and opened under expected ambient lighting.

The existing firmware's `lux < 3` trigger conflicts with detecting an increase in light on opening. It is preserved unchanged and remains a separate issue. No firmware, GPIO assignments, schematic or electronics PCB were modified.
