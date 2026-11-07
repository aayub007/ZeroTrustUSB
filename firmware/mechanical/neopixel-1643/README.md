# Adafruit #1643 NeoPixel ring visible through the lid

Saved in the existing Fusion document as **v93**. The identified part is [Adafruit #1643, twelve 5050 RGB NeoPixels](https://www.adafruit.com/product/1643). It is fitted beside the display on the removable lid. The existing enclosure remains 150 × 120 × 60 mm. The display's PCB origin moves left to X5.6 mm; its source geometry and mounting pattern are retained, and the existing parameter moves its assembly, cutouts and mounting bosses together. Nothing is electrically connected or changed in the schematic, custom PCB or firmware.

## Exact sources and limits of the 3D model

The source is the manufacturer's [NeoPixel Ring PCB repository](https://github.com/adafruit/Adafruit-NeoPixel-Ring), specifically `Adafruit NeoPixel Ring 12 rev B.brd`, downloaded alongside the original revision for comparison.

| Property | Value and evidence |
| --- | --- |
| PCB outer diameter | 36.83 mm from the closed outer Eagle arcs; product page rounds to 36.8 mm |
| PCB inner diameter | 23.368 mm from the Eagle inner dimension circle; product page rounds to 23.3 mm |
| LED positions | Twelve exact Eagle package centres on a 14.732 mm radius, including the source rotations |
| Mounting holes | None specified. The four Ø1.016 mm drills are electrical connection pads, not mechanical mounting holes |
| PCB thickness | 1.57 mm from the related manufacturer STEP; exact delivered #1643 thickness unverified |
| Modeled LED height | 1.4 mm from the related manufacturer STEP, giving a modeled assembly thickness of 2.97 mm; exact delivered LED package unverified |
| Published total height | 6.7 mm on the #1643 product page; reserved independently in the mounting arrangement |

The manufacturer CAD-parts repository has [a twelve-pixel ring STEP labelled #2643](https://github.com/adafruit/Adafruit_CAD_Parts/tree/main/2643%20NeoPixel%20Ring%2012), an RGBW product. **It is not represented as an exact #1643 assembly.** Only its twelve generic 5050 package solids are reused in the source-based #1643 model, after checking that every centre matches the #1643 Eagle coordinates within 0.001 mm. The #1643 PCB annulus, electrical drill positions, five capacitor positions and resistor position come from #1643's own CAD. Passive package dimensions are generic references. PCB/package heights and internal LED details are not verified for the user's delivered revision.

The visible component is explicitly named `Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified`. This is a real 3D mechanical representation, with the limits above; no exact-SKU complete manufacturer STEP was found. The model is unpowered, and its white LED packages do not imply an operating colour.

## Removable mounting

The ring centre is (122.2, 60) mm on the lid. Its PCB backside is Z53 mm. The 6.7 mm published total height is reserved up to Z59.7 mm, 0.3 mm below the exterior lid plane at Z60 mm. The thinner source package geometry is displayed at its actual source height and therefore appears recessed. The height discrepancy must be checked against the physical ring before claiming a flush fit.

The Ø35.4 mm viewing aperture exposes all twelve source LED package outlines. Its radius exceeds the most distant source 5050 package corner by about 0.288 mm. A front perimeter seat contacts the PCB's outer edge rather than the LEDs. A shallow centering collar leaves 0.3 mm radial board clearance.

The separate underside retaining ring has an annular plate and three arms. Three nominal M2 × 5 mm screws hold it to blind bosses in the lid. No holes are added to the ring PCB. Screw centres are (144.2, 60), (122.2, 82) and (122.2, 38) mm. Modeled screw heads are Ø3.5 × 1.6 mm; Ø2.2 mm retainer holes and Ø1.6 × 3.5 mm blind pilots provide 3 mm nominal screw engagement with 0.5 mm tip allowance. These pilots need suitable M2 threading and a fit check for the actual material and fasteners.

Four Ø5.2 mm access notches align with the real electrical pads so they remain available for later soldering. No wires or pins are installed now. The board is retained between the front seat and removable back plate; do not clamp its LED packages. Ring thickness, screw hardware and printing tolerances must be checked before tightening a physical assembly.

Service sequence: remove the enclosure lid, access its underside, undo the three ring-retainer screws, remove the retainer and lift out the ring. The display, ring, retainer and its three screws move with the lid. The USB host stays in its floor-supported mount. There are no constraints joining the lid assembly to the base.

## Editable features, checks and printing

The collar, perimeter seat, viewing opening, bosses, retaining ring, access notches and screws use named native sketches and extrusions. Imported package solids are explicitly labelled reference geometry. `ring_` parameters control the mounting dimensions. The four connection drills and package XY positions are fixed source coordinates, rather than invented mounting geometry.

See [validation.json](validation.json) for closed-case interference, driver access with the lid removed, screw engagement, lid-lift clearance, the larger published-height reservation, and an actual lid move/recompute/follower test. The minimum nominal retainer-to-display-PCB edge gap is 0.38 mm; the right mounting boss has 0.55 mm nominal clearance to the base's inner wall. These small clearances require a trial fit. Physical print fit, exact LED package and populated custom PCB clearance remain unverified.

Print the lid exterior-face-down and the retaining ring flat. Their STL coordinates retain assembly/local origins; orient and drop each to the build plate in the slicer. The mounting features grow from the flat lid and the retainer is a flat separate part. Printer and material remain unconfirmed.

Deliverables: [editable Fusion archive](ZeroTrustUSB_NeoPixel1643_EDITABLE.f3d), [updated lid STL](Lid_With_NeoPixel_FIT_UNVERIFIED.stl), [retainer STL](NeoPixel_Back_Retainer_FIT_UNVERIFIED.stl), [outside top view](display-and-neopixel-outside-top.png), [closed isometric view](display-and-neopixel-closed.png) and [underside mount](neopixel-removable-retainer-underside.png).
