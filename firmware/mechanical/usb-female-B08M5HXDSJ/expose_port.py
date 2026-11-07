"""Expose the provisional female adapter through the left enclosure wall."""
import os,sys,json,datetime
sys.path.insert(0,os.path.dirname(__file__))
from add_visual_adapter import B,activate,adsk,check_health,MODEL,CUT,FOLDER

def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('FemaleUSBOutsidePort','built'):raise RuntimeError('Port already opened')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 prior={o.component.name:list(o.transform2.asArray()) for o in b.root.occurrences}
 backup=os.path.join(FOLDER,'Before_External_USB_Opening_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S')+'.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
 if not b.doc.save('Checkpoint before exposing provisional female USB socket through left wall'):raise RuntimeError('Checkpoint failed')
 start=d.timeline.count
 b.p('female_usb_port_side_clearance','0.3 mm','Provisional per-side opening clearance around the reconstructed metal socket. Actual adapter fit must be verified.')
 b.p('female_usb_socket_outside_projection','0.5 mm','Provisional projection of socket front beyond the outside left wall.')
 b.p('female_usb_port_cut_margin','0.1 mm','Cut overrun beyond wall faces.')
 d.userParameters.itemByName('entry_usb_origin_x').expression='-female_usb_socket_outside_projection'
 base=b.component('Enclosure_Base');before=sum(q.volume for q in base.bRepBodies)*1000
 # YZ plane has sketch X=-world Z and sketch Y=world Y.
 top='entry_usb_origin_z+(female_usb_height+female_usb_socket_height)/2+female_usb_port_side_clearance'
 left='entry_usb_origin_y+(female_usb_width-female_usb_socket_width)/2-female_usb_port_side_clearance'
 height='female_usb_socket_height+2*female_usb_port_side_clearance'
 width='female_usb_socket_width+2*female_usb_port_side_clearance'
 f=b.box(base,'External_USB_A_Socket_Opening_PROVISIONAL','-('+top+')',left,'-female_usb_socket_outside_projection-female_usb_port_cut_margin',height,width,'wall_thickness+female_usb_socket_outside_projection+2*female_usb_port_cut_margin',CUT,base.yZConstructionPlane)
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if base.bRepBodies.count!=1:raise RuntimeError('Base must remain one printable body')
 removed=before-sum(q.volume for q in base.bRepBodies)*1000
 expected=b.ev(height)*b.ev(width)*b.ev('wall_thickness')*1000
 if abs(removed-expected)>.05:raise RuntimeError('Unexpected cut volume '+str(removed)+' expected '+str(expected))
 for o in b.root.occurrences:
  if o.component.name in prior and o.component.name not in [MODEL,'USB_A_FEMALE_B08M5HXDSJ_SPACE_RESERVATION_NOT_ACCURATE_MODEL']:
   if max(abs(a-z) for a,z in zip(prior[o.component.name],o.transform2.asArray()))>1e-6:raise RuntimeError('Other component moved: '+o.component.name)
 occ=next(o for o in b.root.occurrences if o.component.name==MODEL)
 mgr=adsk.fusion.TemporaryBRepManager.get();collisions=[]
 base_occ=next(o for o in b.root.occurrences if o.component==base)
 for body in occ.bRepBodies:
  bb=body.boundingBox
  for shell in base_occ.bRepBodies:
   sb=shell.boundingBox
   if any(getattr(bb.maxPoint,k)<=getattr(sb.minPoint,k) or getattr(sb.maxPoint,k)<=getattr(bb.minPoint,k) for k in 'xyz'):continue
   temp=mgr.copy(body)
   if not mgr.booleanOperation(temp,mgr.copy(shell),adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection check failed')
   if temp.faces.count and temp.volume*1000>.001:collisions.append({'body':body.name,'intersection_mm3':temp.volume*1000})
 if collisions:raise RuntimeError(str(collisions))
 b.stage(start,'Expose_Female_USB_A_Socket_Through_Left_Wall')
 d.attributes.add('FemaleUSBOutsidePort','built','Socket exposed through parametric left-wall opening. Reconstruction and opening fit provisional; no retainer or wiring added.')
 # Show the actual outside face with all prior geometry and visibility preserved.
 vp=b.app.activeViewport;cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False
 cy=b.ev('entry_usb_origin_y+female_usb_width/2');cz=b.ev('entry_usb_origin_z+female_usb_height/2')
 cam.target=adsk.core.Point3D.create(0,cy,cz);cam.eye=adsk.core.Point3D.create(-8,cy,cz);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=7;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'external-usb-socket-left-wall.png'),1500,1000)
 result={'socket_front_x_mm':b.ev('entry_usb_origin_x')*10,'opening_width_mm':b.ev(width)*10,'opening_height_mm':b.ev(height)*10,'clearance_each_side_mm':.3,'base_solids':base.bRepBodies.count,'removed_wall_volume_mm3':removed,'adapter_base_intersections':collisions,'timeline_messages':check_health(d),'other_assembly_poses_preserved':True,'mount_added':False,'wiring_added':False,'physical_adapter_fit_verified':False}
 if not b.doc.save('Expose female USB-A socket through left wall with editable 15.1 x 7.6 mm provisional opening and 0.5 mm outside projection; no electrical wiring'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_ExternalUSB_Port_PROVISIONAL_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Archive failed')
 result.update(document=b.doc.name,archive=archive)
 b.report('external-port-validation.json',result);print(json.dumps(result))
