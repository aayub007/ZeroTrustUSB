# USB host holder revised for printing and assembly

The Adafruit MAX3421E USB Host FeatherWing #5858 is now mounted vertically beside the right wall, on a cradle integrated into the enclosure base. The hanging carrier, its two screws and its lid bosses are superseded. They remain hidden or suppressed in the editable history. The existing lid and display remain separate and removable.

The enclosure stays **150 × 120 × 60 mm**. No electrical connections, wires or external USB opening were added. The manufacturer's USB socket faces the interior rear service area; it is not the enclosure's external USB interface.

## Geometry and source accuracy

- Exact, unscaled manufacturer STEP solids: [Adafruit CAD repository](https://github.com/adafruit/Adafruit_CAD_Parts/tree/main/5858%20USB%20Host%20FeatherWing). The downloaded current STEP is identical to the earlier source file; 102 solids retained.
- Board outline 50.8 × 22.86 × 1.57 mm; complete source-model envelope 51.21374 × 22.86 × 8.5 mm, including the USB socket overhang.
- The [current product page](https://www.adafruit.com/product/5858#technical-details) specifies 52 × 22.8 × 8.8 mm and lists hardware revisions. This mismatch and the user's physical revision remain unverified. The CAD is manufacturer geometry, not a claim that every purchased revision has identical mechanics.
- Source hole centres in PCB coordinates: (2.54, 2.54), (48.26, 2.54), (2.54, 20.32), (48.26, 20.32) mm. Left holes are Ø2.5 mm in STEP, right holes Ø2.54 mm. Mounts use M2 screws rather than assuming M2.5 clearance through the smaller holes.
- Installed headers and their solder tails are not included in the source STEP and remain unverified. No invented headers or electrical connections were added.

## Mount and assembly

The source board is oriented with source +X toward case −Y, source +Y upward and source +Z inward toward case −X. Its bottom-face origin is (141.5, 72, 20) mm in the closed case. The manufacturer solids occupy X133–141.5, Y21.2–72.41374, Z20–42.86 mm.

The support panel runs from the case floor to Z44.66 mm and joins the right case wall. Its inner face is X144.5 mm. Four Ø4.5 mm posts extend 3 mm inward to the PCB mounting plane X141.5 mm. The lower ledge, end guide and upper ledge surround the board without covering its USB socket. The cradle has 0.3 mm nominal edge clearance. Each post and projecting ledge has a native, dimensioned 45-degree support ramp.

Use **four nominal M2 × 5 mm screws**, with modeled Ø3.5 × 1.6 mm heads. The 1.57 mm board leaves 3.43 mm modeled engagement. The horizontal Ø1.6 mm blind pilots are 4 mm deep, leaving 0.57 mm beyond the nominal screw tip. These are tap-drill-size pilots: prepare suitable M2 threads after printing or revise them for the fastener and material actually used. Do not force an unsuitable screw into an untested print.

Assembly and removal:

1. Remove the enclosure lid.
2. Place the module against the four posts, component side facing into the case, and install its four screws from inside the enclosure.
3. To remove the module, undo those four screws and withdraw the board inward from the cradle.
4. **Remove the USB host board before lifting out the central PCB.** The fixed cradle starts at X141.5 mm, outside the provisional PCB edge at X140 mm; the installed USB host and its screw heads project over that edge.

The source board is only 7.4 mm above the bare central PCB reference at its lowest point. This is **not** a verified clearance to the future populated PCB. That PCB's layout and component heights remain provisional.

## Printing and validation

Print the base with its floor on the bed and the open top upward. The holder grows from the floor and wall; its projecting posts and ledges have 45-degree ramps. There is no separate suspended USB bracket to print, align or screw to the lid. Horizontal Ø1.6 mm pilots may require drilling/cleanup. For the lid, orient the exterior flat face toward the bed and drop it to the build plate in the slicer; its STL retains the assembly coordinates. Printer, material, tolerance and physical board fit still need a trial fit; this is not a certified production-ready print.

Native sketches, extrusions, triangular ramps, cuts and assembly joints remain editable in Fusion. User parameters beginning `host_` control the placement and cradle dimensions. The unscaled STEP geometry is stored as an explicitly named imported base feature followed by an orientation feature; its original component solids retain source names.

See [validation.json](validation.json) for modeled interference, screw engagement, 3 mm driver approach, lid lift, module withdrawal and central PCB removal checks. Checks cover the modeled parts; unknown physical headers, populated custom PCB components and printing tolerances are excluded.

Current checkpoint: **v92**. Eight obsolete USB-to-lid joints were still active after the initial rebuild and locked the lid through the USB-to-base joints. Those eight joints have now been deleted. The display-to-lid joint remains; the USB module and its four screws stay attached to the base. An actual 80 mm lid lift was captured, recomputed and checked: the display followed, the base and USB assembly stayed fixed, and native part geometry did not change. The lid is ungrounded and left lifted for inspection. See [movement verification](lid-movement-fix.json) and [open view](lid-movement-fixed-open80mm.png).

Deliverables: [editable Fusion backup](ZeroTrustUSB_USB5858_FloorHolder_EDITABLE.f3d), [base STL](Base_FloorHolder_FIT_UNVERIFIED.stl), [lid STL](Lid_FIT_UNVERIFIED.stl), [interior view](floor-supported-internal-host.png) and [holder close-up](floor-supported-holder-closeup.png). Print mesh geometry is unchanged by the joint correction. The original presentation matrix is retained in the checkpoint and before-state.json.
