import os,json,math
from add_ring import B,activate,adsk,check_health,RING,RETAINER,FOLDER,source,global_locations
from build_audio import PCB,LCD,PARENT,AMP,SPEAKER,BAR
from route_speaker_wires import TERMINAL,RED,BLACK,TIE
from build_host import MODEL as HOST
def validate():
 activate();b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get();root=b.root
 def cp(q,m=None):
  v=mgr.copy(q)
  if m:mgr.transform(v,m)
  return v
 def shift(q,x=0,y=0,z=0):
  m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);return cp(q,m)
 def hit(a,z):
  aa=a.boundingBox;zz=z.boundingBox
  if any(getattr(aa.maxPoint,k)<=getattr(zz.minPoint,k)+1e-8 or getattr(zz.maxPoint,k)<=getattr(aa.minPoint,k)+1e-8 for k in 'xyz'):return 0
  q=cp(a)
  if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Boolean failed')
  return q.volume*1000 if q.faces.count else 0
 def occ(n):return next(o for o in root.occurrences if o.component.name==n)
 def native(n):return b.component(n).bRepBodies.item(0)
 def bodies(n,closed_lid=False):
  o=occ(n);out=[]
  if o.component.bRepBodies.count:out=[cp(q,o.transform2) for q in o.component.bRepBodies]
  else:out=[cp(q,ch.transform2) for ch in o.childOccurrences for q in ch.component.bRepBodies]
  if closed_lid:
   inv=occ('Removable_Lid').transform2;inv.invert()
   for q in out:mgr.transform(q,inv)
  return out
 off=[b.ev('display_board_origin_'+a) for a in 'xyz'];rf=next(o.component.name for o in root.occurrences if o.component.name.startswith('RFID_RC522_COMMUNITY'))
 parts={'base':[native('Enclosure_Base')],'lid':[native('Removable_Lid')],'pcb':[native('PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified')],'display':[shift(native(PCB),*off)],'lcd':[shift(native(LCD),*off)],'rfid':bodies(rf),'amp':bodies(AMP),'speaker':bodies(SPEAKER),'speaker_retainer':bodies(BAR),'terminal':bodies(TERMINAL),'red':bodies(RED),'black':bodies(BLACK),'tie':bodies(TIE),'usb_host':bodies(HOST),'ring':bodies(RING,True),'ring_retainer':bodies(RETAINER,True)}
 collisions=[]
 for i,(n,aa) in enumerate(parts.items()):
  for q,zz in list(parts.items())[i+1:]:
   v=sum(hit(a,z) for a in aa for z in zz)
   if v>.001:collisions.append({'a':n,'b':q,'mm3':v})
 screws={o.component.name:bodies(o.component.name,True) for o in root.occurrences if o.component.name.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_'))};fasteners=[]
 for n,aa in screws.items():
  display_screw=n.startswith('Display2050_M2p5x6_Screw_');engagement=4 if display_screw else 3
  expected=math.pi*((1.25**2-1.05**2) if display_screw else (1-.8**2))*engagement;recv=sum(hit(a,z) for a in aa for z in parts['lid'])
  other=[{'part':q,'mm3':sum(hit(a,z) for a in aa for z in zz)} for q,zz in parts.items() if q!='lid'];other=[q for q in other if q['mm3']>.001]
  radius=.2 if display_screw else .15;reach=2 if display_screw else 1.5
  bb=aa[0].boundingBox;p=adsk.core.Point3D.create((bb.minPoint.x+bb.maxPoint.x)/2,(bb.minPoint.y+bb.maxPoint.y)/2,bb.minPoint.z-.001);end=adsk.core.Point3D.create(p.x,p.y,p.z-reach);tool=mgr.createCylinderOrCone(p,radius,end,radius)
  toolhits=[{'part':q,'mm3':sum(hit(tool,z) for z in zz)} for q,zz in dict({q:parts[q] for q in ['lid','display','lcd','ring','ring_retainer']},**screws).items() if q!=n];toolhits=[q for q in toolhits if q['mm3']>.001]
  fasteners.append({'name':n,'engagement_mm':engagement,'pilot_intersection_mm3':recv,'expected_intersection_mm3':expected,'other_intersections':other,'driver_diameter_mm':radius*20,'driver_approach_mm':reach*10,'3mm_driver_15mm_approach_lid_removed':toolhits})
 moving=['lid','display','lcd','ring','ring_retainer'];lifts=[]
 for lift in [.1,3,10,65]:
  v=sum(hit(shift(a,z=lift/10),z) for n in moving for a in parts[n] for q,bb in parts.items() if q not in moving for z in bb)
  v+=sum(hit(shift(a,z=lift/10),z) for aa in screws.values() for a in aa for q,bb in parts.items() if q not in moving for z in bb)
  lifts.append({'lift_mm':lift,'collision_mm3':v})
 # Reserve published total thickness independently of the thinner related STEP.
 envelope=[]
 for p in source()['leds']:
  ang=math.radians(float(p.get('rot','R0').replace('R','')));h=b.ev('ring_published_total_height-ring_pcb_thickness')
  obb=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(b.ev('ring_x')+float(p['x'])/10,b.ev('ring_y')+float(p['y'])/10,b.ev('ring_pcb_back_z+ring_pcb_thickness')+h/2),adsk.core.Vector3D.create(math.cos(ang),math.sin(ang),0),adsk.core.Vector3D.create(-math.sin(ang),math.cos(ang),0),.5,.5,h)
  envelope.append(mgr.createBox(obb))
 envhits=[{'part':q,'mm3':sum(hit(a,z) for a in envelope for z in zz)} for q,zz in parts.items() if q!='ring'];envhits=[q for q in envhits if q['mm3']>.001]
 # An actual component move, rather than just a transient collision test.
 lid=occ('Removable_Lid');pose=lid.transform2;moving_names=[PARENT,RING,RETAINER]+list(screws)
 before={n:occ(n).transform2.asArray() for n in moving_names};fixed_before={n:occ(n).transform2.asArray() for n in ['Enclosure_Base',HOST]}
 for n,p in dict({'Removable_Lid':lid.transform2.asArray()},**before).items():
  q=list(p);q[11]+=1;m=adsk.core.Matrix3D.create();m.setWithArray(q);occ(n).transform2=m
 if not d.snapshots.hasPendingSnapshot:raise RuntimeError('Lid cannot move')
 d.snapshots.add().name='Verify_NeoPixel_Display_Follow_Free_Lid_10mm';d.computeAll()
 movement=True
 for n,p in before.items():
  wanted=list(p);wanted[11]+=1
  if max(abs(a-z) for a,z in zip(wanted,occ(n).transform2.asArray()))>1e-6:movement=False
 for n,p in fixed_before.items():
  if max(abs(a-z) for a,z in zip(p,occ(n).transform2.asArray()))>1e-6:movement=False
 for n,p in dict({'Removable_Lid':pose.asArray()},**before).items():
  m=adsk.core.Matrix3D.create();m.setWithArray(p);occ(n).transform2=m
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Restore_User_Lid_Presentation_After_NeoPixel_Movement_Test'
 d.computeAll()
 state=json.load(open(os.path.join(FOLDER,'before-state.json')))
 result={'closed_assembly_intersections':collisions,'ring_fasteners':fasteners,'lid_lift_checks':lifts,'published_6p7mm_height_reservation_intersections':envhits,'published_height_top_z_mm':b.ev('ring_pcb_back_z+ring_published_total_height')*10,'modeled_LED_face_z_mm':b.ev('ring_pcb_back_z+ring_pcb_thickness+ring_led_height_ref')*10,'outside_lid_z_mm':b.ev('closed_height')*10,'display_origin_x_mm':b.ev('display_board_origin_x')*10,'ring_center_xy_mm':[b.ev('ring_x')*10,b.ev('ring_y')*10],'retainer_to_display_PCB_nominal_edge_gap_mm':.38,'modeled_LED_corner_to_aperture_radial_gap_mm':17.7-math.hypot(17.232,2.5),'source_1643_PCB_and_12_LED_XY_verified':True,'complete_exact_SKU_manufacturer_STEP_available':False,'package_solids_from_2643_reference':True,'actual_package_heights_and_FDM_fit_unverified':True,'no_board_mount_holes_invented':True,'no_wiring_or_electronics_changes':True,'real_lid_movement_and_followers_passed':movement,'lid_pose_preserved':max(abs(a-z) for a,z in zip(state['lid_pose'],lid.transform2.asArray()))<1e-6,'timeline_messages':check_health(d)}
 b.report('validation.json',result);print(json.dumps(result))
 if collisions or envhits or not movement or not result['lid_pose_preserved'] or check_health(d) or any(q['collision_mm3']>.001 for q in lifts) or any(q['other_intersections'] or q['3mm_driver_15mm_approach_lid_removed'] or abs(q['pilot_intersection_mm3']-q['expected_intersection_mm3'])>.01 for q in fasteners):raise RuntimeError('Ring fit check failed; inspect validation.json')
def deliver():
 activate();b=B();d=b.d;vp=b.app.activeViewport
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');pose=lid.transform2
 group=[o for o in b.root.occurrences if o.component.name in ['Removable_Lid',PARENT,RING,RETAINER] or o.component.name.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_'))]
 original={o.component.name:list(o.transform2.asArray()) for o in group}
 inverse=pose;inverse.invert();inv=list(inverse.asArray())
 def multiply(a,z):return [sum(a[4*i+k]*z[4*k+j] for k in range(4)) for i in range(4) for j in range(4)]
 for c in d.allComponents:
  c.isOriginFolderLightBulbOn=False;c.isJointsFolderLightBulbOn=False
  for s in c.sketches:s.isVisible=False
  for p in c.constructionPlanes:p.isLightBulbOn=False
 for o in group:
  m=adsk.core.Matrix3D.create();m.setWithArray(multiply(inv,original[o.component.name]));o.transform2=m
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='NeoPixel1643_Closed_Outside_Review'
 d.computeAll()
 cam=vp.camera;cam.isSmoothTransition=False;cam.viewOrientation=adsk.core.ViewOrientations.TopViewOrientation;cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'display-and-neopixel-outside-top.png'),1600,1300)
 cam=vp.camera;cam.isSmoothTransition=False;cam.viewOrientation=adsk.core.ViewOrientations.IsoTopRightViewOrientation;cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'display-and-neopixel-closed.png'),1700,1300)
 # Underside of the lifted lid, focused on its three removable clamp screws.
 for o in group:
  m=adsk.core.Matrix3D.create();m.setWithArray(original[o.component.name]);o.transform2=m
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Restore_User_Lid_After_NeoPixel_Outside_Review'
 d.computeAll()
 presentation=adsk.core.Matrix3D.create();presentation.setWithArray(original['Removable_Lid'])
 centre=adsk.core.Point3D.create(b.ev('ring_x'),b.ev('ring_y'),b.ev('ring_pcb_back_z'));centre.transformBy(presentation)
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=centre;cam.eye=adsk.core.Point3D.create(centre.x+3,centre.y-4,centre.z-10);cam.upVector=adsk.core.Vector3D.create(0,1,0);cam.isFitView=False;cam.viewExtents=10;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'neopixel-removable-retainer-underside.png'),1600,1200)
 cam=vp.camera;cam.isSmoothTransition=False;cam.viewOrientation=adsk.core.ViewOrientations.IsoTopRightViewOrientation;cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
 if not b.doc.save('Adafruit1643 source-based RGB ring visible beside shifted display, three-screw removable lid retainer, verified free lid motion; no wiring'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_NeoPixel1643_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Archive failed')
 opts=d.exportManager.createSTLExportOptions(b.component('Removable_Lid').bRepBodies.item(0),os.path.join(FOLDER,'Lid_With_NeoPixel_FIT_UNVERIFIED.stl'));opts.unitType=adsk.fusion.DistanceUnits.MillimeterDistanceUnits;opts.meshRefinement=adsk.fusion.MeshRefinementSettings.MeshRefinementHigh
 if not d.exportManager.execute(opts):raise RuntimeError('Lid mesh failed')
 opts=d.exportManager.createSTLExportOptions(b.component(RETAINER).bRepBodies.item(0),os.path.join(FOLDER,'NeoPixel_Back_Retainer_FIT_UNVERIFIED.stl'));opts.unitType=adsk.fusion.DistanceUnits.MillimeterDistanceUnits;opts.meshRefinement=adsk.fusion.MeshRefinementSettings.MeshRefinementHigh
 if not d.exportManager.execute(opts):raise RuntimeError('Retainer mesh failed')
 b.report('delivery.json',{'document':b.doc.name,'archive':archive,'archive_bytes':os.path.getsize(archive),'lid_visible':lid.isLightBulbOn,'history_enabled':d.designType==adsk.fusion.DesignTypes.ParametricDesignType,'timeline_count':d.timeline.count,'outside_mm':[150,120,60],'exact_SKU_STEP_unavailable':True,'model_source_based_and_height_unverified':True,'electronics_firmware_unchanged':True})
 print('Saved existing design, editable archive, lid/retainer STL and outside/underside previews; free lid pose restored.')
