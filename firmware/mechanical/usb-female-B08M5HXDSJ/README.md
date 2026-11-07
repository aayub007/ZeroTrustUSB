# Female USB entry adapter: research and space reservation

**Latest, v103:** the adapter is raised 9 mm and shifted rearward 19 mm, with a separate removable wall cradle, top strap and four nominal screws. Its support leaves 18.4 mm above the bare PCB. See [raised support, latest views and editable archive](RAISED-SUPPORT.md). Earlier no-support and location descriptions below are historical.

**2026-10-24 update:** saved v102 adds the provisional left-wall opening and exposes the female socket outside. See [latest model and outside-port preview](VISUAL-MODEL.md). A fitted retainer and verified physical fit remain outstanding; earlier statuses below are historical.

**Latest:** a recognizable, editable [female adapter visual model](VISUAL-MODEL.md) now replaces the red block in the viewport. The block is retained hidden. The assembly is saved as v101, with an editable F3D archive and previews. This is a labelled reconstruction with unverified dimensions, not exact-SKU manufacturer CAD. The reservation-only description below records the preceding stage.

Saved in the existing `ZeroTrustUSB_C15_Mechanical_Drawing v97`. This is a **space reservation only**, not an accurate adapter model, functional port or finished mount. Electronics and firmware were preserved.

## Evidence

Requested item: female USB-A to detachable five-position screw-terminal adapter from Amazon ASIN **B08M5HXDSJ**, a mixed male/female set identified as Zovfam in same-ASIN listings. The [same-ASIN seller page](https://www.amazon.com/dp/B08M5HXDSJ) was accessible; the Canadian page was not. Its HTML and all seven seller images are retained here.

The seller describes a maximum envelope of **50 × 21 × 10 mm** for the adapters. [Seller image 3](seller-image-3.jpg) labels the female thickness **0.4 inch (10.16 mm)**. Its other labels, 0.74 inch and 1.48 inch, are on the male adapter and cannot establish the female geometry. The listing therefore does not establish a consistent, detailed female mechanical drawing. No exact-SKU manufacturer STEP or dimensioned drawing was found. Dimensions were not inferred by scaling photographs.

The photographs show a female socket, tapered black housing and detachable green terminal block. No mounting holes are visible in the supplied views. Socket projection, housing shoulders, terminal geometry and exact female overall dimensions remain unverified. A similar Adafruit adapter was not substituted for this SKU.

## Fusion content

- Component: `USB_A_FEMALE_B08M5HXDSJ_SPACE_RESERVATION_NOT_ACCURATE_MODEL`.
- Editable constrained sketch and extrusion reserve **50 × 21 × 10.2 mm**. The height rounds the female image label upward; it is a design allowance, not a measured dimension.
- Closed-case bounds: **X 3–53, Y 60–81, Z 25–35.2 mm**. The left wall is the proposed entry location. Actual socket-face alignment and wall passage remain unresolved.
- The red translucent body is named `NONPHYSICAL_ENVELOPE_NOT_ADAPTER_GEOMETRY_NOT_FOR_PRINT`.
- Assumed wire-access length 15 mm and outside plug-access length 35 mm are editable planning parameters, not verified connector requirements.
- No fitted holder, case opening, detailed adapter geometry, new wiring or print mesh was created.

The reservation has no volumetric intersection with currently visible modeled physical parts in the closed assembly. It is 12.4 mm above the bare provisional PCB, but populated-board clearance is unknown. The future adapter and holder must allow removal before lifting the main PCB. Existing component positions were preserved; timeline checks reported no errors.

A future removable split cradle should capture verified housing shoulders against plug insertion/removal loads, use accessible screws outside the adapter, and allow terminal-block removal and wiring access. Its contact profile and port opening cannot be finalized from the available seller data.

## Deliverables

- [Editable F3D backup](ZeroTrustUSB_EntryUSB_SPACE_RESERVATION_ONLY_EDITABLE.f3d)
- [Interior preview](female-entry-space-reservation-NOT-A-PART-MODEL.png)
- [Validation results](reservation-validation.json)
- [Delivery status](delivery.json)
- [Seller dimensional image](seller-image-3.jpg)
- [Female housing and terminal views](seller-image-7.jpg)

A timestamped `Before_Entry_USB_Reservation_*.f3d` archive and a Fusion version checkpoint were saved before changes.

## Additional CAD search, 2026-10-23

Following the request to find the model independently, searches covered the exact ASIN, Zovfam, USB-A female five-position terminal adapter descriptions, alternate sellers, GrabCAD-indexed models, STEP references, GitHub and related distributor CAD listings. No downloadable exact-ASIN model was found. A generic connector STEP or breakout-board STEP does not represent this complete moulded adapter.

A useful new source is the [manufacturer dimensional drawing for Adafruit #3629](https://cdn-shop.adafruit.com/product-files/3629/3629_C10588+USB+A.pdf), downloaded as [RELATED_NOT_EXACT_Adafruit3629_C10588_USB_A.pdf](RELATED_NOT_EXACT_Adafruit3629_C10588_USB_A.pdf). The [manufacturer product page](https://www.adafruit.com/product/3629) publishes 50 × 20 × 11.1 mm, which differs from the requested listing's 50 × 21 × 10 mm generic maximum. Similar appearance does not prove interchangeable housing geometry.

DigiKey lists a CAD-model page for #3629, but no actual downloadable 3D file was verified from it. It is not evidence that a usable model for the requested Zovfam adapter exists. Winford, SchmalzTech and Soldered publish USB breakout CAD, but their exposed-board products differ mechanically and were not imported as substitutes. No further Fusion changes were made during this research extension.
