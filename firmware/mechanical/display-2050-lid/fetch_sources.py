import urllib.request,json,pathlib,importlib.util
root=pathlib.Path('mechanical/display-2050-lid');root.mkdir(exist_ok=True)
req=urllib.request.Request('https://api.github.com/repos/adafruit/Adafruit_CAD_Parts/git/trees/main?recursive=1',headers={'User-Agent':'ZeroTrustUSB-mechanical-research'})
data=json.load(urllib.request.urlopen(req,timeout=45));(root/'manufacturer-cad-tree.json').write_text(json.dumps(data))
print('Matching manufacturer CAD:',[t['path'] for t in data['tree'] if any(k in t['path'].lower() for k in ['2050','3.5','hx8357'])])
url='https://cdn-learn.adafruit.com/downloads/pdf/adafruit-3-5-color-320x480-tft-touchscreen-breakout.pdf'
with urllib.request.urlopen(url,timeout=60) as r:(root/'Adafruit_3.5_TFT_User_Guide.pdf').write_bytes(r.read())
print('Guide downloaded');print('PDF libraries',{n:bool(importlib.util.find_spec(n)) for n in ['pypdf','fitz','pdfplumber']})
