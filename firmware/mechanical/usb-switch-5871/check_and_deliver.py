"""Targeted closed-case, plug/header service and removable-carrier checks."""
import os,sys,json
sys.path.insert(0,os.path.dirname(__file__))
from build_mount import B,activate,adsk,check_health,FOLDER,MODEL,HOLDER,KEEP,data

def check():
 activate();b=B();d=b.d
 if not d.attributes.itemByName('Switch5871','mount'):raise RuntimeError('Mount construction remains incomplete')
 if not b.doc.save('Checkpoint: #5871 model and removable carrier built; final validation pending'):raise RuntimeError('Pre-validation checkpoint failed')
 checkpoint=os.path.join(FOLDER,'5871_BUILT_BEFORE_VALIDATION_CHECKPOINT.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(checkpoint)):raise RuntimeError('Pre-validation archive failed')
 mgr=adsk.fusion.TemporaryBRepManager.get()
 def islid(n):return n in ['Removable_Lid','Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP','Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified','NeoPixel1643_Removable_ThreeScrew_Retainer'] or n.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_'))
 def isnew(n):return n in [MODEL,HOLDER] or n.startswith(('5871_Board_M2','5871_RearWall_M3'))
 def solids(o):
  out=[]
  for body in o.component.bRepBodies:
   q=mgr.copy(body);mgr.transform(q,o.transform2);out.append(q)
  for child in o.childOccurrences:out.extend(solids(child))
  return out
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');inv=lid.transform2;inv.invert()
 parts={}
 for o in b.root.occurrences:
  n=o.component.name
  if n==KEEP or not o.isLightBulbOn or n.startswith(('SUPERSEDED_','SOURCE_','RFID_CONNECTOR','USB_A_FEMALE_B08M5HXDSJ')):continue
  ps=solids(o)
  if islid(n):
   for p in ps:mgr.transform(p,inv)
  parts[n]=ps
 def hit(a,z):
  aa=a.boundingBox;zz=z.boundingBox
  if any(getattr(aa.maxPoint,k)<=getattr(zz.minPoint,k)+1e-8 or getattr(zz.maxPoint,k)<=getattr(aa.minPoint,k)+1e-8 for k in 'xyz'):return 0
  q=mgr.copy(a)
  if not mgr.booleanOperation(q,mgr.copy(z),adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection check failed')
  return q.volume*1000 if q.faces.count else 0
 def bounds(ps):
  return ([min(getattr(p.boundingBox.minPoint,k) for p in ps) for k in 'xyz'],[max(getattr(p.boundingBox.maxPoint,k) for p in ps) for k in 'xyz'])
 envelope_cache={}
 def group_hit(ps,qs):
  if not ps or not qs:return 0
  aa,az=bounds(ps);za,zz=bounds(qs)
  if any(az[i]<=za[i]+1e-8 or zz[i]<=aa[i]+1e-8 for i in range(3)):return 0
  # An empty intersection with a containing box proves every enclosed solid clear.
  # This avoids hundreds of expensive booleans against the full hollow case.
  large,small=(ps,qs) if len(ps)>=len(qs) else (qs,ps)
  if len(large)>1:
   low,high=(aa,az) if large is ps else (za,zz)
   key=tuple(low+high) # Transient wrapper identities may be reused after a withdrawal step.
   if key not in envelope_cache:
    ob=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(*[(a+z)/2 for a,z in zip(low,high)]),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),*[z-a for a,z in zip(low,high)])
    envelope_cache[key]=mgr.createBox(ob)
   if sum(hit(envelope_cache[key],q) for q in small)<1e-7:return 0
  return sum(hit(p,q) for p in ps for q in qs)
 collisions=[]
 for n,ps in parts.items():
  if not isnew(n):continue
  for other,qs in parts.items():
   if n==other:continue
   if isnew(other):
    if 'Screw_' in n or 'Screw_' in other:
     if n==HOLDER or other==HOLDER:continue # Nominal thread engagement intentionally overlaps pilot material.
    if n>other:continue
   v=group_hit(ps,qs)
   if v>.001:collisions.append({'part':n,'other':other,'volume_mm3':v})
 report={'target_id':b.doc.dataFile.id,'document':b.doc.name,'modeled_closed_intersections':collisions,'wiring_added':False,'physical_revision_verified':False,'complete_original_5871_STEP':False}
 report['stage']='closed_geometry_checked';b.report('validation-in-progress.json',report)
 if collisions:b.report('validation.json',report);raise RuntimeError(str(collisions))
 # Check a reserved future USB-C cable envelope without claiming its assumed dimensions are measured.
 ko=next(o for o in b.root.occurrences if o.component.name==KEEP);plug=solids(ko)[0]
 service=[]
 for n,ps in parts.items():
  if n==MODEL:continue # Its own mating mouth is intentionally adjacent.
  v=group_hit([plug],ps)
  if v>.001:service.append({'part':n,'volume_mm3':v})
 # Group exact source drilled-pad locations into five possible header rows.
 groups={}
 for p in data()['pads']:
  if p['element'].startswith('JP'):groups.setdefault(p['element'],[]).append((b.ev('switch_x')+(20.32-p['x'])/10,b.ev('switch_y')+(22.86-p['y'])/10))
 header=[]
 for name,pts in groups.items():
  low=[min(p[0] for p in pts)-.127,min(p[1] for p in pts)-.127,b.ev('switch_z-switch_header_service_depth')]
  high=[max(p[0] for p in pts)+.127,max(p[1] for p in pts)+.127,b.ev('switch_z')]
  box=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(*[(a+z)/2 for a,z in zip(low,high)]),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),*[z-a for a,z in zip(low,high)])
  keep=mgr.createBox(box)
  for n,ps in parts.items():
   if n==MODEL:continue
   v=group_hit([keep],ps)
   if v>.001:header.append({'row':name,'part':n,'volume_mm3':v})
 report.update(assumed_USB_C_35x16x12mm_service_intersections=service,assumed_8mm_header_service_intersections=header)
 report['stage']='service_envelopes_checked';b.report('validation-in-progress.json',report)
 if service or header:b.report('validation.json',report);raise RuntimeError(str(service+header))
 # Remove two rear-wall screws, then withdraw the complete carrier toward the front.
 removal=[]
 for mm in [1,2,4,8]:
  shift=adsk.core.Matrix3D.create();shift.translation=adsk.core.Vector3D.create(0,-mm/10,0)
  for n,ps in parts.items():
   if not isnew(n) or n.startswith('5871_RearWall_M3'):continue
   moved=[]
   for p in ps:
    q=mgr.copy(p);mgr.transform(q,shift);moved.append(q)
   for other,qs in parts.items():
    if isnew(other) or islid(other):continue # Lid must be removed for service.
    v=group_hit(moved,qs)
    if v>.001:removal.append({'withdrawal_mm':mm,'part':n,'other':other,'volume_mm3':v})
 report['carrier_withdrawal_1_2_4_8mm_intersections']=removal
 if removal:b.report('validation.json',report);raise RuntimeError(str(removal))
 prior=json.load(open(os.path.join(FOLDER,'before-mount-state.json')))['poses']
 report['prior_assembly_poses_preserved']=all(max(abs(a-z) for a,z in zip(prior[o.component.name],o.transform2.asArray()))<1e-6 for o in b.root.occurrences if o.component.name in prior)
 if not report['prior_assembly_poses_preserved']:raise RuntimeError('Prior assembly moved')
 model=parts[MODEL];lo=[min(getattr(q.boundingBox.minPoint,k) for q in model)*10 for k in 'xyz'];hi=[max(getattr(q.boundingBox.maxPoint,k) for q in model)*10 for k in 'xyz']
 report.update(model_bounds_mm=[lo,hi],model_size_mm=[z-a for a,z in zip(lo,hi)],published_overall_mm=[24,20.3,4.9],carrier_to_bare_pcb_gap_mm=b.ev('switch_z-switch_post_height-switch_carrier_thickness')*10-12.6,board_to_bare_pcb_gap_mm=b.ev('switch_z')*10-12.6,header_allowance_to_bare_pcb_gap_mm=b.ev('switch_z-switch_header_service_depth')*10-12.6,wall_screw_engagement_mm=7,board_screw_engagement_mm=6-1.57-.035,timeline_messages=check_health(d),actual_populated_main_pcb_clearance_verified=False,actual_headers_and_cable_verified=False)
 if report['timeline_messages']:raise RuntimeError(str(report['timeline_messages']))
 activate() # Explicitly restore the verified mechanical UI target before viewport changes.
 vp=b.app.activeViewport;vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 # Close-up of source-derived model and its open carrier, without obscuring case walls.
 for o,v in vis:o.isLightBulbOn=isnew(o.component.name)
 cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.target=adsk.core.Point3D.create(7.5,9.7,3.8);cam.eye=adsk.core.Point3D.create(3,3,10);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=9;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'5871-source-model-and-carrier.png'),1500,1100)
 for o,v in vis:o.isLightBulbOn=v and not islid(o.component.name)
 cam=vp.camera;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(-10,-12,25);cam.viewExtents=23;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'5871-installed-in-enclosure.png'),1800,1300)
 for o,v in vis:o.isLightBulbOn=v
 if not b.doc.save('Add #5871 TS3USB30 source-CAD board with matched manufacturer USB-C solid, removable four-post rear-wall carrier; source hole pattern, closed geometry, service and removal checks; no electrical edits'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_5871_Switch_And_Removable_Carrier_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Archive failed')
 report.update(document=b.doc.name,archive=archive,stage='complete',validation_passed=True)
 b.report('validation.json',report);print(json.dumps(report))
