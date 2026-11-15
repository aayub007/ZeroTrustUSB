import sys,os,json,math
HERE=os.path.dirname(__file__)
sys.path.insert(0,os.path.dirname(HERE)+'/d2f-usb-insertion-20261114')
from add_d2f import B as ParentB,adsk,health,lidpart
import verify_veml as prior
import validate_integral as vi
class B(ParentB):
 def report(self,n,v):
  with open(HERE+'/'+n,'w') as f:json.dump(v,f,indent=2)

def views():
 b=B();vp=b.app.activeViewport;vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 def view(file,eye,target,ext):
  c=vp.camera;c.isSmoothTransition=False;c.isPerspective=False;c.eye=adsk.core.Point3D.create(*eye);c.target=adsk.core.Point3D.create(*target);c.upVector=adsk.core.Vector3D.create(0,0,1);c.isFitView=False;c.viewExtents=ext;vp.camera=c;vp.refresh();adsk.doEvents();vp.saveAsImageFile(HERE+'/'+file,1600,1200)
 for o,v in vis:o.isLightBulbOn=o.component.name=='Enclosure_Base'
 view('Click_Holder_Only_Before.png',(12,-3,11),(2.2,4.6,5.4),11)
 for o,v in vis:o.isLightBulbOn=o.component.name=='Enclosure_Base' or o.component.name.startswith(('MFR_MIKROE_4999','HARDWARE_Click_Nylon'))
 view('Click_With_Source_Board_Before.png',(12,-3,11),(2.2,4.6,5.4),11)
 for o,v in vis:o.isLightBulbOn=v
 print('Saved holder-only and manufacturer-board views; visibility restored')

def axes(body,radius):
 out=[]
 for f in body.faces:
  g=f.geometry
  if g.objectType!='adsk::core::Cylinder' or abs(g.radius*10-radius)>1e-4:continue
  v=g.axis;pt=[getattr(g.origin,k)*10 for k in 'xyz'];u=[getattr(v,k) for k in 'xyz']
  if not any(math.dist(pt,q[0])<1e-4 and abs(sum(a*z for a,z in zip(u,q[1])))>.999 for q in out):out.append((pt,u))
 return out

def hole_audit():
 b=B();ps=prior.items(b);supports={n:q for n,bn,q in ps if n in ['Enclosure_Base','Removable_Lid']}
 cases=[('PCB_Reference_',2.54,1.25,'Enclosure_Base'),('Adafruit2050_Display',1.27,1.05,'Removable_Lid'),('MFR_Adafruit_5858',1.27,.8,'Enclosure_Base'),('Adafruit5871',1.27,.8,'Enclosure_Base'),('MFR_Adafruit_904',1.27,.8,'Enclosure_Base'),('MFR_Pololu',1.0922,.8,'Enclosure_Base'),('Adafruit4162',1.25,.8,'Removable_Lid')]
 rows=[]
 for prefix,source_r,pilot_r,parent in cases:
  sources=[(n,bn,q) for n,bn,q in ps if n.startswith(prefix)];targets=axes(supports[parent],pilot_r);holes=[]
  for n,bn,q in sources:
   for point,u in axes(q,source_r):
    candidates=[]
    for target,vu in targets:
     if abs(sum(a*z for a,z in zip(u,vu)))<.999:continue
     delta=[a-z for a,z in zip(point,target)];along=sum(a*z for a,z in zip(delta,u));dist=math.sqrt(max(0,sum(a*a for a in delta)-along*along));candidates.append((dist,target))
    nearest=min(candidates,default=(None,None),key=lambda r:r[0] if r[0] is not None else 1e9)
    if not any(math.dist(point,h['source_axis_point_mm'])<1e-4 for h in holes):holes.append({'source_body':bn,'source_axis_point_mm':point,'source_diameter_mm':2*source_r,'pilot_diameter_mm':2*pilot_r,'axis_offset_mm':nearest[0],'closest_support_axis_mm':nearest[1]})
  rows.append({'prefix':prefix,'source_bodies_found':len(sources),'source_cylinders':holes})
 b.report('hole-axis-audit.json',{'source_geometry_alignment_only_not_printed_fit_certification':True,'rows':rows,'health':health(b.d)})
 print(json.dumps([{'prefix':r['prefix'],'bodies':r['source_bodies_found'],'holes':len(r['source_cylinders']),'offsets':[h['axis_offset_mm'] for h in r['source_cylinders']]} for r in rows]))
