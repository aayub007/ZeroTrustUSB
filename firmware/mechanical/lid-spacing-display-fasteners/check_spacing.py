import os,json,math,importlib
from improve_lid import B,FOLDER,adsk,activate,check_health,PCB,LCD,PARENT,RING,RETAINER
import check_ring
def validate():
 # Reuse modeled solids, nominal screw-pilot, published-height and real rigid
 # lid-assembly motion checks, now including the four new display screws.
 importlib.reload(check_ring);check_ring.B=B;check_ring.FOLDER=FOLDER;check_ring.validate()
 b=B();mgr=adsk.fusion.TemporaryBRepManager.get()
 def copy(q,m=None):
  out=mgr.copy(q)
  if m:mgr.transform(out,m)
  return out
 def hit(a,z):
  aa=a.boundingBox;zz=z.boundingBox
  if any(getattr(aa.maxPoint,k)<=getattr(zz.minPoint,k)+1e-8 or getattr(zz.maxPoint,k)<=getattr(aa.minPoint,k)+1e-8 for k in 'xyz'):return 0
  out=copy(a)
  if not mgr.booleanOperation(out,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection failed')
  return out.volume*1000 if out.faces.count else 0
 def bodies(o):
  if o.component.bRepBodies.count:return [copy(q,o.transform2) for q in o.component.bRepBodies]
  return [copy(q,c.transform2) for c in o.childOccurrences for q in c.component.bRepBodies]
 # Conservative distance to the retainer's enclosing outer circle. Its three
 # ears/arms lie farther from the display in this diagonal arrangement.
 dx=max(b.ev('ring_x-display_board_origin_x-display_source_board_length'),0)*10
 dy=max(b.ev('ring_y-display_board_origin_y-display_source_board_width'),0)*10
 circle_gap=math.hypot(dx,dy)-b.ev('ring_retainer_od')*5
 collar_gap=math.hypot(dx,dy)-b.ev('ring_collar_od')*5
 display=next(o for o in b.root.occurrences if o.component.name==PARENT);pcbo=next(o for o in display.childOccurrences if o.component.name==PCB);retainer=next(o for o in b.root.occurrences if o.component.name==RETAINER)
 measured=b.app.measureManager.measureMinimumDistance(pcbo.bRepBodies.item(0),retainer.bRepBodies.item(0)).value*10
 # Reserve header housings and wire approach using actual source drill rows.
 # Dimensions are explicitly provisional, not an invented connector model.
 src=json.load(open(os.path.join(os.path.dirname(FOLDER),'display-2050-lid','source_geometry.json')));headers={}
 for p in src['header_drills']:
  headers.setdefault(p['header'],[]).append(((p['y']+43.18)/10,(-p['x']+33.02)/10))
 inv=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid').transform2;inv.invert()
 physical={}
 for o in b.root.occurrences:
  n=o.component.name
  if not o.isLightBulbOn or n.startswith(('SUPERSEDED_','RFID_CONNECTOR')) or n=='Removable_Lid' or n==PARENT:continue
  physical[n]=bodies(o)
  if n in [RING,RETAINER] or n.startswith(('NeoPixel1643_M2x5','Display2050_M2p5x6')):
   for q in physical[n]:mgr.transform(q,inv)
 records=[]
 for name,coords in headers.items():
  x0=min(p[0] for p in coords)+b.ev('display_board_origin_x-display_header_assumed_halfwidth');x1=max(p[0] for p in coords)+b.ev('display_board_origin_x+display_header_assumed_halfwidth')
  y0=min(p[1] for p in coords)+b.ev('display_board_origin_y-display_header_assumed_halfwidth');y1=max(p[1] for p in coords)+b.ev('display_board_origin_y+display_header_assumed_halfwidth')
  z1=b.ev('display_board_origin_z');z0=z1-b.ev('display_header_assumed_depth+display_header_assumed_wire_space')
  obb=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create((x0+x1)/2,(y0+y1)/2,(z0+z1)/2),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),x1-x0,y1-y0,z1-z0);box=mgr.createBox(obb)
  collisions=[{'part':n,'mm3':sum(hit(box,z) for z in bb)} for n,bb in physical.items()];collisions=[q for q in collisions if q['mm3']>.001]
  records.append({'header':name,'source_drills':len(coords),'assumed_header_depth_mm':8,'assumed_wire_approach_mm':5,'closed_bounds_mm':[[x0*10,y0*10,z0*10],[x1*10,y1*10,z1*10]],'collisions':collisions})
 result={'previous_retainer_gap_mm':.38,'retainer_clearance_lower_bound_mm':circle_gap,'collar_clearance_lower_bound_mm':collar_gap,'measured_retainer_to_display_PCB_mm':measured,'target_gap_mm':b.ev('lid_minimum_service_gap')*10,'display_origin_xy_mm':[b.ev('display_board_origin_x')*10,b.ev('display_board_origin_y')*10],'ring_center_xy_mm':[b.ev('ring_x')*10,b.ev('ring_y')*10],'display_mount_centres_mm':[[b.ev('display_board_origin_x+2.54 mm')*10,b.ev('display_board_origin_y+2.54 mm')*10],[b.ev('display_board_origin_x+93.98 mm')*10,b.ev('display_board_origin_y+2.54 mm')*10],[b.ev('display_board_origin_x+2.54 mm')*10,b.ev('display_board_origin_y+63.5 mm')*10],[b.ev('display_board_origin_x+93.98 mm')*10,b.ev('display_board_origin_y+63.5 mm')*10]],'display_screw_count':sum(o.component.name.startswith('Display2050_M2p5x6_Screw_') for o in b.root.occurrences),'display_screws':'Nominal M2.5 x 6, D5 x 1.6 head, 4 mm engagement, existing D2.1 pilots x4.2; hardware/FDM fit unverified','header_service_reservations':records,'headers_actual_profile_unverified':True,'box_enlarged':False,'outside_mm':[150,120,60],'timeline_messages':check_health(b.d)}
 b.report('spacing-and-display-mount-validation.json',result);print(json.dumps(result))
 if min(circle_gap,collar_gap)<b.ev('lid_minimum_service_gap')*10 or result['display_screw_count']!=4 or any(q['collisions'] for q in records) or check_health(b.d):raise RuntimeError('Practical spacing check failed')
 report=json.load(open(os.path.join(FOLDER,'validation.json')));report['retainer_to_display_PCB_nominal_edge_gap_mm']=circle_gap;report['practical_service_spacing_passed']=True;report['all_seven_lid_fasteners_checked']=True;b.report('validation.json',report)
def deliver():
 importlib.reload(check_ring);check_ring.B=B;check_ring.FOLDER=FOLDER;check_ring.deliver()
 b=B();d=b.d;vp=b.app.activeViewport;lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
 centre=adsk.core.Point3D.create(b.ev('outside_length')/2,b.ev('outside_width')/2,b.ev('closed_height'));centre.transformBy(lid.transform2)
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=centre;cam.eye=adsk.core.Point3D.create(centre.x,centre.y,centre.z-25);cam.upVector=adsk.core.Vector3D.create(0,1,0);cam.isFitView=False;cam.viewExtents=19;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'all-four-display-screws-and-ring-retainer.png'),1800,1450)
 if not b.doc.save('Increase lid service gap above 4 mm using diagonal display/ring arrangement; add four removable M2.5x6 display screws and verify all seven fasteners, header reservations and free lid assembly motion'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_LidSpacing_DisplayScrews_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Export failed')
 b.report('delivery.json',{'document':b.doc.name,'archive':archive,'bytes':os.path.getsize(archive),'outside_mm':[150,120,60],'display_screws_modeled':4,'real_lid_assembly_motion_verified':True,'header_dimensions_provisional':True,'electronics_firmware_preserved':True})
 print('Updated existing design saved with practical spacing, visible display screws, editable archive and previews.')
