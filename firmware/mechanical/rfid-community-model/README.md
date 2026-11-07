# Downloaded RC522 STEP reference — exact hardware match unverified

Added to the existing `ZeroTrustUSB_C15_Mechanical_Drawing` Fusion document. The downloaded model replaces the plain green rectangle visually, with the original documented/user-reported **59.9 × 39.7 × 2 mm fit reference retained as a hidden, editable component**. The existing enclosure remains **150 × 120 × 60 mm**. Firmware, electronics documents and the user's lid position were preserved. Lid and display visibility were restored after taking the interior screenshot.

This is **not a verified SunFounder or exact purchased-board model**. The source is the [RaspbianFrance/rfid-rc522 repository](https://github.com/RaspbianFrance/rfid-rc522), file [rc522-rfid.step](https://github.com/RaspbianFrance/rfid-rc522/blob/master/rc522-rfid.step). Repository author attribution and the GPL-3.0 license are retained with the downloaded source in this directory. The second candidate repository, XymaBraz/RFID-RC522, was empty when inspected; it supplied no geometry. An NXP MFRC522 IC library model was rejected because it represents only the chip, not the reader module.

## Measured differences

| Dimension | Downloaded community STEP | User's documented/reported reference |
|---|---|---|
| Long board edge | 59.9 mm | 59.9 mm |
| Short board edge | 39.2 mm | 39.7 mm from SunFounder PDF |
| PCB thickness | 1.5 mm | 2 mm reported by user |
| Full populated depth | 8.3 mm including modeled header | Unverified; 2 mm body does not establish pin/connector depth |
| Header | Eight right-angle pins | Actual header geometry/orientation not established |

The model contains a blue board, holes, raised RFID marking, connector housing/pins and a component representation. It is itself simplified and does not establish a complete antenna or IC layout. Its holes, connector geometry and populated details are not accepted as verified manufacturing dimensions for the purchased board. **No scaling or geometry stretching was applied to conceal the differences.** The hidden green fit reference retains the user's dimensions.

The imported reference is named `RFID_RC522_COMMUNITY_STEP_59p9x39p2_NOT_VERIFIED_SUNFOUNDER`, with a source-labelled child component. The native import and actual move/joint features are retained in the timeline; the original STEP does not provide an editable source sketch history for its internals. A real rotation feature turns the board toward the side wall, and a rigid joint with parameter-driven offsets places it relative to the enclosure base.

The community board is centred vertically inside the documented 39.7 mm envelope and its 1.5 mm substrate is centred within the user-reported 2 mm depth. Its full bounds in closed-case coordinates are X45.05–104.95, Y3.5–11.8, Z10.25–49.45 mm. No scaled or mirrored transform is used.

`placement-verification.json` records zero intersections with the modeled base, closed lid, central PCB and display assembly, plus clear upward lid-removal checks. The hidden fit plate is intentionally excluded from physical interference checks because it is an overlapping reference. These checks do not verify the purchased reader's mechanics or RF performance.

The earlier **15 mm plug plus 10 mm wire allowance** remains a hidden, provisional reference. The downloaded right-angle header does not establish that the actual purchased header matches the earlier assumed +X connector exit. Do not treat the generic connector reservation as verified socket insertion, wire bending or unplugging clearance for this STEP header. Final retention and connector geometry still require matching the physical hardware; existing unverified channel features remain provisional.

## Files

- [Imported reference in the enclosure](community-rfid-in-enclosure.png)
- [Standalone source model preview](community-model-inspection.png)
- [Editable Fusion archive containing the imported reference](ZeroTrustUSB_Community_RFID_Reference_EDITABLE.f3d)
- [Pre-import archive](Before_Community_RFID_Import_BACKUP.f3d)
- `rc522-rfid.step`: unchanged downloaded source, SHA-256 `029CB3591392DEFF25626CDC34DCA4D120D4E9096929DA8A4C4EAF2367943DAB`.
- `LICENSE-GPL-3.0.txt`: source repository license, retained verbatim.
- `inspection.json`, `placement-verification.json`, `delivery.json`: measured geometry and delivery evidence.
- `import_reference.py`: import, transform, placement, verification and export script.

Earlier [enclosure and fit-reference documentation](../wide-150x120x60/README.md) remains applicable except for the displayed RFID model. The older F3D in that directory is historical; this directory's archive is the current assembly with the community STEP reference.
