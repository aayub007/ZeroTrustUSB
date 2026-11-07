# Simple ZeroTrustUSB enclosure rebuild

Saved in the existing **ZeroTrustUSB_C15_Mechanical_Drawing v54**, with Capture Design History enabled. Exactly three components remain: `Enclosure_Base`, `Removable_Lid`, and `PCB_Reference_PROVISIONAL_160x100_Mounts_Unverified`. Each contains one solid. No module models, joints, connector openings, vents or cable-routing geometry were added.

[Editable CAD](ZeroTrustUSB_Simple_Enclosure_EDITABLE.f3d) · [Pre-reset full-design backup](ZeroTrustUSB_Before_Simple_Reset_BACKUP.f3d) · [Closed isometric](simple-closed-isometric.png) · [Lid-hidden PCB view](simple-lid-hidden.png) · [Four-standoff view](simple-four-standoffs.png) · [Validation](validation.json)

The PCB is temporarily transparent in the lid-hidden review image so all four standoffs are visible. The saved assembly is closed with normal PCB opacity.

## Dimensions

| Item | Dimension |
|---|---|
| Closed exterior, including lid | **220 × 185 × 75 mm** |
| Base height / lid plate thickness | 72 / 3 mm |
| Walls / solid floor | 3 / 3 mm |
| Outside vertical corner radius | 2 mm |
| Lid locating lip | 3 mm deep, 2 mm thick |
| Provisional lip fit | 0.3 mm per side |
| PCB reference | **160 × 100 × 1.6 mm**, provisional |
| PCB origin in enclosure | X = 30 mm, Y = 42.5 mm |
| PCB underside / top elevation | Z = 11 / 12.6 mm |
| Clearance above inside floor | **8 mm**, provided by four standoffs |
| PCB side clearance to inside walls | 27 mm along X; 39.5 mm along Y |
| PCB standoff outside diameter | 8 mm |

No exterior enlargement was needed. All dimensions, placements and hole patterns use editable parameters and real constrained sketches, extrusions, cuts and fillets. Four-hole features use constrained construction rectangles to define their mounting patterns.

## Explicit screw arrangement

Screw solids were not added; the saved design remains three components. Eight temporary nominal screw envelopes were used for clearance checks only. Threads are not modeled.

| Feature | Lid, four screws | PCB, four screws |
|---|---|---|
| Selected provisional arrangement | M3 × 12 button-head machine screws | M3 × 8 button-head machine screws |
| Clearance holes | Ø3.4 mm | Ø3.4 mm |
| Base receiving feature | Ø10 mm corner bosses | Ø8 mm floor standoffs |
| Nominal tapping pilot | Ø2.5 mm, 12 mm deep | Ø2.5 mm, 7 mm deep |
| Shank engagement | 10.8 mm | 6.4 mm |
| Pilot bottom clearance | 1.2 mm | 0.6 mm |
| Head seating | Ø6.4 × 1.8 mm counterbores | Head bears on PCB reference |

The assumed button-head envelope is Ø5.7 × 1.65 mm; actual purchased screws must match or the parameters must change. The lid counterbores leave a 1.2 mm seat and keep the assumed heads below the 75 mm exterior height. Nominal Ø2.5 mm pilots are intended for an M3 tapping operation after printing; machine screws are not assumed to form threads automatically. Printed thread strength and tolerances require physical confirmation. The provisional tool checks use a Ø4 mm lid driver shaft and Ø8 mm clear space above the PCB screw heads.

Lid screw centres are 7 mm from adjacent outside edges: (7, 7), (213, 7), (7, 178), (213, 178) mm. Four Ø14 mm reliefs in the lip clear these bosses. Removing the four lid screws permits straight upward lid removal.

## Provisional PCB mounting pattern

The available local custom-board backup has a 160 × 100 mm outline and **no verified mounting holes**. Fusion cloud search was offline, so a newer finalized board could not be inspected. Its thickness and mounting pattern remain explicitly provisional.

The four assumed holes are Ø3.4 mm, inset 5 mm from each board edge: **(5, 5), (155, 5), (5, 95), (155, 95) mm in board coordinates**, giving a **150 × 90 mm** pattern. In enclosure coordinates their centres are (35, 47.5), (185, 47.5), (35, 137.5), (185, 137.5) mm. Separate X/Y inset parameters allow this pattern to be replaced when verified. These holes exist only in the mechanical reference plate; the electronics PCB was not edited.

After removing the lid and four PCB screws, the plate lifts vertically off the standoffs. No populated components are represented, so these checks do not establish clearance to actual nearby PCB components.

## Verification and preservation

- Before deletion, a native checkpoint save returned success and the complete previous design was exported as a 5,644,162-byte F3D backup.
- The original timeline, occurrences, bodies, sketches, joints and 172 user parameters were cleared. History remained enabled. The rebuild contains no previous module geometry.
- Complete recompute reports no feature errors or solid interference. Every new sketch is fully constrained.
- The conservative solid PCB removal envelope, covering 64 mm of upward travel, clears the base. Lid lifts of 0.1, 1, 3 and 10 mm clear both base and PCB.
- All eight transient screw/head/tool checks pass. Shank/pilot overlaps match only the intended nominal engagement volumes.
- Small wall, lip-clearance and PCB-length changes recompute successfully; original expressions were restored. PCB centering follows its length parameter.
- Final native document save and editable F3D export both returned success. Fusion cloud search remained unavailable; this does not establish that a remote version upload has completed.

Separate electronics schematic/PCB documents and firmware were not modified. Printer, material, finished PCB hole pattern and actual screw fit remain unverified. This is a simple provisional mechanical model, not a print-fit certification.
