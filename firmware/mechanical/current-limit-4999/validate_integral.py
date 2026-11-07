"""Targeted exact interference tests, using normalized closed lid copies."""
from build_integral import *

LID_NAMES=['Removable_Lid','Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP','Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified']
def lidpart(n):return n in LID_NAMES or n.startswith(('Display2050_M2p5x6_Screw_','NeoPixel1643_M2','HARDWARE_RGB1643'))
def overlap(a,b):
 aa=a.boundingBox;bb=b.boundingBox
 return all(getattr(aa.maxPoint,k)-getattr(bb.minPoint,k)>1e-6 and getattr(bb.maxPoint,k)-getattr(aa.minPoint,k)>1e-6 for k in 'xyz')
def physical(b):
 mgr=adsk.fusion.TemporaryBRepManager.get();lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');inv=lid.transform2.copy();inv.invert()
 out=[]
 # Top-level component native bodies plus recursively visible children.
 def walk(o,top):
  if not o.isLightBulbOn:return
  for q in o.bRepBodies:
   if not q.isLightBulbOn:continue
   temp=mgr.copy(q)
   if lidpart(top):mgr.transform(temp,inv)
   out.append((top,q.name,temp))
  for child in o.childOccurrences:walk(child,top)
 for o in b.root.occurrences:walk(o,o.component.name)
 return out
def intersect(mgr,a,b):
 if not overlap(a,b):return 0
 temp=mgr.copy(a)
 if not mgr.booleanOperation(temp,b,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Boolean failed')
 return temp.volume if temp.isSolid else 0
def check(stage):
 activate();b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get();items=physical(b);hits=[];tested=0
 if stage=='click':
  first=[q for q in items if q[0]==MODEL]
  other=[q for q in items if q[0]!=MODEL and not q[0].startswith('HARDWARE_Click')]
  # Crop the unchanged base outside the board's entire withdrawal corridor.
  # This preserves all potentially intersecting base material and avoids
  # repeating booleans against remote enclosure details 67 times.
  x0,x1=3.6,22.8;y0,y1=11.2,68.3;z0,z1=23.4,49.9
  obb=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create((x0+x1)/20,(y0+y1)/20,(z0+z1)/20),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),(x1-x0)/10,(y1-y0)/10,(z1-z0)/10)
  clip=mgr.createBox(obb)
  for i,(n,body,q) in enumerate(other):
   if n=='Enclosure_Base':
    q=mgr.copy(q)
    if not mgr.booleanOperation(q,clip,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Base crop failed')
    other[i]=(n,body,q)
 elif stage=='base':
  first=[q for q in items if q[0]=='Enclosure_Base']
  other=[q for q in items if q[0]!='Enclosure_Base' and not q[0].startswith(('HARDWARE_Click_M2p5x8_Screw','5871_Board_M2','USB5858_Board_M2','PAM8302_M2x6','Entry_USB_Strap_M2p5'))]
 elif stage=='washers':
  first=[q for q in items if q[0].startswith(('HARDWARE_RGB','HARDWARE_EntryUSB'))]
  other=[q for q in items if q not in first]
 elif stage=='speaker':
  first=[q for q in items if q[0]=='Enclosure_Base']
  other=[q for q in items if q[0].startswith(('SPEAKER_DWEII','Speaker_Red_Lead','Speaker_Black_Lead'))]
 else:raise RuntimeError('Unknown test stage')
 for na,ba,a in first:
  for nb,bb,z in other:
   if na==nb or not overlap(a,z):continue
   tested+=1;volume=intersect(mgr,a,z)
   if volume>1e-7:hits.append({'a':na+'/'+ba,'b':nb+'/'+bb,'volume_mm3':volume*1000})
 out={'stage':stage,'closed_lid_normalized_without_moving_document':True,'bbox_candidates_tested':tested,'interferences':hits,'feature_messages':check_health(d)}
 b.report('validation-'+stage+'.json',out);print(json.dumps(out))
