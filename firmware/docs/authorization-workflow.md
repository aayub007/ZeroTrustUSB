# Inspection-only authorization workflow

This is the current workflow, superseding the earlier simulated/card-only USB
instructions. Firmware, TFT, NeoPixel ring, speaker events and the Wi-Fi dashboard
consume one `AuthorizationMachine` in `UsbInspector::session`.

## States and administration

| State | Ring / action |
| --- | --- |
| Idle | RED, no session |
| Inspecting | YELLOW, bounded MAX3421E enumeration / descriptor reads |
| Pending admin | YELLOW, “Admin approval required.”; registered active admin RFID or authenticated dashboard admin |
| Pending employee | YELLOW, “Employee verification required.”; active registered employee RFID only |
| Admin acknowledgement | BLUE for 900 ms, authorization granted for this insertion |
| Granted | GREEN; **computer passthrough unavailable** |
| Denied | RED; reason retained; unplug/reconnect before trying another authorization |
| Fault | RED, data disabled and load off commanded; explicit reset required |

Both pending states have a 60-second authorization timeout. Requests are accepted
only before that deadline; NVS persistence may finish shortly after acceptance.
Unknown-device admin approval must persist successfully before granting. Rejection,
expired requests, wrong cards, storage failures and unusable identity do not enroll
a device. A known device never accepts admin recognition as employee verification.
Unplug/reconnect clears the authorizing identity and requires a fresh employee tap.
A serial-less device is refused persistent approval rather than receiving a broad
VID/PID-only approval or an undocumented admin-session exception.

The dashboard exposes pending approval/rejection, current-session revocation,
saved-approval revocation, fault reset and staged RFID management. All mutations
require the existing valid administrator session, origin and request-header checks.
Approve/reject/session-revoke carry `bootId:insertionCounter`; the firmware checks
the token **after** polling for USB changes, so an old request cannot apply to a
different attachment. An approval grants the current insertion, not computer routing.

Card changes now require two deliberate steps:

1. Signed-in dashboard admin stages an explicit add/update/remove with UID/role.
2. Within 60 seconds, remove/retap an **already active, registered admin RFID card**.
   A held card does not reconfirm automatically. Employee/unknown cards, timeout,
   registry changes or NVS failure reject the staged operation. This tap is consumed
   by management and never also authorizes a USB.

Unknown scans never enroll cards. The last active administrator cannot be removed
through management. An already empty/corrupt admin registry does not promote the
next scanned card; recovery requires explicit provisioning. Existing first-boot
provisioning uses the project's fixed preconfigured card UIDs, never a scanned UID.
Credentials remain unchanged; card identity never creates a browser login session.

Existing USB SHA256 approvals remain under `ztusb-usb/approved`. RFID legacy
`ztusb-rfid/registry` is migrated without deletion into separate admin (`a0/a1`)
and employee (`e0/e1`) blobs. The inactive pair is written first, then one `active`
marker commits both roles. An interrupted save retains the previous active pair.
New empty role stores remain empty across reboot; a corrupt new store fails closed
instead of silently falling back to possibly revoked legacy cards. USB records
and role records remain separate. Optional USB display metadata is hash-bound,
so interrupted metadata writes cannot relabel a different approval.

## Identity fields and limitations

The matching fingerprint remains SHA256 of the full device descriptor (including
VID, PID, bcdDevice/class fields and descriptor indexes), the entire supported
configuration descriptor (maximum 256 bytes), and the **raw UTF-16 USB serial
descriptor**, including its descriptor header. Matching uses the full digest.
Manufacturer/product strings are fetched asynchronously for display; they are
not additional hash inputs. Missing strings are unavailable, not invented.
Legacy approvals may have no saved display metadata; their fingerprint still works.

The displayed serial/manufacturer/product may be shortened; the original serial
bytes used for matching are not shortened. Non-BMP display characters may appear
as `?`. Descriptor changes can invalidate a previous match. Two devices can claim
identical descriptors/serials; SHA256 does not authenticate their origin. This is
descriptor matching, **not cryptographic device identity**, malware inspection,
or proof of trustworthiness. Hubs, multiple devices and oversized/invalid
configurations fail closed. Identity timeout yields an unusable identity, not a
fake serial number.

## Hardware outputs and faults

Pin assignments/levels come from the existing individual test files:

| Function | GPIO / current behavior |
| --- | --- |
| TS3USB30 S | 15 LOW, PORT1/MAX3421E |
| TS3USB30 OE | 14 HIGH disables data; current bench firmware never enables data |
| Current Limit 5 EN | 48 LOW disables load; HIGH allows inspection power |
| Current Limit FLT | 1 active LOW; interrupt latches an event and cuts outputs |
| TPS2116 selection request | 21 LOW; never request disconnected VIN1 |
| TPS2116 ST | 47 status only; LOW is VIN2 selected / output inactive, not FLT |
| MAX3421E | CS10, IRQ9, existing delayed hardware RST4 unchanged |

SPI11/13/12, TFT6/5, RFID8/7, I2C17/18, NeoPixel42, audio16 and switch2 are
unchanged. The insertion switch is telemetry; only MAX3421E enumeration establishes
an authorization session.

At setup, OE is driven HIGH and EN LOW before other initialization. Once light,
reader and policy permit inspection, only PORT1/VIN2 are used. Pending, denied and
granted devices can remain attached to MAX3421E for identification/removal tracking;
the **computer path always remains unavailable** because PORT2 and VIN1 are disconnected.
GREEN means the policy granted permission, not that the computer received a device.

FLT uses a native IRAM GPIO interrupt, separate from the audio timer interrupt.
It writes OE HIGH / EN LOW and latches a flag; main-loop code then updates policy,
ring, reason, events and sound. If GPIO interrupt setup fails, the load stays blocked.
Tamper detection cuts outputs before NVS/logging. Reader loss, stale/unavailable
light and host loss also latch the shared fault state. Clearing an input does not
resume a grant. Restore light and clear the persistent tamper latch if applicable,
then use **Reset cleared protection fault**. A still-connected device must be
re-enumerated or unplugged/reconnected and freshly authorized.

The existing 5.00 lux light policy and 1500 ms light freshness limit were preserved;
the light threshold remains uncalibrated. No validated numeric overvoltage/current
trip thresholds existed in firmware, so none were invented or enabled. INA219's
measurement validity range is not an overvoltage protection threshold. The Current
Limit board's actual configured hardware current-limit/thermal protection remains
responsible for fast electrical protection; FLT does not identify which cause fired.
This build does **not** claim configured software overvoltage protection.

ST LOW is normal for VIN2. ST does not prove voltage, load power, MODE wiring or
source availability. [Pololu's TPS2116 documentation](https://www.pololu.com/product/3729)
describes its mode/selection inputs; [Current Limit 5](https://www.mikroe.com/current-limit-5-click)
uses its separate hardware fault signal.

Physical validation is still required: check signal voltage levels, wiring, actual
MIC current-limit configuration, TS3USB30 routing and whether **every load/VBUS
feed passes through the controlled switch**. A parallel external/FeatherWing VBUS
feed can defeat EN-based power removal. Reset/brownout safety also requires suitable
hardware default pulls/interlocks; firmware cannot establish pin levels before it
runs. No zero-latency protection or measured cutoff time is claimed.

## Display, audio and testing

Live dashboard/TFT show classification, identifiers/available strings, required
action, authorizing role/identifier, voltage/current, light/tamper, source status,
reason and latest event time. Events use milliseconds since boot, not wall clock;
the latest 32 are retained in RAM. Pending plays one short existing tone, grant
plays approved.wav once, wrong-role/card denial plays nope.wav once, and other
denials/faults play fah.wav once. An active approval clip stops on revocation.
Held RFID debounce and the bounded audio worker remain unchanged.

Software validation: PlatformIO firmware build in esp32-s3-devkitc-1; native tests
of the real state machine and audio event selector; Chrome mock-API regressions
including current/stale insertion controls, employee-only verification, fault and
inspection-only labels; LittleFS build with existing dashboard/audio. These do not
exercise the physical board, real NVS migration under power loss, or measured
GPIO/speaker behavior. No upload or hardware demonstration was performed.

From the firmware directory, close Serial Monitor, then upload both images:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t upload
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32-s3-devkitc-1 -t uploadfs
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor -b 115200
```

Do not feed external power into ESP32 5Vin while computer USB is connected.
Connect a phone to the unchanged AP and open http://192.168.4.1/. Test unknown USB
with employee denial, reconnect and approve using admin RFID, then reconnect as a
known USB: admin must be denied and a fresh employee insertion/tap must grant.
Repeat unknown approval using the authenticated dashboard. Test reject, timeout,
unplug/reinsert, saved approval revocation, and staged RFID management with both
wrong and existing admin cards. Assert ST LOW alone stays non-faulting. Test tamper
and the hardware FLT input using a controlled bench procedure; verify OE/EN and
actual load voltage, fault latch/reset and fresh verification. Do not create an
uncontrolled short or overvoltage to test protection. Confirm PORT2 remains
disconnected and both screens always say computer passthrough unavailable.
