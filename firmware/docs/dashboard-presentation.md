# Presentation and display improvements

The main dashboard prioritizes live RFID activity: a featured card panel shows recognition, reported physical RGB color, reader health, scan count, and freshness. The visual ring follows `rgb.colour`, so a green recognized card with a yellow pending output is shown as a yellow ring. It does not infer successful USB authorization. A brief card animation runs only on a new scan sequence within the same controller boot and respects reduced-motion preferences.

The overview shows gateway state, the current-boot scan counter, reader status, and denials in the retained log. USB inspection and power telemetry are grouped in **Hardware details**, collapsed by default and labeled unavailable. Clicking Power monitor or opening its URL anchor expands the details automatically. Reader faults, connection errors, and stale telemetry remain visible outside that disclosure.

Click **Presentation mode** to enter a read-only display. Names and UIDs in the featured panel and card table are replaced with placeholders; sidebar identity is replaced with Presenter; activity messages are generalized while retaining severity and uptime. Admin sections and controls are hidden, browser mutations are blocked, and Excel export is disabled. Click **Exit presentation** to restore the regular view. Logging out or expiring a session resets this mode so login remains usable.

Presentation masking is a display convenience, not a security boundary: authenticated telemetry remains in browser memory and can be inspected by someone controlling that browser. Backend authorization remains unchanged. Do not share an authenticated browser session with someone who should not access raw device data.

The event timeline adds icons for card activity, administrative actions, and errors. It retains real telemetry and never generates artificial attempts or charts. Preview readings remain labeled sample data.

After editing the HTML, rebuild the filesystem to regenerate its matching compressed HTML and script-hash CSP: `pio run -e esp32-s3-devkitc-1 -t buildfs`. Upload the matching filesystem to deploy it. The implementation has been checked using the existing login and mock-API Chrome tests, including presentation masking, mutation blocking, restoring controls, hardware navigation, desktop/mobile sizing, existing analytics, and Excel export.
