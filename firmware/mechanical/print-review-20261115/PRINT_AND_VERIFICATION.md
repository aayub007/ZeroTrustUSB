# ZeroTrustUSB updated print files - 15 November 2026

Remove the old objects from PrusaSlicer and import ALL THREE PRINT_*.stl files here. A saved slicer plate does not automatically pick up the new retainer. Import as separate objects, not one merged assembly. Electronics, PCB reference, screw models and cable-tie references are excluded.

## Parts and orientation

| File | Print X x Y x Z, mm | CAD solid volume, mm3 |
| --- | --- | --- |
| PRINT_Base_mm.stl | 120.000 x 155.300 x 75.000 | 80090.037 |
| PRINT_Lid_mm.stl | 120.000 x 150.000 x 10.500 | 16895.571 |
| PRINT_Click_Retainer_mm.stl | 55.326 x 29.000 x 6.020 | 659.033 |

Combined solid CAD volume: 97644.641 mm3; supplied maximum 98,322.384 mm3. Supports/brims are additional. Every part fits the supplied 127 x 215.9 x 203.2 mm envelope in the exported orientation.

The base is floor-down. The lid is outside-face-down. The small Click retainer is flat-face-down. Keep these orientations. Base and lid usually need separate jobs on the supplied small bed; the small retainer can share the lid plate if the actual usable bed permits.

## Current Limit 5 Click holder

The earlier white part was a purchased nylon cable-tie reference, not a missing printable body. This revision supplies a real separate printed retainer, held by TWO M2 x 8 mm screws. The two integral bosses have 1.6 mm diameter x 6 mm deep blind pilots, with a 2 mm closed back. The retainer has 2.4 mm screw clearance holes. Nominal engagement is 6 mm. Choose suitable thread-forming screws or prepare the pilots for the actual hardware. Do not drill the Click PCB: it has no mounting holes.

The unscaled manufacturer module has been rotated so its long 8-pin rows face INTO the enclosure. Its component side faces the wall. The retainer captures a clear strip of the bare board with 0.3 mm nominal edge/face clearance; remove its two screws and slide the retainer inward to release the module. Mounting and unplugging remain manual assembly operations.

## Checks and limits

43 source-pattern / printed-joint mount axes checked; no alignment failures. Native timeline recomputed without reported errors. Exact CAD checks cover the closed lid, models against the base, Click retainer, sampled removal, USB insertion-switch hardware and nominal header/tool access. No positive intersections above 0.001 mm3 remained in those tests. Details: mount-holes.csv and validation-*.json in mechanical/print-review-20261115.

The base is one connected CAD lump and has one exterior mesh shell plus four negatively oriented enclosed void shells from historical attachment bores. These are internal cavities, not floating printable parts. Six edge-only USB-mount contacts found by the mesh audit were reinforced with small native integral joins. The final mesh must have zero non-manifold edges and consistent winding.

The main PCB reference remains 130 x 80 x 1.6 mm, at the verified asymmetric four-hole pattern. Its four PCB drills are 5.08 mm; the matching printed pilots are 2.5 mm for the previously specified M3 screws and washers. The 25 mm space above the bare PCB is clear of modeled obstructions. This is a reserved component/header/wire envelope, not a measurement of the actual installed clone and jumpers.

Reported settings: 0.20 mm SPEED and 0.4 mm nozzle. Use the actual printer preset and matching filament preset (the earlier brief specified grey PLA). The 0.8 mm walls/floor need continuous extrusion paths and four 0.2 mm floor layers; the 1 mm lid needs five. Review the slicer Preview before printing. Raised interior mounts and horizontal overhangs require localized removable supports: use support enforcers or supports everywhere as appropriate, then check that supported features do not start in air. Build-plate-only supports can miss internal overhangs above the case floor. Keep support out of screw pilots and removable catches where practical.

PrusaSlicer and the actual printer profile were NOT executed here. STL edge topology, winding, connected-shell count, CAD/mesh volume and scale WERE checked. Printer shrinkage, horizontal-hole ovality, screw fit and the strength of the thin walls/flexures remain unmeasured. Nominal CAD alignment does not guarantee physical fit. No test print or G-code is supplied.

The reconstructed Amazon USB adapter, actual speaker tab dimensions, installed jumper/header sizes, ESP32 clone stack height and D2F/USB-plug shoulder engagement still need physical confirmation. The existing D2F detector is an adjustable prototype; mesh checks cannot verify its click/hold/release behaviour. No firmware or electrical connections were changed.

## Assembly

Remove supports first. Install the main board using its existing four mounts and washers without overtightening. Fit the Click module with long pins inward, engage the board edges in the retainer and tighten its two M2 screws gently. Connect wiring before closing the lid; keep wires out of screw paths and the seam. The retainer is printed plastic; the Click, all other electronic boards and metal screws are real purchased parts.

Editable archive and neutral STEP backups: mechanical/print-review-20261115. Earlier STL files were preserved under previous-print-files in that same review folder.
