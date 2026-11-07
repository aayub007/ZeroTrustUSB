# Circuit Quest — Hardware Dashboard

A local, buildless monitoring and control dashboard for the physical escape room. Players solve puzzles on the hardware; the dashboard reports controller state and provides operator actions. Open **Test-Codes/CircuitQuest/index.html**. All implementation files are here; `data/index.html`, firmware, PlatformIO, and other test projects are untouched by this implementation.

## Preview in VS Code

1. Open `Test-Codes/CircuitQuest/index.html`.
2. With the VS Code **Live Server** extension, right-click → **Open with Live Server**. Check that the address ends in `/Test-Codes/CircuitQuest/index.html`.
3. Alternatively open this file directly in Chrome/Edge. The simulation requires no server, installation, build, CDN, fonts, or internet access.

Use **Dashboard** to monitor session state, elapsed time, penalties, puzzle progress, sensor telemetry, outputs, faults, player records, and the event journal. Reset, latch requests, hints, and output tests are operator controls. The vault is a status model; its door follows measured lid telemetry, including unauthorized opening alerts. There are no playable keypad, wiring, or encoder controls on the dashboard.

The atmospheric presentation in `game-theme.css` adds a vault-room scene, a seven-step mission route, always-visible sensor instruments, and brief telemetry-driven mechanism notifications. It requires no downloaded assets or services. Indicators show simulation, stale readings, faults, and unauthorized lid openings explicitly; decorative motion respects reduced-motion preferences.

The arena presentation in `arena.css` adds four core readouts: mission time, current score, best score, and top player. Best/leader values compare completed runs at the current session's difficulty. The leaderboard has its own difficulty filter and ranks elapsed time plus hint penalties ascending; lower scores win. There are no seeded winners or invented high scores.

The electric cyan/orange palette and `circuit-flow.css` add an animated PCB background with illuminated traces and traveling pulses. These are decorative atmosphere, independent of physical sensor readings. The SVG layer cannot intercept clicks, uses no external assets, reduces effects on mobile, and becomes static when reduced motion is requested.

Enter a **Demo player name** in Tools & settings before tapping virtual RFID. Complete a clean simulated run to populate the separate demo standings. Up to 50 completed demo runs remain in this tab's memory across reset; refresh clears them. Operator-modified runs remain available in the run inspector but are excluded from ranking. Demo results never enter real player records. The **Who did what** inspector shows current or completed runs, players, cumulative stage-completion times, hint penalties, errors, and movement alerts.

For live attribution, firmware may additionally supply `rfid.playerName`, current `stageResults`, and `playerName`/`stageResults` on each real record. Names are strings up to 60 characters. A stage result is `{ "stage": "binary", "playerName": "Player name", "elapsedMs": 12500, "at": "ISO timestamp" }`; at most four results are accepted, using the four puzzle stage names. These times are cumulative puzzle time at stage acceptance, not individual stage duration. Missing names use an explicitly unnamed player or reported card UID; missing stage events remain unavailable. The existing firmware does not implement this proposed Circuit Quest API.

Use **Tools & settings** to choose the data source, configure demo encoder settings, select a demo stage, and expand the **Simulation workbench**. All virtual RFID, keypad, wire, encoder, distance, movement, lid, and fault inputs live here. Live mode needs the proposed firmware API and an HTTP server; a local file cannot connect to that API.

## Demonstrating telemetry

The default source is clearly labeled simulated hardware. To exercise the monitor, open Tools & settings, choose a demo difficulty, and expand the workbench:

1. Tap virtual RFID to start a session.
2. Enter decimal 8 in the workbench keypad input, then send the entry. Incorrect entries are counted without extra penalties.
3. Set L1→R3, L2→R1, L3→R4, L4→R2 and check wiring.
4. Establish the encoder reference and rotate nine counts for the default 135° example with 24 counts per revolution. Rotation before reference stays unreferenced.
5. Send a valid 10 cm distance reading and wait three uninterrupted seconds. Invalid/out-of-range readings reset the hold. Movement alert interrupts it until the sensor settles.
6. Latch release is requested and time freezes. Open the virtual lid to confirm completion. Close it before using Reset on the dashboard.

Switch back to Dashboard at any point to observe telemetry. Inputs persist until changed, and remain stage-sensitive. Demo stage selection and manual/output overrides mark the session modified. Every demo run is excluded from player records, and there are no fabricated leaderboard entries.

## Rules and hardware interpretation

Score = puzzle-solving elapsed seconds + hint penalty seconds; lower wins. Easy hints add 15 seconds, Normal 30, Hard 60 with a maximum of one hint per run. Wrong answers and movement events are counted with no automatic score penalty. Puzzle time freezes at authorized final unlock, not at lid opening.

Reset requires a healthy lid-switch reading confirming closed. The UI and simulator block locking onto an open lid. Closing a lid never automatically changes the latch command. Unexpected opening before authorized unlock is an alert, not victory. Commanded latch state, measured lid state, and **unmeasured physical lock engagement** are distinct. The DFPlayer Mini remains part of the hardware: the UI reports the last requested track, never confirmed playback.

Supported hardware: ESP32-S3, RC522, 4×3 keypad, four-pair jumper-wire puzzle, incremental rotary encoder, VL53L0X, MPU6050, lid microswitch, OLED, NeoPixel, existing DFPlayer Mini/speaker, servo latch. There is no camera, colour-recognition puzzle, or I/O expander, and no GPIO assignments are invented.

### Encoder policy is still a hardware decision

The actual target, tolerance, reference method, and acceptance rule are unspecified. Operator settings configure **simulation only**; defaults are clearly labeled examples. The demo offers immediate acceptance within tolerance or a one-second uninterrupted hold, and either a zero-at-current-count reference or a configurable known-logical-angle reference. Neither acceptance option requires a push-button.

Firmware must establish a reference for an incremental encoder; it does not measure absolute shaft angle. `countsPerRevolution` means decoded counts per full turn (including the firmware's chosen edge/quadrature convention), not necessarily the encoder's advertised pulses. The demo establishes logical zero at the current count and uses:

```text
origin = 0 for zero-current-count, or referenceAngle for known-logical-angle
angle = (origin + (count - referenceCount) * 360 / countsPerRevolution) modulo 360
wrap negative results into [0, 360)
error = shortest circular angular distance between angle and target
inTolerance = referenced AND error <= tolerance
```

Negative/multiple turns wrap. Tolerance is circular across 0°. Changing settings clears the demo reference and marks the run operator-modified. A target unreachable with a selected count resolution must be corrected through configuration. Actual firmware may use another reference method, and must report that method and decide acceptance. Do not assume a physical shaft position or unverified GPIOs.

## Proposed live API — not implemented in existing firmware

`LiveAdapter` in `app.js` is independent of `Simulator`. Selecting **Live ESP32** polls a proposed same-origin API every second. Failure displays disconnected status; last received readings are explicitly marked last known. At five seconds without fresh data, readings are stale and commands are blocked. A missing API never silently switches to demo. Players use physical inputs; virtual inputs are confined to the demo workbench and unavailable in live mode.

The ESP32 owns stage transitions, accepted inputs, reference establishment, timing, hints, penalties, interlocks, latch commands, victory, records, and output requests. The browser only renders snapshots and optionally extrapolates the displayed elapsed timer between fresh snapshots; that interpolation never sets the official time or score. Holds and dial acceptance use firmware telemetry exclusively. **Dashboard disconnection must not stop the physical game.** Each fresh snapshot has an incrementing `sequence`, including heartbeat snapshots; `bootId` changes on reboot. Duplicate/out-of-order snapshots never refresh the freshness deadline.

### GET `/api/circuitquest/state`

Return HTTP 200 JSON, `Cache-Control: no-store`, with the complete snapshot below. Missing/invalid fields are rejected. Unreferenced angle must be `null`. Example values here illustrate schema; they are not current hardware readings.

```json
{
  "schemaVersion": 1,
  "bootId": "unique-per-controller-boot",
  "sequence": 42,
  "demo": false,
  "modified": false,
  "stage": "idle",
  "completed": 0,
  "difficulty": "normal",
  "elapsedMs": 0,
  "penaltySeconds": 0,
  "hints": 0,
  "wrongAnswers": 0,
  "tamperEvents": 0,
  "authorizedUnlock": false,
  "feedback": "Tap your RFID card to begin.",
  "hintText": "",
  "rfid": null,
  "keypad": "",
  "wires": [0, 0, 0, 0],
  "encoder": {
    "count": 0,
    "referenceCount": null,
    "referenced": false,
    "angle": null,
    "target": 135,
    "tolerance": 3,
    "countsPerRevolution": 24,
    "inTolerance": false,
    "referenceMethod": "firmware-defined",
    "referenceAngle": 0,
    "wraparound": true,
    "acceptance": "automatic"
  },
  "distance": { "cm": null, "valid": false, "holdMs": 0 },
  "movement": false,
  "lidOpen": false,
  "latchCommand": "lock",
  "oled": ["CIRCUIT QUEST", "TAP RFID TO BEGIN"],
  "rgb": "#d8b575",
  "dfplayerTrack": null,
  "faults": [],
  "events": [{ "at": "2026-10-13T16:00:00Z", "message": "Controller ready" }],
  "records": [],
  "operator": { "authenticated": false }
}
```

Stages: `idle`, `binary`, `wires`, `encoder`, `distance`, `unlock`, `victory`. `completed` is the number of released puzzle mechanisms, 0–4. `elapsedMs` is authoritative puzzle time, frozen after final completion. RFID session, when present: `{ "uid": "...", "startedAt": "ISO timestamp" }`. Wires are four right-terminal indexes for L1–L4; `0` means disconnected. Encoder target/tolerance values above are examples, not prescribed live settings. `acceptance` currently supports `automatic` or `hold`; expand adapter/UI when an actual firmware policy is selected.

Fault names match the hardware labels listed in `HARDWARE` in `app.js`. A lid switch fault must prevent reset/lock/victory in firmware; the UI shows measured lid as unknown. Distance sample validity and age checks belong to firmware and must reset the hold on sensor failures. Events use ISO timestamps newest first. Records are backend-owned completed player runs: `{ "stage": "victory", "demo": false, "modified": false, "difficulty": "normal", "elapsedMs": 42000, "penaltySeconds": 30, "at": "ISO timestamp" }`. Invalid/demo/modified record payloads are rejected; the table additionally filters eligibility and difficulty, sorting time + penalty ascending.

### POST `/api/circuitquest/command`

```json
{ "command": "hint", "bootId": "unique-per-controller-boot", "sequence": 42 }
```

Commands supported by this adapter: `reset`, `lock`, `unlock`, `hint`, `test-oled`, `test-rgb`, `test-audio`. Tests request an OLED pattern, brass RGB, or DFPlayer track 1 respectively. The browser never treats command acknowledgement as telemetry or proof of playback/latch engagement. Return 202 accepted or 200 acknowledged; gameplay changes arrive in a later snapshot. A timeout means result unknown: do not automatically retry manual actions. Backend must serialize actions, re-check physical interlocks at execution, and reject stale boot/session context. Manual latch requests and output tests mark the run modified server-side. The backend must exclude modified/demo records; browser filtering is not the authority.

**Implement operator authentication on the backend**, with secure session cookies, authorization for commands/private telemetry, CSRF validation, rate limits, and appropriate network transport. No authentication endpoints or PINs are fabricated here. Use the eventual backend's login flow. A logged-in snapshot provides `operator: { "authenticated": true, "csrfToken": "session-token" }`; requests use same-origin cookies and the `X-CSRF-Token` header. The browser's disabled buttons are convenience checks, not security. The adapter blocks all browser commands without a backend-authenticated operator; a physical player should continue using hardware, including any physical hint controls.

No live stage skip or browser-injected sensor commands exist. Live encoder configuration/difficulty changes must be added only once the actual authenticated firmware settings contract is defined. Do not connect the proposed escape-room API to unrelated existing firmware endpoints.

## Verification

From the firmware workspace, with Node installed:

```powershell
node --check Test-Codes/CircuitQuest/app.js
node Test-Codes/CircuitQuest/quest.test.cjs
node Test-Codes/CircuitQuest/browser.test.cjs
```

The rule tests use a controlled monotonic clock and cover a full playthrough, puzzle failures, reference/angle wrap, configurable encoder acceptance, hint penalties, tamper/invalid/out-of-range interrupted holds, unexpected lid opening, reset/lock interlocks, record exclusions, device faults, live authorization, non-optimistic commands, stale/repeated telemetry, malformed snapshots, and no simulation fallback. The browser smoke test requires the locally installed Chrome and Node 22; it serves only this folder on a temporary localhost port, tests desktop/mobile layout and actual controls, and closes its server/browser afterward. Screenshot artifacts are written to the system temp folder. Physical hardware integration is intentionally not claimed or tested.
