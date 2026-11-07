"""Source-based #1643 RGB ring and removable lid mounting, without wiring."""
import os,sys,json,math,xml.etree.ElementTree as ET
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\usb-host-5858')
from build_host import B as ParentB,activate,adsk,check_health,mate_lid,NEW,JOIN,CUT,profiles_extrude,appearance
FOLDER=os.path.dirname(__file__)
RING='Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified'
RETAINER='NeoPixel1643_Removable_ThreeScrew_Retainer'
class B(ParentB):
 def report(self,n,v):
  with open(os.path.join(FOLDER,n),'w') as f:json.dump(v,f,indent=2)
def source():
 board=ET.parse(os.path.join(FOLDER,'1643-RGB-ring12-revB.brd')).getroot().find('drawing/board')
 elements=[dict(q.attrib) for q in board.findall('elements/element')]
 return {'leds':[q for q in elements if q['name'].startswith('LED')],'passives':[q for q in elements if q['name'].startswith('C') or q['name']=='R1'],'pads':[q for q in elements if q['name'].startswith('JP')],'outer_diameter':36.83,'inner_diameter':23.368,'holes':[]}
def origin_disk(b,c,name,z,diam,h,op=NEW,inside=None):
 s=b.sketch(c,name,z)
 for d in [diam]+([inside] if inside else []):
  q=s.sketchCurves.sketchCircles.addByCenterRadius(s.originPoint,b.ev(d)/2)
  s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(.3,.3,0)).parameter.expression=d
 return b.extrude(c,name,s,h,op,2 if inside else 1)
def locations():return [('ring_mount_radius','0 mm'),('0 mm','ring_mount_radius'),('0 mm','-ring_mount_radius')]
def global_locations():return [('ring_x+ring_mount_radius','ring_y'),('ring_x','ring_y+ring_mount_radius'),('ring_x','ring_y-ring_mount_radius')]
def at_circle(b,c,name,x,y,z,d,h,op):
 s=b.sketch(c,name,z);b.circles(s,x,y,[d]);return profiles_extrude(b,c,name,s,h,op)
def add_source_holes(b,c,data):
 s=b.sketch(c,'SOURCE_Four_Connection_Pad_Drills_NOT_Mounting_Holes','0 mm')
 for p in data['pads']:
  q=s.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(float(p['x'])/10,float(p['y'])/10,0),.0508);q.isFixed=True
 return profiles_extrude(b,c,'SOURCE_Four_D1p016_Connection_Drills',s,'ring_pcb_thickness',CUT)
def model_part_box(b,c,p,z,l,w,h,label):
 # Transform the native sketch coordinates from the exact Eagle package pose.
 s=b.sketch(c,label,z);ang=math.radians(float(p.get('rot','R0').replace('R','')));x=float(p['x']);y=float(p['y']);ll=b.ev(l)*10;ww=b.ev(w)*10
 points=[]
 for u,v in [(-ll/2,-ww/2),(ll/2,-ww/2),(ll/2,ww/2),(-ll/2,ww/2)]:points.append(adsk.core.Point3D.create((x+u*math.cos(ang)-v*math.sin(ang))/10,(y+u*math.sin(ang)+v*math.cos(ang))/10,0))
 for i in range(4):s.sketchCurves.sketchLines.addByTwoPoints(points[i],points[(i+1)%4]).isFixed=True
 return b.extrude(c,label,s,h,NEW)
def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('NeoPixel1643','built'):raise RuntimeError('Already built')
 if any(j.name.startswith('USB5858_') and j.name.endswith('_Rigid_To_Removable_Lid') for j in b.root.joints):raise RuntimeError('Obsolete USB-to-lid constraint exists')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
 b.report('before-state.json',{'document':b.doc.name,'lid_pose':lid.transform2.asArray(),'display_origin_x':d.userParameters.itemByName('display_board_origin_x').expression})
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(os.path.join(FOLDER,'Before_NeoPixel1643_BACKUP.f3d'))):raise RuntimeError('Backup failed')
 if not b.doc.save('Checkpoint before source-based Adafruit1643 ring, lid opening and removable three-screw mount'):raise RuntimeError('Checkpoint failed')
 data=source();b.report('source-geometry.json',data)
 params=[('ring_x','122.2 mm'),('ring_y','60 mm'),('ring_pcb_od','36.83 mm'),('ring_pcb_id','23.368 mm'),('ring_pcb_thickness','1.57 mm'),('ring_led_height_ref','1.4 mm'),('ring_published_total_height','6.7 mm'),('ring_5050_size','5 mm'),('ring_opening_diameter','35.4 mm'),('ring_pcb_radial_clearance','0.3 mm'),('ring_collar_od','ring_pcb_od+2*ring_pcb_radial_clearance+2 mm'),('ring_pcb_back_z','closed_height-lid_thickness-ring_pcb_thickness'),('ring_retainer_thickness','2 mm'),('ring_retainer_od','39.4 mm'),('ring_retainer_id','25 mm'),('ring_mount_radius','22 mm'),('ring_boss_diameter','4.5 mm'),('ring_screw_clearance','2.2 mm'),('ring_pilot','1.6 mm'),('ring_pilot_depth','3.5 mm'),('ring_screw_length','5 mm'),('ring_screw_head_diameter','3.5 mm'),('ring_screw_head_height','1.6 mm'),('ring_pad_access_diameter','5.2 mm')]
 for n,e in params:
  b.p(n,e,'#1643 source PCB Rev B XY verified. PCB thickness and 5050 package height use #2643 manufacturer mechanical reference, NOT verified exact #1643 stack. Published total height 6.7 mm differs. Mounts/FDM fit nominal; no board mounting holes invented.')
 d.userParameters.itemByName('ring_pcb_back_z').expression='closed_height-ring_published_total_height-0.3 mm'
 # All existing display cutouts, mounts and the display assembly use this parameter.
 d.userParameters.itemByName('display_board_origin_x').expression='5.6 mm';d.computeAll()
 c=b.newcomponent(RING)
 f=origin_disk(b,c,'SOURCE_1643_RevB_Annular_PCB','0 mm','ring_pcb_od','ring_pcb_thickness',NEW,'ring_pcb_id');f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
 add_source_holes(b,c,data)
 # Reuse only the generic manufacturer mechanical package solids. The board,
 # electrical pads, resistor and capacitor positions come from #1643 itself.
 tmp=b.app.importManager.importToNewDocument(b.app.importManager.createSTEPImportOptions(os.path.join(FOLDER,'MFR_2643_RGBW_reference_NOT_1643.step')))
 sd=adsk.fusion.Design.cast(b.app.activeProduct);mgr=adsk.fusion.TemporaryBRepManager.get();leds=[]
 for o in sd.rootComponent.allOccurrences:
  if o.component.name=='WS28115050':
   for body in o.component.bRepBodies:
    q=mgr.copy(body);mgr.transform(q,o.transform2);leds.append(q)
 if len(leds)!=12:raise RuntimeError('Unexpected manufacturer reference LED count')
 for p in data['leds']:
  match=next((q for q in leds if abs((q.boundingBox.minPoint.x+q.boundingBox.maxPoint.x)*5-float(p['x']))<.001 and abs((q.boundingBox.minPoint.y+q.boundingBox.maxPoint.y)*5-float(p['y']))<.001),None)
  if not match:raise RuntimeError('RGBW mechanical reference LED position does not match exact #1643 CAD')
 tmp.close(False);b.doc.activate()
 bf=c.features.baseFeatures.add();bf.name='Twelve_5050_MFR2643_Package_Solids_Match1643_XY_HeightUnverified';bf.startEdit()
 for i,q in enumerate(leds,1):c.bRepBodies.add(q,bf).name='LED_'+str(i)+'_5050_Mechanical_Reference_Height_NotVerified'
 bf.finishEdit()
 for body in c.bRepBodies:
  if body.name.startswith('LED_'):body.appearance=appearance(b,'Plastic - Matte (White)')
 for p in data['passives']:
  f=model_part_box(b,c,p,'ring_pcb_thickness','1.6 mm','0.8 mm','0.8 mm','SOURCE_'+p['name']+'_0603_GenericHeightUnverified')
  f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
 mate_lid(b,c,'NeoPixel1643_Source_Model','ring_x','ring_y','ring_pcb_back_z')
 lc=b.component('Removable_Lid')
 at_circle(b,lc,'NeoPixel1643_Visible_Outside_Lid_Aperture','ring_x','ring_y','closed_height-lid_thickness','ring_opening_diameter','lid_thickness',CUT)
 s=b.sketch(lc,'NeoPixel1643_Front_PCB_Perimeter_Seat','ring_pcb_back_z+ring_pcb_thickness');b.circles(s,'ring_x','ring_y',['ring_collar_od','ring_opening_diameter'])
 b.extrude(lc,'NeoPixel1643_Front_PCB_Perimeter_Seat',s,'closed_height-lid_thickness-ring_pcb_back_z-ring_pcb_thickness',JOIN,2)
 # Two concentric circles form the shallow PCB centering collar.
 s=b.sketch(lc,'NeoPixel1643_Underside_Centering_Collar','ring_pcb_back_z');b.circles(s,'ring_x','ring_y',['ring_collar_od','ring_pcb_od+2*ring_pcb_radial_clearance'])
 b.extrude(lc,'NeoPixel1643_Underside_Centering_Collar',s,'ring_pcb_thickness',JOIN,2)
 for i,(x,y) in enumerate(global_locations(),1):
  at_circle(b,lc,'NeoPixel1643_Lid_M2_Boss_'+str(i),x,y,'ring_pcb_back_z','ring_boss_diameter','closed_height-lid_thickness-ring_pcb_back_z',JOIN)
  at_circle(b,lc,'NeoPixel1643_Blind_Pilot_'+str(i),x,y,'ring_pcb_back_z','ring_pilot','ring_pilot_depth',CUT)
 c=b.newcomponent(RETAINER)
 origin_disk(b,c,'Ring_Back_Clamp_Annulus','-ring_retainer_thickness','ring_retainer_od','ring_retainer_thickness',NEW,'ring_retainer_id')
 for label,x,y,l,w in [('Right','18 mm','-2 mm','4 mm','4 mm'),('Top','-2 mm','18 mm','4 mm','4 mm'),('Bottom','-2 mm','-ring_mount_radius','4 mm','4 mm')]:
  b.box(c,label+'_Clamp_Arm',x,y,'-ring_retainer_thickness',l,w,'ring_retainer_thickness',JOIN)
 for i,(x,y) in enumerate(locations(),1):
  at_circle(b,c,'Clamp_Ear_'+str(i),x,y,'-ring_retainer_thickness','ring_boss_diameter','ring_retainer_thickness',JOIN)
  at_circle(b,c,'Clamp_M2_Clearance_'+str(i),x,y,'-ring_retainer_thickness','ring_screw_clearance','ring_retainer_thickness',CUT)
 s=b.sketch(c,'Four_Source_Connection_Pad_Access_Notches','-ring_retainer_thickness')
 for p in data['pads']:
  q=s.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(float(p['x'])/10,float(p['y'])/10,0),b.ev('ring_pad_access_diameter')/2);q.isFixed=True
 profiles_extrude(b,c,'Four_Source_Connection_Pad_Access_Notches',s,'ring_retainer_thickness',CUT)
 c.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
 mate_lid(b,c,'NeoPixel1643_Removable_Retainer','ring_x','ring_y','ring_pcb_back_z')
 for i,(x,y) in enumerate(global_locations(),1):
  c=b.newcomponent('NeoPixel1643_M2x5_Clamp_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  origin_disk(b,c,'M2_Nominal_Shank','0 mm','2 mm','ring_screw_length')
  origin_disk(b,c,'M2_Nominal_Head','-ring_screw_head_height','ring_screw_head_diameter','ring_screw_head_height',JOIN)
  b.box(c,'Illustrative_Slotted_Head','-1.1 mm','-0.25 mm','-ring_screw_head_height','2.2 mm','0.5 mm','0.5 mm',CUT)
  mate_lid(b,c,'NeoPixel1643_Clamp_Screw_'+str(i),x,y,'ring_pcb_back_z-ring_retainer_thickness')
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 state=json.load(open(os.path.join(FOLDER,'before-state.json')))
 if max(abs(x-y) for x,y in zip(state['lid_pose'],lid.transform2.asArray()))>1e-6:raise RuntimeError('Lid presentation moved unexpectedly')
 d.attributes.add('NeoPixel1643','built','Source-based exact #1643 PCB/LED XY; generic manufacturer 5050 solids mechanically checked. Removable 3xM2 clamp. No wiring.')
 print('Source-based #1643 ring, outside-visible lid aperture, centering collar and removable three-screw retainer built. Display moved left; lid remains free.')
