import os,json,math
from build_host import B,activate,adsk,check_health,MODEL,HOLDER,FOLDER
from build_audio import PCB,LCD,PARENT,AMP,SPEAKER,BAR
from route_speaker_wires import TERMINAL,RED,BLACK,TIE

def validate():
 activate();b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get()
 def cp(q,m=None):
  z=mgr.copy(q)
  if m:mgr.transform(z,m)
  return z
 def shift(q,x=0,y=0,z=0):
  m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);return cp(q,m)
 def native(n):return b.component(n).bRepBodies.item(0)
 def rootbodies(n):
  o=next(o for o in b.root.occurrences if o.component.name==n)
  if o.component.bRepBodies.count:return [cp(q,o.transform2) for q in o.component.bRepBodies]
  return [cp(q,ch.transform2) for ch in o.childOccurrences for q in ch.component.bRepBodies]
 def hostclosed(n):
  o=next(o for o in b.root.occurrences if o.component.name==n)
  lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');m=lid.transform2;m.invert();world=o.transform2;m.transformBy(world)
  # Matrix multiplication convention verified independently by bounding boxes.
  inv=lid.transform2;inv.invert()
  out=[]
  for q in o.component.bRepBodies:
   z=cp(q,o.transform2);mgr.transform(z,inv);out.append(z)
  return out
 def hit(a,z):
  q=cp(a)
  if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Boolean failed')
  return q.volume*1000 if q.faces.count else 0
 off=[b.ev('display_board_origin_'+a) for a in 'xyz']
 rf=next(o.component.name for o in b.root.occurrences if o.component.name.startswith('RFID_RC522_COMMUNITY'))
 parts={'base':[native('Enclosure_Base')],'lid':[native('Removable_Lid')],'pcb':[native('PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified')],'display':[shift(native(PCB),*off)],'lcd':[shift(native(LCD),*off)],'rfid':rootbodies(rf),'amp':rootbodies(AMP),'speaker':rootbodies(SPEAKER),'retainer':rootbodies(BAR),'terminal':rootbodies(TERMINAL),'red':rootbodies(RED),'black':rootbodies(BLACK),'tie':rootbodies(TIE),'usb_host':hostclosed(MODEL),'usb_carrier':hostclosed(HOLDER)}
 collisions=[]
 for n in ['usb_host','usb_carrier']:
  for other,bb in parts.items():
   if other==n or (n=='usb_carrier' and other=='usb_host'):continue
   v=sum(hit(a,z) for a in parts[n] for z in bb)
   if v>.001:collisions.append({'a':n,'b':other,'mm3':v})
 bounds={}
 for n in ['usb_host','usb_carrier']:
  bb=[a.boundingBox for a in parts[n]]
  bounds[n]={'min_mm':[min(getattr(q.minPoint,k) for q in bb)*10 for k in 'xyz'],'max_mm':[max(getattr(q.maxPoint,k) for q in bb)*10 for k in 'xyz']}
 # Reserved larger future plug, not an installed connector or new electrical connection.
 def box(x,y,z,l,w,h):return mgr.createBox(adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(x+l/2,y+w/2,z+h/2),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),l,w,h))
 future=box(b.ev('host_origin_x-10 mm'),b.ev('host_origin_y+0.5 mm'),b.ev('host_origin_z+2.43 mm'),b.ev('12 mm'),b.ev('host_future_plug_length'),b.ev('host_future_plug_width'))
 plug_hits=[{'part':n,'mm3':sum(hit(future,z) for z in bb)} for n,bb in parts.items() if n!='usb_host']
 plug_hits=[p for p in plug_hits if p['mm3']>.001]
 screw_report=[];fastener_solids={o.component.name:hostclosed(o.component.name) for o in b.root.occurrences if o.component.name.startswith('USB5858_') and '_Screw_' in o.component.name}
 for o in b.root.occurrences:
  n=o.component.name
  if not n.startswith('USB5858_') or '_Screw_' not in n:continue
  screws=fastener_solids[n];receiver='usb_carrier' if '_Board_' in n else 'lid'
  others=[]
  for p,bb in parts.items():
   if p==receiver:continue
   v=sum(hit(a,z) for a in screws for z in bb)
   if v>.001:others.append({'part':p,'mm3':v})
  engage=3.43 if '_Board_' in n else 5
  expected=math.pi*((2/2)**2-(1.6/2)**2)*engage
  receiving=sum(hit(a,z) for a in screws for z in parts[receiver])
  bb=screws[0].boundingBox
  if '_Board_' in n:
   p=adsk.core.Point3D.create(bb.minPoint.x-.001,(bb.minPoint.y+bb.maxPoint.y)/2,(bb.minPoint.z+bb.maxPoint.z)/2);end=adsk.core.Point3D.create(p.x-1.5,p.y,p.z)
  else:
   p=adsk.core.Point3D.create((bb.minPoint.x+bb.maxPoint.x)/2,(bb.minPoint.y+bb.maxPoint.y)/2,bb.minPoint.z-.001);end=adsk.core.Point3D.create(p.x,p.y,p.z-1.5)
  tool=mgr.createCylinderOrCone(p,.15,end,.15)
  tool_hits=[{'part':q,'mm3':sum(hit(tool,z) for z in zs)} for q,zs in dict({q:parts[q] for q in ['lid','display','lcd','usb_host','usb_carrier']},**fastener_solids).items() if q!=n]
  tool_hits=[q for q in tool_hits if q['mm3']>.001]
  screw_report.append({'name':n,'receiver_intersection_mm3':receiving,'expected_thread_pilot_intersection_mm3':expected,'other_collisions':others,'engagement_mm':engage,'3mm_driver_15mm_approach_collisions':tool_hits})
 moving=['lid','display','lcd','usb_host','usb_carrier'];lifts=[]
 for lift in [.1,3,10,30,65]:
  v=sum(hit(shift(a,z=lift/10),z) for n in moving for a in parts[n] for other,bb in parts.items() if other not in moving for z in bb)
  lifts.append({'mm':lift,'collision_mm3':v})
 low=b.ev('floor_thickness+pcb_underside_clearance');high=b.ev('closed_height')+.2
 sweep=box(b.ev('(outside_length-pcb_length)/2'),b.ev('(outside_width-pcb_width)/2'),low,b.ev('pcb_length'),b.ev('pcb_width'),high-low)
 sweep_v=sum(hit(sweep,z) for n,bb in parts.items() if n not in moving+['pcb'] for z in bb)
 state=json.load(open(os.path.join(FOLDER,'before-state.json')));lo=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
 result={'closed_bounds':bounds,'solid_collisions':collisions,'future_35x18x12_plug_reservation_collisions':plug_hits,'fasteners':screw_report,'lid_lifts':lifts,'pcb_removal_sweep_collision_mm3':sweep_v,'timeline_messages':check_health(d),'lid_pose_preserved':max(abs(x-y) for x,y in zip(state['lid_pose'],lo.transform2.asArray()))<1e-6,'source_holes_mm':[[2.54,2.54,2.5],[48.26,2.54,2.54],[2.54,20.32,2.5],[48.26,20.32,2.54]],'source_geometry_unscaled':True,'physical_revision_headers_and_fdm_fit_unverified':True}
 b.report('validation.json',result)
 print(json.dumps(result))
 if collisions or plug_hits or any(s['other_collisions'] or s['3mm_driver_15mm_approach_collisions'] or abs(s['receiver_intersection_mm3']-s['expected_thread_pilot_intersection_mm3'])>.01 for s in screw_report) or any(p['collision_mm3']>.001 for p in lifts) or sweep_v>.001 or check_health(d) or not result['lid_pose_preserved']:raise RuntimeError('Fit check failed; inspect validation.json')

def deliver():
 activate();b=B();d=b.d;vp=b.app.activeViewport
 lo=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');display=next(o for o in b.root.occurrences if o.component.name==PARENT)
 original=lo.transform2;vis=[lo.isLightBulbOn,display.isLightBulbOn]
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 lo.transform2=adsk.core.Matrix3D.create()
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='USB5858_Closed_Fit_Review_Position'
 d.computeAll();lo.isLightBulbOn=False;display.isLightBulbOn=False
 for c in d.allComponents:
  c.isOriginFolderLightBulbOn=False;c.isJointsFolderLightBulbOn=False
  for s in c.sketches:s.isVisible=False
  for p in c.constructionPlanes:p.isLightBulbOn=False
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,2.5);cam.eye=adsk.core.Point3D.create(-9,-14,24);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=23;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'internal-host-carrier.png'),1800,1300)
 # Close-up from the board/component side, with case hidden temporarily.
 base=next(o for o in b.root.occurrences if o.component.name=='Enclosure_Base');basevis=base.isLightBulbOn;base.isLightBulbOn=False
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(14,4.5,3.6);cam.eye=adsk.core.Point3D.create(2,8,8);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=9;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'manufacturer-model-and-holder.png'),1600,1200)
 base.isLightBulbOn=basevis;lo.isLightBulbOn=vis[0];display.isLightBulbOn=vis[1];lo.transform2=original
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Restore_User_Lid_Position_After_USB5858_Review'
 d.computeAll()
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(1,0,3);cam.eye=adsk.core.Point3D.create(-20,-25,27);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
 if not b.doc.save('Internal Adafruit 5858 manufacturer STEP, four M2 board mounts, removable lid carrier and two M2 attachment screws; no wiring or external port'):raise RuntimeError('Save failed')
 path=os.path.join(FOLDER,'ZeroTrustUSB_USB5858_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Export failed')
 b.report('delivery.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'archive':path,'bytes':os.path.getsize(path),'lid_visible':lo.isLightBulbOn,'history_enabled':d.designType==adsk.fusion.DesignTypes.ParametricDesignType,'timeline_count':d.timeline.count,'electronics_firmware_unchanged':True})
 print('Saved existing document, editable F3D and two previews. Lid visibility and user pose restored.')
