# Raised USB entry and removable support

Saved in the existing mechanical document as **v103** on 2026-10-24. Closed modeled geometry checks found no interference, excluding intended nominal screw/pilot engagement. Inward cartridge withdrawal checks at 1, 2, 4 and 8 mm passed. Strap screw heads have 4.2 mm vertical clearance to the modeled closed display PCB. Timeline checks passed. These checks do not validate unmodeled PCB components, actual connectors, printed tolerances or screw strength.

The adapter underside moves from Z25 to **Z34 mm**, a 9 mm rise. Its Y origin moves from 60 to **79 mm**, placing it behind the main display/header area. The socket remains exposed 0.5 mm outside the left wall; the existing parametric wall opening follows the new position. The former opening is not left behind.

The new, separate `Entry_USB_Removable_Wall_Cradle_PROVISIONAL_FIT` has a flat printing floor, guide rails, a socket shoulder frame, a rear housing stop below the detachable terminal header, and wall attachment ears. It seats against the enclosure's inner wall. A separate `Entry_USB_Removable_Top_Strap_PROVISIONAL_FIT` captures the black housing from above. These are native sketch/extrusion features in the design timeline.

Two accessible **M3 × 10 mm** screws from outside retain the cradle through 3.4 mm wall holes into nominal 2.5 mm blind pilots. Nominal engagement is 7 mm. Two **M2.5 × 10 mm** screws secure the removable strap through 2.9 mm holes into 2.1 mm blind pilots, also with 7 mm nominal engagement. Screws are simplified nominal solids without modeled threads. Pilot suitability and screw type must be checked on a printed coupon; the CAD does not establish a strength or service-life rating.

The adapter cannot simply slide through the socket-sized wall opening because its black housing is larger. Install the adapter from inside, with the metal socket entering the opening. The cradle's shoulder frame and rear stop resist movement in opposite directions; the strap prevents lift-out. To remove the whole cartridge, remove the two outside wall screws, withdraw the cartridge inward at least 8 mm, then lift it with the lid removed. The strap can be removed separately to release the adapter. The cradle must be removed before lifting out the main PCB.

The support floor is at **Z31 mm**, leaving **18.4 mm above the bare provisional PCB top at Z12.6 mm**. The adapter underside itself leaves **21.4 mm**. These are vertical gaps to a bare reference plate, not guarantees that the final populated board fits. Future components and wiring beneath the support need their own clearance check; the final PCB layout remains unresolved.

The cradle and strap are separate single printable solids. Print the cradle with its flat underside on the bed and the strap flat. The cradle has a short socket-opening bridge; actual printer/material performance and fit remain unverified. Side/end clearances are provisional, and the adapter is still a visual reconstruction rather than exact-SKU manufacturer geometry.

The electronics, firmware, PCB geometry and unrelated assembly positions are preserved. No electrical connections were added. The removable lid remains intact and independent.

- [Support close-up](raised-usb-cradle-detail.png)
- [Interior view](raised-usb-cradle-in-enclosure.png)
- [Outside port and mounting screws](raised-usb-outside-two-mounting-screws.png)
- [Validation and saved document version](raised-support-validation.json)
- [Editable Fusion assembly](ZeroTrustUSB_Raised_USB_Removable_Cradle_PROVISIONAL_EDITABLE.f3d)

Use the validation report for the actual completed checks. A timestamped F3D backup and version checkpoint precede the change.
