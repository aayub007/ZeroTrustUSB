# Adafruit #2050 mounted to the removable lid

Saved in the existing `ZeroTrustUSB_C15_Mechanical_Drawing` document, version 63. Design history is enabled; timeline groups 04 and 05 contain the source-based display, rigid lid mate, opening, pocket and four mounting bosses. Timeline groups are expanded. The user's moved lid pose was retained. The base and central provisional PCB retain their existing features. No firmware or electronics documents were edited.

This is a **source-based reconstruction, not an imported complete manufacturer STEP or a verified complete populated assembly**. The official CAD library search found no complete #2050 STEP. Other Adafruit 3.5-inch products were not substituted. The PCB outline, tab radii, FPC slot, four mounting holes and 40 header drills come from the official resistive-touch Eagle board. The LCD envelope and active face come from the manufacturer-linked panel drawing. Headers, SD socket, flex cable and other populated electronics are omitted.

## Sources and dimensions

- [Official #2050 product](https://www.adafruit.com/product/2050)
- [Guide downloads and LCD drawing](https://learn.adafruit.com/adafruit-3-5-color-320x480-tft-touchscreen-breakout/downloads)
- [Official PCB source](https://github.com/adafruit/3.5inch-TFT-Breakout-PCB)
- [Official CAD parts library](https://github.com/adafruit/Adafruit_CAD_Parts)
- Local raw LCD drawing: `../research/Adafruit35inTFT.pdf`.

| Feature | Dimensions, mm | Basis |
|---|---|---|
| Board bounding outline, including mounting tabs | 96.52 × 66.04 | Eagle CAD; central board width 55.88 |
| Mounting holes | Four Ø3; pitch 91.44 × 60.96 | Eagle CAD |
| Mount centers, landscape board-local XY | (2.54,2.54), (93.98,2.54), (2.54,63.50), (93.98,63.50) | Eagle CAD |
| PCB thickness | 2 | Nominal retail specification; physical stack unverified |
| Raw LCD envelope | 84.07 × 54.34 × 3.3 | Manufacturer-linked panel drawing |
| Active area | 73.44 × 48.96 | Panel drawing |
| Touch viewing area | 75.09 × 50.66 | Panel drawing |
| Case outside dimensions, closed | 220 × 185 × 75 | Existing case preserved |

The source coordinate mapping to landscape board-local coordinates is X = Eagle Y + 43.18; Y = −Eagle X + 33.02. The panel top datum uses Eagle Y = 47.4. Eagle's panel outline length is 84.7, whereas the raw panel drawing gives 84.07; the reconstruction keeps the top datum and uses the raw length. This alignment and the user's physical board revision require confirmation before fabrication.

## Editable provisional mounting choices

The display board is centered on the lid. In closed case coordinates, its origin is (61.74,59.48,68), board top Z70 and glass front Z73.6. A rigid joint attaches the display parent to an offset joint origin inside the lid; changing `display_board_origin_x/y/z` moves the assembly. Corresponding lid sketches reference these parameters.

- PCB-to-panel gap: assumed 0.3 mm; front recess: 1.4 mm.
- Panel pocket: 0.3 mm clearance per side; 1.2 mm remaining bezel thickness.
- Viewing aperture: 76.09 × 51.66 mm, allowing 0.5 mm per side beyond the nominal touch viewing area.
- Pocket roof Z73.8 leaves 0.2 mm above the modeled glass, avoiding intentional pressure on the resistive panel.
- Four Ø5.4 mm lid bosses extend 2 mm down to the modeled board top. Nominal panel-to-boss side gap is 0.31 mm.
- Provisional M2.5 × 6 screws enter from inside, through the source Ø3 board holes into Ø2.1 × 4.2 mm blind pilots. Modeled engagement is 4 mm and outside pilot roof is 0.8 mm. Screw envelopes are validation objects only; no hardware solids were added. Actual fastener selection and FDM pilots require physical confirmation. Threads are not modeled.

Actual PCB thickness, spacer/gap arrangement, physical revision, populated underside height and flex-cable requirements remain unverified. No final fabrication fit is claimed for these dimensions.

## Verification and deliverables

`validation.json` records zero timeline warnings/errors, zero solid intersections in closed alignment, four nominal fastener envelope checks and collision-free upward lid/display removal at 0.1, 3 and 10 mm. A display-origin parameter was changed by 1 mm, recomputed, checked for joint following and restored. Base/central-PCB feature counts and the user's lid pose were preserved. These checks cover the modeled simplified geometry only.

- `ZeroTrustUSB_Display_On_Lid_SOURCE_BASED.f3d`: editable Fusion archive.
- `Before_Display_Lid_Addition_CURRENT_POSE.f3d`: pre-addition archive.
- `display-lid-isometric.png`: lid viewing side.
- `display-and-enclosure.png`: enclosure with the user's lid arrangement preserved.
- `add_display.py`, `finish_display.py`: modeling and verification scripts.
- `Adafruit_2050_Resistive_Source.brd`, `source_geometry.json`: source and extracted geometry.

Manufacturer source attribution and license are retained in `MANUFACTURER_README.md` and `MANUFACTURER_LICENSE.txt` (CC BY-SA); the reconstructed PCB geometry is derived from that source. The SHA-256 of the source board is `93ed73f36335bfe19fe1089d4f23b3a1810b4e013f129c59973e1f9ea873834d`.
