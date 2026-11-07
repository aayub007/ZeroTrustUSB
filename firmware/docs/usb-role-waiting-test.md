# Direct MAX3421E: role verification and tamper

This build uses real MAX3421E insertion/descriptor callbacks. It does not simulate a USB insertion or grant. The stick is connected directly to MAX3421E. Computer forwarding, VBUS switching, physical cutoff and TPS2116 are unavailable/unverified; an authorization decision does not establish computer access or remove power from the stick. OE14 is commanded HIGH, EN48 LOW and S15 LOW; those GPIO states do not prove physical isolation of the directly powered MAX socket.

Existing NVS cards, separate admin/employee roles, USB approvals, credentials and partition layout are preserved. No automatic card enrollment, formatting or nonvolatile limiter-setting changes occur. Source backup: `backups/before-waiting-role-policy-*`.

## State transitions

- Unknown, identified USB: ADMIN APPROVAL REQUIRED / YELLOW. A saved active admin RFID card or authenticated dashboard administrator can persist approval and authorize this insertion. BLUE acknowledges for 900 ms, then GREEN. Approved audio plays once at the existing volume/mute setting.
- Later approved insertion: EMPLOYEE ID REQUIRED / YELLOW. Only an active employee card satisfies it. Admin recognition alone cannot substitute.
- Wrong-role, disabled or unknown card while waiting: reject the tap, play Nope once, remain YELLOW, preserve the original 60-second deadline. Repeated reads while holding the card do not create new taps. Deliberate dashboard rejection or expiration ends the request as DENIED / RED.
- A valid light reading below 3 lux: immediately upon that sampled result, cancel the pending/granted software session, clear its approval deadline, turn RED and request Fah once, interrupting any approval clip. No approvals are accepted during tamper. Sensor read errors show SENSOR ERROR and no zero is substituted. Audio is rearmed only after a valid reading >=3 lux; recovery is silent and never restores access automatically. Unplug/reinsert for a fresh request.

The VEML7700 is sampled approximately every 500 ms; this is software observation, not zero-latency hardware protection or a calibrated tamper threshold. Manual non-Stop audio commands cannot interrupt a latched tamper alert. Speaker PCM/PWM settings are unchanged.

USB matching uses VID/PID within the raw device descriptor, configuration descriptor and raw serial-string descriptor (when usable), hashed together as before. Manufacturer/product and readable serial are displayed. Descriptors/serials and RFID UIDs are copyable, not cryptographic proof. Serial-less devices remain ineligible for persistent approval in this build; the dashboard reports that limitation rather than fabricating an identifier.

## Test steps

1. Connect to **ZeroTrustUSB**, browse **http://192.168.4.1**, and sign in with existing credentials. Keep the VEML7700 at >=3 lux. Confirm the live reader, light and ring status. Unmute/set an audible volume for listening.
2. Plug a serial-equipped stick directly into MAX3421E. Confirm its actual VID/PID/serial in the dashboard. If the host is unavailable or descriptors never arrive, stop here: role-policy success has not been demonstrated.
3. For an unknown stick, expect ADMIN APPROVAL REQUIRED / YELLOW. Tap an employee or unregistered card: Nope once, still YELLOW and still waiting. Lift the card for about a second. Tap a registered admin: saved approval, BLUE briefly, then GREEN, Approved once. Alternatively use the authenticated Approve unknown USB button.
4. Unplug/reinsert the same stick. Expect EMPLOYEE ID REQUIRED / YELLOW. Tap admin or an invalid card: Nope, still waiting. Tap an active employee: GREEN and Approved once. A dashboard administrator cannot bypass this employee requirement using the unknown-device approval action.
5. While pending or approved, cover the VEML7700 until its valid lux reading is below 3. Expect TAMPER DETECTED / RED and Fah once. Leave covered: no repeated Fah and no accepted approval. Uncover to >=3 lux: alert rearms silently, session remains blocked; unplug/reinsert. Cover again later to verify a new single Fah event.
6. Sensor-disconnection testing should be done with power off before changing wiring. On restart with the light sensor missing, expect SENSOR ERROR / RED and no fake zero-lux event. Restore wiring with power off, restart, and verify recovery. This does not erase USB or RFID records.

No test above demonstrates physical power cutoff or forwarding to a computer. A saved approval from an earlier test will classify as approved; an authenticated administrator can deliberately revoke that saved USB record before testing the unknown-device path again. Revoking a record is an explicit management action, not an automatic reset.

## Build/upload and validation

Use `esp32-s3-devkitc-1`. Firmware and LittleFS both require upload when this dashboard changes. Existing audio files and LittleFS layout are retained. The amplifier/ring may use their separate external supply with common GND; do not feed external 5 V into ESP32 5Vin while computer USB powers the ESP32.

Native policy tests cover wrong-role waiting, correct-card retry, unchanged deadlines, stale insertion tokens, unknown/admin persistence requirements, employee-only verification, tamper cancellation/recovery, and BLUE-to-GREEN timing. Mock dashboard tests cover required-action labels and disabling approval during tamper. Native tests and frontend mocks do not constitute physical card, light, speaker or USB hardware validation.

Firmware and LittleFS were built and successfully uploaded to COM14 for this change. Audio ISR-placement and registry stack-frame checks also passed. Actual startup capture is `.pio/usb-role-waiting-startup.log`: MAX3421E revision 0x13, oscillator/host startup passed; no mounted USB or VID/PID was observed during 18 seconds. RFID responded with revision 0xB2; two saved cards loaded with one active admin. INA219 configuration 0x399F was readable and enclosure light was approximately 63 lux NORMAL. No role or USB approval records were changed by testing. Card/audio/colour transitions still require the physical steps above, starting with real USB enumeration.
