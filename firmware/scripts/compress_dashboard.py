# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"""Generate the compressed dashboard before PlatformIO builds LittleFS."""
import gzip
import base64
import hashlib
import re
from pathlib import Path

Import("env")


def compress_dashboard():
    data_dir = Path(env.subst("$PROJECT_DATA_DIR"))
    html = (data_dir / "index.html").read_bytes()
    compressed = gzip.compress(html, compresslevel=9, mtime=0)
    output = data_dir / "index.html.gz"
    if not output.exists() or output.read_bytes() != compressed:
        output.write_bytes(compressed)
    # HTML parsing normalizes CRLF to LF before CSP hashes are checked.
    text = html.decode("utf-8").replace("\r\n", "\n").replace("\r", "\n")
    scripts = re.findall(r"<script>([\s\S]*?)</script>", text)
    if not scripts:
        raise RuntimeError("Dashboard inline script missing; CSP cannot be generated")
    hashes = " ".join("'sha256-" + base64.b64encode(hashlib.sha256(script.encode("utf-8")).digest()).decode("ascii") + "'" for script in scripts)
    policy = "default-src 'self'; script-src " + hashes + "; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'"
    csp_path = data_dir / "dashboard.csp"
    if not csp_path.exists() or csp_path.read_text("utf-8") != policy:
        csp_path.write_text(policy, "utf-8")
    print(f"Dashboard: {len(html)} bytes -> {len(compressed)} bytes (gzip)")


# Generate before PlatformIO scans data/ and creates the filesystem builder.
# A pre-action attached before that builder exists can be replaced by it.
compress_dashboard()
