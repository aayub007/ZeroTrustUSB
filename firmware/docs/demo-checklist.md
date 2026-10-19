# Dashboard setup and checks

The dashboard uses graphite surfaces, ivory typography, and inline SVG icons.
Sidebar search filters navigation; the selected section follows scrolling and anchor clicks.
RFID recognition, RGB state, insertion-switch status, and the card registry come from firmware.
USB inspection, routing, power sensors, and integrated device-decision history remain unavailable.
Excel exports and attempt charts use the available snapshot, not lifetime records.

Configure `AP_SSID`, `AP_PASSWORD`, `DASHBOARD_USERNAME`, and
`DASHBOARD_PASSWORD` in `include/secrets.h` (excluded from Git). For a new checkout,
copy `include/secrets.example.h` to `include/secrets.h` and set your credentials.
Credentials are not embedded in the HTML. The API returns the signed-in username
and role, and never returns the password.

Upload both the firmware and filesystem using PlatformIO's **Upload** and
**Upload Filesystem Image** targets. After the board restarts, connect to its
Wi-Fi and open `http://192.168.4.1`. Local files and Live Server cannot verify
credentials because they do not have the firmware login API.

Authentication uses `POST /api/login` with form fields `username` and `password`,
`GET /api/session`, and `POST /api/logout`. The ESP32 issues a random HttpOnly,
SameSite=Strict cookie. Sessions expire after eight hours or a device restart;
up to four sessions are stored in RAM. Five failed attempts cause a 30-second
cooldown. The device serves HTTP on its local Wi-Fi; credentials travel over
that connection, without HTTPS.

Telemetry at `/api/state` and the card registry require an authenticated administrator.
Browser POST requests additionally send `X-ZeroTrustUSB-Request: dashboard`; the firmware
requires this header as well as checking Origin and Fetch Metadata. External API scripts
must send the header and a valid session cookie. Unauthorized requests never grant access.

Checks:

- `node test/dashboard-login.cjs`: login errors, restoration, logout, offline
  and local-preview messaging, and rejection of the old browser-stored role.
- `node test/dashboard-browser.cjs`: actual Chrome rendering and sign-in against
  a mock API, with desktop/mobile screenshots in `.pio/`. Requires Node 22 and
  Chrome at its standard Windows installation path.
- `pio run`: compile the ESP32 firmware.

Filesystem builds automatically generate `data/index.html.gz` and `data/dashboard.csp` from the HTML.
The firmware serves this compressed version when the browser accepts gzip,
and otherwise serves the original HTML. The generated CSP allows only the exact inline
script hash and blocks third-party scripts, framing, base URL injection, and object embeds.
Inline styles remain allowed for the existing UI. Generated files are excluded from Git.
Upload the firmware and matching filesystem together; the updated server refuses to serve
a dashboard image missing its CSP file. Editing HTML requires rebuilding its generated assets.
`http://192.168.4.1/health` provides a lightweight connection and filesystem check.

For real-device browser checks, connect the PC to the ESP32 Wi-Fi and run
`$env:LIVE_ESP32='1'; node test/dashboard-browser.cjs` in PowerShell, then remove
the variable with `Remove-Item Env:LIVE_ESP32`. This reads credentials locally
from `include/secrets.h` without printing them. The default mode uses a mock API.

On the device, verify a wrong password shows an error, a correct password opens
the dashboard, refresh preserves the session, and sign-out returns to the gate.

See [deployment-readiness.md](deployment-readiness.md) for the security review, remaining
limitations, and the checks needed before a classroom demonstration or production deployment.
