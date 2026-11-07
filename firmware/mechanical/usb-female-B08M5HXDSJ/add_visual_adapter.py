"""Editable visual reconstruction; exact Zovfam dimensions remain unverified."""
import os,sys,json,datetime
sys.path.insert(0,os.path.dirname(__file__))
from reserve_entry import B as ReservationBuilder,activate,adsk,check_health,mate,appearance,NAME
FOLDER=os.path.dirname(__file__)
NEW=adsk.fusion.FeatureOperations.NewBodyFeatureOperation
CUT=adsk.fusion.FeatureOperations.CutFeatureOperation
MODEL='USB_A_Female_Terminal_Adapter_VISUAL_RECONSTRUCTION_FIT_UNVERIFIED'

class B(ReservationBuilder):
 def sketch(self,c,name,z='0 mm',base=None):
  if base is None:return super().sketch(c,name,z)
  plane=self.plane(c,name,z,base)
  s=c.sketches.add(plane);s.name=name+'_Sketch';s.isComputeDeferred=True
  return s

def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('FemaleUSBVisual','built'):raise RuntimeError('Visual adapter already built')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 prior={o.component.name:list(o.transform2.asArray()) for o in b.root.occurrences}
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 backup=os.path.join(FOLDER,'Before_Visual_Adapter_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S')+'.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
 if not b.doc.save('Checkpoint before replacing entry USB reservation display with provisional recognizable adapter model'):raise RuntimeError('Checkpoint failed')
 start=d.timeline.count
 for n,e in [('female_usb_length','50 mm'),('female_usb_width','21 mm'),('female_usb_height','10.2 mm'),('female_usb_socket_length','8 mm'),('female_usb_socket_width','14.5 mm'),('female_usb_socket_height','7 mm'),('female_usb_shell_wall','0.4 mm'),('female_usb_nose_length','6 mm'),('female_usb_taper_length','5 mm'),('female_usb_housing_end','34 mm'),('female_usb_terminal_start','39 mm'),('female_usb_terminal_pitch','3.5 mm')]:
  b.p(n,e,'VISUAL RECONSTRUCTION: dimensions/profiles are provisional design assumptions within seller maximum envelope, not exact Zovfam CAD. Socket and terminal details illustrative. Do not manufacture fitted mounts from this model.')
 c=b.newcomponent(MODEL)
 black=appearance(b,'Plastic - Matte (Black)');green=appearance(b,'Plastic - Matte (Green)');metal=appearance(b,'Steel - Satin')
 def box(n,x,y,z,l,w,h,op=NEW):return b.box(c,n,x,y,z,l,w,h,op)
 lo='(female_usb_width-female_usb_socket_width)/2'
 hi='(female_usb_width+female_usb_socket_width)/2'
 x0='female_usb_socket_length';x1=x0+'+female_usb_nose_length';x2=x1+'+female_usb_taper_length';xe='female_usb_housing_end'
 sections=[]
 for name,x,y,w in [('Narrow',x1,lo,'female_usb_socket_width'),('Wide',x2,'0 mm','female_usb_width')]:
  s=b.sketch(c,'Housing_Taper_'+name+'_Section',x,c.yZConstructionPlane)
  b.rect(s,'-female_usb_height',y,'female_usb_height',w);s.isComputeDeferred=False;sections.append(s)
 li=c.features.loftFeatures.createInput(NEW)
 for s in sections:li.loftSections.add(s.profiles.item(0))
 lf=c.features.loftFeatures.add(li);lf.name='Parametric_Housing_Taper_ASSUMED'
 for s in sections:s.isVisible=False
 box('Housing_Narrow_Nose',x0,lo,'0 mm','female_usb_nose_length','female_usb_socket_width','female_usb_height',adsk.fusion.FeatureOperations.JoinFeatureOperation)
 housing=box('Housing_Wide_Rear',x2,'0 mm','0 mm',xe+'-('+x2+')','female_usb_width','female_usb_height',adsk.fusion.FeatureOperations.JoinFeatureOperation).bodies.item(0)
 housing.appearance=black;housing.name='Black_Moulded_Housing_Profile_UNVERIFIED'
 z='(female_usb_height-female_usb_socket_height)/2'
 shell=box('Female_USB_A_Metal_Shell','0 mm',lo,z,'female_usb_socket_length','female_usb_socket_width','female_usb_socket_height').bodies.item(0);shell.appearance=metal
 # Mouth ends before the socket back wall. Only the socket occupies this region.
 box('Hollow_Female_Socket_Mouth','0 mm',lo+'+female_usb_shell_wall',z+'+female_usb_shell_wall','female_usb_socket_length-female_usb_shell_wall','female_usb_socket_width-2*female_usb_shell_wall','female_usb_socket_height-2*female_usb_shell_wall',CUT)
 shell.name='USB_A_Female_Shell_Illustrative_Not_Exact_Connector'
 tongue=box('USB_Insulating_Tongue','0.7 mm','(female_usb_width-12 mm)/2',z+'+1.5 mm','female_usb_socket_length-1.1 mm','12 mm','1.4 mm').bodies.item(0);tongue.appearance=black;tongue.name='USB_Female_Insulating_Tongue_Illustrative'
 # Terminal halves remain distinct bodies to communicate the detachable plug.
 neck=box('Terminal_Header_Green_Neck','female_usb_housing_end','(female_usb_width-17.5 mm)/2','2 mm','female_usb_terminal_start-female_usb_housing_end','17.5 mm','6 mm').bodies.item(0);neck.appearance=green;neck.name='Fixed_Terminal_Header_ASSUMED'
 plug=box('Detachable_Five_Way_Terminal_Block','female_usb_terminal_start','0 mm','0 mm','female_usb_length-female_usb_terminal_start','female_usb_width','female_usb_height').bodies.item(0);plug.appearance=green
 for i in range(5):
  yy='female_usb_width/2+'+str(i-2)+'*female_usb_terminal_pitch'
  b.disk(c,'Terminal_'+str(i+1)+'_Screw_Recess','female_usb_length-5 mm',yy,'female_usb_height-2.7 mm','2.8 mm','2.7 mm',CUT)
  # Wire entries open along +X. YZ plane: sketch X=-global Z, Y=global Y.
  b.box(c,'Terminal_'+str(i+1)+'_Wire_Entry_ASSUMED','-6.2 mm',yy+'-1.1 mm','female_usb_length','2.8 mm','2.2 mm','-3 mm',CUT,c.yZConstructionPlane)
 for i in range(5):
  yy='female_usb_width/2+'+str(i-2)+'*female_usb_terminal_pitch'
  screw=b.disk(c,'Terminal_'+str(i+1)+'_Nominal_Screw','female_usb_length-5 mm',yy,'female_usb_height-2.7 mm','2.4 mm','1.8 mm').bodies.item(0);screw.appearance=metal;screw.name='Terminal_Screw_'+str(i+1)+'_Illustrative'
  box('Terminal_'+str(i+1)+'_Screwdriver_Slot','female_usb_length-6.2 mm',yy+'-0.2 mm','female_usb_height-1.3 mm','2.4 mm','0.4 mm','0.4 mm',CUT)
 for i in range(4):
  q=box('USB_Contact_'+str(i+1)+'_Illustrative','1 mm','female_usb_width/2-4.15 mm+'+str(i)+'*2.5 mm',z+'+2.9 mm','5.8 mm','0.8 mm','0.12 mm').bodies.item(0);q.appearance=metal;q.name='USB_Contact_'+str(i+1)+'_Illustrative_No_Wiring'
 mate(b,c,['entry_usb_origin_x','entry_usb_origin_y','entry_usb_origin_z'],'Female_Entry_USB_Visual_To_Base')
 old=next(o for o in b.root.occurrences if o.component.name==NAME);old.isLightBulbOn=False
 d.computeAll()
 for o in b.root.occurrences:
  if o.component.name in prior and max(abs(a-z) for a,z in zip(prior[o.component.name],o.transform2.asArray()))>1e-6:raise RuntimeError('Existing assembly moved: '+o.component.name)
 if check_health(d):raise RuntimeError(str(check_health(d)))
 b.stage(start,'Female_USB_Adapter_Visual_Reconstruction_FIT_UNVERIFIED')
 d.attributes.add('FemaleUSBVisual','built','User authorized recognizable reconstruction. Exact source CAD unavailable; profile, socket and terminal subdimensions assumed. No wiring or case opening added.')
 occ=next(o for o in b.root.occurrences if o.component==c)
 bounds=occ.boundingBox
 report={'model':MODEL,'source_type':'native sketch/extrusion visual reconstruction, NOT downloaded manufacturer STEP','exact_Zovfam_geometry_verified':False,'mount_fit_verified':False,'case_cutout_added':False,'wiring_added':False,'old_red_reservation_hidden':True,'prior_poses_preserved':True,'timeline_messages':check_health(d),'bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [bounds.minPoint,bounds.maxPoint]],'solids':c.bRepBodies.count}
 b.report('visual-model-validation.json',report)
 # Focus on adapter with other geometry hidden for an unobstructed review image.
 vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 for o,v in vis:o.isLightBulbOn=(o==occ)
 vp=b.app.activeViewport;cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(2.8,7.05,3);cam.eye=adsk.core.Point3D.create(-3,2,7);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=7;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'female-adapter-visual-model.png'),1500,1100)
 for o,v in vis:o.isLightBulbOn=v
 # Leave an interior view so the replacement is immediately visible, lid unchanged.
 lidgroup=['Removable_Lid','Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP','Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified','NeoPixel1643_Removable_ThreeScrew_Retainer']
 for o in b.root.occurrences:
  if o.component.name in lidgroup or o.component.name.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_')):o.isLightBulbOn=False
 cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,2.5);cam.eye=adsk.core.Point3D.create(-10,-12,24);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.viewExtents=23;cam.isFitView=False;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'female-adapter-in-enclosure.png'),1800,1300)
 # Restore lid visibility rather than deleting or leaving it hidden.
 for o,v in vis:
  if o!=old:o.isLightBulbOn=v
 if not b.doc.save('Add recognizable provisional female USB adapter with black tapered housing, hollow socket and detachable green five-way terminal; red reservation hidden; exact fit unverified'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_FemaleAdapter_VISUAL_FIT_UNVERIFIED_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Export failed')
 report.update(document=b.doc.name,archive=archive)
 b.report('visual-model-validation.json',report)
 print(json.dumps(report))
