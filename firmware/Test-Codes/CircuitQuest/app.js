// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
/* Circuit Quest: browser simulator and proposed, independent ESP32 adapter. */
"use strict";
(() => {
  const STAGES = ["idle", "binary", "wires", "encoder", "distance", "unlock", "victory"];
  const PUZZLES = STAGES.slice(1, 5);
  const WIRE_SOLUTION = [3, 1, 4, 2];
  const PENALTIES = { easy: 15, normal: 30, hard: 60 };
  const HARDWARE = ["ESP32-S3", "RC522", "Keypad", "Jumper wires", "Rotary encoder", "VL53L0X", "MPU6050", "Lid switch", "OLED", "NeoPixel", "DFPlayer", "Servo"];
  const wrap = angle => ((angle % 360) + 360) % 360;
  const angularError = (a, b) => Math.abs(((a - b + 540) % 360) - 180);
  const eligible = s => s.stage === "victory" && !s.demo && !s.modified;
  const score = s => s.elapsedMs / 1000 + s.penaltySeconds;
  const rankedRuns = (s, difficulty) => (s?.demo ? s.demoRuns || [] : s?.records || [])
    .filter(r => r.stage === "victory" && !r.modified && r.demo === Boolean(s.demo) && r.difficulty === difficulty && Number.isFinite(r.elapsedMs) && Number.isFinite(r.penaltySeconds))
    .sort((a, b) => score(a) - score(b) || String(a.at).localeCompare(String(b.at)));
  const clone = object => JSON.parse(JSON.stringify(object));
  const escapeHTML = value => String(value ?? "—").replace(/[&<>"']/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));

  class Simulator {
    constructor(now = () => performance.now(), wallClock = () => new Date().toISOString()) {
      this.now = now;
      this.wallClock = wallClock;
      this.demoRuns = [];
      this.settings = { countsPerRevolution: 24, target: 135, tolerance: 3, acceptance: "automatic", referenceMethod: "zero-current-count", referenceAngle: 0, wraparound: true };
      this.resetState();
    }
    resetState(difficulty = "normal") {
      const events = this.state?.events || [];
      const faults = this.state?.faults || [];
      this.startedAt = null;
      this.holdStartedAt = null;
      this.angleStartedAt = null;
      this.feedbackExpiresAt = null;
      this.state = {
        demo: true, modified: false, stage: "idle", completed: 0, difficulty,
        elapsedMs: 0, penaltySeconds: 0, hints: 0, wrongAnswers: 0, tamperEvents: 0,
        authorizedUnlock: false, feedback: "", hintText: "", rfid: null,
        keypad: "", wires: [0, 0, 0, 0],
        encoder: { ...this.settings, count: 0, referenceCount: null, referenced: false, angle: null, inTolerance: false },
        distance: { cm: null, valid: false, holdMs: 0 },
        movement: false, lidOpen: false, latchCommand: "lock",
        oled: ["CIRCUIT QUEST", "TAP RFID TO BEGIN"], rgb: "#d8b575", dfplayerTrack: null,
        faults, events, records: [], demoRuns: this.demoRuns, stageResults: [], operator: { authenticated: true },
      };
      this.log("Vault ready. Browser simulation; no hardware commands are sent.");
    }
    log(message) {
      this.state.events.unshift({ at: this.wallClock(), message });
      this.state.events = this.state.events.slice(0, 100);
    }
    notify(message) { this.state.feedback = message; this.feedbackExpiresAt = this.now() + 5000; this.log(message); }
    blocked(device) {
      if (this.state.faults.includes("ESP32-S3") || this.state.faults.includes(device)) {
        this.notify(`${device} unavailable. Clear the simulated device fault to continue.`);
        return true;
      }
      if (this.state.lidOpen) { this.notify("Close the lid before continuing the puzzles."); return true; }
      return false;
    }
    elapsed() {
      if (this.startedAt !== null && PUZZLES.includes(this.state.stage)) this.state.elapsedMs = Math.max(0, this.now() - this.startedAt);
    }
    complete() {
      const s = this.state;
      this.elapsed();
      s.stageResults.push({ stage: s.stage, at: this.wallClock(), elapsedMs: s.elapsedMs, playerName: s.rfid?.playerName || "Unnamed demo player" });
      s.completed++;
      s.stage = STAGES[s.completed + 1];
      s.feedback = "Mechanism released. Follow the next signal.";
      this.feedbackExpiresAt = this.now() + 3500;
      s.hintText = "";
      s.rgb = "#a7c4a1";
      s.dfplayerTrack = s.completed + 1;
      this.holdStartedAt = null;
      this.angleStartedAt = null;
      this.log(`Mechanism ${s.completed} released; DFPlayer track ${s.dfplayerTrack} requested (unconfirmed).`);
      if (s.stage === "unlock") {
        s.authorizedUnlock = true;
        s.latchCommand = "release";
        s.oled = ["LATCH RELEASE", "LIFT THE LID"];
        s.feedback = "Latch release requested. Lift the lid to finish.";
        this.log("Puzzle time frozen. Servo latch release requested; engagement unmeasured.");
      } else s.oled = ["CIRCUIT QUEST", s.stage.toUpperCase()];
    }
    tick() {
      const s = this.state;
      if (this.feedbackExpiresAt !== null && this.now() >= this.feedbackExpiresAt) { s.feedback = ""; this.feedbackExpiresAt = null; }
      this.elapsed();
      if (s.stage === "encoder") {
        const e = s.encoder;
        e.inTolerance = e.referenced && angularError(e.angle, e.target) <= e.tolerance;
        if (!e.inTolerance || s.lidOpen || s.faults.includes("Rotary encoder") || s.faults.includes("ESP32-S3")) this.angleStartedAt = null;
        else if (e.acceptance === "automatic") this.complete();
        else {
          if (this.angleStartedAt === null) this.angleStartedAt = this.now();
          if (this.now() - this.angleStartedAt >= 1000) this.complete();
        }
      }
      if (s.stage === "distance") {
        const d = s.distance;
        const within = d.valid && Number.isFinite(d.cm) && d.cm >= 9 && d.cm <= 11;
        const interrupted = s.movement || s.lidOpen || s.faults.includes("VL53L0X") || s.faults.includes("MPU6050") || s.faults.includes("ESP32-S3");
        if (!within || interrupted) { this.holdStartedAt = null; d.holdMs = 0; }
        else {
          if (this.holdStartedAt === null) this.holdStartedAt = this.now();
          d.holdMs = Math.min(3000, Math.max(0, this.now() - this.holdStartedAt));
          if (d.holdMs >= 3000) this.complete();
        }
      }
      return s;
    }
    command(name, payload = {}) {
      const s = this.state;
      // Account for elapsed time before an input; acceptance occurs after that input.
      this.elapsed();
      switch (name) {
        case "difficulty":
          if (s.stage === "idle" && Object.hasOwn(PENALTIES, payload.value)) s.difficulty = payload.value;
          break;
        case "rfid":
          if (s.stage !== "idle" || this.blocked("RC522")) break;
          s.rfid = { uid: String(payload.uid || "DE:MO:00:01"), playerName: String(payload.playerName || "Unnamed demo player").trim().slice(0, 60), startedAt: this.wallClock() };
          this.startedAt = this.now();
          s.stage = "binary"; s.feedback = "Session accepted. Your first mechanism is ready.";
          s.oled = ["CIRCUIT QUEST", "BINARY CHALLENGE"]; s.dfplayerTrack = 1;
          this.log(`RFID session started (${s.difficulty}); DFPlayer track 1 requested (unconfirmed).`);
          break;
        case "key":
          if (s.stage !== "binary" || this.blocked("Keypad")) break;
          if (payload.value === "*") s.keypad = "";
          else if (payload.value === "#") {
            if (s.keypad && Number(s.keypad) === 8) this.complete();
            else { s.wrongAnswers++; this.notify("That sum does not fit. Try again; no score penalty."); s.keypad = ""; }
          } else if (/^\d$/.test(payload.value) && s.keypad.length < 4) s.keypad += payload.value;
          break;
        case "wire":
          if (s.stage === "wires" && Number.isInteger(payload.left) && payload.left >= 0 && payload.left < 4 && Number.isInteger(payload.right) && payload.right >= 0 && payload.right <= 4) s.wires[payload.left] = payload.right;
          break;
        case "check-wires":
          if (s.stage !== "wires" || this.blocked("Jumper wires")) break;
          if (s.wires.every((v, i) => v === WIRE_SOLUTION[i])) this.complete();
          else { s.wrongAnswers++; this.notify("Circuit incomplete. Check all four connections; no score penalty."); }
          break;
        case "reference":
          if (this.blocked("Rotary encoder")) break;
          s.encoder.referenceCount = s.encoder.count; s.encoder.referenced = true;
          s.encoder.angle = s.encoder.referenceMethod === "known-logical-angle" ? s.encoder.referenceAngle : 0;
          this.angleStartedAt = null;
          this.log(`Demo encoder reference established: current count is logical ${s.encoder.angle}°.`);
          break;
        case "rotate":
          if (this.blocked("Rotary encoder") || !Number.isInteger(payload.delta) || Math.abs(payload.delta) > 10000) break;
          s.encoder.count += payload.delta;
          if (s.encoder.referenced) s.encoder.angle = wrap((s.encoder.referenceMethod === "known-logical-angle" ? s.encoder.referenceAngle : 0) + (s.encoder.count - s.encoder.referenceCount) * 360 / s.encoder.countsPerRevolution);
          break;
        case "distance":
          s.distance.cm = Number.isFinite(payload.cm) ? payload.cm : null;
          s.distance.valid = payload.valid === true && s.distance.cm !== null && s.distance.cm >= 0 && s.distance.cm <= 200;
          break;
        case "tamper":
          s.movement = true; s.tamperEvents++; this.holdStartedAt = null; this.angleStartedAt = null; s.distance.holdMs = 0;
          this.notify("Movement detected. Hold interrupted; completed mechanisms retained.");
          break;
        case "settle": s.movement = false; this.log("Movement sensor settled."); break;
        case "lid":
          if (s.faults.includes("Lid switch") || s.faults.includes("ESP32-S3")) { this.notify("Lid reading unavailable while the device fault is active."); break; }
          if (s.lidOpen === Boolean(payload.open)) break;
          s.lidOpen = Boolean(payload.open);
          if (s.lidOpen) {
            this.holdStartedAt = null; s.distance.holdMs = 0;
            if (s.authorizedUnlock && s.stage === "unlock") {
              s.stage = "victory"; s.oled = ["VAULT OPEN", "MISSION COMPLETE"]; s.dfplayerTrack = 6;
              s.feedback = "Lid opening confirmed. Mission complete.";
              this.demoRuns.push({ stage: "victory", demo: true, modified: s.modified, playerName: s.rfid?.playerName || "Operator demo", difficulty: s.difficulty, elapsedMs: s.elapsedMs, penaltySeconds: s.penaltySeconds, hints: s.hints, wrongAnswers: s.wrongAnswers, tamperEvents: s.tamperEvents, at: this.wallClock(), stageResults: clone(s.stageResults) });
              if (this.demoRuns.length > 50) this.demoRuns.shift();
              this.log("Measured lid opening confirms victory. Track 6 requested (unconfirmed). Demo run excluded from records.");
            } else if (s.stage !== "victory") this.notify("ALERT: unexpected lid opening before authorized unlock. Close the lid; this is not victory.");
          } else this.log("Lid switch reports closed. Latch command unchanged.");
          break;
        case "hint": {
          if (!PUZZLES.includes(s.stage)) break;
          if (s.difficulty === "hard" && s.hints >= 1) { this.notify("Hard mode allows one hint per run."); break; }
          const hints = {
            binary: "Read each binary number with place values 8, 4, 2, 1. Convert both, then add their decimal values.",
            wires: "The etched path is the clue: connect each left terminal to its matching right terminal. Every right terminal is used once.",
            encoder: "Establish the encoder reference first. Turn toward the current target; the tolerance is measured around the 360° circle.",
            distance: "Stay between 9 and 11 cm. The three-second hold starts over whenever the reading is invalid, out of range, or movement is detected."
          };
          s.hints++; s.penaltySeconds += PENALTIES[s.difficulty]; s.hintText = hints[s.stage];
          this.log(`Hint ${s.hints} requested: +${PENALTIES[s.difficulty]} seconds.`);
          break;
        }
        case "reset":
          if (s.lidOpen || s.faults.includes("Lid switch") || s.faults.includes("ESP32-S3")) { this.notify("Reset blocked: a healthy lid switch must confirm the lid is closed."); break; }
          this.resetState(s.difficulty);
          break;
        case "lock":
          if (s.lidOpen || s.faults.includes("Lid switch") || s.faults.includes("Servo") || s.faults.includes("ESP32-S3")) { this.notify("Lock request blocked: lid must be confirmed closed and latch hardware available."); break; }
          s.modified = true; s.latchCommand = "lock"; s.authorizedUnlock = false;
          this.log("Operator lock requested. Session excluded from player records; physical engagement unmeasured.");
          break;
        case "unlock":
          if (s.faults.includes("Servo") || s.faults.includes("ESP32-S3")) { this.notify("Unlock request blocked: latch hardware unavailable."); break; }
          s.modified = true; s.latchCommand = "release"; s.authorizedUnlock = true;
          if (s.stage !== "victory") s.stage = "unlock";
          s.oled = ["MANUAL RELEASE", "LIFT THE LID"];
          this.log("Manual unlock requested. Session excluded from player records.");
          break;
        case "stage":
          if (!PUZZLES.includes(payload.value) || s.lidOpen) { this.notify("Stage selection requires a closed lid and a puzzle stage."); break; }
          s.modified = true; s.stage = payload.value; s.completed = PUZZLES.indexOf(payload.value);
          s.authorizedUnlock = false; s.latchCommand = "lock"; s.hintText = "";
          this.startedAt = this.now() - s.elapsedMs; this.holdStartedAt = null; this.angleStartedAt = null;
          s.distance.holdMs = 0; s.oled = ["DEMO STAGE", s.stage.toUpperCase()];
          this.log(`Demo stage selected: ${s.stage}. Session excluded from player records.`);
          break;
        case "fault":
          if (!HARDWARE.includes(payload.device)) break;
          if (payload.active) { if (!s.faults.includes(payload.device)) s.faults.push(payload.device); }
          else s.faults = s.faults.filter(device => device !== payload.device);
          this.log(`${payload.device}: ${payload.active ? "simulated fault" : "fault cleared"}.`);
          break;
        case "settings": {
          const { countsPerRevolution, target, tolerance, acceptance, referenceMethod = this.settings.referenceMethod, referenceAngle = this.settings.referenceAngle } = payload;
          if (!Number.isInteger(countsPerRevolution) || countsPerRevolution < 1 || countsPerRevolution > 10000 || !Number.isFinite(target) || target < 0 || target >= 360 || !Number.isFinite(tolerance) || tolerance < 0 || tolerance > 180 || !["automatic", "hold"].includes(acceptance) || !["zero-current-count", "known-logical-angle"].includes(referenceMethod) || !Number.isFinite(referenceAngle) || referenceAngle < 0 || referenceAngle >= 360) { this.notify("Encoder settings are invalid."); break; }
          this.settings = { ...this.settings, countsPerRevolution, target, tolerance, acceptance, referenceMethod, referenceAngle };
          s.modified = true;
          Object.assign(s.encoder, this.settings, { referenceCount: null, referenced: false, angle: null, inTolerance: false });
          this.angleStartedAt = null;
          this.notify("Demo configuration applied. Re-establish the encoder reference; run excluded from records.");
          break;
        }
        case "test-oled": s.modified = true; s.oled = ["OLED OUTPUT TEST", "0123456789 ABCDEF"]; this.log("OLED test requested; session excluded."); break;
        case "test-rgb": s.modified = true; s.rgb = "#e3bc76"; this.log("NeoPixel brass colour requested; session excluded."); break;
        case "test-audio": s.modified = true; s.dfplayerTrack = 1; this.log("DFPlayer track 1 requested, playback unconfirmed; session excluded."); break;
        default: this.notify("Unknown simulator command.");
      }
      // Inputs that interrupt a hold must be handled before acceptance is evaluated.
      this.tick();
      return this.state;
    }
  }

  // This is a proposed integration, not an API supplied by the current firmware.
  class LiveAdapter {
    constructor(fetcher = (...args) => fetch(...args), now = () => performance.now()) {
      this.fetcher = fetcher; this.now = now; this.state = null; this.receivedAt = null;
      this.connection = "disconnected"; this.error = "Awaiting ESP32 telemetry.";
      this.busy = false; this.commandBusy = false; this.closed = false; this.abort = null;
      this.lastSequence = null; this.bootId = null;
    }
    static validate(s) {
      const finite = v => typeof v === "number" && Number.isFinite(v);
      if (!s || s.schemaVersion !== 1 || typeof s.bootId !== "string" || !Number.isSafeInteger(s.sequence) || s.sequence < 0 || s.demo !== false || !STAGES.includes(s.stage) || !Object.hasOwn(PENALTIES, s.difficulty) || typeof s.modified !== "boolean" || !Number.isInteger(s.completed) || s.completed < 0 || s.completed > 4 || !finite(s.elapsedMs) || s.elapsedMs < 0 || !finite(s.penaltySeconds) || s.penaltySeconds < 0 || ![s.hints, s.wrongAnswers, s.tamperEvents].every(v => Number.isInteger(v) && v >= 0) || typeof s.lidOpen !== "boolean" || typeof s.authorizedUnlock !== "boolean" || !["lock", "release"].includes(s.latchCommand) || !s.encoder || !s.distance || !Array.isArray(s.wires) || s.wires.length !== 4 || !s.wires.every(v => Number.isInteger(v) && v >= 0 && v <= 4) || typeof s.keypad !== "string" || !/^\d{0,4}$/.test(s.keypad) || typeof s.movement !== "boolean" || !Array.isArray(s.faults) || !s.faults.every(v => typeof v === "string") || !Array.isArray(s.events) || !s.events.every(v => typeof v.at === "string" && typeof v.message === "string") || !Array.isArray(s.records) || !Array.isArray(s.oled) || !s.oled.every(v => typeof v === "string") || typeof s.rgb !== "string" || !/^#[0-9a-f]{6}$/i.test(s.rgb) || !(s.dfplayerTrack === null || Number.isInteger(s.dfplayerTrack)) || !s.operator || typeof s.operator.authenticated !== "boolean" || (s.operator.authenticated && typeof s.operator.csrfToken !== "string")) throw new Error("Invalid telemetry contract; readings rejected.");
      const e = s.encoder, d = s.distance;
      if (!Number.isSafeInteger(e.count) || !Number.isInteger(e.countsPerRevolution) || e.countsPerRevolution < 1 || typeof e.referenced !== "boolean" || !finite(e.target) || e.target < 0 || e.target >= 360 || !finite(e.tolerance) || e.tolerance < 0 || e.tolerance > 180 || typeof e.inTolerance !== "boolean" || !["automatic", "hold"].includes(e.acceptance) || (e.referenced ? !finite(e.angle) || e.angle < 0 || e.angle >= 360 : e.angle !== null) || typeof d.valid !== "boolean" || !(d.cm === null || finite(d.cm)) || (d.valid && d.cm === null) || !finite(d.holdMs) || d.holdMs < 0 || d.holdMs > 3000 || (s.stage === "victory" && (!s.authorizedUnlock || !s.lidOpen))) throw new Error("Invalid sensor telemetry; readings rejected.");
      if (!s.records.every(r => r.demo === false && r.modified === false && r.stage === "victory" && Object.hasOwn(PENALTIES, r.difficulty) && finite(r.elapsedMs) && r.elapsedMs >= 0 && finite(r.penaltySeconds) && r.penaltySeconds >= 0 && typeof r.at === "string")) throw new Error("Invalid leaderboard records; snapshot rejected.");
      const validName = v => typeof v === "string" && v.length <= 60;
      const validStages = rows => Array.isArray(rows) && rows.length <= 4 && rows.every(r => PUZZLES.includes(r.stage) && finite(r.elapsedMs) && r.elapsedMs >= 0 && typeof r.at === "string" && (r.playerName === undefined || validName(r.playerName)));
      if ((s.rfid?.playerName !== undefined && !validName(s.rfid.playerName)) || (s.stageResults !== undefined && !validStages(s.stageResults)) || !s.records.every(r => (r.playerName === undefined || validName(r.playerName)) && (r.stageResults === undefined || validStages(r.stageResults)))) throw new Error("Invalid player attribution; snapshot rejected.");
      return s;
    }
    async poll() {
      if (this.busy || this.closed) return;
      this.busy = true; this.abort = new AbortController();
      const timeout = setTimeout(() => this.abort?.abort(), 3500);
      try {
        const response = await this.fetcher("/api/circuitquest/state", { credentials: "same-origin", cache: "no-store", signal: this.abort.signal });
        if (!response.ok) throw new Error(`ESP32 telemetry unavailable (HTTP ${response.status}).`);
        const state = LiveAdapter.validate(await response.json());
        if (this.closed) return;
        if (state.bootId === this.bootId && this.lastSequence !== null && state.sequence <= this.lastSequence) throw new Error("Repeated or out-of-order telemetry; waiting for a fresh snapshot.");
        this.state = clone(state); this.receivedAt = this.now(); this.bootId = state.bootId; this.lastSequence = state.sequence;
        this.connection = "connected"; this.error = "";
      } catch (error) {
        if (!this.closed) { this.connection = "disconnected"; this.error = error.message; }
      } finally { clearTimeout(timeout); this.busy = false; }
    }
    get stale() { return this.receivedAt !== null && this.now() - this.receivedAt >= 5000; }
    get ready() { return !this.closed && this.connection === "connected" && !this.stale && this.state !== null; }
    async command(name) {
      if (!this.ready) throw new Error("Command blocked: live telemetry is disconnected or stale.");
      if (!this.state.operator.authenticated) throw new Error("Backend operator authentication is required. Sign in through the eventual device backend.");
      if (!["reset", "lock", "unlock", "hint", "test-oled", "test-rgb", "test-audio"].includes(name)) throw new Error("This control is simulation-only. Use the physical hardware in live mode.");
      if ((name === "reset" || name === "lock") && (this.state.lidOpen || this.state.faults.includes("Lid switch"))) throw new Error("Command blocked: lid must be confirmed closed.");
      if (this.commandBusy) throw new Error("A command is already pending.");
      this.commandBusy = true;
      const controller = new AbortController();
      const timeout = setTimeout(() => controller.abort(), 3500);
      try {
        const response = await this.fetcher("/api/circuitquest/command", {
          method: "POST", credentials: "same-origin", signal: controller.signal,
          headers: { "Content-Type": "application/json", "X-CSRF-Token": this.state.operator.csrfToken },
          body: JSON.stringify({ command: name, bootId: this.bootId, sequence: this.lastSequence })
        });
        if (!response.ok) throw new Error(`Command rejected by backend (HTTP ${response.status}).`);
        // Acknowledgement never mutates gameplay. Wait for a later snapshot.
        return "Request sent. Awaiting authoritative telemetry.";
      } finally { clearTimeout(timeout); this.commandBusy = false; }
    }
    close() { this.closed = true; this.abort?.abort(); }
  }

  if (typeof module !== "undefined" && module.exports) module.exports = { Simulator, LiveAdapter, wrap, angularError, eligible, score, rankedRuns, HARDWARE };
  if (typeof document === "undefined") return;

  const $ = id => document.getElementById(id);
  let simulator = new Simulator(), live = null, mode = "demo", operatorView = false;
  let renderKey = "", uiMessage = "", uiMessageUntil = 0, pollAt = 0;
  let observedProgress = null, observedSource = "", toastUntil = 0;
  let runSelection = "current";
  const time = ms => {
    const seconds = Math.floor(ms / 1000);
    return `${String(Math.floor(seconds / 60)).padStart(2, "0")}:${String(seconds % 60).padStart(2, "0")}.${Math.floor(ms % 1000 / 100)}`;
  };
  const displayAngle = e => e.referenced && e.angle !== null ? `${e.angle.toFixed(1)}°` : "Unreferenced";
  const currentState = () => mode === "demo" ? simulator.state : live?.state;
  const canCommand = () => mode === "demo" || (live?.ready && live.state.operator.authenticated);
  const pairs = entries => entries.map(([key, value]) => `<dt>${escapeHTML(key)}</dt><dd>${escapeHTML(value)}</dd>`).join("");
  function message(text) { uiMessage = text; uiMessageUntil = performance.now() + 6000; $("feedback").textContent = text; }
  async function command(name, payload = {}) {
    try {
      if (mode === "demo") simulator.command(name, payload);
      else message(await live.command(name));
    } catch (error) { message(error.name === "AbortError" ? "Command timed out. Result is unknown; await telemetry before retrying." : error.message); }
    render();
  }
  function puzzleMarkup(s) {
    const descriptions = {
      idle: ["Standby", "Awaiting RFID session", "The RC522 reader starts a session when a physical card is accepted."],
      binary: ["Stage 01 / Keypad", "Keypad validation", "Monitoring the physical keypad. The controller validates the submitted answer."],
      wires: ["Stage 02 / Jumper wires", "Wire continuity", "Monitoring the four physical jumper connections. The controller validates the mapping."],
      encoder: ["Stage 03 / Rotary encoder", "Encoder alignment", "Referenced logical angle reported by the controller. Acceptance is decided by firmware."],
      distance: ["Stage 04 / VL53L0X", "Distance hold", "Monitoring the sensor's uninterrupted three-second hold within the configured range."],
      unlock: ["Awaiting lid switch", "Unlock authorized", "Latch release has been requested. Waiting for measured lid opening; physical lock engagement is unmeasured."],
      victory: ["Session finished", "Completion confirmed", "The lid switch confirmed opening after authorized unlock. Solving time is frozen."]
    };
    const [label, title, description] = descriptions[s.stage];
    let content = '<span class="puzzle-index">' + label + '</span><h2>' + title + '</h2><p>' + description + '</p>';
    if (s.stage === "binary") content += '<div class="monitor-reading"><span>KEYPAD ENTRY</span><strong id="keypad-display"></strong></div>';
    if (s.stage === "wires") content += '<div class="monitor-reading"><span>CURRENT CONNECTIONS</span><strong id="wire-monitor"></strong></div>';
    if (s.stage === "encoder") content += '<div class="target-line"><span>' + (s.demo ? 'DEMO CONFIGURATION' : 'FIRMWARE TARGET') + '</span><b>' + s.encoder.target + '° ±' + s.encoder.tolerance + '°</b></div><div class="dial-wrap" id="dial-wrap"><div class="dial-face"></div><span class="dial-number n0">0</span><span class="dial-number n90">90</span><span class="dial-number n180">180</span><span class="dial-number n270">270</span><div class="dial-pointer" id="dial-pointer"></div><div class="dial-hub" id="dial-value">—</div></div><p id="encoder-status" class="instruction-note"></p>';
    if (s.stage === "distance") content += '<div class="distance-display"><span id="distance-value">—</span> <small>cm</small></div><div class="hold-track" role="progressbar" aria-label="Distance hold" aria-valuemin="0" aria-valuemax="3" id="hold-track"><span id="hold-fill"></span></div><div class="hold-label"><span id="distance-status"></span><span id="hold-time"></span></div>';
    if (s.stage === "idle") content += '<div class="monitor-reading"><span>INPUT SOURCE</span><strong>' + (s.demo ? 'Simulated hardware' : 'Physical hardware') + '</strong></div><p class="instruction-note">' + (s.demo ? 'Virtual input controls are in Tools & settings.' : 'Players interact with the escape-room hardware.') + '</p>';
    if (s.stage === "victory") content += '<div class="monitor-reading"><span>FINAL SCORE · TIME + HINTS</span><strong>' + score(s).toFixed(1) + 's</strong></div><p class="instruction-note">' + (s.demo || s.modified ? 'Excluded from player records' : 'Player record managed by controller') + '</p>';
    return content;
  }
  function buildSimulation() {
    $("simulation-controls").innerHTML = `<section class="sim-group"><h3>01 / Session & keypad</h3><label>RFID UID<input id="sim-uid" value="DE:MO:00:01" maxlength="32"></label><button id="sim-rfid">Tap virtual RFID</button><label>Keypad entry<input id="sim-keypad" inputmode="numeric" maxlength="4" placeholder="Enter decimal answer"></label><button id="sim-submit-keypad">Send keypad entry + #</button></section><section class="sim-group"><h3>02 / Jumper wiring</h3>${[0, 1, 2, 3].map(i => `<label>L${i + 1}<select data-sim-wire="${i}">${[0, 1, 2, 3, 4].map(r => `<option value="${r}">${r ? `R${r}` : "Disconnected"}</option>`).join("")}</select></label>`).join("")}<button data-command="check-wires">Check wiring</button></section><section class="sim-group"><h3>03 / Encoder</h3><p class="fine-print">Incremental counts are converted to a referenced logical angle; this is not absolute shaft position.</p><button data-command="reference">Establish reference at current count</button><div class="button-row"><button data-rotate="-1">−1 count</button><button data-rotate="1">+1 count</button></div><label>Rotate by signed counts<input id="sim-counts" type="number" value="1" min="-10000" max="10000" step="1"></label><button id="sim-rotate">Rotate encoder</button></section><section class="sim-group"><h3>04 / Distance & movement</h3><label>Distance (cm)<input id="sim-distance" type="number" min="0" max="200" step=".1" value="20"></label><button id="sim-set-distance">Send distance reading</button><div class="button-row"><button data-command="invalid-distance">Invalid reading</button><button data-command="tamper">Movement alert</button><button data-command="settle">Settle sensor</button></div><p class="fine-print">Readings persist in simulation. An active movement alert blocks the hold until the sensor settles.</p></section><section class="sim-group"><h3>05 / Lid & device faults</h3><div class="button-row"><button data-lid="open">Open lid</button><button data-lid="closed">Close lid</button></div><label>Hardware device<select id="sim-fault">${HARDWARE.map(device => `<option>${device}</option>`).join("")}</select></label><div class="button-row"><button id="sim-add-fault">Inject fault</button><button id="sim-clear-fault">Clear fault</button></div></section><section class="sim-group"><h3>06 / Operator overrides</h3><label>Jump to stage<select id="sim-stage">${PUZZLES.map(stage => `<option value="${stage}">${stage}</option>`).join("")}</select></label><button id="sim-skip">Select demo stage</button><div class="button-row"><button data-command="reset">Reset</button><button data-command="unlock">Manual unlock</button></div><p class="fine-print">Stage selection, manual latch requests, configuration changes, and output tests mark the session operator-modified. All demo runs are excluded from player records.</p></section>`;
  }
  function renderOperator(s) {
    if (!s) {
      $("device-details").innerHTML = pairs([["Connection", "Disconnected"], ["Telemetry", "No data received"], ["Session", "Unknown"]]);
      $("sensor-details").innerHTML = pairs([["All sensors", "Unknown — awaiting telemetry"]]);
      $("output-details").innerHTML = pairs([["All commands", "Unknown"]]);
      $("oled-preview").textContent = "NO TELEMETRY"; $("event-log").innerHTML = "";
      $("leaderboard").textContent = "No live records available.";
    } else {
      const unavailable = mode === "live" && !live.ready ? "LAST KNOWN · " : "";
      $("device-details").innerHTML = pairs([
        ["Connection", mode === "demo" ? "Simulated" : `${live.connection}${live.stale ? " / stale" : ""}`],
        ["Hardware", unavailable + (s.faults.length ? s.faults.join(", ") : "No reported faults")],
        ["Game state", unavailable + s.stage], ["Difficulty", s.difficulty],
        ["RFID UID", s.rfid?.uid || "No session"], ["Session started", s.rfid?.startedAt || "—"],
        ["Record eligibility", s.demo ? "Excluded: demo" : s.modified ? "Excluded: operator modified" : "Player run"],
        ["Wrong / movement", `${s.wrongAnswers} / ${s.tamperEvents}`],
        ["Operator auth", mode === "demo" ? "Demo controls only" : s.operator.authenticated ? "Backend session authenticated" : "Backend sign-in required"]
      ]);
      $("sensor-details").innerHTML = pairs([
        ["Reading status", mode === "demo" ? "Simulation" : live.ready ? "Fresh telemetry" : "STALE / LAST KNOWN"],
        ["Keypad", s.keypad || "Empty"], ["Wire mapping", s.wires.map((v, i) => `L${i + 1}→${v ? `R${v}` : "—"}`).join(" ")],
        ["Encoder count", s.encoder.count], ["Reference", s.encoder.referenced ? `Established at count ${s.encoder.referenceCount ?? "(firmware)"}` : "Unreferenced"],
        ["Logical angle", displayAngle(s.encoder)], ["Current target / tolerance", `${s.encoder.target}° ±${s.encoder.tolerance}°${s.demo ? " (demo example)" : ""}`],
        ["Counts / revolution", s.encoder.countsPerRevolution], ["Acceptance", s.encoder.acceptance],
        ["Reference method", s.encoder.referenceMethod || "Firmware-defined"],
        ["Distance", s.distance.valid ? `${s.distance.cm} cm` : "Invalid / unavailable"], ["Hold progress", `${(s.distance.holdMs / 1000).toFixed(1)} / 3.0s`],
        ["Movement", s.movement ? "ALERT" : "Settled"], ["Measured lid", unavailable + (s.faults.includes("Lid switch") ? "UNKNOWN / SWITCH FAULT" : s.lidOpen ? "Open" : "Closed")]
      ]);
      $("oled-preview").textContent = s.oled.join("\n");
      $("output-details").innerHTML = pairs([["Commanded latch", unavailable + s.latchCommand], ["Authorized unlock", s.authorizedUnlock ? "Yes" : "No"], ["Physical engagement", "Unmeasured"], ["Commanded RGB", s.rgb], ["Requested DFPlayer track", s.dfplayerTrack ?? "None"], ["Playback confirmation", "Not connected"]]);
      const journal = s.events.slice(0, 50).map(event => `<li><time>${escapeHTML(event.at)}</time>${escapeHTML(event.message)}</li>`).join("");
      if ($("event-log").innerHTML !== journal) $("event-log").innerHTML = journal;
      const rows = rankedRuns(s, $("leaderboard-filter").value);
      $("leaderboard").innerHTML = rows.length ? `<table><thead><tr><th>Rank</th><th>Player</th><th>Score</th><th>Time</th><th>Hints</th></tr></thead><tbody>${rows.slice(0, 20).map((r, i) => `<tr class="${i === 0 ? "first-place" : ""}"><td><span class="rank-number">${i === 0 ? "♛ " : ""}${i + 1}</span></td><td><strong>${escapeHTML(r.playerName || "Unnamed player")}</strong><small>${escapeHTML(r.at)}</small></td><td>${score(r).toFixed(1)}s</td><td>${(r.elapsedMs / 1000).toFixed(1)}s</td><td>+${r.penaltySeconds}s</td></tr>`).join("")}</tbody></table>` : '<div class="arena-empty"><span aria-hidden="true">◇</span><h3>The top spot is waiting.</h3><p>No eligible records for this difficulty.</p><small>Finish a clean run to set the first score.</small></div>';
    }
    document.querySelectorAll("#dashboard-telemetry [data-command], #operator-view [data-command]").forEach(button => { button.disabled = !s || !canCommand() || ((button.dataset.command === "reset" || button.dataset.command === "lock") && (s.lidOpen || s.faults.includes("Lid switch"))); });
    $("encoder-settings").querySelectorAll("input, select, button").forEach(input => { input.disabled = mode !== "demo"; });
    $("operator-demo-stage").hidden = mode !== "demo";
    $("demo-difficulty").closest("label").hidden = mode !== "demo";
    $("demo-difficulty").disabled = mode !== "demo" || s?.stage !== "idle";
    if (s) $("demo-difficulty").value = s.difficulty;
  }
  function renderAtmosphere(s, healthy) {
    const source = mode + ":" + (s?.bootId || "simulation");
    if (source !== observedSource || !s || !healthy || (observedProgress !== null && s.completed < observedProgress)) toastUntil = 0;
    document.body.classList.toggle("stale-state", !healthy);
    document.body.classList.toggle("fault-state", Boolean(s && healthy && s.faults.length));
    document.body.classList.toggle("movement-state", Boolean(s && healthy && s.movement));
    document.body.classList.toggle("alert-state", Boolean(s && healthy && (s.movement || s.faults.length || (s.lidOpen && !s.authorizedUnlock))));
    const staleLabel = s && !healthy ? "LAST KNOWN · " : "";
    const faults = s?.faults || [];
    $("instrument-rfid").textContent = s ? s.rfid?.uid || "No session" : "Unknown";
    $("instrument-rfid-note").textContent = staleLabel + (faults.includes("RC522") ? "Reader fault" : s?.rfid ? "Session accepted" : "Awaiting card");
    $("instrument-angle").textContent = s && !faults.includes("Rotary encoder") ? s.encoder.referenced ? displayAngle(s.encoder) : "—" : "Unknown";
    $("instrument-angle-note").textContent = staleLabel + (faults.includes("Rotary encoder") ? "Encoder fault" : s?.encoder.referenced ? "Referenced by controller" : "Unreferenced");
    $("instrument-distance").textContent = s && s.distance.valid && !faults.includes("VL53L0X") ? s.distance.cm.toFixed(1) + " cm" : "—";
    $("instrument-distance-note").textContent = staleLabel + (faults.includes("VL53L0X") ? "Sensor fault" : s?.stage === "distance" ? "Hold " + (s.distance.holdMs / 1000).toFixed(1) + " / 3.0s" : s?.distance.valid ? "Valid reading" : "No valid reading");
    $("instrument-lid").textContent = !s || faults.includes("Lid switch") ? "Unknown" : s.lidOpen ? "Open" : "Closed";
    $("instrument-lid-note").textContent = staleLabel + (faults.includes("Lid switch") ? "Switch fault" : s?.lidOpen && !s.authorizedUnlock ? "UNAUTHORIZED OPENING" : "Measured position");
    $("route-status").textContent = !s ? "Awaiting telemetry" : !healthy ? "Last known progression" : s.stage === "idle" ? "Awaiting session" : s.stage === "victory" ? "Completion confirmed" : s.stage === "unlock" ? "Awaiting lid confirmation" : `${s.completed} / 4 mechanisms released`;
    const current = !s ? -1 : s.stage === "idle" ? 0 : s.stage === "unlock" ? 6 : PUZZLES.includes(s.stage) ? PUZZLES.indexOf(s.stage) + 1 : -1;
    [...$("mission-route").children].forEach((step, i) => {
      const done = Boolean(s && (i === 0 ? s.stage !== "idle" : i <= 4 ? s.completed >= i : i === 5 ? s.authorizedUnlock : s.stage === "victory" && s.lidOpen));
      step.className = done ? "done" : i === current ? "current" : "";
      step.setAttribute("aria-current", !done && i === current ? "step" : "false");
    });
    if (s && healthy && observedSource === source && observedProgress !== null && s.completed > observedProgress && !s.modified) {
      $("mechanism-toast-detail").textContent = `${s.completed} / 4 released · ${s.demo ? "simulated telemetry" : "controller confirmed"}`;
      toastUntil = performance.now() + 2800;
    }
    if (s && healthy) { observedProgress = s.completed; observedSource = source; }
    if (!s || !healthy || source !== observedSource) toastUntil = 0;
    $("mechanism-toast").hidden = !healthy || performance.now() >= toastUntil;
  }
  function renderArena(s, healthy) {
    const elapsed = s ? s.elapsedMs + (mode === "live" && healthy && PUZZLES.includes(s.stage) ? Math.max(0, performance.now() - live.receivedAt) : 0) : 0;
    const leaders = s ? rankedRuns(s, s.difficulty) : [];
    const best = leaders[0], stale = s && !healthy ? "LAST KNOWN · " : "";
    $("hud-time").textContent = s ? time(elapsed) : "—";
    $("hud-time-note").textContent = stale + (!s ? "Awaiting controller" : s.stage === "idle" ? "Awaiting RFID session" : s.stage === "unlock" || s.stage === "victory" ? "Puzzle time frozen" : "Clock running · " + s.difficulty.toUpperCase());
    $("hud-score").textContent = s && s.stage !== "idle" ? (elapsed / 1000 + s.penaltySeconds).toFixed(1) + "s" : "—";
    $("hud-score-note").textContent = s ? `Time + ${s.penaltySeconds}s hints · lower wins` : "Awaiting telemetry";
    $("hud-best-label").textContent = mode === "demo" ? "DEMO BEST SCORE" : "PLAYER BEST SCORE";
    $("hud-best").textContent = best ? score(best).toFixed(1) + "s" : "—";
    $("hud-best-note").textContent = stale + (s ? s.difficulty.toUpperCase() + " · " + (best ? "Best completed run" : "No clean completed runs") : "No records received");
    $("hud-leader").textContent = best?.playerName || (best ? "Unnamed player" : "Unclaimed");
    $("hud-leader-note").textContent = stale + (best ? (mode === "demo" ? "Demo standings · this tab" : "Controller player records") : "Finish a run to set the pace");
    $("record-scope").textContent = mode === "demo" ? "DEMO RESULTS · THIS TAB ONLY" : healthy ? "CONTROLLER PLAYER RECORDS" : "LIVE RECORDS · DISCONNECTED / LAST KNOWN";
    const runs = (s?.demo ? s.demoRuns || [] : s?.records || []).filter(r => r.difficulty === $("leaderboard-filter").value);
    const key = (r, i) => r.at + "|" + (r.playerName || "") + "|" + i;
    if (!runs.some((r, i) => key(r, i) === runSelection)) runSelection = "current";
    if (document.activeElement !== $("run-selector")) {
      $("run-selector").innerHTML = '<option value="current">Current session</option>' + runs.map((r, i) => `<option value="${escapeHTML(key(r, i))}">${escapeHTML(r.playerName || "Unnamed player")} · ${score(r).toFixed(1)}s${r.modified ? " · modified" : ""}</option>`).join("");
      $("run-selector").value = runSelection;
    }
    const selected = runSelection === "current" ? s : runs.find((r, i) => key(r, i) === runSelection);
    const name = selected?.playerName || selected?.rfid?.playerName || (selected?.rfid ? "Card " + selected.rfid.uid : "Awaiting player");
    $("run-player").textContent = name;
    $("run-status").textContent = stale + (selected?.stage || "unknown").toUpperCase();
    $("run-stats").innerHTML = selected ? `<div><small>TIME</small><strong>${(selected.elapsedMs / 1000).toFixed(1)}s</strong></div><div><small>PENALTY</small><strong>+${selected.penaltySeconds}s</strong></div><div><small>ERRORS / ALERTS</small><strong>${selected.wrongAnswers ?? "—"} / ${selected.tamperEvents ?? "—"}</strong></div>` : "";
    const milestones = selected?.stageResults || [];
    $("run-milestones").innerHTML = milestones.length ? milestones.map(r => `<li><span>✓</span><div><strong>${escapeHTML(r.stage[0].toUpperCase() + r.stage.slice(1))} released</strong><small>${escapeHTML(r.playerName || name)} · at +${time(r.elapsedMs)}</small></div></li>`).join("") : '<li class="no-milestones">No stage completion events reported yet.</li>';
    $("run-note").textContent = selected?.modified ? "Operator-modified run · excluded from rankings." : mode === "demo" ? "Simulated runs are kept in this tab only and never enter player records." : "Player names and stage details require controller attribution; absent data stays unknown.";
  }
  function render() {
    const s = currentState();
    const healthy = mode === "demo" || live?.ready;
    renderAtmosphere(s, healthy);
    renderArena(s, healthy);
    $("summary-state").textContent = s ? s.stage.toUpperCase() : "Unknown";
    $("summary-progress").textContent = s ? s.completed + " / 4" : "—";
    $("summary-faults").textContent = s ? s.faults.length : "—";
    $("summary-alerts").textContent = s ? s.tamperEvents : "—";
    if ($("wire-monitor") && s) $("wire-monitor").textContent = s.wires.map((v, i) => "L" + (i + 1) + " → " + (v ? "R" + v : "—")).join(" · ");
    $("connection").textContent = mode === "demo" ? "● BROWSER SIMULATION" : live?.stale ? "● LIVE · STALE TELEMETRY" : healthy ? "● LIVE · ESP32 TELEMETRY" : "● LIVE · DISCONNECTED";
    $("connection").classList.toggle("offline", !healthy);
    $("mode-note").innerHTML = mode === "demo" ? "DEMO LAB <span>A browser simulation. No physical hardware is connected.</span>" : `LIVE MODE <span>${healthy ? "ESP32 owns validation, timing, and interlocks. Use the physical controls." : escapeHTML(live?.error || "Telemetry stale; waiting for a new snapshot.")} ${s && !healthy ? "Displayed readings are LAST KNOWN, not current." : ""}</span>`;
    $("simulation-tray").hidden = mode !== "demo";
    const key = `${mode}:${s?.stage || "unavailable"}:${s?.difficulty}:${s?.lidOpen}:${s?.encoder.target}:${s?.encoder.tolerance}:${s?.encoder.referenceMethod}:${healthy}`;
    if (key !== renderKey) {
      renderKey = key;
      $("puzzle-content").innerHTML = s ? puzzleMarkup(s) : '<span class="puzzle-index">LIVE MODE / NO TELEMETRY</span><h2>Waiting for the vault.</h2><p>No ESP32 state has been received. The proposed API must be implemented in firmware before live monitoring is available.</p><p class="instruction-note">SIMULATION IS NEVER USED AS A LIVE FALLBACK.<br>Open Tools & settings to change the data source.</p>';
      $("puzzle-content").classList.remove("entering");
      void $("puzzle-content").offsetWidth;
      $("puzzle-content").classList.add("entering");
    }
    if (!s) {
      $("timer").textContent = "—"; $("penalty").textContent = "—"; $("difficulty-tag").textContent = "UNKNOWN";
      $("stage-label").textContent = "AWAITING LIVE TELEMETRY"; $("latch-caption").textContent = "LATCH · UNKNOWN"; $("lid-caption").textContent = "LID · UNKNOWN";
      $("progress-label").textContent = "PROGRESS UNKNOWN"; $("hint-button").disabled = true; $("hint-content").hidden = true;
      $("feedback").textContent = uiMessageUntil > performance.now() ? uiMessage : "";
      $("vault-frame").classList.remove("open"); $("wheel-spokes").style.transform = "rotate(0deg)";
      $("vault-frame").classList.remove("idle");
      for (let i = 0; i < 4; i++) { $(`mechanism-${i}`).classList.remove("done"); $("progress-track").children[i].className = ""; }
      renderOperator(null);
      return;
    }
    const interpolate = mode === "live" && healthy && PUZZLES.includes(s.stage) ? Math.max(0, performance.now() - live.receivedAt) : 0;
    $("timer").textContent = time(s.elapsedMs + interpolate);
    $("penalty").textContent = `+${String(s.penaltySeconds).padStart(2, "0")}s`;
    $("difficulty-tag").textContent = s.difficulty.toUpperCase();
    $("stage-label").textContent = s.stage === "idle" ? "SESSION / STANDBY" : s.stage === "victory" ? "VAULT OPEN / MISSION COMPLETE" : s.stage === "unlock" ? "ALL MECHANISMS RELEASED" : `CONTROLLER STAGE / ${s.stage.toUpperCase()}`;
    $("progress-label").textContent = `${s.completed} / 4 RELEASED`;
    $("latch-caption").textContent = `${healthy ? "" : "LAST KNOWN · "}LATCH COMMAND · ${s.latchCommand.toUpperCase()}`;
    $("lid-caption").textContent = `${healthy ? "" : "LAST KNOWN · "}LID · ${s.faults.includes("Lid switch") ? "UNKNOWN" : s.lidOpen ? "OPEN" : "CLOSED"}`;
    // The dashboard visualizes measured lid position, including unexpected openings.
    // A servo command alone cannot open the digital model or confirm a win.
    $("vault-frame").classList.toggle("open", s.lidOpen && healthy && !s.faults.includes("Lid switch"));
    $("vault-frame").classList.toggle("idle", s.stage === "idle" && healthy);
    $("wheel-spokes").style.transform = `rotate(${s.completed * 45}deg)`;
    for (let i = 0; i < 4; i++) {
      $(`mechanism-${i}`).classList.toggle("done", i < s.completed);
      $("progress-track").children[i].className = i < s.completed ? "done" : PUZZLES.indexOf(s.stage) === i ? "current" : "";
    }
    $("feedback").textContent = performance.now() < uiMessageUntil ? uiMessage : s.feedback || "";
    $("hint-content").textContent = s.hintText || ""; $("hint-content").hidden = !s.hintText;
    $("hint-button").disabled = !PUZZLES.includes(s.stage) || !canCommand() || (s.difficulty === "hard" && s.hints >= 1);
    $("hint-button").innerHTML = `◇ Issue hint <span>+${PENALTIES[s.difficulty]}s</span>`;
    if ($("keypad-display")) $("keypad-display").textContent = s.keypad || "···";
    if ($("dial-pointer")) {
      $("dial-pointer").hidden = !s.encoder.referenced;
      $("dial-pointer").style.transform = `rotate(${s.encoder.angle || 0}deg)`;
      $("dial-value").textContent = s.encoder.referenced ? `${Math.round(s.encoder.angle)}°` : "—";
      $("dial-wrap").classList.toggle("acceptable", s.encoder.inTolerance && healthy);
      $("encoder-status").textContent = s.encoder.referenced ? `${displayAngle(s.encoder)} LOGICAL ANGLE · ${s.encoder.inTolerance ? "IN TOLERANCE" : "TURN TOWARD THE TARGET"}` : "UNREFERENCED · WAITING FOR FIRMWARE TO ESTABLISH A REFERENCE";
    }
    if ($("distance-value")) {
      $("distance-value").textContent = s.distance.valid ? s.distance.cm.toFixed(1) : "—";
      $("hold-fill").style.width = `${s.distance.holdMs / 30}%`;
      $("hold-track").setAttribute("aria-valuenow", (s.distance.holdMs / 1000).toFixed(1));
      $("hold-time").textContent = `${(s.distance.holdMs / 1000).toFixed(1)} / 3.0s`;
      $("distance-status").textContent = !healthy ? "STALE / LAST KNOWN" : s.movement ? "MOVEMENT · HOLD INTERRUPTED" : !s.distance.valid ? "INVALID READING" : s.distance.cm < 9 || s.distance.cm > 11 ? "OUTSIDE TARGET RANGE" : "IN RANGE · KEEP STEADY";
    }
    document.querySelectorAll("[data-wire], [data-sim-wire]").forEach(select => {
      if (document.activeElement !== select) select.value = s.wires[Number(select.dataset.wire ?? select.dataset.simWire)];
    });
    renderOperator(s);
  }
  function setView(operator) {
    operatorView = operator;
    $("player-view").hidden = operator; $("operator-view").hidden = !operator;
    $("player-tab").classList.toggle("active", !operator); $("operator-tab").classList.toggle("active", operator);
    $("player-tab").setAttribute("aria-pressed", String(!operator)); $("operator-tab").setAttribute("aria-pressed", String(operator));
    render();
  }
  $("player-tab").addEventListener("click", () => setView(false));
  $("operator-tab").addEventListener("click", () => setView(true));
  $("hint-button").addEventListener("click", () => command("hint"));
  $("mode-select").addEventListener("change", event => {
    live?.close(); mode = event.target.value; uiMessageUntil = 0; renderKey = "";
    if (mode === "live") { live = new LiveAdapter(); pollAt = 0; live.poll().then(render); }
    else { live = null; simulator = new Simulator(); }
    render();
  });
  document.addEventListener("click", event => {
    const b = event.target.closest("button"); if (!b || b.disabled) return;
    if (b.dataset.command) {
      if (b.dataset.command === "invalid-distance") command("distance", { cm: null, valid: false });
      else command(b.dataset.command);
    } else if (b.dataset.key) command("key", { value: b.dataset.key });
    else if (b.dataset.difficulty) command("difficulty", { value: b.dataset.difficulty });
    else if (b.dataset.rotate) command("rotate", { delta: Number(b.dataset.rotate) });
    else if (b.dataset.distance) command("distance", { cm: Number(b.dataset.distance), valid: true });
    else if (b.dataset.lid) command("lid", { open: b.dataset.lid === "open" });
  });
  document.addEventListener("change", event => {
    const e = event.target;
    if (e.dataset.wire !== undefined || e.dataset.simWire !== undefined) command("wire", { left: Number(e.dataset.wire ?? e.dataset.simWire), right: Number(e.value) });
  });
  $("encoder-settings").addEventListener("submit", event => {
    event.preventDefault(); const data = new FormData(event.target);
    command("settings", { countsPerRevolution: Number(data.get("countsPerRevolution")), target: Number(data.get("target")), tolerance: Number(data.get("tolerance")), acceptance: data.get("acceptance"), referenceMethod: data.get("referenceMethod"), referenceAngle: Number(data.get("referenceAngle")) });
  });
  $("leaderboard-filter").addEventListener("change", render);
  $("run-selector").addEventListener("change", event => { runSelection = event.target.value; render(); });
  $("simulation-tray").insertAdjacentHTML("beforebegin", '<label class="demo-difficulty" style="max-width:240px;margin-top:20px">Demo difficulty<select id="demo-difficulty"><option value="easy">Easy</option><option value="normal" selected>Normal</option><option value="hard">Hard</option></select></label>');
  $("demo-difficulty").addEventListener("change", event => command("difficulty", { value: event.target.value }));
  const recordsCard = $("leaderboard").closest(".operator-card");
  $("standings-filter").append($("leaderboard-filter").closest("label"));
  $("standings-table").append($("leaderboard"));
  recordsCard.remove();
  for (const id of ["device-details", "sensor-details", "output-details", "event-log"]) {
    $("dashboard-telemetry").append($(id).closest(".operator-card"));
  }
  $("simulation-tray").before($("operator-demo-stage"));
  buildSimulation();
  $("sim-uid").closest("label").insertAdjacentHTML("beforebegin", '<label>Demo player name<input id="sim-player-name" value="Player 01" maxlength="60" placeholder="Name for this simulated run"></label>');
  $("sim-rfid").addEventListener("click", () => command("rfid", { uid: $("sim-uid").value, playerName: $("sim-player-name").value }));
  $("sim-submit-keypad").addEventListener("click", () => {
    const entry = $("sim-keypad").value;
    if (!/^\d{1,4}$/.test(entry)) return message("Use one to four decimal digits for the simulated keypad.");
    command("key", { value: "*" });
    for (const digit of entry) command("key", { value: digit });
    command("key", { value: "#" });
  });
  $("sim-rotate").addEventListener("click", () => {
    const delta = Number($("sim-counts").value);
    if (!Number.isInteger(delta) || Math.abs(delta) > 10000) return message("Rotation requires an integer count between −10000 and 10000.");
    command("rotate", { delta });
  });
  $("sim-set-distance").addEventListener("click", () => command("distance", { cm: $("sim-distance").value === "" ? null : Number($("sim-distance").value), valid: true }));
  $("sim-add-fault").addEventListener("click", () => command("fault", { device: $("sim-fault").value, active: true }));
  $("sim-clear-fault").addEventListener("click", () => command("fault", { device: $("sim-fault").value, active: false }));
  $("sim-skip").addEventListener("click", () => command("stage", { value: $("sim-stage").value }));
  $("operator-skip").addEventListener("click", () => command("stage", { value: $("operator-stage").value }));
  render();
  setInterval(() => {
    if (mode === "demo") simulator.tick();
    else if (performance.now() - pollAt >= 1000) { pollAt = performance.now(); live.poll().then(render); }
    render();
  }, 100);
})();
