import os,json,math
from rebuild_floor import B,activate,adsk,check_health,MODEL,FOLDER
from build_audio import PCB,LCD,PARENT,AMP,SPEAKER,BAR
from route_speaker_wires import TERMINAL,RED,BLACK,TIE
def validate():
 activate();b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get()
 def cp(q,m=None):
  v=mgr.copy(q)
  if m:mgr.transform(v,m)
  return v
 def shift(q,x=0,y=0,z=0):
  m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);return cp(q,m)
 def bodies(name):
  o=next(o for o in b.root.occurrences if o.component.name==name)
  if o.component.bRepBodies.count:return [cp(q,o.transform2) for q in o.component.bRepBodies]
  return [cp(q,ch.transform2) for ch in o.childOccurrences for q in ch.component.bRepBodies]
 def native(name):return b.component(name).bRepBodies.item(0)
 def hit(a,z):
  q=cp(a)
  if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Boolean failed')
  return q.volume*1000 if q.faces.count else 0
 def box(x,y,z,l,w,h):return mgr.createBox(adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(x+l/2,y+w/2,z+h/2),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),l,w,h))
 off=[b.ev('display_board_origin_'+a) for a in 'xyz']
 rf=next(o.component.name for o in b.root.occurrences if o.component.name.startswith('RFID_RC522_COMMUNITY'))
 parts={'base':[native('Enclosure_Base')],'lid':[native('Removable_Lid')],'pcb':[native('PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified')],'display':[shift(native(PCB),*off)],'lcd':[shift(native(LCD),*off)],'rfid':bodies(rf),'amp':bodies(AMP),'speaker':bodies(SPEAKER),'retainer':bodies(BAR),'terminal':bodies(TERMINAL),'red':bodies(RED),'black':bodies(BLACK),'tie':bodies(TIE),'usb_host':bodies(MODEL)}
 collision=[]
 for n,bb in parts.items():
  if n=='usb_host':continue
  v=sum(hit(a,z) for a in parts['usb_host'] for z in bb)
  if v>.001:collision.append({'part':n,'mm3':v})
 screwparts={o.component.name:bodies(o.component.name) for o in b.root.occurrences if o.component.name.startswith('USB5858_Board_M2x5_Screw_')}
 screws=[]
 for n,aa in screwparts.items():
  expected=math.pi*(1-.8**2)*3.43;receiving=sum(hit(a,z) for a in aa for z in parts['base'])
  other=[{'part':q,'mm3':sum(hit(a,z) for a in aa for z in bb)} for q,bb in dict(parts,**screwparts).items() if q not in ['base',n]]
  other=[q for q in other if q['mm3']>.001]
  bb=aa[0].boundingBox;p=adsk.core.Point3D.create(bb.minPoint.x-.001,(bb.minPoint.y+bb.maxPoint.y)/2,(bb.minPoint.z+bb.maxPoint.z)/2);end=adsk.core.Point3D.create(p.x-1.5,p.y,p.z)
  tool=mgr.createCylinderOrCone(p,.15,end,.15)
  tools=[{'part':q,'mm3':sum(hit(tool,z) for z in zz)} for q,zz in dict(parts,**screwparts).items() if q not in ['lid','display','lcd',n]]
  tools=[q for q in tools if q['mm3']>.001]
  screws.append({'name':n,'engagement_mm':3.43,'nominal_receiver_intersection_mm3':receiving,'expected_pilot_intersection_mm3':expected,'other_collisions':other,'3mm_driver_15mm_approach_collisions':tools})
 lidlifts=[]
 for lift in [.1,3,10,30,65]:
  v=sum(hit(shift(a,z=lift/10),z) for n in ['lid','display','lcd'] for a in parts[n] for q,bb in dict(parts,**screwparts).items() if q not in ['lid','display','lcd'] for z in bb)
  lidlifts.append({'lift_mm':lift,'collision_mm3':v})
 withdrawals=[]
 for dist in [.1,3,8,15]:
  v=sum(hit(shift(a,x=-dist/10),z) for a in parts['usb_host'] for q,bb in parts.items() if q not in ['lid','display','lcd','usb_host'] for z in bb)
  withdrawals.append({'inward_withdrawal_mm':dist,'collision_mm3':v})
 low=b.ev('floor_thickness+pcb_underside_clearance');high=b.ev('closed_height')+.2
 sweep=box(b.ev('(outside_length-pcb_length)/2'),b.ev('(outside_width-pcb_width)/2'),low,b.ev('pcb_length'),b.ev('pcb_width'),high-low)
 pcb_sweep=sum(hit(sweep,z) for q,bb in parts.items() if q not in ['lid','display','lcd','usb_host','pcb'] for z in bb)
 # Larger than the STEP plug envelope; reservation only, no electrical connection.
 future=box(b.ev('host_origin_x-10 mm'),b.ev('host_origin_y+0.5 mm'),b.ev('host_origin_z+2.43 mm'),b.ev('12 mm'),b.ev('35 mm'),b.ev('18 mm'))
 plug=[{'part':q,'mm3':sum(hit(future,z) for z in bb)} for q,bb in parts.items() if q!='usb_host'];plug=[q for q in plug if q['mm3']>.001]
 lo=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');state=json.load(open(os.path.join(FOLDER,'before-state.json')))
 result={'host_intersections':collision,'four_board_fasteners':screws,'lid_lifts':lidlifts,'usb_withdrawal_after_four_screws_removed':withdrawals,'central_pcb_removal_sweep_after_host_removed_mm3':pcb_sweep,'future_plug_reservation_35x18x12_collisions':plug,'base_solid_count':b.component('Enclosure_Base').bRepBodies.count,'fixed_holder_minimum_x_mm':b.ev('host_origin_x')*10,'main_pcb_maximum_x_mm':140,'bare_pcb_to_host_vertical_gap_mm':7.4,'populated_pcb_clearance_verified':False,'timeline_messages':check_health(d),'lid_pose_preserved':max(abs(x-y) for x,y in zip(state['lid_pose'],lo.transform2.asArray()))<1e-6,'old_carrier_hidden':all(not o.isLightBulbOn for o in b.root.occurrences if o.component.name.startswith('SUPERSEDED_USB5858_')),'lid_mount_bosses_suppressed':all(f.isSuppressed for f in b.component('Removable_Lid').features.extrudeFeatures if f.name.startswith('USB5858_Carrier_Two_')),'print_design':'Base floor down; integrated wall support and 45 degree ramps; horizontal 1.6 mm pilots require printer fit check','fabrication_ready':False}
 b.report('validation.json',result);print(json.dumps(result))
 if collision or plug or pcb_sweep>.001 or any(q['collision_mm3']>.001 for q in lidlifts+withdrawals) or any(q['other_collisions'] or q['3mm_driver_15mm_approach_collisions'] or abs(q['nominal_receiver_intersection_mm3']-q['expected_pilot_intersection_mm3'])>.01 for q in screws) or check_health(d) or not result['lid_mount_bosses_suppressed']:raise RuntimeError('Floor holder check failed; inspect validation.json')
def deliver():
 activate();b=B();d=b.d;vp=b.app.activeViewport
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');display=next(o for o in b.root.occurrences if o.component.name==PARENT);vis=[lid.isLightBulbOn,display.isLightBulbOn]
 lid.isLightBulbOn=False;display.isLightBulbOn=False
 for c in d.allComponents:
  c.isOriginFolderLightBulbOn=False;c.isJointsFolderLightBulbOn=False
  for s in c.sketches:s.isVisible=False
  for p in c.constructionPlanes:p.isLightBulbOn=False
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,2.6);cam.eye=adsk.core.Point3D.create(-10,-12,24);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=22;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'floor-supported-internal-host.png'),1800,1300)
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(14.1,4.6,2.6);cam.eye=adsk.core.Point3D.create(3,10,10);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=9;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'floor-supported-holder-closeup.png'),1600,1200)
 lid.isLightBulbOn=vis[0];display.isLightBulbOn=vis[1]
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(1,0,3);cam.eye=adsk.core.Point3D.create(-20,-25,27);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
 for g in d.timeline.timelineGroups:g.isCollapsed=False
 if not b.doc.save('Replace hanging USB5858 carrier with floor/wall-supported integrated cradle, 45-degree print supports and four accessible removable board screws'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_USB5858_FloorHolder_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Archive failed')
 for name,label in [('Enclosure_Base','Base_FloorHolder_FIT_UNVERIFIED'),('Removable_Lid','Lid_FIT_UNVERIFIED')]:
  opts=d.exportManager.createSTLExportOptions(b.component(name).bRepBodies.item(0),os.path.join(FOLDER,label+'.stl'));opts.meshRefinement=adsk.fusion.MeshRefinementSettings.MeshRefinementHigh;opts.unitType=adsk.fusion.DistanceUnits.MillimeterDistanceUnits
  if not d.exportManager.execute(opts):raise RuntimeError('STL export failed')
 b.report('delivery.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'archive':archive,'archive_bytes':os.path.getsize(archive),'history_enabled':d.designType==adsk.fusion.DesignTypes.ParametricDesignType,'timeline_count':d.timeline.count,'lid_visible':lid.isLightBulbOn,'outside_mm':[150,120,60],'electronics_firmware_unchanged':True,'physical_print_fit_unverified':True})
 print('Saved existing mechanical document; editable F3D, base/lid STL and interior previews exported; original lid pose/visibility restored.')
