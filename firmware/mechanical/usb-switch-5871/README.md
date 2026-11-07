# Adafruit #5871 TS3USB30 USB data switch

**Current delivery status:** model and carrier construction completed, but Fusion MCP disconnected during final validation. Final save/export and clearance results remain unconfirmed. See [status and recovery instructions](STATUS.md).

This is a **USB data switch**, not a USB host controller or hub. Adafruit describes it as a one-to-two USB data selector; power is not switched. The existing MAX3421E board supplies the host-controller function. This mechanical work does not modify their electrical connections or firmware.

## Source geometry and limits

The manufacturer [product page](https://www.adafruit.com/product/5871) publishes **24.0 × 20.3 × 4.9 mm** overall. The [manufacturer PCB CAD](https://github.com/adafruit/Adafruit-TS3USB30-PCB) supplies an exact nominal **20.32 × 22.86 mm board outline**, four **R2.54 mm corners**, source pad/drill locations and four **2.5 mm mounting holes**. Source-board mounting coordinates, in mm from its lower-left corner, are (2.54, 2.54), (17.78, 2.54), (2.54, 20.32), and (17.78, 20.32).

No complete #5871 manufacturer STEP was found in the complete, untruncated Adafruit CAD repository tree. The model is therefore a source-CAD reconstruction, named `Adafruit5871_TS3USB30_SOURCE_CAD_Matched_USB_C_STEP_OtherHeightsNominal`.

The USB-C solid is copied **without scaling** from Adafruit's [#4090 STEP](https://github.com/adafruit/Adafruit_CAD_Parts/blob/main/4090%20USB%20C%20Breakout/4090%20USB%20C%20Breakout.step). Both PCB files identify the connector as `USB_C_CUSB31-CFM2AX-01-X`. The STEP assembly origin does not align with that package's PCB origin. Alignment instead uses the four mounting-tab centroids at X ±4.32 mm: the two Y pairs differ from the PCB target positions by at most 0.0025 mm after applying a -5.10793051847112 mm native-Y translation. No connector scaling or photo-based sizing is used. The related #4090 board itself is **not installed**; its imported reference assembly is hidden.

Generic 0603 resistor solids also come from that manufacturer STEP. Other bodies are simplified, placed at source PCB coordinates: capacitor height 1.1 mm, regulator height 1.45 mm and LED height 0.6 mm are nominal assumptions. The TS3USB30 UQFN body uses TI's nominal 1.4 × 1.8 mm package and 0.55 mm maximum height. The source Eagle two-layer stack implies nominal PCB thickness **1.57 mm**; the actual physical board is unmeasured. The board model includes source mounting/header drills, USB milled slots and visible pad geometry, with simplified copper thickness. Routed copper, solder and full silkscreen are not reproduced.

The resulting modeled assembly measures **20.32 × 24.0005 × 4.77 mm**. The connector overhang accounts for the larger overall length. **Reserve the published 4.9 mm total height**, rather than treating the smaller modeled height as a verified physical measurement. Installed headers and actual cable bodies remain unverified.

## Installation and planned mount

Provisional board bounds: X65–85.32, Y81–103.86, Z39–40.57 mm, with USB-C facing case -Y. The open rear-wall carrier uses the source four-hole pattern, four nominal M2 × 6 board screws and two accessible M3 × 10 rear-wall attachment screws. It leaves underside access for header/solder connections and is removable before the main PCB is lifted. A 35 × 16 × 12 mm USB-C plug/cable approach and 8 mm underside header-service depth are provisional allowances, not measured cable/header dimensions.

The source model has been built. Mount construction and final assembled-clearance checks must be completed before treating the installation as delivered; see subsequent validation output for actual status.

Only `ZeroTrustUSB_C15_Mechanical_Drawing`, lineage `HuNoXnpKRzaUNEx4vQy8gQ`, is authorized for changes. Every Fusion tool operation explicitly resolves this document ID; mutation entry points activate and verify it before using design objects. No schematic or PCB document is modified.

## Evidence

- [Source geometry](source-geometry.json)
- [Source versions](source-versions.json)
- [Model provenance](model-provenance.json)
- [Connector source inspection](connector-source-inspection.json)
- [Manufacturer product photograph](manufacturer-5871.jpg)
- [Manufacturer PCB license](Adafruit-PCB-license.txt)

Designed by Limor Fried/Ladyada for Adafruit Industries. PCB source is distributed under its accompanying Creative Commons Attribution/Share-Alike license. Adafruit invests time and resources providing this open-source design; support Adafruit by purchasing its products. Manufacturer CAD-derived geometry retains the original source credit and applicable CAD repository license.
