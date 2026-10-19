# Dashboard analytics and Excel exports

Open the main dashboard and use **Download Excel** near the page title. The file is a genuine `.xlsx` workbook generated entirely in the browser, with five sheets:

- Overview: source, connection freshness, boot ID, device uptime, scan counter, outcome counts, and scope notes.
- RFID attempts: available RFID event IDs, uptime timestamps, UID, name, role, recognition outcome, and original message.
- Activity log: the available device log across all event types.
- Registered cards: the registry currently loaded in the dashboard.
- Device decisions: available device decisions, currently an empty header-only sheet because this firmware does not supply integrated USB decision history.

Exports contain the current available snapshot, not lifetime history. Event times are elapsed seconds since controller boot. The export-generation and last-received times use UTC. Disconnected/stale exports retain their freshness status in Overview. The file contains no Wi-Fi or dashboard passwords. Names and messages are encoded as text cells, including strings that start with formula characters.

**Access analytics** in the sidebar opens a bar chart of admin recognition, employee recognition, card denial, and unclassified RFID events. These are RFID outcomes, distinct from USB approvals. Counts are recomputed from the available snapshot rather than accumulated per poll, and duplicate event IDs are counted once. Unrecognized event formats stay unclassified. Resetting the last displayed card does not erase retained log events.

The firmware's event buffer holds up to 32 events across all kinds. Older attempts may be absent. The separate device scan counter covers the current controller boot and can exceed the chart total. Longer history and hourly trends would require persistent event storage or a backend; the chart does not invent missing attempts.

For a password-free visual preview, run `node scripts/preview-dashboard.cjs` and open `http://127.0.0.1:8080/`. The preview uses labeled sample data and disables device commands and registry editing; exporting that sample snapshot is allowed. Refresh after editing the HTML. Restart the preview process after editing its sample API data.

Validation: `node test/dashboard-login.cjs` and `node test/dashboard-browser.cjs` check existing interactions, classified/unclassified attempt counts, duplicate filtering, OOXML/ZIP structure and checksums, text-cell safety, the Excel download, scroll navigation, and desktop/mobile overflow. Browser validation uses a mock API and locally installed Chrome. The generated test workbook is saved in `.pio/dashboard-export.xlsx`.
