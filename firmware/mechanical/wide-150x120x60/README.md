# 150 × 120 × 60 mm enclosure and provisional side-wall RFID layout

The existing `ZeroTrustUSB_C15_Mechanical_Drawing` was widened from 100 to **120 mm**. Length remains 150 mm and total closed height remains 60 mm. The native parametric timeline remains enabled; group **06** contains the provisional RFID envelope and polymer slide channels. The lid display retains its original source dimensions and follows the new case centre. The user's moved lid pose was restored before saving. Electronics documents and firmware were not edited.

The centred PCB reference remains **130 × 80 × 1.6 mm**, with unverified 5 mm inset mounting holes. The interior between 3 mm walls is **144 × 114 mm**. PCB edge clearance is 7 mm along X and 17 mm along Y. The base is 57 mm high, the lid plate is 3 mm thick, and the PCB underside remains 8 mm above the inside floor.

## RFID source update and remaining assumptions

### Current body thickness and visible model

The user subsequently reported **0.2 cm thickness**, so the current simplified reader body is **59.9 × 39.7 × 2 mm**. `rfid_body_thickness` is editable and explicitly attributed to the user. The body is opaque green for visibility, with no invented antenna traces, ICs, mounting holes or pins. Its named component is now `RFID_SideWall_MFRC522_59p9x39p7x2mm_UserThickness_MountsUnverified`. Earlier 10 mm reader-body envelope statements below are historical and superseded; they do not describe the current reader solid.

The connector/wire reference keeps its independent **10 mm depth**, with the existing **15 mm plug + 10 mm wire access** length allowances. These are still assumptions and are not reduced to the body's 2 mm thickness. The cradle narrowed with the reader; the right rear lip is now also reversibly suppressed to avoid crossing the deeper connector reservation. The bottom ledge and left channel/lip remain. Final retention remains unresolved until the actual header/components are checked.

The saved document intentionally shows the interior with lid/display hidden, an opaque green reader and a partially transparent PCB. Their geometry and lid pose were preserved. Enable `Removable_Lid` and the display parent in the Browser to show the complete assembly. The separate connector-space reference stays hidden. [Interior view](rfid-green-2mm-interior.png), [close-up](rfid-green-2mm-closeup.png) and [thickness record](rfid-body-thickness.json) document the change. The same editable F3D archive was refreshed, and [the pre-change backup](Before_RFID_2mm_Thickness_BACKUP.f3d) is retained. Modeled collision, fastener, removal and connector-space checks pass without feature errors. This remains a simplified mechanical reference; actual protruding populated components and header geometry are not modeled.

### Added connector and wiring allowance

The reader face remains **59.9 × 39.7 mm**. Following the user's request to allow for pins and connecting wires, timeline group **07** adds a separate nonphysical reference component with **15 mm assumed header/plug allowance plus 10 mm wire/withdrawal allowance** beyond the reader's right (+X) edge. The total longitudinal reader-plus-service envelope is **84.9 mm**. These are editable parameters `rfid_connector_extra_length` and `rfid_wire_access_extra_length`.

The reservation spans X104.95–129.95, Y4–14, Z10–49.7 mm. It reserves the full reader height instead of inventing pin coordinates. The actual pin length, header location, straight/right-angle orientation, plug size, cable type and bend radius remain unverified; the chosen +X exit is a provisional layout assumption. A different header orientation may require relocating this service space. No actual pin or connector model was added, and the board was not enlarged. The enclosure remains 150 × 120 × 60 mm.

The right side-channel extrusion is reversibly suppressed because it crossed the new service space. The bottom ledge, left channel and rear edge lips remain. **Final secure reader retention is unresolved** pending the physical header and board geometry; this open-ended cradle is a layout study, not a print-ready mount. No holes were invented in the reader. The nonphysical reservation is hidden in the normal saved view, and can be enabled in the Browser under `RFID_CONNECTOR_AND_WIRE_SPACE_PROVISIONAL_RightEdgeExit`.

[Connector-space preview](rfid-connector-wire-allowance.png) and [connection-space checks](rfid-connection-space.json) show the separate allowance. It has zero intersections with the modeled base, lid, PCB, reader and display. An assumed plug can withdraw 10 mm along +X without a modeled collision. The existing twelve nominal fastener checks, PCB removal and lid/reader removal checks also passed after the cradle change. These checks do not establish the physical connector fit or a minimum wire bend radius. The document and main editable F3D archive were saved again; [pre-change backup](Before_RFID_Connection_Space_BACKUP.f3d) is retained.

The user subsequently identified [this SunFounder MFRC522 module PDF](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/5531/4411_CN0090%20other%20related%20document%20%281%29.pdf) as their RFID documentation. Page 2 gives the reader board dimensions as **59.9 × 39.7 mm**. The separate white tap card is **85.5 × 54 mm** and the key fob is 28 × 35.3 × 4 mm. These are separate items; the card dimensions are not used for the internal reader cradle. See [extracted source record](rfid-user-source.json).

The saved Fusion envelope and dependent cradle now use the reader's documented 59.9 mm length and 39.7 mm vertical height. The component is named `RFID_SideWall_MFRC522_UserPDF_59p9x39p7_DepthAndMountsUnverified`. The previous 60 × 40 mm estimate below is historical. The depth remains an assumed 10 mm. This PDF does not specify detailed edge geometry, board thickness, populated depth, mounting-hole positions or connector clearance, so the rectangular envelope and slide cradle remain provisional. The supplied document also does not establish the exact delivered board revision. Firmware, GPIO assignments and electronics are unchanged; tutorial wiring in the document was not applied.

After the update the envelope occupies X45.05–104.95, Y4–14, Z10–49.7 mm. All modeled collision, screw and removal checks passed again; the existing document and editable archive were saved. The enclosure remains 150 × 120 × 60 mm. RF performance through the wall is still untested.

### Earlier assumed envelope record

Repository identification: MFRC522 purchase ASIN **B07VLDSYRW**, with a reseller-suggested HiLetgo identity that remains unconfirmed. [Purchase link](https://www.amazon.ca/dp/B07VLDSYRW). The prior [research](../RESEARCH.md) does not establish the delivered board outline, mounting holes, header orientation or populated height. No verified manufacturer STEP or mechanical drawing is available for this exact purchased board.

The newly named component `RFID_SideWall_ASIN_B07VLDSYRW_ASSUMED_60x40x10_NoVerifiedMounts` is therefore a **60 mm long × 40 mm high × 10 mm deep assumed populated envelope**, not a source-accurate RFID model. These dimensions remain editable parameters. Its antenna-facing surface is assumed to be in the XZ plane, facing outward toward negative Y through a long side wall. The envelope occupies X45–105, Y4–14, Z10–50 mm. The wall is 3 mm thick and uncut, with an assumed 1 mm wall-to-envelope air gap. Read distance and operation through the wall are not tested.

Five real sketch/extrusion features add a bottom ledge, two side channels and two rear edge lips to the base. The provisional channels have 0.3 mm envelope clearance, 1.5 mm walls and a 1.7 mm ledge. They are an open-top, hole-free polymer cradle study; no RFID mounting holes were invented. The reader can nominally slide upward after lid removal. Actual retention, board-edge/component clearance, connector orientation, strain relief and cable bends must be resolved against the physical board before fabrication. The envelope does not represent antenna keep-out geometry, and no complete RF installation has been validated. No wall opening or permanent external marking was added.

The RFID envelope is 6 mm clear of the bare PCB's front edge; the channel rear edge is 4.2 mm clear. Its top is 4 mm below the lid lip's lowest plane and 3 mm below the modelled display PCB's lower elevation. These are simplified-model measurements, not clearances to a populated main PCB or an actual RFID header.

## Verification and deliverables

`validation.json` records zero modeled assembly intersections, zero feature warnings/errors, all 12 previously modeled screw/head/driver checks passing, and retained PCB/lid removal clearance. RFID slide-out checks at 0.1, 3, 10 and 50 mm pass with the lid removed. The new cradle and RFID envelope clear the PCB's full vertical removal path. The actual RF performance and fit of all other separate modules remain unverified.

- [Interior with provisional RFID cradle](wide-side-rfid-interior.png)
- [Top view of the RFID service strip](wide-rfid-top.png)
- [Closed enclosure](wide-closed.png)
- [Assembly retaining the user's lid position](wide-assembly.png)
- [Editable Fusion archive](ZeroTrustUSB_150x120x60_RFID_PROVISIONAL_EDITABLE.f3d)
- [Pre-change backup](Before_Width120_RFID_BACKUP.f3d)
- [Validation](validation.json) and [save/export record](delivery.json)

Previous [compact enclosure](../compact-150x100x60/README.md) and [source-based display](../display-2050-lid/README.md) records remain available. This width and RFID study supersede the compact enclosure's 100 mm width; the main PCB reference, screw assumptions and display reconstruction limitations otherwise remain applicable.
