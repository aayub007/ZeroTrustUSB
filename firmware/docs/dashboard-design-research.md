# Main dashboard: visual and motion research

The October 2026 refinement changes `data/index.html`, keeping it self-contained and suitable for the ESP32 filesystem. The Circuit Quest theme is unchanged by this work.

## Research and application

- **Clear hierarchy and meaningful charts.** Carbon emphasizes accessible, accurate data visualization. The dashboard keeps four real summary metrics, a featured RFID panel, and separate outcome counts with explicit retention limits. No decorative charts or fictional readings were added. [Carbon visualization overview](https://www.carbondesignsystem.com/building-blocks/data-visualization/overview).
- **Efficient everyday motion.** Carbon distinguishes productive motion for controls and information changes from expressive motion for occasional important events. Buttons, tabs, and disclosures use short eased transitions; the login/dashboard entrance and actual new scans get slightly more visible feedback. [Carbon motion guidance](https://v10.carbondesignsystem.com/guidelines/motion/overview/).
- **One focal point and short durations.** Atlassian recommends focused motion, short interaction feedback, and moderate panel transitions rather than simultaneous competing effects. The featured scan remains the main visual focus; entrance motion lasts roughly 200–450 milliseconds, with a small one-time summary stagger. [Atlassian motion](https://atlassian.design/foundations/motion).
- **Different surface contrast for different appearances.** Atlassian uses dedicated light/dark neutral surfaces and layered elevation. The evening view uses charcoal/forest surfaces, sage highlights, and warm ivory; daylight uses warm pale surfaces, darker green text, and different status colors. It does not simply invert the page. [Atlassian color](https://atlassian.design/foundations/color), [elevation](https://atlassian.design/foundations/elevation/).
- **Animation should communicate a change.** Nielsen Norman Group describes animation as feedback for transitions and state changes. Activity entries now update only when their content or masking changes. New events receive a brief highlight; repeated polling no longer reconstructs the same list or resets its scroll position. Numeric readings are displayed directly rather than replaced by animated fictional values. [The role of animation in UX](https://www.nngroup.com/articles/animation-purpose-ux/).
- **Utilitarian motion should stay restrained.** Material distinguishes a functional standard motion scheme from more expressive behavior. This browser implementation uses local CSS easing rather than importing platform motion libraries; the principle informs the restrained transitions. [Material motion overview](https://m3.material.io/styles/motion/overview/how-it-works).
- **Motion must be optional.** W3C's guidance for interaction-triggered animation supports disabling nonessential movement. The dashboard honors `prefers-reduced-motion`, responds to changes in that setting, and provides a manual Motion on/off control. There are no continuously animated background loops. [W3C animation from interactions](https://www.w3.org/WAI/WCAG21/Understanding/animation-from-interactions).

## Controls and implementation

Use **Daylight view / Evening view** in the header to change appearance. **Motion on / Motion off** controls optional animations; if the operating system requests reduced motion, motion stays off and the button explains why.

Only appearance and motion preferences are stored locally, under `ztusb.appearance` and `ztusb.motionOff`. These values do not authenticate anyone, grant permissions, or change physical device state. Storage failures are handled by the existing preference helpers; malformed preference values fall back to the normal choices.

The update preserves backend authentication, presentation masking and read-only behavior, card registration controls, available-history analytics, Excel export, stale/error indicators, and sidebar navigation. All styles and animations are local, with no CDN, third-party scripts, downloaded fonts, or tracking services.

Browser checks cover both appearances, saved theme restoration, manual/system motion disabling, unchanged-log DOM stability, desktop/mobile overflow, and existing functions. Passing these checks is not a full accessibility certification. The deployment build regenerates compressed HTML and the exact script-hash CSP, and packages both in the matching filesystem image. Hardware is not flashed automatically.
