> Current VEML7700 lid revision, 2026-11-06: source-based standard Adafruit4162 QT sensor, four aligned lid mounts, full-board opaque hood and rear-seam light channel/base occluder. Case150 x120 x76mm; printed solid volume98,022.058mm3. Use [new base/lid package](veml7700-lid/ZeroTrustUSB_VEML7700_Lid_Print_Package.zip) and [required optical masks, assumptions and firmware conflict](veml7700-lid/READ_BEFORE_PRINT.md). No firmware/electronics edits. RGB immunity requires real opacity/sealing tests. Right-angle5378 physical identity not confirmed by connector count; standard4162 is modeled from linked guide. Previous packages below are historical.

> Current speaker/port revision, 2026-11-05, Fusion v125: replacement uxcell B0D9QXMKWG speaker and integral holder; ESP32 USB-C passage on MAX side; two rear passages lowered beside speaker. Case150 x120 x76mm; printed solid volume96,528.934mm3. Use [updated package](speaker-side-usbc-revision/ZeroTrustUSB_Updated_Speaker_Print_Package.zip) and [current fit/PCB keepout notes](speaker-side-usbc-revision/READ_BEFORE_PRINT.md). Previous print ZIP is superseded.

> Current print revision, 2026-11-05: **150 x 120 x 76 mm**, corrected asymmetric user PCB mounts, official Pololu3729 model, watertight oriented base/lid STLs; geometric part volume **98,126.861 mm3**. See [print package](final-print-20261105/ZeroTrustUSB_Print_Package.zip) and [required pre-print checks](final-print-20261105/READ_BEFORE_PRINT.md). Physical PCB/template, installed-stack, slicer/support and electrical reconciliation remain conditional. Older entries below are historical.

> **Current 2026-11-01, Fusion v117:** case **150 x 120 x 85 mm**, with **25 mm protected above the 130 x 80 mm PCB reference**. The approved headroom change is applied and exact modeled clearance checks passed. Only overhanging project modules/mounts and their cable passages were raised; base and lid remain the two printed parts. See [current CAD, meshes, views and physical-fit limits](ina219-904-rear-access/STATUS.md). Earlier entries below are historical.

> **Work in progress, 2026-11-01:** Current Limit pins have an open edge cradle and 15.4mm wall clearance; user-confirmed INA219 STEMMA QT and three rear cable pass-throughs are modeled. **PCB header/wiring headroom remains unresolved:** current 60mm case has local 7.4–9.6mm gaps. A 150 x 120 x 85mm / 25mm protected-PCB-space revision awaits the size choice. See [current CAD, views and limits](ina219-904-rear-access/STATUS.md). Older records below are historical.

> **Current 2026-11-01:** MIKROE-4999 manufacturer STEP added to the existing mechanical document. Current enclosure: **150 x 120 x 60 mm**, with a **130 x 80 x 1.6 mm provisional PCB reference**. USB carriers and Click guides are integral with the base; printed straps/retainers are replaced by hardware washers and a provisional integral speaker clip. The print set is base plus lid. See [current CAD, meshes, validation, hardware and fit limits](current-limit-4999/README.md). Earlier records below are historical.

> **Current on 2026-10-24:** existing Fusion document saved as **v103**. The female USB adapter is raised **9 mm** and shifted rearward **19 mm**, with its outside opening following the position. A separate removable cradle attaches through two outside M3x10 screws; a removable strap uses two M2.5x10 screws. Support-to-bare-PCB gap is **18.4 mm**, adapter-to-bare-PCB gap **21.4 mm**. Closed modeled interference, inward removal and timeline checks passed. Actual adapter fit and final populated-PCB clearance remain unverified. See [current support, views, validation and editable CAD](usb-female-B08M5HXDSJ/RAISED-SUPPORT.md). Earlier assembly descriptions below are historical.

> **Work in progress:** Adafruit #5871 source-CAD model and carrier were built, but the Fusion MCP connection failed during final validation. Their final saved/recovered state and delivery archive are unconfirmed. See [current status](usb-switch-5871/STATUS.md). The completed v103 delivery above remains the last fully verified assembly.


# ZeroTrustUSB provisional enclosure assembly

The provisional assembly is saved in the existing `ZeroTrustUSB_C15_Mechanical_Drawing` Fusion document, lineage `HuNoXnpKRzaUNEx4vQy8gQ`. Final observed checkpoint: v47. Capture Design History remains enabled. The original layout is retained in `Before_Enclosure_Assembly.f3d`.

Deliverables: [editable F3D assembly](ZeroTrustUSB_Enclosure_Assembly_PROVISIONAL.f3d), [base mesh](ZeroTrustUSB_Base_PROVISIONAL_NOT_FOR_PRINT.stl), [lid mesh](ZeroTrustUSB_Lid_PROVISIONAL_NOT_FOR_PRINT.stl), [closed exterior](enclosure-closed.png), [open interior](enclosure-open.png), [exploded assembly](enclosure-exploded.png) and [section](enclosure-section.png). Separate diffuser, RGB retainer, RFID retainer and switch-clamp meshes are also provided. [layout-plan.svg](layout-plan.svg) is refreshed from the final assembly bounds.

## Design and accuracy

The provisional exterior is **250 × 210 × 85 mm**. The earlier 220 × 185 × 75 mm study was enlarged to reserve populated-board space, separate module supports, wiring and assembly access. Walls, floor and lid are initially 3 mm; lid clearance is 0.3 mm per side. These are editable design choices, not validated printing tolerances.

Named components distinguish `MFR_` manufacturer STEP models, `CAD_`/`DRAWING_` source-based simplifications and `PLACEHOLDER_` unidentified hardware. `PROVISIONAL_` identifies tentative enclosure interfaces. Sketches, extrusions, cuts and fillets are actual timeline operations. User parameters drive dimensions and placements; four existing manufacturer-placement joints are retained.

Manufacturer geometry includes Adafruit #5858 and #2130, Pololu #3729 and MikroE MIKROE-4999. Their models are imported at true scale. Display #2050 and TS3USB30 #5871 use source-based simplified geometry. Exact source dimensions, hole coordinates, model limitations and purchase identification are recorded in `component-dimensions.csv`, `RESEARCH.md`, `pcb-dimensions.json` and `step-dimensions.json`.

The custom PCB is a **160 × 100 mm provisional mechanical envelope**, not a finalized populated PCB assembly. Four inset mechanical mounting positions are tentative; no electronics PCB holes, nets or placements were changed. A 25 mm populated-height envelope and 5 mm plan overhang are assumptions, reserved separately from the bare-board solid. The actual ESP32 clone remains an explicitly assumed 70 × 30 × 18 mm placeholder; an official DevKitC model has not been substituted.

## Assembly provisions

- The base has four lid bosses, a locating-lip interface, provisional custom-PCB posts, source-based module posts, adjustable module cradles, tie-entry slots with recessed underside crossings, a speaker grille and edge fillets.
- The removable lid carries the display bezel and four retaining bosses, nonmetallic RFID tap panel and cradle, removable RFID end bar, RGB diffuser and removable ring retainer, and amplifier adjustment access.
- The VEML7700 has an opaque base chimney, telescoping lid skirt and baffled wire passage. Closed-lid optical isolation, opening response and calibration require physical testing.
- External openings provide device USB, computer USB, external power, panel-adapter and provisional ESP32 programming access. Source socket positions are retained; grip dimensions and unidentified adapter cutouts remain provisional.
- Hidden references reserve plug grips, a service wiring trunk, populated-PCB space, display-header space, a lid disconnect loop and cable riser. Source header pad locations are known; assumed header housings and cable envelopes are not exact cable models.
- The insertion-switch bracket and removable clamp form an adjustable mounting study. The switch suffix, terminal form, actuator geometry and USB-to-switch linkage remain unverified; there is no validated insertion-detection mechanism.

Screws are simplified nominal models: M3 × 12 lid, M3 × 8 custom PCB, M2 × 6 lower modules and RGB retainer, M2.5 × 5 display, and assumed nonmetallic M2 × 6 RFID retainer hardware. Pilot sizes, tapping/thread formation, heads and material must be verified with the selected fasteners. Model interference inside pilot holes represents intended nominal screw engagement, not modeled threads.

## Practical assembly sequence

1. Inspect and trial-fit the printed base, lid, lip and fastener pilots before installing electronics. Confirm actual connector and terminal-block access.
2. Install source-mounted USB, power and amplifier boards. Restrain unidentified modules and the speaker using their provisional cradles and tie provisions; avoid loading soldered connectors.
3. Fit the custom PCB with the actual clone only after its outline, populated heights and hole pattern are frozen. Keep the reserved service lane clear.
4. Assemble the lid separately: diffuser and gasket, RGB ring and removable retainer; display and its four screws; RFID reader in its polymer rails with the removable end bar. Nonmetallic RFID fasteners are assumed.
5. Route and secure separate base and lid harnesses. Provide a disconnectable loop and verify lid movement without pulling connectors. Check the optical baffle with the installed cables.
6. Confirm screwdriver reach, programming access and amplifier adjustment with the actual tools. Disconnect the lid harness before complete lid removal; close and fasten only after inspecting for trapped wires.

## Validation records

`manufacturer-restoration-check.json` compares all 171 manufacturer bodies against their pre-enclosure timeline state by volume, surface area and face count. Early cross-component cut scopes were corrected to target the intended component bodies; manufacturer shapes were restored and checked. New cut features explicitly specify participant bodies.

The final check records are `assembly-validation.json` (recompute and exact solid interference), `reserved-space-validation.json` (exact intersection of assumed populated/wiring/plug reservations), `assembly-access-validation.json` (assumed screwdriver shafts and sampled vertical lid removal) and `enclosure-parameter-check.json` (small parameter changes and restoration). These records describe modeled geometry only; they do not certify physical fit or flexible-wire behavior.

Final modeled checks: no feature errors or unintended solid collisions across 221 physical bodies; all ten populated-board, wiring, header and plug reservations clear; 14 assumed 3 mm screwdriver shafts clear, with up to 69.484 mm reach to the open rim; vertical lid lifts of 0.2, 1, 5 and 12 mm clear. Four placement joints remain. All 171 manufacturer bodies match their pre-enclosure volume, surface area and face counts. The 41 internal manufacturer-model overlaps are preserved; 27 screw/pilot overlaps were individually reviewed and their volumes match the intended nominal engagement annuli (`fastener-engagement-review.json`). Wall 3 → 3.2 mm, mating clearance 0.3 → 0.4 mm and height 85 → 86 mm changed and restored without feature errors.

Corrections during validation included restricting cut participants, rebuilding the display-window cut at its original timeline position, moving TS3USB30 clear of a corner boss, moving Click supports away from its header housings, flattening the removable RFID end bar, and correcting signed dimensions so the left openings pass through the outer wall. Manufacturer models, the electronics design and firmware were preserved. Driver/lid checks preceded the final port-skin correction; restored material lies below driver paths and outside lid-removal travel.

## Remaining identification and fit gaps

The repository and available source CAD do not establish the actual ESP32 clone, VEML7700 and INA219 breakout versions, speaker, RGB ring, panel USB assemblies or cable grips. The MFRC522 purchase ASIN identifies a product family but does not verify its delivered board revision, populated height or mounting coordinates. The Omron D2F suffix and actuator remain unknown. Display revision, touch-stack alignment and installed header heights must match the physical board. The custom PCB outline, population, terminal overhang and mounting pattern remain provisional.

Actual printer build volume and material are unknown. Both major parts require at least the modeled 250 × 210 mm footprint, plus the selected adhesion margin. Review local roofs, bosses, rails and openings in the slicer; trial-print interfaces. A starting orientation is base floor on the bed and lid exterior face on the bed, subject to the chosen printer, finish and support strategy. Exported meshes retain assembly coordinates and need orientation in the slicer.

**These files are PROVISIONAL_NOT_FOR_PRINT.** Exact mounting holes and final cutouts for unidentified parts cannot be certified from placeholders.

## Separate firmware conflict

Firmware was preserved. `src/main.cpp` currently latches tamper when illumination falls below 5 lux and requires sufficient light to reset. A normally dark closed enclosure conflicts with detecting light increasing when the lid opens. Mechanical shielding does not resolve this logic conflict; review the intended behavior separately before functional testing. GPIO assignments and electrical connections were not modified.
