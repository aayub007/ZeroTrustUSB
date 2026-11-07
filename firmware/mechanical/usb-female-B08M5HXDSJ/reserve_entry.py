"""Reserve an entry-USB location without inventing a fitted adapter model."""
import os,sys,json,datetime
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\lid-spacing-display-fasteners')
from improve_lid import B as PreviousB,activate,adsk,check_health,PARENT,RING,RETAINER
from build_audio import mate,appearance
FOLDER=os.path.dirname(__file__)
NAME='USB_A_FEMALE_B08M5HXDSJ_SPACE_RESERVATION_NOT_ACCURATE_MODEL'
class B(PreviousB):
 def report(self,n,v):
  with open(os.path.join(FOLDER,n),'w') as f:json.dump(v,f,indent=2)
def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('EntryUSBReservation','built'):raise RuntimeError('Already reserved')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
 prior={o.component.name:list(o.transform2.asArray()) for o in b.root.occurrences}
 b.report('before-state.json',{'document':b.doc.name,'lid_pose':lid.transform2.asArray(),'root_poses':prior})
 stamp=datetime.datetime.now().strftime('%Y%m%d_%H%M%S')
 backup=os.path.join(FOLDER,'Before_Entry_USB_Reservation_'+stamp+'.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
 if not b.doc.save('Checkpoint before provisional female entry USB space reservation; exact adapter geometry unavailable'):raise RuntimeError('Checkpoint failed')
 params=[('entry_usb_reserved_length','50 mm'),('entry_usb_reserved_width','21 mm'),('entry_usb_reserved_height','10.2 mm'),('entry_usb_origin_x','wall_thickness'),('entry_usb_origin_y','60 mm'),('entry_usb_origin_z','25 mm'),('entry_usb_assumed_wire_access','15 mm'),('entry_usb_assumed_outside_plug_access','35 mm')]
 for n,e in params:b.p(n,e,'SPACE RESERVATION ONLY, NOT accurate female adapter geometry. Seller generic maximum 50x21x10 mm; female photo labels thickness 0.4 in=10.16 mm, rounded upward to10.2 for reservation. Female nose, housing profile, mount and cutout UNVERIFIED. Positions/access allowances are design assumptions.')
 c=b.newcomponent(NAME)
 f=b.box(c,'REFERENCE_ONLY_Generic_Listing_Maximum_Envelope_NOT_FOR_PRINT','entry_usb_origin_x','entry_usb_origin_y','entry_usb_origin_z','entry_usb_reserved_length','entry_usb_reserved_width','entry_usb_reserved_height')
 f.bodies.item(0).name='NONPHYSICAL_ENVELOPE_NOT_ADAPTER_GEOMETRY_NOT_FOR_PRINT'
 f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (Red)');c.opacity=.35
 p=b.plane(c,'PLANNED_LEFT_WALL_USB_ENTRY_DATUM_NO_CUTOUT','0 mm',c.yZConstructionPlane);p.isLightBulbOn=False
 mate(b,c,['0 mm','0 mm','0 mm'],'Entry_USB_Reference_Only_Fixed_To_Base')
 d.computeAll()
 # Only this nonphysical reservation is added. Existing physical geometry and
 # all previous root occurrence poses must remain unchanged.
 for o in b.root.occurrences:
  if o.component.name in prior and max(abs(a-z) for a,z in zip(prior[o.component.name],o.transform2.asArray()))>1e-6:raise RuntimeError('Existing assembly pose changed: '+o.component.name)
 mgr=adsk.fusion.TemporaryBRepManager.get();block=c.bRepBodies.item(0)
 def copy(body,m=None):
  q=mgr.copy(body)
  if m:mgr.transform(q,m)
  return q
 def hit(a,z):
  aa=a.boundingBox;zz=z.boundingBox
  if any(getattr(aa.maxPoint,k)<=getattr(zz.minPoint,k)+1e-8 or getattr(zz.maxPoint,k)<=getattr(aa.minPoint,k)+1e-8 for k in 'xyz'):return 0
  q=copy(a)
  if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection failed')
  return q.volume*1000 if q.faces.count else 0
 collisions=[];inv=lid.transform2;inv.invert()
 for o in b.root.occurrences:
  n=o.component.name
  if n==NAME or not o.isLightBulbOn or n.startswith(('SUPERSEDED_','RFID_CONNECTOR')):continue
  if o.component.bRepBodies.count:parts=[copy(q,o.transform2) for q in o.component.bRepBodies]
  else:parts=[copy(q,ch.transform2) for ch in o.childOccurrences for q in ch.component.bRepBodies]
  if n in ['Removable_Lid',PARENT,RING,RETAINER] or n.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_')):
   for q in parts:mgr.transform(q,inv)
  v=sum(hit(block,q) for q in parts)
  if v>.001:collisions.append({'part':n,'mm3':v})
 result={'reference_only':True,'accurate_adapter_model_created':False,'exact_SKU_STEP_or_mechanical_drawing_found':False,'published_generic_maximum_mm':[50,21,10],'female_seller_image_thickness_inch':.4,'reserved_envelope_mm':[50,21,10.2],'closed_reserved_bounds_mm':[[3,60,25],[53,81,35.2]],'modeled_existing_geometry_intersections':collisions,'provisional_bare_PCB_top_clearance_mm':12.4,'actual_populated_PCB_fit_verified':False,'adapter_removal_required_before_main_PCB_lift':True,'female_socket_projection_and_profile_unverified':True,'mount_created':False,'case_cutout_created':False,'electrical_connections_added':False,'existing_geometry_untouched':True,'existing_assembly_poses_preserved':True,'timeline_messages':check_health(d),'source':'https://www.amazon.com/dp/B08M5HXDSJ','seller_dimension_image':'seller-image-3.jpg','measurement_request_answer':'User asked to rely on product link; missing dimensions are not fabricated.'}
 b.report('reservation-validation.json',result)
 if collisions or check_health(d):raise RuntimeError('Reservation collides with modeled parts')
 d.attributes.add('EntryUSBReservation','built','Nonphysical maximum envelope only. Exact female model/mount/port remain unresolved; no case cut or electrical connection.')
 vp=b.app.activeViewport;vis=[]
 for o in b.root.occurrences:
  if o.component.name in ['Removable_Lid',PARENT,RING,RETAINER] or o.component.name.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_')):vis.append((o,o.isLightBulbOn));o.isLightBulbOn=False
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,2.5);cam.eye=adsk.core.Point3D.create(-10,-12,24);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=23;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'female-entry-space-reservation-NOT-A-PART-MODEL.png'),1800,1300)
 for o,v in vis:o.isLightBulbOn=v
 cam=vp.camera;cam.isSmoothTransition=False;cam.viewOrientation=adsk.core.ViewOrientations.IsoTopRightViewOrientation;cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
 if not b.doc.save('Reserve provisional female USB entry space only; exact Zovfam housing/socket dimensions and CAD unavailable; no final mount, case cutout or electrical connections'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_EntryUSB_SPACE_RESERVATION_ONLY_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Archive failed')
 b.report('delivery.json',{'document':b.doc.name,'archive':archive,'bytes':os.path.getsize(archive),'reference_component':NAME,'actual_model_and_mount_completed':False,'case_cutout_created':False,'electronics_and_firmware_preserved':True})
 print(json.dumps(result));print('Saved editable space reservation only; exact model, holder and port remain unverified and unbuilt.')
