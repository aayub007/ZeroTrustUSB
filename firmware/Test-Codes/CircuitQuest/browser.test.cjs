// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"use strict";
// Local Chrome smoke test with Node built-ins only. Never connects to an ESP32.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const os = require("node:os");
const http = require("node:http");
const { spawn } = require("node:child_process");
const root = __dirname;
const chrome = process.env.CHROME_PATH || "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe";
const screenshots = fs.mkdtempSync(path.join(os.tmpdir(), "circuitquest-screens-"));
const profile = fs.mkdtempSync(path.join(os.tmpdir(), "circuitquest-chrome-"));
const errors = [];
const server = http.createServer((req, res) => {
  const filename = { "/": "index.html", "/index.html": "index.html", "/styles.css": "styles.css", "/game-theme.css": "game-theme.css", "/arena.css": "arena.css", "/circuit-flow.css": "circuit-flow.css", "/app.js": "app.js" }[req.url];
  if (!filename) { res.writeHead(404); res.end("No API implemented in this preview."); return; }
  res.setHeader("Content-Type", filename.endsWith("css") ? "text/css" : filename.endsWith("js") ? "application/javascript" : "text/html; charset=utf-8");
  res.end(fs.readFileSync(path.join(root, filename)));
});
let browser, socket;
(async () => {
  await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));
  const url = `http://127.0.0.1:${server.address().port}/`;
  assert.equal((await fetch(url)).status, 200);
  browser = spawn(chrome, ["--headless=new", "--disable-gpu", "--no-first-run", "--no-default-browser-check", "--remote-debugging-port=0", `--user-data-dir=${profile}`, "about:blank"], { windowsHide: true });
  const endpoint = await new Promise((resolve, reject) => {
    let output = "";
    const timeout = setTimeout(() => reject(new Error("Chrome startup timed out")), 20000);
    browser.on("error", error => { clearTimeout(timeout); reject(error); });
    browser.stderr.on("data", chunk => {
      if (process.env.QA_DEBUG) process.stderr.write(chunk);
      output += chunk;
      const match = output.match(/DevTools listening on (ws:\/\/[^\s]+)/);
      if (match) { clearTimeout(timeout); resolve(match[1]); }
    });
  });
  const tabs = await (await fetch(endpoint.replace("ws:", "http:").replace(/\/devtools\/browser\/.*/, "/json/list"))).json();
  socket = new WebSocket(tabs.find(tab => tab.type === "page").webSocketDebuggerUrl);
  await new Promise(resolve => socket.addEventListener("open", resolve, { once: true }));
  let nextId = 0;
  const pending = new Map();
  socket.addEventListener("message", event => {
    if (process.env.QA_DEBUG) console.log("CDP", String(event.data).slice(0, 500));
    const message = JSON.parse(event.data);
    if (message.method === "Runtime.exceptionThrown") errors.push(message.params.exceptionDetails);
    const entry = pending.get(message.id);
    if (entry) { clearTimeout(entry.timeout); pending.delete(message.id); message.error ? entry.reject(message.error) : entry.resolve(message.result); }
  });
  const cdp = (method, params = {}) => new Promise((resolve, reject) => {
    const id = ++nextId;
    const timeout = setTimeout(() => { pending.delete(id); reject(new Error(`CDP timeout: ${method}`)); }, 15000);
    pending.set(id, { resolve, reject, timeout }); socket.send(JSON.stringify({ id, method, params }));
  });
  const evaluate = async expression => {
    const result = await cdp("Runtime.evaluate", { expression, returnByValue: true, awaitPromise: true });
    if (result.exceptionDetails) throw new Error(JSON.stringify(result.exceptionDetails));
    return result.result.value;
  };
  const until = async expression => {
    for (let i = 0; i < 80; i++) { if (await evaluate(expression)) return; await new Promise(resolve => setTimeout(resolve, 100)); }
    throw new Error(`Condition timed out: ${expression}`);
  };
  const click = selector => evaluate(`document.querySelector(${JSON.stringify(selector)}).click()`);
  const set = (selector, value) => evaluate(`{const e=document.querySelector(${JSON.stringify(selector)});e.value=${JSON.stringify(value)};e.dispatchEvent(new Event('change',{bubbles:true}));}`);
  const screenshot = async name => {
    // Allow stage-entry animations to finish before judging contrast or layout.
    await new Promise(resolve => setTimeout(resolve, 650));
    fs.writeFileSync(path.join(screenshots, `${name}.png`), Buffer.from((await cdp("Page.captureScreenshot", { captureBeyondViewport: true })).data, "base64"));
  };
  const noOverflow = async () => assert.equal(await evaluate("document.documentElement.scrollWidth <= innerWidth"), true, "Page must fit the viewport");
  await cdp("Runtime.enable"); await cdp("Page.enable");
  await cdp("Emulation.setDeviceMetricsOverride", { width: 1440, height: 1120, deviceScaleFactor: 1, mobile: false });
  await cdp("Page.navigate", { url });
  await until("document.readyState === 'complete' && document.getElementById('device-details').textContent.includes('Simulated')");
  assert.match(await evaluate("document.getElementById('connection').textContent"), /SIMULATION/);
  assert.equal(await evaluate("document.querySelectorAll('.game-hud article').length"),4);
  assert.equal(await evaluate("getComputedStyle(document.querySelector('.circuit-signals use')).animationName"),'circuit-current');
  assert.equal(await evaluate("getComputedStyle(document.querySelector('.circuit-background')).pointerEvents"),'none');
  assert.equal(await evaluate("document.getElementById('hud-leader').textContent"),'Unclaimed');
  assert.equal(await evaluate("document.querySelectorAll('#player-view [data-key], #player-view [data-wire], #player-view [data-rotate], #player-view [data-distance]').length"), 0, 'Dashboard must not contain playable puzzle controls');
  assert.equal(await evaluate("document.querySelector('#dashboard-telemetry #sensor-details') !== null"), true);
  assert.equal(await evaluate("document.querySelector('#operator-view #simulation-tray') !== null"), true);
  assert.equal(await evaluate("document.querySelectorAll('#mission-route li').length"), 7);
  assert.equal(await evaluate("document.getElementById('instrument-angle-note').textContent"), 'Unreferenced');
  await noOverflow(); await screenshot('desktop-dashboard');
  await click('#operator-tab');
  await set('#demo-difficulty', 'hard');
  await click('#sim-rfid');
  await set('#sim-keypad', '7'); await click('#sim-submit-keypad');
  assert.match(await evaluate("document.getElementById('feedback').textContent"), /does not fit/);
  await click('#player-tab'); await click('#hint-button');
  assert.equal(await evaluate("document.getElementById('penalty').textContent"), '+60s');
  assert.equal(await evaluate("document.getElementById('hint-button').disabled"), true);
  await click('#operator-tab'); await set('#sim-keypad', '8'); await click('#sim-submit-keypad');
  await until("document.getElementById('stage-label').textContent.includes('WIRES')");
  await click('[data-command="check-wires"]');
  assert.match(await evaluate("document.getElementById('feedback').textContent"), /incomplete/);
  for (const [i, value] of [3, 1, 4, 2].entries()) await set('[data-sim-wire="' + i + '"]', String(value));
  await click('[data-command="check-wires"]');
  await until("document.getElementById('stage-label').textContent.includes('ENCODER')");
  assert.equal(await evaluate("document.querySelectorAll('#mission-route .done').length"), 3);
  assert.equal(await evaluate("document.getElementById('mechanism-toast').hidden"), false);
  await click('[data-rotate="1"]');
  assert.match(await evaluate("document.getElementById('encoder-status').textContent"), /UNREFERENCED/);
  await click('[data-command="reference"]'); await set('#sim-counts', '5'); await click('#sim-rotate');
  await click('#player-tab'); await screenshot('desktop-encoder-monitor');
  await cdp('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true });
  await noOverflow(); await screenshot('mobile-dashboard');
  await click('#operator-tab'); await set('#sim-counts', '4'); await click('#sim-rotate');
  await until("document.getElementById('stage-label').textContent.includes('DISTANCE')");
  await set('#sim-distance', '10'); await click('#sim-set-distance');
  await until("Number(document.getElementById('hold-track').getAttribute('aria-valuenow')) >= .5");
  await click('[data-command="tamper"]');
  assert.equal(await evaluate("document.body.classList.contains('alert-state')"), true);
  assert.equal(await evaluate("document.getElementById('hold-time').textContent"), '0.0 / 3.0s');
  await click('[data-command="settle"]');
  await until("document.getElementById('stage-label').textContent.includes('ALL MECHANISMS')");
  const frozenTime = await evaluate("document.getElementById('timer').textContent");
  assert.equal(await evaluate("document.getElementById('vault-frame').classList.contains('open')"), false);
  await click('[data-lid="open"]');
  await until("document.getElementById('stage-label').textContent.includes('MISSION COMPLETE')");
  assert.equal(await evaluate("document.getElementById('timer').textContent"), frozenTime);
  assert.equal(await evaluate("document.getElementById('vault-frame').classList.contains('open')"), true);
  assert.match(await evaluate("document.getElementById('puzzle-content').textContent"), /Excluded/);
  assert.equal(await evaluate("document.getElementById('hud-leader').textContent"),'Player 01');
  assert.equal(await evaluate("document.querySelectorAll('#run-milestones li').length"),4);
  await set('#leaderboard-filter','hard');
  assert.match(await evaluate("document.getElementById('leaderboard').textContent"),/Player 01/);
  assert.equal(await evaluate("document.getElementById('record-scope').textContent"),'DEMO RESULTS · THIS TAB ONLY');
  await set('#leaderboard-filter','normal');
  await click('#player-tab'); await noOverflow();
  assert.match(await evaluate("document.getElementById('sensor-details').textContent"), /Open/);
  assert.equal(await evaluate("document.querySelector('#dashboard-telemetry [data-command=reset]').disabled"), true);
  assert.match(await evaluate("document.getElementById('leaderboard').textContent"), /No eligible/);
  await click('#operator-tab'); await click('[data-lid="closed"]'); await click('#player-tab');
  await click('#dashboard-telemetry [data-command="reset"]');
  await click('#operator-tab'); await set('#mode-select', 'live');
  await until("document.getElementById('connection').textContent.includes('DISCONNECTED')");
  assert.match(await evaluate("document.getElementById('device-details').textContent"), /No data received/);
  await click('#player-tab');
  assert.match(await evaluate("document.getElementById('puzzle-content').textContent"), /Waiting for the vault/);
  assert.equal(await evaluate("document.getElementById('simulation-tray').hidden"), true);
  assert.equal(await evaluate("document.getElementById('timer').textContent"), '—');
  assert.equal(await evaluate("document.getElementById('instrument-lid').textContent"), 'Unknown');
  assert.equal(await evaluate("document.querySelectorAll('#mission-route .done').length"), 0);
  await click('#operator-tab'); await set('#mode-select', 'demo'); await click('#player-tab');
  await cdp('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-reduced-motion', value: 'reduce' }] });
  assert.equal(await evaluate("getComputedStyle(document.querySelector('.vault-art')).animationName"), 'none');
  assert.equal(await evaluate("getComputedStyle(document.querySelector('.circuit-signals use')).animationName"),'none');
  await cdp('Emulation.setDeviceMetricsOverride', { width: 320, height: 700, deviceScaleFactor: 1, mobile: true });
  await noOverflow();
  assert.equal(errors.length, 0, JSON.stringify(errors));
  console.log("PASS dashboard: read-only session monitor, main-screen telemetry, isolated simulation tools, simulated hardware sequence, failures, hard hints, encoder reference, hold interruption, lid interlocks, live disconnect, reduced motion, 1440/390/320px layouts.");
  console.log(`Screenshots: ${screenshots}`);
})().catch(error => { console.error(error); process.exitCode = 1; }).finally(async () => {
  socket?.close();
  if (browser && browser.exitCode === null) {
    const exited = new Promise(resolve => browser.once("exit", resolve));
    browser.kill(); await Promise.race([exited, new Promise(resolve => setTimeout(resolve, 2000))]);
  }
  await new Promise(resolve => server.close(resolve));
  // Only remove the exact temporary profile created by this test, inside the OS temp directory.
  const absolute = path.resolve(profile), tmp = path.resolve(os.tmpdir()) + path.sep;
  if (absolute.startsWith(tmp) && path.basename(absolute).startsWith("circuitquest-chrome-")) {
    try { fs.rmSync(absolute, { recursive: true, force: true, maxRetries: 3, retryDelay: 100 }); } catch { /* Chrome may retain a short-lived file lock. */ }
  }
});
