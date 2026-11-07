# Compact ZeroTrustUSB enclosure

The existing `ZeroTrustUSB_C15_Mechanical_Drawing` document now uses **150 × 100 × 60 mm outside dimensions including the lid**. Native design history and the original editable sketch/extrusion/fillet features remain enabled. No scaled copies of components were used. The display retains its source dimensions; only enclosure parameters and the approved provisional mechanical PCB reference changed. Electronics documents and firmware were not edited.

The user approved a **130 × 80 × 1.6 mm provisional PCB reference**. This is not the size of a verified final electronics board. Its four provisional Ø3.4 mm holes are 5 mm from each edge: local XY (5,5), (125,5), (5,75), (125,75), giving a 120 × 70 mm pitch. The actual board outline and mounting pattern still require finalization.

| Feature | Millimetres |
|---|---|
| Closed enclosure exterior | 150 × 100 × 60 |
| Base height / lid thickness | 57 / 3 |
| Wall / floor thickness | 3 / 3 |
| Interior between walls | 144 × 94 |
| Provisional PCB reference | 130 × 80 × 1.6 |
| PCB lower-left position | X10, Y10, Z11 |
| PCB underside clearance above floor | 8 |
| PCB edge clearance to inside walls | 7 per side |
| Lid locating lip depth / thickness | 3 / 2 |
| Lip fit clearance | 0.3 per side, provisional |
| Lid screw centres from adjacent outer edges | 6 |
| Corner boss diameter | 10 |
| Minimum PCB corner-to-corner-boss gap | 0.657 nominal |

The lid screw centres moved from 7 mm to 6 mm from adjacent edges because the previous positions intersected the corners of the approved 130 × 80 board reference. The bosses retain Ø10 mm, M3 tapping pilots and accessible button-head counterbores. PCB standoffs remain Ø8 mm, with provisional M3 mounting. All retained fastener arrangements are documented in the earlier [simple rebuild](../simple-rebuild-20261023/README.md) and [display mounting](../display-2050-lid/README.md); the dimensions above supersede their larger case/PCB dimensions and corner screw offsets.

The source-based #2050 display remains centered on the lid, with its existing viewing opening, recessed panel pocket and four M2.5 mounting bosses. It remains a simplified reconstruction rather than a complete manufacturer STEP. Actual display stack height, populated electronics, physical fasteners and FDM tolerances require confirmation. This reduced enclosure has been checked only for the currently modeled base, lid, provisional bare PCB and simplified display assembly. Fit of omitted wired modules or a populated PCB is not established.

## Checks and files

`validation.json` records zero feature errors/warnings and zero closed-assembly solid interferences. All 12 nominal screw, head and driver-envelope checks passed. The complete PCB outline can lift vertically past the base walls and corner bosses, with the lid removed. Lid/display assembly lift checks at 0.1, 3, 10 and 60 mm passed. The display's parametric joint followed the changed case dimensions. The user's moved lid position was preserved in the saved design; the closed view temporarily uses a recorded review position.

- [Closed isometric](compact-closed-isometric.png)
- [Central PCB and four standoffs](compact-central-pcb.png); PCB is transparent in this image only.
- [Assembly with user's lid position](compact-assembly-user-pose.png)
- [Editable Fusion archive](ZeroTrustUSB_150x100x60_EDITABLE.f3d)
- [Pre-resize backup](Before_Compact_Resize_CURRENT_BACKUP.f3d)
- [Verification](validation.json) and [save/export record](delivery.json)

The modeled closed exterior envelope is approximately 71% smaller by volume than the prior 220 × 185 × 75 mm case. No other module models, openings or decorative features were added.
