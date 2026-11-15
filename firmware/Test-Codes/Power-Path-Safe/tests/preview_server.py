"""Local-only dashboard screenshot fixture. Never packaged into firmware."""
import json
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler
from pathlib import Path

assets=Path(__file__).resolve().parents[1]/'speaker-data'
class Handler(SimpleHTTPRequestHandler):
    def __init__(self,*args,**kwargs): super().__init__(*args,directory=str(assets),**kwargs)
    def do_GET(self):
        if self.path.startswith('/api/state'):
            now=60000
            value=dict(uptime=now,admin=False,state='ADMIN APPROVAL REQUIRED',reason='PREVIEW FIXTURE: waiting for an admin decision. No hardware is connected to this preview.',route='PORT1 / MAX',inserted=True,switchRaw=0,stable=True,session=4,request=4,approved=False,tamper=False,voltage=4.96,current=38.5,inaAt=now,lux=42.5,luxAt=now,threshold=150,en=1,oe=0,flt=1,st=1,vin='VIN1 / external requested',max='Host initialized',rfid='TEST FIXTURE UID',rfidAt=50000,rfidDecision='Employee identified',rgb='WAITING FOR ADMIN / YELLOW',tft='Preview only',speaker='Idle',volume=25,usb=dict(available=True,configured=True,manufacturer='PREVIEW FIXTURE',product='Example inspected USB',vid='TEST',pid='TEST',**{'class':'0x08 / Mass Storage'},capacity=8.0),history=[[t,4.95+(t//1000%4)*.008,36+(t//1000%6)] for t in range(1000,61000,1000)],lightHistory=[[t,40+(t//1000%5)] for t in range(1000,61000,1000)],events=[dict(t=2000,text='PREVIEW FIXTURE: inserted'),dict(t=50000,text='RFID employee identified (fixture)'),dict(t=55000,text='Approval: awaiting admin (fixture)')],rules=[],cards=[])
            payload=json.dumps(value).encode();self.send_response(200);self.send_header('Content-Type','application/json');self.end_headers();self.wfile.write(payload)
        elif self.path=='/' or self.path in ('/admin','/employee','/devices','/settings'):
            payload=(assets/'dashboard.html').read_text(encoding='utf-8').replace('<body>','<body><div style="position:fixed;bottom:0;right:0;z-index:99;background:#ffe6a2;padding:8px 14px;color:#463300;font:12px sans-serif">LOCAL PREVIEW · SYNTHETIC TEST FIXTURE · NO HARDWARE RESULT</div>').encode()
            self.send_response(200);self.send_header('Content-Type','text/html; charset=utf-8');self.end_headers();self.wfile.write(payload)
        else: super().do_GET()
if __name__=='__main__':ThreadingHTTPServer(('127.0.0.1',8765),Handler).serve_forever()
