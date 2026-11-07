# Speaker lead layout and physical assembly

The existing Fusion document now contains visible red and black speaker leads, a source-footprint output-terminal representation, a smooth service turn, a wire guide with a cable-tie anchor and an illustrative cable tie. It retains the original enclosure dimensions **150 × 120 × 60 mm**, the lid/display, central PCB and RFID models. Firmware, GPIO assignments, electrical schematic and electronics PCB were not edited.

**Status: realistic, editable assembly layout for review; physical fabrication fit is unverified.** The user confirmed that frame, cable and connector measurements are unavailable. This work therefore cannot establish a final manufactured fit, exact installed terminal geometry or tested acoustic performance. The current archive deliberately identifies itself as a review model.

[Wiring close-up](speaker-wiring-closeup.png) · [Top view](speaker-wiring-top.png) · [Editable full assembly](ZeroTrustUSB_Audio_Wiring_REVIEW_EDITABLE.f3d) · [Before-change backup](Before_Realistic_Speaker_Wiring_BACKUP.f3d) · [Validation](harness-validation.json) · [Path measurements](harness-paths.json)

## Connection choice

The user delegated the connection choice. The proposed assembly uses **bare speaker leads in the PAM8302 screw terminal**, avoiding a separate mating socket/pigtail. Removing the supplied speaker plug is a future physical assembly step; nothing was electrically rewired through tools. Keep or label the original wire polarity when preparing the lead.

The modeled red lead follows the source board's **VO+** output and the modeled black lead follows **VO−**. The black speaker lead is not a ground connection. Adafruit describes these as bridge-tied speaker outputs with no speaker connection to ground. [Official amplifier pinouts](https://learn.adafruit.com/adafruit-pam8302-mono-2-5w-class-d-audio-amplifier/pinouts).

The source Eagle footprint gives output pad centres at board-local **(20.447,9.293)** for VO+ and **(20.447,5.793)** for VO−, a **3.5 mm pitch**. The source terminal footprint outline is 7 × 7 mm. The green housing, wire-entry ports, clamp screws and height in this model are illustrative, not a verified 3D model of the supplied terminal. Its housing starts above the imported STEP's pad representations to avoid modeling an overlap. Exact installed terminal standoff, height and wire-entry geometry must be checked physically.

## Mount and wire changes

- Reader, display, case dimensions and speaker envelope dimensions were preserved. The speaker remains a **15 × 10 × 3.5 mm listing-based rectangular envelope**, not an exact oval speaker/magnet/diaphragm model.
- The speaker's right retainer boss moved outward to **X93, Y114.3 mm**, giving the cable room to leave the guide notch and turn. Its offset is now `speaker_right_boss_offset = 8 mm`. The removable retainer, clearance hole, blind pilot and screw position were updated. A fresh cut feature verifies the moved pilot location.
- Audio screw heads now use a **provisional Ø3.5 mm** envelope and a **3 mm precision-driver** envelope. The earlier Ø3.8 mm heads crowd the source terminal footprint. The small nominal gap is not a manufacturing tolerance guarantee; purchased fasteners and the actual terminal must be checked.
- Each lead uses genuine editable **3D sketches and native solid pipe features**. The original preliminary spline sweep is retained suppressed in history; the visible path has exact **3 mm service-turn arcs**, a straight guided section and a smooth 3D terminal fan-out. Native control points can be edited. Future module-position changes require rerouting the path rather than assuming it follows every placement parameter automatically.
- Assumed insulated wire OD is **1 mm**. The red insulated route measures **59.40 mm**, and the black **57.87 mm**. Each has a **1.8 mm illustrative bare end**, bringing modeled totals to about **61.20 and 59.67 mm**. These fit within the listing's nominal 80 mm lead length, leaving approximately 19–20 mm for physical trimming/termination/slack decisions. The drawn bare-end length is **not** a stripping instruction.
- Minimum sampled centreline bend radii are approximately **2.89 mm red** and **2.95 mm black**, above the provisional 2 mm design minimum. The actual cable's minimum bend radius is unknown. The two insulated leads have a reported minimum separation of zero in Fusion: they may touch; modeled solid intersections above the 0.001 mm³ check threshold were absent. No manufacturing margin is claimed for the unmeasured wire OD.
- A floor-supported open wire guide and a through-slot provide an anchor for a small cable tie. The visible **2.5 mm tie** is an illustrative purchased-hardware representation; its exact size and clamp force are unverified. At assembly it should retain the insulation without damaging it. A loose visual tie is not evidence of validated strain-relief force.
- Added floor supports under the wire guide and speaker retainer bosses, plus a centre rib below the speaker ledge, improve print support. Printer/material, actual fit and remaining support/bridging requirements still require slicer review.

## Proposed assembly order

1. Dry-fit the real speaker frame and cable exit in the cradle. Confirm that the ledge/retainer contact only the frame and do not press the diaphragm; adjust the provisional envelope, notch or contact surfaces as necessary.
2. Fit the PAM8302 to its holder using the two selected M2 screws. Verify the source hole-size difference documented in [README.md](README.md), actual head clearance and actual screw engagement.
3. Seat the speaker and fit its removable retainer with two screws. Check its sound face against the provisional rear-wall slots and confirm any required gasket/acoustic clearance.
4. Route the speaker lead through the right-hand notch, around the illustrated service turn and into the open guide. Dry-fit the lid and PCB before choosing the final wire length.
5. With power disconnected, prepare the bare ends to suit the **actual terminal's** strip-length specification, preserve polarity and clamp them in the amplifier's speaker +/− terminals. Avoid leaving exposed conductor outside the clamp. The original plug can be removed at this stage if following this termination choice.
6. Retain the insulated cable at the tie anchor after checking the real wire OD and available slack. Leave enough service slack to undo the speaker retainer without tugging the speaker's solder joints.
7. For future speaker removal, disconnect the leads and release the tie first, then undo the two retainer screws and lift off the bar. The central PCB retains its independent vertical removal path.
8. Test the notification sound and amplifier gain with the 1 W speaker, then verify the closed lid, wiring and sound opening. Gain and firmware were left unchanged by this CAD work.

## Checks and remaining limits

The updated model has no timeline warnings/errors and no solid intersections above tolerance among the base, closed lid, central PCB, display, community RFID, amplifier, speaker envelope, retainer, illustrative terminal, lead bodies and tie. Receiving-pilot overlap from the four nominal M2 screw shanks is intentional and checked against the expected annular volumes. Screw heads and 3 mm drivers clear the new terminal and wiring. Upward lid removal and the filled full-height central-PCB removal prism remain clear. The user's lid pose and final lid/display visibility were preserved.

To establish fabrication readiness, the remaining evidence is the physical speaker frame/tab and cable-exit geometry; wire OD/bend limits; actual terminal housing/ports/strip length; actual M2 head and engagement dimensions; and a print-fit/acoustic test. No additional measurements were invented or presented as manufacturer-verified dimensions. Existing source-based display and community RFID model limitations remain in force.
