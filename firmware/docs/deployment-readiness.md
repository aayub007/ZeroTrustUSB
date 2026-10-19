# Deployment readiness review

Reviewed October 13, 2026. This is a code review and local validation, not a penetration-test certificate or a claim of zero risk.

## What was hardened

- The firmware now requires an administrator session for `/api/state`. Previously this unauthenticated endpoint exposed card UIDs, names, roles, and event logs despite the dashboard's login screen.
- Browser POST actions, including login/logout and card commands, require `X-ZeroTrustUSB-Request: dashboard` in addition to existing exact-Origin and Fetch Metadata checks. No permissive CORS endpoint is provided. SameSite cookies remain an additional layer, not the only protection.
- JSON and dashboard responses add `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, `Referrer-Policy: no-referrer`, and restrictions on camera/microphone/geolocation.
- PlatformIO generates a Content Security Policy using the exact inline JavaScript SHA-256 hash. There is no `unsafe-inline` or `unsafe-eval` permission for scripts. Styles retain `unsafe-inline` because the interface uses inline styling. The CSP also restricts connections/forms to the same origin, prevents framing, and disables base URL changes and object embeds.
- A missing generated policy returns a clear HTTP 503 rather than serving an unprotected dashboard. `/health` now reports `dashboardReady` and requires both HTML and its policy.
- An API HTTP 401 after sign-in closes the dashboard, clears browser authorization state, and asks the user to sign in again.

Existing protections include backend authorization on commands, randomly generated 32-byte session tokens, HttpOnly/SameSite=Strict cookies, eight-hour session expiry, login cooldown after five failures, safe DOM text rendering, validated registry inputs, and exclusion of `include/secrets.h` from Git. These reduce particular risks; they do not guarantee security.

The local preview is a separate loopback-only server with sample data, an automatically restored viewer session, and disabled commands/registry edits. It is not included in the device filesystem or used as an authentication fallback. Do not expose it on a public network.

## Remaining limits

1. **Plain HTTP:** dashboard credentials and session cookies are not protected by HTTPS at the application layer. The current cookie cannot use `Secure` while the app is served over HTTP. Do not expose this service to the internet or treat it as production-ready; a trusted TLS-capable deployment or secure management transport is needed. Wi-Fi protection is not a replacement for application-level TLS.
2. **RFID UID recognition:** a UID lookup identifies a presented card; it does not provide strong, cryptographic identity verification. This firmware does not implement secure USB inspection or physical USB data/power enforcement.
3. **Shared administrator credentials:** individual admin identities, revocation, and strong audit attribution are not implemented. Session storage and cooldown are in RAM, so restarting the device resets them. The global cooldown can also be used to temporarily delay legitimate sign-in attempts.
4. **Short audit history:** only 32 events across all event types are retained in RAM. Lifetime attempts, hourly trends, tamper-resistant audit retention, and centralized monitoring are not available. Excel exports are labeled snapshots.
5. **Hardware verification remains:** local/mock checks do not prove the uploaded board behavior, wiring, actual NeoPixel count, power safety, resilience under load, or the protections of the complete physical USB design.
6. **Secrets and physical access:** keep credentials out of presentations, screenshots, Git, and exported artifacts. Rotate any password previously shared publicly. Firmware binary extraction and physical access require a separate ESP32 secure-boot/flash-encryption and provisioning plan; those protections are not claimed here.

## Before tomorrow's local demonstration

- Build both firmware and filesystem with PlatformIO: `pio run -e esp32-s3-devkitc-1` and `pio run -e esp32-s3-devkitc-1 -t buildfs`.
- Upload the firmware and matching filesystem using the normal PlatformIO upload targets; these changes have not been flashed by the assistant.
- Verify `/health` reports ready, then use only the device's isolated local Wi-Fi for the demonstration. Avoid using personal or reused passwords.
- Verify that unsigned `/api/state` returns 401, a login request without the required custom header returns 403, wrong credentials do not grant access, and authenticated dashboard actions still work. Test a rejected cross-origin request and the five-failure cooldown on the actual device.
- Check successful login, refresh, logout, revoked/expired session behavior, card registration changes, reboot persistence of the registry, real RFID/RGB updates, scroll navigation, and Excel download on the physical board.
- Present unavailable USB/power features as unavailable. Show the scope notes on analytics and sample data labels when using the preview.

## Validation completed locally

The firmware build succeeded. Login regression tests and Chrome mock-API checks passed, including authenticated telemetry behavior, custom request headers, the enforced hash-based CSP, card management, RFID/RGB display, attempt analytics, XLSX download/structure, scroll navigation, and desktop/mobile layout. Mock API results do not certify firmware request handling on a physical device. Filesystem packaging and hash consistency should also be checked before upload.

Security guidance used: [OWASP Authentication Cheat Sheet](https://cheatsheetseries.owasp.org/cheatsheets/Authentication_Cheat_Sheet.html) and [OWASP CSRF Prevention Cheat Sheet](https://cheatsheetseries.owasp.org/cheatsheets/Cross-Site_Request_Forgery_Prevention_Cheat_Sheet.html).
