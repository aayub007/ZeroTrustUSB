> Current VEML7700 lid revision, 2026-11-06: source-based standard Adafruit4162 QT sensor, four aligned lid mounts, full-board opaque hood and rear-seam light channel/base occluder. Case150 x120 x76mm; printed solid volume98,022.058mm3. Use [new base/lid package](veml7700-lid/ZeroTrustUSB_VEML7700_Lid_Print_Package.zip) and [required optical masks, assumptions and firmware conflict](veml7700-lid/READ_BEFORE_PRINT.md). No firmware/electronics edits. RGB immunity requires real opacity/sealing tests. Right-angle5378 physical identity not confirmed by connector count; standard4162 is modeled from linked guide. Previous packages below are historical.

> Current speaker/port revision, 2026-11-05, Fusion v125: replacement uxcell B0D9QXMKWG speaker and integral holder; ESP32 USB-C passage on MAX side; two rear passages lowered beside speaker. Case150 x120 x76mm; printed solid volume96,528.934mm3. Use [updated package](speaker-side-usbc-revision/ZeroTrustUSB_Updated_Speaker_Print_Package.zip) and [current fit/PCB keepout notes](speaker-side-usbc-revision/READ_BEFORE_PRINT.md). Previous print ZIP is superseded.

> Current print revision, 2026-11-05: **150 x 120 x 76 mm**, corrected asymmetric user PCB mounts, official Pololu3729 model, watertight oriented base/lid STLs; geometric part volume **98,126.861 mm3**. See [print package](final-print-20261105/ZeroTrustUSB_Print_Package.zip) and [required pre-print checks](final-print-20261105/READ_BEFORE_PRINT.md). Physical PCB/template, installed-stack, slicer/support and electrical reconciliation remain conditional. Older entries below are historical.

> **Current 2026-11-01, Fusion v117:** case **150 x 120 x 85 mm**, with **25 mm protected above the 130 x 80 mm PCB reference**. The approved headroom change is applied and exact modeled clearance checks passed. Only overhanging project modules/mounts and their cable passages were raised; base and lid remain the two printed parts. See [current CAD, meshes, views and physical-fit limits](ina219-904-rear-access/STATUS.md). Earlier entries below are historical.

> **Work in progress, 2026-11-01:** Current Limit pins have an open edge cradle and 15.4mm wall clearance; user-confirmed INA219 STEMMA QT and three rear cable pass-throughs are modeled. **PCB header/wiring headroom remains unresolved:** current 60mm case has local 7.4–9.6mm gaps. A 150 x 120 x 85mm / 25mm protected-PCB-space revision awaits the size choice. See [current CAD, views and limits](ina219-904-rear-access/STATUS.md). Older records below are historical.

> **Current 2026-11-01:** MIKROE-4999 manufacturer STEP added to the existing mechanical document. Current enclosure: **150 x 120 x 60 mm**, with a **130 x 80 x 1.6 mm provisional PCB reference**. USB carriers and Click guides are integral with the base; printed straps/retainers are replaced by hardware washers and a provisional integral speaker clip. The print set is base plus lid. See [current CAD, meshes, validation, hardware and fit limits](current-limit-4999/README.md). Earlier records below are historical.

# ZeroTrustUSB mechanical research and provisional layout

Target: existing ZeroTrustUSB_C15_Mechanical_Drawing document. Capture Design History retained.

All units are mm. Manufacturer source coordinates are local to the source PCB/STEP, not the enclosure. Complete structured records: [components.json](components.json), [PCB geometry](pcb-dimensions.json), [STEP geometry](step-dimensions.json), [CSV](component-dimensions.csv).

The current provisional enclosure is 250 x 210 x 85 mm, with 3 mm wall/floor/lid and 0.3 mm lid clearance per side. Plug, tool and population allowances are assumptions, not measured hardware. The enclosure, mounts and provisional cutouts now exist; see ASSEMBLY.md and the final validation records.

Four manufacturer STEP files were imported unchanged in shape. Placement-parameter checks verified that each complete manufacturer model moves together when its X placement parameter changes. Imported source geometry does not gain fabricated native sketch/extrusion history. Simplified and unidentified parts use real named constrained sketches, offset planes and extrusions.

Initial saved layout, before enclosure construction: 20 top-level named components, 105 timeline entries, 137 user parameters, four placement joints, 12 fully constrained envelope sketches and three hidden USB access solids. All four imported model placements passed a 1 mm movement-and-restore check. The ESP32 envelope passed a 70 -> 72 -> 70 mm length check. No timeline messages or cross-component bounding-box overlaps were reported. These are packaging checks, not physical fit verification.

## Component records

### ZeroTrustUSB custom terminal-block PCB, current v1 outline PROVISIONAL

- Source: ../backups/ZeroTrustUSB_v1_before_rules_20261019T031445Z.brd
- Outline: [160, 100]
- Populated height: null
- Mounting holes: []
- Connectors: {"description": "38 placed elements outside outline; current placements are not a physical assembly."}
- Assumptions: PCB thickness 1.6 mm assumed for layout; outline not frozen.
- Remaining gaps: Final PCB placement, mounting pattern, populated height and outline.

### Actual ESP32-S3 clone: unidentified

- Source: User identifies a clone; platformio.ini selects esp32-s3-devkitc-1 for compilation only.
- Outline: null
- Populated height: null
- Mounting holes: null
- Connectors: null
- Assumptions: 70 x 30 x 18 mm envelope; no official DevKitC model substituted.
- Remaining gaps: Clone vendor/version, true outline, mounting pattern, USB positions and header height.

### Adafruit #5858; downloaded model has PQFP32_5X5MM; physical revision unconfirmed

- Source: https://github.com/adafruit/Adafruit_CAD_Parts/tree/main/5858%20USB%20Host%20FeatherWing; https://github.com/adafruit/Adafruit-USB-Host-FeatherWing-PCB
- Outline: [50.8, 22.86]
- Populated height: {"model_total": 8.5, "board": 1.57, "complete_envelope": [51.21374, 22.86, 8.5], "includes_installed_headers": false}
- Mounting holes: [{"x": 48.26, "y": 20.32, "drill": "2.54", "source": "MS1/FEATHERWING_NODIM/hole"}, {"x": 48.26, "y": 2.54, "drill": "2.54", "source": "MS1/FEATHERWING_NODIM/hole"}, {"x": 2.54, "y": 20.32, "drill": "2.5", "source": "MS1/FEATHERWING_NODIM/P$1", "purpose": "mechanical_mounting"}, {"x": 2.54, "y": 2.54, "drill": "2.5", "source": "MS1/FEATHERWING_NODIM/P$2", "purpose": "mechanical_mounting"}]
- Connectors: [{"name": "JP1", "value": "", "package": "1X12_ROUND", "x": "30.48", "y": "19.05", "rot": null}, {"name": "JP2", "value": "", "package": "1X12_ROUND_76MIL", "x": "30.48", "y": "3.81", "rot": "R180"}, {"name": "X2", "value": "USB Type A", "package": "USB_HOST-SMT", "x": "12.7", "y": "11.43", "rot": "R270"}, {"name": "JP4", "value": "", "package": "1X04_ROUND", "x": "33.02", "y": "16.002", "rot": null}]
- Assumptions: USB plug allowance 35 x 18 x 12 mm, facing -X.
- Remaining gaps: Installed header orientation/height, cable type, physical revision match.

### Adafruit #2050 resistive-touch breakout; source PCB revision not matched to physical unit

- Source: https://github.com/adafruit/3.5inch-TFT-Breakout-PCB; https://cdn-shop.adafruit.com/datasheets/Adafruit35inTFT.pdf
- Outline: [66.04, 96.52]
- Populated height: {"complete_assembly": null, "raw_lcd_outer": [84.07, 54.34, 3.3], "raw_lcd_active_area": [73.44, 48.96]}
- Mounting holes: [{"x": -30.48, "y": -40.64, "drill": "3", "source": "U$7/MOUNTINGHOLE_3.0_PLATEDTHIN/P$1", "purpose": "mechanical_mounting"}, {"x": 30.48, "y": -40.64, "drill": "3", "source": "U$15/MOUNTINGHOLE_3.0_PLATEDTHIN/P$1", "purpose": "mechanical_mounting"}, {"x": -30.48, "y": 50.8, "drill": "3", "source": "U$16/MOUNTINGHOLE_3.0_PLATEDTHIN/P$1", "purpose": "mechanical_mounting"}, {"x": 30.48, "y": 50.8, "drill": "3", "source": "U$17/MOUNTINGHOLE_3.0_PLATEDTHIN/P$1", "purpose": "mechanical_mounting"}]
- Connectors: [{"name": "JP2", "value": "", "package": "1X20_ROUND", "x": "0", "y": "-40.64", "rot": "R180"}, {"name": "JP1", "value": "", "package": "1X20_ROUND", "x": "0", "y": "50.292", "rot": "R180"}]
- Assumptions: PCB thickness 1.6 mm; LCD centered on PCB; source PCB rotated 90 degrees in layout.; No final viewing/touch cutout.
- Remaining gaps: Physical PCB revision; complete assembly/header height; raw drawing versus actual touch-stack alignment.

### Adafruit #2130 PAM8302; STEP component PAM8302 v2

- Source: https://github.com/adafruit/Adafruit_CAD_Parts/tree/main/2130%20PAM8302; https://github.com/adafruit/Adafruit-PAM8302-Mono-Amplifier-PCB
- Outline: [24.13, 15.24]
- Populated height: {"model_total": 3.1, "installed_terminal_header_height": null}
- Mounting holes: [{"x": 21.59, "y": 12.954, "drill": "2.2", "source": "U$10/MOUNTINGHOLE_2.0_PLATED/P$1", "purpose": "mechanical_mounting"}, {"x": 21.59, "y": 2.286, "drill": "2.2", "source": "U$11/MOUNTINGHOLE_2.0_PLATED/P$1", "purpose": "mechanical_mounting"}]
- Connectors: [{"name": "JP1", "value": "", "package": "1X05_ROUND_70", "x": "3.048", "y": "7.62", "rot": "R90"}, {"name": "X1", "value": "", "package": "TERMBLOCK_1X2-3.5MM", "x": "20.447", "y": "7.493", "rot": "R90"}]
- Assumptions: Keep volume-trimmer and terminal access clear; installed connectors are not complete in STEP.
- Remaining gaps: Mounting diameter conflict: current PCB 2.2 mm; STEP 2.54 mm at same centers. Actual installed terminal/header height.

### Adafruit #5871 TS3USB30; current PCB CAD

- Source: https://github.com/adafruit/Adafruit-TS3USB30-PCB; https://www.adafruit.com/product/5871
- Outline: [20.32, 22.86]
- Populated height: {"published_product_height": 4.9, "geometry_measured": false}
- Mounting holes: [{"x": 17.78, "y": 2.54, "drill": "2.5", "source": "U$23/MOUNTINGHOLE_2.5_PLATED/P$1", "purpose": "mechanical_mounting"}, {"x": 2.54, "y": 2.54, "drill": "2.5", "source": "U$31/MOUNTINGHOLE_2.5_PLATED/P$1", "purpose": "mechanical_mounting"}, {"x": 2.54, "y": 20.32, "drill": "2.5", "source": "U$28/MOUNTINGHOLE_2.5_PLATED/P$1", "purpose": "mechanical_mounting"}, {"x": 17.78, "y": 20.32, "drill": "2.5", "source": "U$29/MOUNTINGHOLE_2.5_PLATED/P$1", "purpose": "mechanical_mounting"}]
- Connectors: [{"name": "JP2", "value": "", "package": "1X04_ROUND", "x": "2.54", "y": "12.7", "rot": "R270"}, {"name": "JP5", "value": "", "package": "1X04_ROUND", "x": "10.16", "y": "2.54", "rot": "R180"}, {"name": "JP1", "value": "", "package": "1X04_ROUND", "x": "17.78", "y": "12.7", "rot": "R270"}, {"name": "X1", "value": "USB C", "package": "USB_C_CUSB31-CFM2AX-01-X", "x": "10.16", "y": "18.923", "rot": "R180"}, {"name": "JP3", "value": "", "package": "1X01_ROUND_76MIL", "x": "2.54", "y": "6.35", "rot": null}, {"name": "JP4", "value": "", "package": "1X01_ROUND_76MIL", "x": "17.78", "y": "6.35", "rot": null}]
- Assumptions: Simplified box, not a complete STEP model.; USB-C plug allowance 16 x 35 x 12 mm, facing +Y; shell overhang/cable bend provisional.
- Remaining gaps: Physical source revision match and installed cable/header envelope; no matching official STEP in downloaded CAD index.

### Pololu #3729 TPS2116; manufacturer shared usb09a/usb09b mechanical model

- Source: https://www.pololu.com/product/3729/resources; https://www.pololu.com/file/0J2236/tps2116-power-mux-with-usb-type-c-dimensions.pdf; https://www.pololu.com/file/0J2237/tps2116-power-mux-with-usb-type-c.step
- Outline: [25.4, 12.7]
- Populated height: {"step_total": 4.276, "drawing_board": 1.02, "drawing_connector_above_board": 3.3}
- Mounting holes: [{"x": 2.54, "y": 6.35, "drill": 2.1844, "source": "STEP; drawing rounds diameter to 2.18 mm"}, {"x": 22.86, "y": 6.35, "drill": 2.1844, "source": "STEP"}]
- Connectors: {"usb_c_centerline_x": 12.7, "usb_c_front_y": 13.695, "direction": "+Y", "header_y_rows": [1.27, 11.43], "source_coordinates": "Manufacturer STEP origin; drawing dimensional tolerances apply."}
- Assumptions: USB-C plug allowance 16 x 35 x 12 mm.
- Remaining gaps: Installed headers/cable; no electrical substitution: STEP label usb09a is shared mechanical geometry for #3728/#3729.

### MIKROE-4999 Current Limit 5 Click, manufacturer CAD v101

- Source: https://www.mikroe.com/current-limit-5-click; https://download.mikroe.com/documents/2d-3d-files/Current_Limit_5_click_2d_3d_files.zip
- Outline: [25.4, 42.926]
- Populated height: {"step_envelope": [25.77999, 42.926, 18.6102], "z_min": -10.1102, "z_max": 8.5, "pcb_geometry_z_min": -2.22004, "pcb_geometry_z_max": 0}
- Mounting holes: null
- Connectors: {"terminal_screw_centers": [[7.366, 35.95373], [9.906, 35.95373], [12.95401, 35.95373], [15.49401, 35.95373]], "terminal_body_y_range": [32.85373, 39.05373], "headers": "Included in STEP, extend to z=-10.1102 mm.", "reference_notches": [{"x": 1.01753, "y": 36.82847, "cylinder_diameter": 4.57506}, {"x": 21.84247, "y": 36.82847, "cylinder_diameter": 4.57506}], "caution": "Notch cylinders are not verified round mounting holes."}
- Assumptions: 8 mm screwdriver access diameter assumed.
- Remaining gaps: Confirm physical revision and chosen support method; no invented through-hole mounts.

### MFRC522, ASIN B07VLDSYRW; reseller listings suggest HiLetgo kit (identity unconfirmed)

- Source: https://www.amazon.ca/dp/B07VLDSYRW; https://store.shopping.yahoo.co.jp/inter-trade/b07vldsyrw.html
- Outline: null
- Populated height: null
- Mounting holes: null
- Connectors: {"direction": "Header position unverified; RFID zone faces lid."}
- Assumptions: 60 x 40 x 10 mm envelope; no mechanical accuracy claimed from reseller/photo.
- Remaining gaps: Manufacturer mechanical drawing or physical outline, hole pattern and header arrangement.

### VEML7700 breakout: unidentified

- Source: Repository wiring documentation; no purchase link, BOM or hardware image identifies exact version.
- Outline: null
- Populated height: null
- Mounting holes: null
- Connectors: null
- Assumptions: [30, 20, 12] mm bounding box, ALL dimensions assumed. No verified mounting holes or final cutouts; provisional enclosure provisions are documented in ASSEMBLY.md.
- Remaining gaps: Exact manufacturer/part/revision, envelope, mounting coordinates and connector/cable hardware.

### INA219 breakout: unidentified

- Source: Repository wiring documentation; no purchase link, BOM or hardware image identifies exact version.
- Outline: null
- Populated height: null
- Mounting holes: null
- Connectors: null
- Assumptions: [30, 25, 15] mm bounding box, ALL dimensions assumed. No verified mounting holes or final cutouts; provisional enclosure provisions are documented in ASSEMBLY.md.
- Remaining gaps: Exact manufacturer/part/revision, envelope, mounting coordinates and connector/cable hardware.

### Speaker: unidentified

- Source: Repository wiring documentation; no purchase link, BOM or hardware image identifies exact version.
- Outline: null
- Populated height: null
- Mounting holes: null
- Connectors: null
- Assumptions: [50, 50, 25] mm bounding box, ALL dimensions assumed. No verified mounting holes or final cutouts; provisional enclosure provisions are documented in ASSEMBLY.md.
- Remaining gaps: Exact manufacturer/part/revision, envelope, mounting coordinates and connector/cable hardware.

### RGB ring: unidentified

- Source: Repository wiring documentation; no purchase link, BOM or hardware image identifies exact version.
- Outline: null
- Populated height: null
- Mounting holes: null
- Connectors: null
- Assumptions: [50, 50, 8] mm bounding box, ALL dimensions assumed. No verified mounting holes or final cutouts; provisional enclosure provisions are documented in ASSEMBLY.md.
- Remaining gaps: Exact manufacturer/part/revision, envelope, mounting coordinates and connector/cable hardware.

### Panel USB connector assembly: unidentified

- Source: Repository wiring documentation; no purchase link, BOM or hardware image identifies exact version.
- Outline: null
- Populated height: null
- Mounting holes: null
- Connectors: null
- Assumptions: [25, 20, 15] mm bounding box, ALL dimensions assumed. No verified mounting holes or final cutouts; provisional enclosure provisions are documented in ASSEMBLY.md.
- Remaining gaps: Exact manufacturer/part/revision, envelope, mounting coordinates and connector/cable hardware.

### Omron D2F family; suffix unknown

- Source: https://omronfs.omron.com/en_US/ecb/products/pdf/en-d2f.pdf; ../Test-Codes/D2F.cpp
- Outline: [12.8, 5.8]
- Populated height: null
- Mounting holes: null
- Connectors: {"description": "Terminals, plunger/lever and required travel depend on suffix."}
- Assumptions: 10 mm total vertical envelope assumed; 6.5 mm nominal body height from family drawing. Bracket and clamp are provisional; actuator and linkage remain unverified.
- Remaining gaps: D2F suffix, actuator and terminal style; generic STEP would risk substituting a different variant.

## Layout and access

The original 220 x 185 x 75 mm packaging study is superseded by the 250 x 210 x 85 mm provisional enclosure assembly. See [ASSEMBLY.md](ASSEMBLY.md) for mounting provisions, assembly sequence, checks and remaining fit gaps. The source dimension records above retain their original accuracy limitations; provisional enclosure openings do not verify unidentified hardware.

Lower deck: custom PCB and actual-clone placeholder, with assumed populated-board height and terminal overhang. The speaker is beside the PCB, above a floor grille. USB switching and device host hardware occupy the left service band; power modules, amplifier and sensor occupy separate perimeter zones. Display, nonmetallic RFID tap area and RGB diffuser form the lid assembly. The VEML7700 has a telescoping optical baffle.

Hidden reference geometry reserves plugs, the populated board, source-positioned display headers with assumed housing heights, a service wiring trunk and a disconnectable lid harness route. Editable provisional cuts and adjustable mounts are clearly named. Actual wire bending, retention loads and switch actuation remain unverified.

## Separate light-sensor conflict

src/main.cpp latches tamper below 5 lux. A dark closed enclosure is incompatible with light-increase-on-opening detection. Firmware was preserved.

The VEML7700 placeholder faces the interior/lid. Light isolation from display/RGB, lid-opening response and closed-state calibration remain unverified. No firmware, GPIO assignments, schematic nets or PCB geometry were changed.
