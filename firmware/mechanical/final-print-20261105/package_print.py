"""Rigid print orientation and explicit binary STL manifold/scale checks."""
from pathlib import Path
import struct,json,math,collections,hashlib,zipfile
P=Path(__file__).resolve().parent
def process(source,out,kind):
 raw=(P/source).read_bytes();n=struct.unpack_from('<I',raw,80)[0]
 if len(raw)!=84+50*n:raise ValueError('Not a valid binary STL')
 tris=[];data=bytearray(b'ZeroTrustUSB oriented millimetre mesh; base+lid only'.ljust(80,b' ')+struct.pack('<I',n));edges=collections.Counter();directed=collections.Counter();vol=0
 def transform(p):
  x,y,z=p
  return (y,150-x,z) if kind=='base' else (y,x,76-z)
 def normal(p):
  x,y,z=p
  return (y,-x,z) if kind=='base' else (y,x,-z)
 for i in range(n):
  rec=struct.unpack_from('<12fH',raw,84+i*50);vs=[transform(rec[j:j+3]) for j in [3,6,9]];tris+=vs
  data.extend(struct.pack('<12fH',*(normal(rec[:3])+tuple(x for p in vs for x in p)),rec[-1]))
  vs=[tuple(round(v,6) for v in p) for p in vs]
  for a,b in zip(vs,vs[1:]+vs[:1]):edges[tuple(sorted((a,b)))]+=1;directed[(a,b)]+=1
  a,b,c=vs;vol+=(a[0]*(b[1]*c[2]-b[2]*c[1])+a[1]*(b[2]*c[0]-b[0]*c[2])+a[2]*(b[0]*c[1]-b[1]*c[0]))/6
 lo=[min(p[k] for p in tris) for k in range(3)];hi=[max(p[k] for p in tris) for k in range(3)];dims=[b-a for a,b in zip(lo,hi)]
 nonmanifold=sum(c!=2 for c in edges.values());bad_winding=sum(directed[(a,b)]!=directed[(b,a)] for a,b in edges)
 report={'file':out,'units':'mm (STL has no intrinsic units; checked against CAD bounds)','triangles':n,'bounds_mm':[lo,hi],'dimensions_mm':dims,'signed_mesh_volume_mm3':vol,'nonmanifold_edges':nonmanifold,'inconsistent_winding_edges':bad_winding,'watertight_edge_manifold':nonmanifold==0 and bad_winding==0,'strict_machine_fit':all(d<m for d,m in zip(dims,[127,215.9,203.2])),'orientation':'floor down; 150mm along bed Y' if kind=='base' else 'outside face down; 150mm along bed Y','mesh_vertices_read_at_precision_mm':1e-6}
 (P/out).write_bytes(data);report['sha256']=hashlib.sha256(data).hexdigest();return report

if __name__=='__main__':
 out=[process('Base_native_mm.stl','PRINT_Base_mm.stl','base'),process('Lid_native_mm.stl','PRINT_Lid_mm.stl','lid')]
 cad=json.loads((P/'final-delivery.json').read_text())
 for a,b in zip(out,cad['parts']):a['CAD_volume_mm3']=b['volume_mm3'];a['mesh_volume_error_percent']=abs(abs(a['signed_mesh_volume_mm3'])-b['volume_mm3'])/b['volume_mm3']*100
 (P/'mesh-verification.json').write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
