// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"use strict";
const assert = require("node:assert/strict");
const { Simulator, LiveAdapter, angularError, wrap, eligible, score, rankedRuns, HARDWARE } = require("./app.js");
let passed = 0;
function test(name, fn) { fn(); passed++; console.log(`PASS ${name}`); }
function setup() {
  let clock = 0;
  const sim = new Simulator(() => clock, () => "2026-10-13T16:00:00.000Z");
  return { sim, advance: ms => { clock += ms; sim.tick(); }, moveClock: ms => { clock += ms; } };
}
function binary(sim) { sim.command("rfid"); sim.command("key", { value: "8" }); sim.command("key", { value: "#" }); }
function wires(sim) { [3, 1, 4, 2].forEach((right, left) => sim.command("wire", { left, right })); sim.command("check-wires"); }
function angle(sim) { sim.command("reference"); sim.command("rotate", { delta: 9 }); }
function distanceStage() { const t = setup(); binary(t.sim); wires(t.sim); angle(t.sim); assert.equal(t.sim.state.stage, "distance"); return t; }

test("complete RFID → binary → wires → referenced encoder → hold → unlock → lid → victory", () => {
  const { sim, advance } = setup();
  sim.command("rfid", { uid: "AA:BB" }); advance(1200);
  sim.command("key", { value: "8" }); sim.command("key", { value: "#" });
  assert.equal(sim.state.stage, "wires"); wires(sim); assert.equal(sim.state.stage, "encoder");
  angle(sim); assert.equal(sim.state.stage, "distance");
  sim.command("hint"); sim.command("distance", { cm: 10, valid: true });
  advance(2999); assert.equal(sim.state.stage, "distance"); advance(1);
  assert.equal(sim.state.stage, "unlock"); assert.equal(sim.state.completed, 4);
  assert.equal(sim.state.authorizedUnlock, true); assert.equal(sim.state.latchCommand, "release");
  const frozen = sim.state.elapsedMs; advance(9000); assert.equal(sim.state.elapsedMs, frozen);
  sim.command("lid", { open: true }); assert.equal(sim.state.stage, "victory");
  assert.equal(score(sim.state), 34.2); assert.equal(eligible(sim.state), false);
  sim.command("reset"); assert.equal(sim.state.stage, "victory");
  sim.command("lid", { open: false }); assert.equal(sim.state.latchCommand, "release");
  sim.command("reset"); assert.equal(sim.state.stage, "idle"); assert.equal(sim.state.latchCommand, "lock");
});
test("incorrect and empty binary answers count errors without adding score penalties", () => {
  const { sim } = setup(); sim.command("rfid");
  sim.command("key", { value: "#" }); sim.command("key", { value: "7" }); sim.command("key", { value: "#" });
  assert.equal(sim.state.stage, "binary"); assert.equal(sim.state.wrongAnswers, 2); assert.equal(sim.state.penaltySeconds, 0);
  sim.command("key", { value: "2" }); sim.command("key", { value: "*" }); assert.equal(sim.state.keypad, "");
});
test("wire challenge rejects incomplete, duplicate, and incorrect mappings", () => {
  const { sim } = setup(); binary(sim); sim.command("check-wires");
  [1, 1, 1, 1].forEach((right, left) => sim.command("wire", { left, right })); sim.command("check-wires");
  [1, 2, 3, 4].forEach((right, left) => sim.command("wire", { left, right })); sim.command("check-wires");
  assert.equal(sim.state.stage, "wires"); assert.equal(sim.state.wrongAnswers, 3); assert.equal(sim.state.penaltySeconds, 0);
  wires(sim); assert.equal(sim.state.stage, "encoder");
});
test("unreferenced encoder cannot advance and rotation establishes no implicit reference", () => {
  const { sim } = setup(); binary(sim); wires(sim); sim.command("rotate", { delta: 9 });
  assert.equal(sim.state.encoder.angle, null); assert.equal(sim.state.stage, "encoder");
  sim.command("reference"); assert.equal(sim.state.encoder.angle, 0); assert.equal(sim.state.encoder.referenceCount, 9);
  sim.command("rotate", { delta: 8 }); assert.equal(sim.state.encoder.angle, 120); assert.equal(sim.state.stage, "encoder");
  sim.command("rotate", { delta: 1 }); assert.equal(sim.state.stage, "distance");
});
test("encoder wraparound, negative counts, and circular tolerance", () => {
  assert.equal(wrap(-15), 345); assert.equal(wrap(735), 15); assert.equal(angularError(359, 1), 2);
  const { sim } = setup(); sim.command("reference"); sim.command("rotate", { delta: -1 }); assert.equal(sim.state.encoder.angle, 345);
  sim.command("rotate", { delta: 26 }); assert.equal(sim.state.encoder.angle, 15);
});
test("configured encoder hold requires uninterrupted time in tolerance", () => {
  const { sim, advance } = setup(); sim.command("settings", { countsPerRevolution: 360, target: 359, tolerance: 3, acceptance: "hold" });
  binary(sim); wires(sim); sim.command("reference"); advance(900); assert.equal(sim.state.stage, "encoder");
  sim.command("rotate", { delta: 10 }); advance(2000); assert.equal(sim.state.stage, "encoder");
  sim.command("rotate", { delta: -10 }); advance(999); assert.equal(sim.state.stage, "encoder"); advance(1); assert.equal(sim.state.stage, "distance");
});
test("invalid encoder settings rejected; configuration clears reference and excludes run", () => {
  const { sim } = setup(); sim.command("settings", { countsPerRevolution: 0, target: 135, tolerance: 3, acceptance: "automatic" });
  assert.equal(sim.state.encoder.countsPerRevolution, 24);
  sim.command("reference"); sim.command("settings", { countsPerRevolution: 48, target: 90, tolerance: 2, acceptance: "automatic" });
  assert.equal(sim.state.encoder.referenced, false); assert.equal(sim.state.modified, true);
});
test("configurable known-angle reference uses counts relative to its configured logical origin", () => {
  const { sim } = setup();
  sim.command("settings", { countsPerRevolution: 24, target: 135, tolerance: 3, acceptance: "automatic", referenceMethod: "known-logical-angle", referenceAngle: 90 });
  binary(sim); wires(sim); sim.command("reference");
  assert.equal(sim.state.encoder.angle, 90);
  sim.command("rotate", { delta: 3 }); assert.equal(sim.state.encoder.angle, 135); assert.equal(sim.state.stage, "distance");
});
for (const [name, reading] of [["invalid", { cm: null, valid: false }], ["out-of-range", { cm: 12, valid: true }], ["negative", { cm: -10, valid: true }], ["nonfinite", { cm: NaN, valid: true }]]) {
  test(`${name} distance restarts three-second hold`, () => {
    const { sim, advance } = distanceStage(); sim.command("distance", { cm: 10, valid: true }); advance(2000);
    sim.command("distance", reading); assert.equal(sim.state.distance.holdMs, 0);
    sim.command("distance", { cm: 10, valid: true }); advance(2999); assert.equal(sim.state.stage, "distance"); advance(1); assert.equal(sim.state.stage, "unlock");
  });
}
test("tamper at acceptance boundary interrupts hold, retains progress, and adds no penalty", () => {
  const { sim, advance, moveClock } = distanceStage(); sim.command("distance", { cm: 10, valid: true }); advance(2000); moveClock(1000);
  sim.command("tamper"); assert.equal(sim.state.stage, "distance"); assert.equal(sim.state.completed, 3); assert.equal(sim.state.distance.holdMs, 0);
  assert.equal(sim.state.tamperEvents, 1); assert.equal(sim.state.penaltySeconds, 0);
  advance(5000); assert.equal(sim.state.stage, "distance"); sim.command("settle"); advance(3000); assert.equal(sim.state.stage, "unlock");
});
test("distance limits 9 and 11 cm are inclusive", () => {
  for (const cm of [9, 11]) { const { sim, advance } = distanceStage(); sim.command("distance", { cm, valid: true }); advance(3000); assert.equal(sim.state.stage, "unlock"); }
});
test("unexpected lid opening is an alert; reset/lock and progress blocked; closing never auto-relocks", () => {
  const { sim } = setup(); sim.command("lid", { open: true }); sim.command("rfid"); assert.equal(sim.state.stage, "idle");
  sim.command("reset"); assert.equal(sim.state.lidOpen, true); sim.command("lock"); assert.equal(sim.state.modified, false);
  sim.command("lid", { open: false }); binary(sim); sim.command("lid", { open: true }); wires(sim);
  assert.equal(sim.state.stage, "wires"); assert.equal(sim.state.authorizedUnlock, false);
  sim.command("lid", { open: false }); wires(sim); assert.equal(sim.state.stage, "encoder");
});
test("unexpected lid during distance hold interrupts but cannot win", () => {
  const { sim, advance } = distanceStage(); sim.command("distance", { cm: 10, valid: true }); advance(2500);
  sim.command("lid", { open: true }); advance(10000); assert.equal(sim.state.stage, "distance"); assert.equal(sim.state.distance.holdMs, 0);
  sim.command("lid", { open: false }); advance(3000); assert.equal(sim.state.stage, "unlock");
});
test("easy/normal/hard hint penalties and hard maximum one", () => {
  for (const [difficulty, penalty] of [["easy", 15], ["normal", 30], ["hard", 60]]) {
    const { sim } = setup(); sim.command("difficulty", { value: difficulty }); sim.command("rfid"); sim.command("hint"); sim.command("hint");
    assert.equal(sim.state.penaltySeconds, difficulty === "hard" ? penalty : penalty * 2);
    assert.equal(sim.state.hints, difficulty === "hard" ? 1 : 2);
    sim.command("difficulty", { value: "easy" }); assert.equal(sim.state.difficulty, difficulty);
  }
});
test("stage clues are cleared on advancement and not charged outside a puzzle", () => {
  const { sim } = setup(); sim.command("hint"); assert.equal(sim.state.hints, 0);
  sim.command("rfid"); sim.command("hint"); assert.ok(sim.state.hintText); sim.command("key", { value: "8" }); sim.command("key", { value: "#" }); assert.equal(sim.state.hintText, "");
});
test("manual unlock, skip, latch request, and output tests exclude records", () => {
  for (const [cmd, payload] of [["unlock", {}], ["lock", {}], ["stage", { value: "distance" }], ["test-oled", {}], ["test-rgb", {}], ["test-audio", {}]]) {
    const { sim } = setup(); sim.command("rfid"); sim.command(cmd, payload); assert.equal(sim.state.modified, true);
    assert.equal(eligible({ ...sim.state, demo: false, stage: "victory" }), false);
  }
  assert.equal(eligible({ stage: "victory", demo: false, modified: false }), true);
  assert.equal(eligible({ stage: "unlock", demo: false, modified: false }), false);
});
test("device faults block matching puzzle and invalidate distance hold", () => {
  const { sim } = setup(); sim.command("fault", { device: "RC522", active: true }); sim.command("rfid"); assert.equal(sim.state.stage, "idle");
  sim.command("fault", { device: "RC522", active: false }); sim.command("rfid");
  sim.command("fault", { device: "Keypad", active: true }); sim.command("key", { value: "8" }); assert.equal(sim.state.keypad, "");
  const t = distanceStage(); t.sim.command("distance", { cm: 10, valid: true }); t.advance(2000);
  t.sim.command("fault", { device: "VL53L0X", active: true }); assert.equal(t.sim.state.distance.holdMs, 0); t.advance(5000); assert.equal(t.sim.state.stage, "distance");
  t.sim.command("fault", { device: "VL53L0X", active: false }); t.advance(3000); assert.equal(t.sim.state.stage, "unlock");
  assert.equal(HARDWARE.length, 12);
});
test("lid switch fault blocks reset/lock and prevents invented lid confirmation", () => {
  const { sim } = setup(); sim.command("fault", { device: "Lid switch", active: true }); sim.command("lid", { open: true });
  assert.equal(sim.state.lidOpen, false); sim.command("reset"); assert.equal(sim.state.faults.includes("Lid switch"), true); sim.command("lock"); assert.equal(sim.state.modified, false);
});

test("named demo history survives reset, ranks time plus penalties, and excludes overrides", () => {
  const { sim, advance } = setup();
  function finish(playerName, delay, hint) {
    sim.command("rfid", { playerName }); binary(sim); wires(sim); angle(sim);
    advance(delay); if (hint) sim.command("hint");
    sim.command("distance", { cm: 10, valid: true }); advance(3000); sim.command("lid", { open: true });
  }
  finish("Ada", 500, true);
  assert.equal(sim.state.demoRuns[0].stageResults.length, 4);
  assert.equal(sim.state.demoRuns[0].stageResults[0].playerName, "Ada");
  sim.command("lid", { open: false }); sim.command("reset");
  assert.equal(sim.state.demoRuns.length, 1);
  finish("Lin", 1000, false);
  const ranked = rankedRuns(sim.state, "normal");
  assert.equal(ranked[0].playerName, "Lin"); assert.equal(score(ranked[0]), 4);
  assert.equal(score(ranked[1]), 33.5); assert.equal(sim.state.records.length, 0);
  sim.command("lid", { open: false }); sim.command("reset"); sim.command("rfid", { playerName: "Operator" });
  sim.command("unlock"); sim.command("lid", { open: true });
  assert.equal(sim.state.demoRuns.length, 3); assert.equal(rankedRuns(sim.state, "normal").length, 2);
  assert.equal(rankedRuns(sim.state, "hard").length, 0);
  assert.equal(rankedRuns({ demo: false, records: sim.state.demoRuns }, "normal").length, 0);
});

async function liveTests() {
  let clock = 0, posts = 0;
  const { sim } = setup();
  const snapshot = () => ({ ...JSON.parse(JSON.stringify(sim.state)), demo: false, schemaVersion: 1, bootId: "test-boot", sequence: 1, operator: { authenticated: true, csrfToken: "test-token" } });
  let data = snapshot();
  const live = new LiveAdapter(async (url, options) => {
    if (options?.method === "POST") { posts++; assert.equal(options.headers["X-CSRF-Token"], "test-token"); return { ok: true }; }
    return { ok: true, json: async () => data };
  }, () => clock);
  await live.poll(); assert.equal(live.ready, true); assert.equal(live.state.demo, false);
  await live.command("unlock"); assert.equal(posts, 1); assert.equal(live.state.stage, "idle"); assert.equal(live.state.latchCommand, "lock");
  await assert.rejects(live.command("stage"), /simulation-only/);
  data.operator = { authenticated: false }; data.sequence++; await live.poll(); await assert.rejects(live.command("unlock"), /authentication/);
  clock += 5000; assert.equal(live.stale, true); assert.equal(live.ready, false); await assert.rejects(live.command("reset"), /stale/);
  data.sequence++; await live.poll(); assert.equal(live.ready, true);
  await live.poll(); assert.equal(live.ready, false); assert.match(live.error, /Repeated/);
  data = { stage: "victory" }; await live.poll(); assert.match(live.error, /Invalid/); assert.equal(live.state.stage, "idle");
  data = snapshot(); data.bootId = "new-boot"; data.encoder.referenced = false; data.encoder.angle = 135;
  await live.poll(); assert.match(live.error, /Invalid sensor/);
  data = snapshot(); data.bootId = "new-boot"; await live.poll(); assert.equal(live.ready, true);
  data.records = [{ ...data, stage: "victory", demo: true, at: "2026-10-13" }]; data.sequence++; await live.poll(); assert.match(live.error, /leaderboard/);
  live.close(); assert.equal(live.ready, false);
  const disconnected = new LiveAdapter(async () => { throw new Error("Device offline"); });
  await disconnected.poll(); assert.equal(disconnected.state, null); assert.equal(disconnected.ready, false);
  console.log("PASS live adapter: auth, no optimistic state, stale/disconnect, schema, sequence, no demo fallback, records");
  console.log(`Verified ${passed} simulator cases and live-adapter integration checks.`);
}
liveTests().catch(error => { console.error(error); process.exitCode = 1; });
