// ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"use strict";
// Local visual preview only. No device credentials, ESP32 requests, or file mutations.
const http = require("node:http");
const fs = require("node:fs");
const path = require("node:path");
const startedAt = Date.now();
const htmlPath = path.join(__dirname, "..", "data", "index.html");
const session = { username: "Local preview", role: "viewer" };
const previewBar = `<style>
.local-preview-bar{position:sticky;top:0;z-index:300;background:#d1d6bb;color:#182c2c;padding:12px 18px;text-align:center;font:12px system-ui;line-height:1.5}
.local-preview-bar strong{margin-right:10px;letter-spacing:.6px;font-size:11px}
@media(min-width:761px){.sidebar{top:65px!important}}
.gate{top:44px!important}
</style><div class="local-preview-bar" role="status"><strong>LOCAL PREVIEW · SAMPLE DATA</strong>No ESP32 connected. Device commands and edits are disabled.</div>`;
function previewHTML() {
  return fs.readFileSync(htmlPath, "utf8")
    .replace("<body>", "<body>" + previewBar)
    .replace("<strong>LIVE RFID + RGB</strong>", "<strong>SAMPLE RFID + RGB</strong>")
    .replace("Real card scans and ring status from the ESP32. USB inspection, routing, power and sensors are not integrated.", "Example readings for visual preview only. No requests are sent to hardware.")
    .replace("Connect to the device Wi-Fi and open <strong>http://192.168.4.1</strong>.\n      Sign-in is verified by the ESP32. RFID and RGB status are live; USB and sensors are not integrated.", "This local preview opens automatically with a read-only sample session. Refresh to return to the dashboard.");
}
function createPreviewServer() {
  return http.createServer((req, res) => {
    res.setHeader("Cache-Control", "no-store");
    const route = new URL(req.url, "http://127.0.0.1").pathname;
    const json = (status, value) => { res.writeHead(status, { "Content-Type": "application/json; charset=utf-8" }); res.end(JSON.stringify(value)); };
    if (route.startsWith("/api/")) {
      if (req.method !== "GET") {
        if (["/api/login", "/api/logout"].includes(route) && req.method === "POST") {
          req.resume(); json(200, route === "/api/login" ? session : { ok: true }); return;
        }
        req.resume(); json(403, { error: "Read-only local preview: device commands and edits are disabled." }); return;
      }
      if (route === "/api/session") return json(200, session);
      if (route === "/api/cards") return json(200, { editable: false, revision: 1, cards: [{ uid: "AA BB CC DD", name: "Example badge", role: "Employee", enabled: true }] });
      if (route === "/api/state") {
        const uptimeMs = Date.now() - startedAt + 120000;
        return json(200, {
          bootId: "local-preview", uptimeMs, registryRevision: 1, demo: { blinkEnabled: false },
          reader: { ready: true, version: 0x92 },
          card: { sequence: 3, uid: "AA BB CC DD", name: "Example badge", role: "Employee", result: "employee_recognized", scannedAtMs: 120000, colour: "GREEN" },
          rgb: { colour: "GREEN", ledCount: 16 },
          usb: { state: "none", requestId: 0, switchInserted: false },
          log: [
            { id: 1, atMs: 118000, kind: "rfid", message: "11 22 33 44 | Example admin | Admin | admin_recognized" },
            { id: 2, atMs: 119000, kind: "rfid", message: "00 00 00 00 | Unrecognized sample | None | access_denied" },
            { id: 3, atMs: 120000, kind: "rfid", message: "AA BB CC DD | Example badge | Employee | employee_recognized" }
          ]
        });
      }
      return json(404, { error: "This endpoint is unavailable in the local preview." });
    }
    if (req.method === "GET" && ["/", "/index.html", "/data/index.html"].includes(route)) {
      res.writeHead(200, { "Content-Type": "text/html; charset=utf-8" }); res.end(previewHTML()); return;
    }
    res.writeHead(404); res.end("Not found");
  });
}
if (require.main === module) {
  const port = Number(process.env.DASHBOARD_PREVIEW_PORT || 8080);
  const server = createPreviewServer();
  server.on("error", error => { console.error(`Preview could not start: ${error.message}. Set DASHBOARD_PREVIEW_PORT to another port if needed.`); process.exitCode = 1; });
  server.listen(port, "127.0.0.1", () => console.log(`Local dashboard preview: http://127.0.0.1:${server.address().port}\nOpens automatically with sample data. No password needed. Press Ctrl+C to stop.`));
}
module.exports = { createPreviewServer };
