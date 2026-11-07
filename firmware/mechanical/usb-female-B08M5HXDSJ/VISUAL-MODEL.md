# Female adapter visual reconstruction

**Latest, v103:** added a raised removable wall cradle and top strap; see [current support and placement](RAISED-SUPPORT.md). Earlier no-retainer and location statements below describe preceding stages.

**Updated 2026-10-24, saved v102:** the socket now passes through the left wall, with its face projecting 0.5 mm outside. A real parametric base cut creates a 15.1 × 7.6 mm opening (0.3 mm nominal clearance per side around the reconstructed socket). The base remains one solid; the adapter has no volumetric intersection with the base, and timeline checks passed. Other assembly poses were preserved. Actual adapter dimensions and printed fit remain unverified. No retainer or new wiring was added. See [outside view](external-usb-socket-left-wall.png), [validation](external-port-validation.json), and [updated editable assembly](ZeroTrustUSB_ExternalUSB_Port_PROVISIONAL_EDITABLE.f3d). Earlier no-opening statements below describe the previous stage.

This model represents the visible structure requested by the user: an open metal USB-A female socket with an insulating tongue and four illustrative contacts, tapered black housing, fixed green terminal header, detachable green five-way terminal plug, five recessed screw heads and five wire-entry openings.

It is a native Fusion reconstruction using named sketches, extrusions and a housing loft. It is **not an exact-SKU manufacturer STEP**. The overall planning envelope is 50 × 21 × 10.2 mm, based on the seller's generic maximum and female-labelled thickness. Internal divisions and connector details are adjustable assumptions, not dimensions verified for the physical Zovfam adapter. The similar Adafruit drawing is research evidence, not proof of interchangeable geometry.

Key parameters use the `female_usb_` prefix: overall length/width/height, socket length/width/height, shell wall, housing nose/taper length, housing end, terminal start and terminal pitch. Placement uses the existing `entry_usb_origin_x/y/z` parameters. Assumed socket envelope is 8 × 14.5 × 7 mm with 0.4 mm shell walls; terminal pitch is provisionally 3.5 mm. These details must not be used as verified manufacturing dimensions.

The previous red reservation is retained hidden for comparison. Existing electronics, firmware and assembly poses are preserved. No new electrical connections, adapter holder or enclosure opening are included in this visual-model step. The socket is at the inner face of the proposed left-wall entry location; the wall is not opened, so this is not yet a usable external port.

The removable lid remains in the document. The interior preview temporarily hides the lid assembly, then restores its prior visibility.

- [Adapter close-up](female-adapter-visual-model.png)
- [Adapter in enclosure](female-adapter-in-enclosure.png)
- [Editable assembly archive](ZeroTrustUSB_FemaleAdapter_VISUAL_FIT_UNVERIFIED_EDITABLE.f3d)
- [Validation and saved document version](visual-model-validation.json)
- [Research and related drawing](README.md)
