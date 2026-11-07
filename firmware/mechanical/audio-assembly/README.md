# PAM8302 amplifier and selected mini speaker

> **Current wiring update:** the existing document now includes modeled red/black leads, a source-footprint illustrative terminal, a wire guide/tie anchor, revised speaker screw positions and print-support ribs. See [the wiring layout, assembly steps and current editable archive](WIRING.md). The earlier dimensions and archive below describe the pre-wiring stage. Actual hardware interfaces remain unmeasured, so the current assembly is ready for review and physical fit testing rather than fabrication approval.

Built inside the existing `ZeroTrustUSB_C15_Mechanical_Drawing` document. The enclosure remains **150 × 120 × 60 mm**, and its native design-history timeline remains enabled. The central provisional PCB, display, community RFID reference, firmware and electrical connections were preserved. Lid/display visibility and the user's moved lid pose were restored after interior review images.

## Source identification and speaker choice

The user supplied [2130_Web.pdf](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/2259/2130_Web.pdf), confirming **Adafruit PAM8302 #2130**. The actual manufacturer STEP was imported without scaling from the [Adafruit CAD parts repository](https://github.com/adafruit/Adafruit_CAD_Parts/tree/main/2130%20PAM8302). The local unmodified source is `2130 PAM8302_MANUFACTURER.step`, SHA-256 `B1C5DD72BD6CA331C666666F1F061C49ECAA2994C6505DEC3C82E514D734DB66`. The mounting pattern was cross-checked against [Adafruit's PCB CAD](https://github.com/adafruit/Adafruit-PAM8302-Mono-Amplifier-PCB), retained locally as `Adafruit PAM8302_SOURCE.brd`.

The user supplied two speaker options and delegated selection for short approved/denied notification sounds. The **first, smaller DWEII speaker, ASIN B0D7SC3ZFG**, was selected for compact packaging and short tones. Its [listing](https://www.amazon.com/dp/B0D7SC3ZFG) specifies a **15 × 10 × 3.5 mm, 1 W, 8 Ω** speaker and an 80 mm lead. The listing photos were inspected for qualitative orientation only; no dimensional coordinates were estimated from photos. Images are retained as source references. **No exact manufacturer STEP or detailed mounting drawing was found.** The black speaker solid is therefore a clearly named, rectangular listing-based envelope, not a detailed or exact speaker model. Its oval rim, magnet, diaphragm, tabs and connector are not reconstructed from photographs.

The alternate [uxcell speaker, ASIN B0D9QXMKWG](https://www.amazon.ca/dp/B0D9QXMKWG), was not installed. Third-party copies suggest a 44 × 31 × 15 mm, 3 W, 4 Ω item, but its primary listing was inaccessible during this work; those alternate dimensions were not used for fabrication. Selection of the smaller speaker is a packaging recommendation for notification tones, not a measured loudness or speech-intelligibility comparison.

The Adafruit document supports speakers of at least 4 Ω, so the selected 8 Ω load is within its stated range. The small speaker is rated 1 W; amplifier gain/output must be set appropriately rather than assuming full amplifier output is suitable. No gain or firmware changes were made, and audio performance has not been tested. The speaker connector description is inconsistent between the supplied URL and listing text (2.54 versus 1.25 mm); no exact plug geometry or electrical mating compatibility is claimed.

## Amplifier holder and screws

- Imported source envelope: **24.13 × 15.24 × 3.1 mm**. Installed headers and terminal blocks are not complete in this STEP.
- Board origin in closed-case coordinates: **X20, Y101.3, Z7 mm**. The source model retains its original dimensions.
- Two source mounting centres, board-local XY: **(21.59,2.286)** and **(21.59,12.954) mm**, pitch 10.668 mm.
- Source discrepancy: mounting drill is **2.54 mm in the STEP** and **2.2 mm in the PCB CAD**. The same centres agree. Nominal **M2** screws clear both; the model's source holes were not changed.
- Three low holder walls are integrated into the base; the existing rear case wall forms the fourth boundary. The holder is open on top for the volume trimmer and connection access. It is a surrounding pocket, not a closed cover.
- Board underside is Z7; two **Ø4.5 mm** bosses rise from the floor to support it. Holder walls end at Z8, below the central PCB's underside Z11, preserving the PCB's vertical removal path.
- Two separately named nominal **M2 × 6 mm** screw models include shanks, heads and illustrative slotted drives. Threads are not modeled. Assumed heads are **Ø3.8 × 1.6 mm**; receiving pilots are **Ø1.6 × 4.9 mm**, bottom Z2.1. Nominal engagement is **4.4 mm**, with 0.5 mm tip clearance. Purchased screw geometry and pilot tapping/printing must be verified.
- A conservative **12 mm additional height above the STEP** was checked for installed connections and adjustment access; this is an assumed reservation, not a verified terminal or plug model.

## Speaker holder, retention and sound opening

The speaker envelope is upright against the opposite wall from the RFID: **X70–85, Y112.7–116.2, Z15–25 mm**, with its nominal sound face toward the rear wall. This orientation is a provisional mounting choice. The 3 mm rear wall starts at Y117, leaving a nominal 0.8 mm gap to the modeled speaker face.

The speaker rests on a wall-attached bottom ledge. Side guides and a **separate removable top retainer** hold the provisional envelope. The retainer is fastened by two additional modeled M2 × 6 screws into Ø1.6 mm pilots in Ø4.5 mm bosses. Their centres are **(66.5,114.3)** and **(88.5,114.3) mm**. Retainer thickness is 1.5 mm, with 0.3 mm clearance above the speaker. Nominal screw engagement is 4.5 mm with 0.5 mm tip clearance. Remove the two retainer screws and lift off the bar before lifting out the speaker. No holes were added to the speaker itself.

A provisional wire notch opens the right guide, and **five 1.2 × 6 mm slots** pass through the rear wall behind the sound face. The cable exit, connector fit, contact with the speaker's real frame, acoustic gap, grille coverage and any gasket must be confirmed against the actual speaker before printing. Do not clamp the diaphragm. The exact oval frame/tab outline is not established by the rectangular envelope. No actual wire route, plug model, acoustic tuning or complete populated-PCB fit is claimed.

## Checks and saved files

`validation.json` records:

- Zero solid intersections among the modeled base, closed lid, central PCB, display, community RFID, amplifier, speaker envelope and retainer.
- Four audio screw checks, with only intentional shank overlap inside receiving pilots; heads, other solids and 4 mm driver envelopes clear.
- Clear upward lid removal at 0.1, 3, 10 and 60 mm.
- A clear full-height vertical removal sweep for the complete central PCB rectangle.
- Clear amplifier removal after undoing its screws, and speaker/retainer removal in assembly order.
- No timeline errors/warnings; the user's lid pose is preserved.

[Audio mounts close-up](audio-mounts-closeup.png) · [Interior](audio-interior.png) · [Top view](audio-top.png) · [Editable full assembly](ZeroTrustUSB_Audio_Assembly_EDITABLE.f3d) · [Pre-audio backup](Before_Audio_Addition_BACKUP.f3d) · [Validation](validation.json) · [Save/export record](delivery.json)

The archive includes the earlier GPL-3.0 community RFID reference; its [unchanged source, license and accuracy limitations](../rfid-community-model/README.md) remain applicable. The source-based display limitations and provisional main-PCB mounting dimensions also remain applicable. The current editable archive is the audio assembly in this directory; earlier stage archives are retained historically.
