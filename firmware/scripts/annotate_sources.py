"""Add a consistent assistance notice to first-party source, preserving bytes otherwise."""
from pathlib import Path
import codecs
import re

ROOT = Path(__file__).resolve().parents[1]
NOTICE = "ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable."
EXTENSIONS = {".cpp", ".c", ".h", ".hpp", ".py", ".js", ".cjs", ".css", ".html", ".svg"}
DIRECTORIES = ("src", "include", "scripts", "test", "Test-Codes", "mechanical", "data")

def annotate(path, notice=NOTICE):
    raw = path.read_bytes()
    if notice.encode() in raw:
        return False
    bom = codecs.BOM_UTF8 if raw.startswith(codecs.BOM_UTF8) else b""
    body = raw[len(bom):]
    newline = b"\r\n" if b"\r\n" in body else b"\n"
    suffix = path.suffix.lower()
    if suffix in {".html", ".svg"}:
        comment = "<!-- " + notice + " -->"
    elif suffix == ".css":
        comment = "/* " + notice + " */"
    elif suffix in {".py", ".ini"}:
        comment = ("; " if suffix == ".ini" else "# ") + notice
    else:
        comment = "// " + notice
    offset = 0
    lines = body.splitlines(keepends=True)
    if lines and lines[0].startswith(b"#!"):
        offset = len(lines[0])
    if suffix == ".py":
        for line in lines[:2]:
            if re.search(rb"coding[:=]\s*[-\w.]+", line):
                offset = sum(len(x) for x in lines[:lines.index(line)+1])
    if body.startswith(b"<?xml"):
        offset = body.index(b"?>") + 2
        if body[offset:offset+len(newline)] == newline: offset += len(newline)
    if suffix == ".css" and body.startswith(b"@charset"):
        offset = body.index(b";") + 1
        if body[offset:offset+len(newline)] == newline: offset += len(newline)
    insert = comment.encode("utf-8") + newline
    # All original bytes, including existing copyrights and line endings, survive.
    updated = bom + body[:offset] + insert + body[offset:]
    assert updated[:len(bom)+offset] + updated[len(bom)+offset+len(insert):] == raw
    path.write_bytes(updated)
    return True

def main():
    files=[]
    for directory in DIRECTORIES:
        for path in (ROOT/directory).rglob("*"):
            if not path.is_file() or path.suffix.lower() not in EXTENSIONS: continue
            if any(part in {"__pycache__", "node_modules", "research"} for part in path.relative_to(ROOT).parts): continue
            if path.name == "secrets.h": continue
            files.append(path)
    files.append(ROOT/"platformio.ini")
    changed=sum(annotate(path) for path in sorted(set(files)))
    for name in ("pwm_audio.c", "pwm_audio.h"):
        changed += annotate(ROOT/"lib/esp_pwm_audio/src"/name,
                            "ZeroTrustUSB local adaptations: developed with ChatGPT assistance. Upstream Espressif copyright and Apache-2.0 license are preserved.")
    print(f"Added ChatGPT-assistance notices to {changed} source/configuration files.")

if __name__ == "__main__": main()
