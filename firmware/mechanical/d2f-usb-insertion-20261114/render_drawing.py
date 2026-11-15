import sys,struct,zlib
from pathlib import Path
P=Path(__file__).resolve().parent
sys.path.insert(0,str(P/'pdf-reader'))
import pypdfium2
b=pypdfium2.PdfDocument(str(P/'Omron_D2F_manufacturer.pdf'))[3].render(scale=2)
raw=bytes(b.buffer);rows=[]
for y in range(b.height):
 r=raw[y*b.stride:y*b.stride+b.width*3];out=bytearray(len(r));out[0::3]=r[2::3];out[1::3]=r[1::3];out[2::3]=r[0::3];rows.append(b'\x00'+out)
def chunk(t,d):return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
(P/'drawing.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',b.width,b.height,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(rows)))+chunk(b'IEND',b''))
