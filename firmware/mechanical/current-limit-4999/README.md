# Current Limit 5 Click and integral enclosure mounts

Updated 2026-11-01 in the existing `ZeroTrustUSB_C15_Mechanical_Drawing` document, lineage `HuNoXnpKRzaUNEx4vQy8gQ`. The current saved version is recorded in `delivery.json`. Electronics documents and firmware were not edited.

## Files

- [Editable assembly](ZeroTrustUSB_Integral_Mounts_CurrentLimit4999_EDITABLE.f3d)
- [Base STL](ZeroTrustUSB_Base_INTEGRAL_MOUNTS_PROVISIONAL.stl)
- [Lid STL](ZeroTrustUSB_Lid_INTEGRAL_MOUNTS_PROVISIONAL.stl)
- [Installed interior](integral-mounts-interior.png), [closed view](integral-mounts-closed.png), [manufacturer model](current-limit-4999-manufacturer-model.png)
- [Backup before changes](Before_CurrentLimit4999.f3d)

The print set contains **two parts: base and lid**. USB carriers are part of the base through actual Combine features. The Click guides and speaker clip are native, dimensioned sketch/extrusion features joined to the base. Hardware, electronic models, hidden source references and superseded retainers are excluded from these STLs. The archive retains hidden historical components for editing; do not export every component as a print part.

## Dimensions and source

The existing case remains **150 x 120 x 60 mm**, with a provisional **130 x 80 x 1.6 mm** central PCB reference. This is the actual case width observed in Fusion; earlier chat advice referring to a 100mm-wide case was outdated. No final electronic PCB outline or mounting pattern is certified by this model.

MIKROE-4999 Current Limit 5 Click uses the unscaled manufacturer `Current_Limit_5_click_v101.step`, downloaded in the earlier research from [Mikroe's 2D/3D archive](https://download.mikroe.com/documents/2d-3d-files/Current_Limit_5_click_2d_3d_files.zip). The [manufacturer brochure](https://www.mikroe.com/brochure?ref=MIKROE-4999) specifies the M-size 42.9 x 25.4mm board. CAD outline is 42.926 x 25.4mm; the full STEP includes underside pins and terminal blocks, approximately 42.926 x 25.780 x 18.610mm in its source orientation. These are source-CAD dimensions, not physical measurements of the delivered board. The CAD board solid is 2.2200362mm thick; verify the actual board before relying on its clamp fit.

All 67 imported solids retain their source volumes. The hidden original STEP hierarchy is preserved, and the visible flattened copy has real rotation and parameter-driven translation features. Imported shapes are not represented as invented sketches.

## Mount and assembly

The Click board is vertical on the left wall. Parameters `click_x=14mm`, `click_y=25mm`, `click_z=24mm` locate the source-based assembly. Short channels engage bare board edges away from the modeled header rows. Two removable M2.5 clamps and large washers engage its blank front margin; **no mounting holes were invented in the board**. A rear stop is integral with the base. Terminal screws face the interior for tool access; no electrical wires or connections were added.

With the lid removed, remove both Click clamp screws and washers, slide the module approximately 13.5mm toward the front to disengage the short guides, then lift it out. The revised position reserves this travel past the corner boss. This is a geometric assembly provision, not a tested physical insertion/removal procedure. Header plugs, wires and actual tools remain unverified.

The entry-USB and #5871 carriers are now part of the base; their former outside attachment screws are hidden and wall clearance cuts suppressed. The separate entry-USB strap and RGB retainer are replaced by nominal hardware washers. The speaker's separate retainer and its screws are hidden; a floor-rooted cantilever clip retains the back edge of its provisional frame. The old malformed cable-tie visual is hidden; it is not a print part.

Nominal replacement hardware, not manufacturer-verified purchases:

| Location | Hardware | Nominal engagement |
| --- | --- | --- |
| Click front edge, 2 positions | M2.5 x 8, 8mm OD / 2.7mm ID / 1mm washers | 4.78mm into 5mm pilots |
| Entry USB, 2 positions | M2.5 x 8, 10mm OD / 2.7mm ID / 1mm washers | 7mm, preserving former engagement |
| RGB ring, 3 positions | M2 x 4, **insulating** 9mm OD / 2.2mm ID / 1mm washers | 3mm, within 3.5mm pilots |

Confirm washer availability, size, screw heads and printed pilot/thread fit before purchase and assembly. Do not substitute conducting RGB washers over solder pads. RGB washer clearance pockets open to the base rim for lid removal and retain at least 1.5mm of outside wall at the deepest local cut. Existing module-board fasteners remain separate hardware, not printed parts.

## PCB clearance and printing

The Click model occupies approximately X=3.89..22.51, Y=25..67.926mm; it overhangs the provisional main PCB's left edge. Its lowest guide is at Z=22.2mm. Above the bare reference PCB top at Z=12.6mm, the local guide clearance is **9.6mm**, notably around X=10..15.8, Y=55..60mm. Keep that region clear of taller PCB parts and leave wiring/tool access. Other parts of this module and its supports create additional keepouts: inspect the actual CAD when finalizing the PCB. The final populated PCB has not been supplied or validated.

Print the base floor down. Flip the lid exterior face down and use the slicer's lay-flat function; STL coordinates retain the modeling coordinate system. Integrated carriers create internal overhangs: review and use suitable slicer supports as needed. This conversion removes separate bracket prints; it does **not** establish support-free printing. Printer, material and build volume remain unconfirmed. The speaker clip's 1.2mm arm and 0.3mm lip gap are provisional; material flexibility, layer direction and the actual speaker frame require a trial fit. Do not load the sound-emitting diaphragm.

## Verification and limits

`validation-click.json` reports zero intersections in 63 final candidate tests against the closed-normalized assembly and the exact base material within the withdrawal corridor. `validation-speaker.json` reports zero intersections for the modeled speaker and its four wire solids against the base. `validation-washers.json` reports zero intersections in ten candidate tests. These are targeted checks of the changed interfaces, not a new certification of every legacy model or wire.

Capture Design History is enabled. No feature error/warning messages remained at delivery. Manufacturer solid volumes were preserved, base and lid each remain one solid body, and the closed lid transform was verified as identity. The final saved view shows the closed lid. The interior image temporarily hides the lid and its display/RGB assembly; those components were not deleted. All actual connector, speaker, printed-flexure, hardware and populated-board fits remain provisional until checked on the physical parts.
