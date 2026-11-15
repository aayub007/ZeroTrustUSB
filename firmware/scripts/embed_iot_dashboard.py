# Embed the product page into this environment only; no LittleFS replacement.
from pathlib import Path
import gzip, hashlib, base64, re
Import("env")
p=Path(env.subst("$PROJECT_DIR")) / "dashboard" / "index.html"
html=p.read_text(encoding='utf-8-sig').replace('<link rel="stylesheet" href="styles.css">','<style>'+p.with_name('styles.css').read_text(encoding='utf-8')+'</style>').replace('<script src="app.js"></script>','<script>'+p.with_name('app.js').read_text(encoding='utf-8')+'</script>')
raw=html.encode('utf-8')
text=raw.decode('utf-8').replace('\r\n','\n').replace('\r','\n')
hashes=' '.join("'sha256-"+base64.b64encode(hashlib.sha256(s.encode()).digest()).decode()+"'" for s in re.findall(r'<script>([\s\S]*?)</script>',text))
policy="default-src 'self'; script-src "+hashes+"; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'"
blob=gzip.compress(raw,mtime=0)
folder=Path(env.subst('$BUILD_DIR'))/'iot-generated'
folder.mkdir(parents=True,exist_ok=True)
header='#pragma once\nstatic const unsigned char IOT_PAGE[] PROGMEM={'+','.join(str(b) for b in blob)+'};\nstatic const char IOT_CSP[] PROGMEM=R"CSP('+policy+')CSP";\n'
output=folder/'iot_page.h'
if not output.exists() or output.read_text()!=header: output.write_text(header)
env.Append(CPPPATH=[str(folder)])
print('IoT dashboard embedded:',len(raw),'bytes;',len(blob),'gzip bytes. Existing LittleFS untouched.')
