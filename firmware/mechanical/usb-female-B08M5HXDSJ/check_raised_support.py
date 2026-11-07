"""Closed-case interference and removable cartridge checks, with delivery."""
import os,sys,json
sys.path.insert(0,os.path.dirname(__file__))
from raise_and_support import B,activate,adsk,check_health,MODEL,CRADLE,STRAP,FOLDER

def check():
 activate();b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get()
 b.p('entry_usb_cradle_wall_fit','0 mm','Mounting ears seat directly against inner wall. Adapter guide clearance is a separate parameter.')
 d.computeAll()
 reportpath=os.path.join(FOLDER,'raised-support-validation.json');result=json.load(open(reportpath))
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');inv=lid.transform2;inv.invert()
 def islid(n):return n in ['Removable_Lid','Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP','Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified','NeoPixel1643_Removable_ThreeScrew_Retainer'] or n.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_'))
 def new(n):return n in [MODEL,CRADLE,STRAP] or n.startswith(('Entry_USB_Wall_M3','Entry_USB_Strap_M2'))
 def solids(o):
  out=[]
  for q in o.component.bRepBodies:
   p=mgr.copy(q);mgr.transform(p,o.transform2);out.append(p)
  for child in o.childOccurrences:out.extend(solids(child))
  return out
 parts={}
 for o in b.root.occurrences:
  n=o.component.name
  if not o.isLightBulbOn or n.startswith(('SUPERSEDED_','RFID_CONNECTOR','USB_A_FEMALE_B08M5HXDSJ')):continue
  ps=solids(o)
  if islid(n):
   for p in ps:mgr.transform(p,inv)
  parts[n]=ps
 def hit(a,z):
  aa=a.boundingBox;zz=z.boundingBox
  if any(getattr(aa.maxPoint,k)<=getattr(zz.minPoint,k)+1e-8 or getattr(zz.maxPoint,k)<=getattr(aa.minPoint,k)+1e-8 for k in 'xyz'):return 0
  q=mgr.copy(a)
  if not mgr.booleanOperation(q,mgr.copy(z),adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Boolean check failed')
  return q.volume*1000 if q.faces.count else 0
 collisions=[]
 for n,ps in parts.items():
  if not new(n):continue
  for other,qs in parts.items():
   if other==n:continue
   if new(other):
    # Nominal screw shanks intentionally overlap pilot material representing threads.
    if n.startswith(('Entry_USB_','USB_A_')) and ('Screw_' in n or 'Screw_' in other):continue
    if n>other:continue
   v=sum(hit(p,q) for p in ps for q in qs)
   if v>.001:collisions.append({'part':n,'other':other,'mm3':v})
 result['closed_modeled_geometry_intersections']=collisions
 if collisions:json.dump(result,open(reportpath,'w'),indent=2);raise RuntimeError(str(collisions))
 # Withdraw the whole cartridge inward after removing the two outside wall screws.
 removal=[]
 for mm in [1,2,4,8]:
  shift=adsk.core.Matrix3D.create();shift.translation=adsk.core.Vector3D.create(mm/10,0,0)
  for n,ps in parts.items():
   if not new(n) or n.startswith('Entry_USB_Wall_M3'):continue
   for p in ps:
    moved=mgr.copy(p);mgr.transform(moved,shift)
    for other,qs in parts.items():
     if new(other):continue
     v=sum(hit(moved,q) for q in qs)
     if v>.001:removal.append({'withdrawal_mm':mm,'part':n,'other':other,'mm3':v})
 result['cartridge_withdrawal_1_2_4_8mm_intersections']=removal
 if removal:json.dump(result,open(reportpath,'w'),indent=2);raise RuntimeError(str(removal))
 pcb=parts['PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified']
 pcbtop=max(p.boundingBox.maxPoint.z for p in pcb)*10
 result['minimum_support_to_bare_pcb_vertical_gap_mm']=min(p.boundingBox.minPoint.z for p in parts[CRADLE])*10-pcbtop
 result['adapter_to_bare_pcb_gap_mm']=min(p.boundingBox.minPoint.z for p in parts[MODEL])*10-pcbtop
 result['strap_screw_to_closed_display_pcb_vertical_gap_mm']=53-max(p.boundingBox.maxPoint.z for n,ps in parts.items() if n.startswith('Entry_USB_Strap_M2') for p in ps)*10
 result['wall_screw_nominal_engagement_mm']=7;result['strap_screw_nominal_engagement_mm']=7
 result['closed_clearance_checks_pending']=False;result['timeline_messages']=check_health(d)
 if result['timeline_messages']:raise RuntimeError(str(result['timeline_messages']))
 # Support close-up and interior; temporary visibility changes are restored.
 vis=[(o,o.isLightBulbOn) for o in b.root.occurrences];vp=b.app.activeViewport
 for o,v in vis:o.isLightBulbOn=new(o.component.name) or o.component.name=='PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified'
 cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.target=adsk.core.Point3D.create(2.5,9,3.2);cam.eye=adsk.core.Point3D.create(-4,4.5,9);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=10;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'raised-usb-cradle-detail.png'),1500,1100)
 for o,v in vis:o.isLightBulbOn=v and not islid(o.component.name)
 cam=vp.camera;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(-10,-12,25);cam.viewExtents=23;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'raised-usb-cradle-in-enclosure.png'),1800,1300)
 for o,v in vis:o.isLightBulbOn=v
 cam=vp.camera;cam.target=adsk.core.Point3D.create(0,8.95,3.91);cam.eye=adsk.core.Point3D.create(-8,8.95,3.91);cam.viewExtents=8;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'raised-usb-outside-two-mounting-screws.png'),1500,1000)
 if not b.doc.save('Raise entry USB9mm and shift19mm rearward; removable cradle with two outside M3x10 screws and two M2.5x10 strap screws; closed geometry and inward removal checked; PCB population remains unverified'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_Raised_USB_Removable_Cradle_PROVISIONAL_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Archive failed')
 result.update(document=b.doc.name,archive=archive)
 json.dump(result,open(reportpath,'w'),indent=2);print(json.dumps(result))
