"""Raised, removable wall-mounted cartridge for the provisional entry USB."""
import os,sys,json,datetime
sys.path.insert(0,os.path.dirname(__file__))
from add_visual_adapter import B,activate,adsk,check_health,MODEL,CUT,FOLDER
from build_audio import mate,pair,appearance
from rebuild_simple import profiles_extrude
NEW=adsk.fusion.FeatureOperations.NewBodyFeatureOperation
JOIN=adsk.fusion.FeatureOperations.JoinFeatureOperation
CRADLE='Entry_USB_Removable_Wall_Cradle_PROVISIONAL_FIT'
STRAP='Entry_USB_Removable_Top_Strap_PROVISIONAL_FIT'

def yzholes(b,c,name,x,z,ys,dia,length,op):
 s=b.sketch(c,name,x,c.yZConstructionPlane)
 ln=s.sketchCurves.sketchLines.addByTwoPoints(adsk.core.Point3D.create(-b.ev(z),b.ev(ys[0]),0),adsk.core.Point3D.create(-b.ev(z),b.ev(ys[1]),0));ln.isConstruction=True
 s.geometricConstraints.addVertical(ln);b.anchor(s,ln.startSketchPoint,'-('+z+')',ys[0])
 s.sketchDimensions.addDistanceDimension(ln.startSketchPoint,ln.endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,adsk.core.Point3D.create(-b.ev(z)-.3,b.ev(ys[0]),0)).parameter.expression='('+ys[1]+')-('+ys[0]+')'
 for p in [ln.startSketchPoint,ln.endSketchPoint]:
  q=s.sketchCurves.sketchCircles.addByCenterRadius(p,b.ev(dia)/2)
  s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(p.geometry.x+.2,p.geometry.y+.2,0)).parameter.expression=dia
 return profiles_extrude(b,c,name,s,length,op)

def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('RaisedEntryUSB','built'):raise RuntimeError('Already built')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 before={o.component.name:list(o.transform2.asArray()) for o in b.root.occurrences}
 backup=os.path.join(FOLDER,'Before_Raised_USB_Cradle_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S')+'.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
 if not b.doc.save('Checkpoint before raising entry USB and adding removable wall cradle'):raise RuntimeError('Checkpoint failed')
 start=d.timeline.count
 for n,e in [('entry_usb_cradle_floor','3 mm'),('entry_usb_cradle_side_fit','0.3 mm'),('entry_usb_cradle_wall_fit','0 mm'),('entry_usb_cradle_end_fit','0.3 mm'),('entry_usb_cradle_rail_width','5.7 mm'),('entry_usb_strap_width','8 mm'),('entry_usb_strap_thickness','3 mm'),('entry_usb_wall_screw_diameter','3 mm'),('entry_usb_wall_screw_length','10 mm'),('entry_usb_wall_clearance_hole','3.4 mm'),('entry_usb_wall_pilot','2.5 mm'),('entry_usb_strap_screw_diameter','2.5 mm'),('entry_usb_strap_screw_length','10 mm'),('entry_usb_strap_clearance_hole','2.9 mm'),('entry_usb_strap_pilot','2.1 mm')]:
  b.p(n,e,'Provisional FDM cartridge design. Verify physical adapter, thread-forming screw suitability and printed fit. No verified exact-SKU dimensions.')
 d.userParameters.itemByName('entry_usb_origin_z').expression='34 mm'
 d.userParameters.itemByName('entry_usb_origin_y').expression='79 mm'
 z='entry_usb_origin_z';y='entry_usb_origin_y';floor=z+'-entry_usb_cradle_floor';top=z+'+female_usb_height'
 # A separate cradle, printable on its flat underside, attaches to the left wall.
 c=b.newcomponent(CRADLE)
 b.box(c,'Cradle_Flat_Printing_Floor','wall_thickness+entry_usb_cradle_wall_fit',y+'-6 mm',floor,'33.5 mm','female_usb_width+12 mm','entry_usb_cradle_floor')
 for side,yy in [('Front',y+'-6 mm'),('Rear',y+'+female_usb_width+entry_usb_cradle_side_fit')]:
  b.box(c,side+'_Housing_Guide_Rail','7.2 mm',yy,z,'29.6 mm','entry_usb_cradle_rail_width','female_usb_height',JOIN)
 # Ears above the PCB plane; outside screws are accessible without removing PCB.
 for i,yy in enumerate([y+'-7.5 mm',y+'+22.5 mm'],1):
  b.box(c,'Wall_Attachment_Ear_'+str(i),'wall_thickness+entry_usb_cradle_wall_fit',yy,floor,'8 mm','7 mm','10 mm',JOIN)
 # Positive stops prevent the adapter walking fore/aft under insertion loads.
 b.box(c,'Socket_Shoulder_Front_Stop','5.5 mm',y+'-entry_usb_cradle_side_fit',floor,'1.7 mm','female_usb_width+2*entry_usb_cradle_side_fit','entry_usb_cradle_floor+female_usb_height',JOIN)
 holez=z+'+(female_usb_height+female_usb_socket_height)/2+female_usb_port_side_clearance'
 holey=y+'+(female_usb_width-female_usb_socket_width)/2-female_usb_port_side_clearance'
 b.box(c,'Cradle_Front_Socket_Passage','-('+holez+')',holey,'5.4 mm','female_usb_socket_height+2*female_usb_port_side_clearance','female_usb_socket_width+2*female_usb_port_side_clearance','1.9 mm',CUT,c.yZConstructionPlane)
 b.box(c,'Housing_Rear_Stop_Below_Terminal_Header','entry_usb_origin_x+female_usb_housing_end+entry_usb_cradle_end_fit',y+'-entry_usb_cradle_side_fit',z,'3 mm','female_usb_width+2*entry_usb_cradle_side_fit','1.7 mm',JOIN)
 wallcenters=[y+'-4 mm',y+'+26 mm'];wallz=z+'+2 mm'
 yzholes(b,c,'M3_Cradle_Blind_Pilots','wall_thickness+entry_usb_cradle_wall_fit',wallz,wallcenters,'entry_usb_wall_pilot','7.5 mm',CUT)
 base=b.component('Enclosure_Base')
 yzholes(b,base,'M3_Outside_Access_Wall_Clearance','-0.1 mm',wallz,wallcenters,'entry_usb_wall_clearance_hole','wall_thickness+0.2 mm',CUT)
 points=[('26 mm',y+'-3.15 mm'),('26 mm',y+'+female_usb_width+3.15 mm')]
 pair(b,c,'M2p5_Strap_Blind_Pilots',points,top+'-8 mm','entry_usb_strap_pilot','8 mm',CUT)
 c.bRepBodies.item(0).name='Single_Printable_Removable_USB_Cradle'
 c.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (Gray)')
 mate(b,c,['0 mm','0 mm','0 mm'],'Entry_USB_Cradle_Removable_M3_Wall_Attachment')
 strap=b.newcomponent(STRAP)
 b.box(strap,'Top_Strap_Plate','22 mm',y+'-6 mm',top,'entry_usb_strap_width','female_usb_width+12 mm','entry_usb_strap_thickness')
 pair(b,strap,'M2p5_Strap_Clearance_Holes',points,top,'entry_usb_strap_clearance_hole','entry_usb_strap_thickness',CUT)
 strap.bRepBodies.item(0).name='Single_Printable_Removable_Top_Strap';strap.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (Gray)')
 mate(b,strap,['0 mm','0 mm','0 mm'],'Entry_USB_Top_Strap_Removable_M2p5_Attachment')
 hardware=[]
 for i,yy in enumerate(wallcenters,1):
  screw=b.newcomponent('Entry_USB_Wall_M3x10_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  s=b.sketch(screw,'M3_Shank','0 mm',screw.yZConstructionPlane);b.circles(s,'-('+wallz+')',yy,['entry_usb_wall_screw_diameter']);b.extrude(screw,'M3_Nominal_Shank',s,'entry_usb_wall_screw_length')
  s=b.sketch(screw,'M3_Head','-2 mm',screw.yZConstructionPlane);b.circles(s,'-('+wallz+')',yy,['5.5 mm']);b.extrude(screw,'M3_Nominal_Head',s,'2 mm',JOIN)
  screw.bRepBodies.item(0).appearance=appearance(b,'Steel - Satin');mate(b,screw,['0 mm','0 mm','0 mm'],'Entry_USB_Wall_Fastener_'+str(i));hardware.append(screw.name)
 for i,(xx,yy) in enumerate(points,1):
  screw=b.newcomponent('Entry_USB_Strap_M2p5x10_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  bearing=top+'+entry_usb_strap_thickness'
  b.disk(screw,'M2p5_Nominal_Shank',xx,yy,bearing+'-entry_usb_strap_screw_length','entry_usb_strap_screw_diameter','entry_usb_strap_screw_length')
  b.disk(screw,'M2p5_Nominal_Head',xx,yy,bearing,'4.5 mm','1.6 mm',JOIN)
  screw.bRepBodies.item(0).appearance=appearance(b,'Steel - Satin');mate(b,screw,['0 mm','0 mm','0 mm'],'Entry_USB_Strap_Fastener_'+str(i));hardware.append(screw.name)
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if c.bRepBodies.count!=1 or strap.bRepBodies.count!=1 or base.bRepBodies.count!=1:raise RuntimeError('Print components must remain single solids')
 for o in b.root.occurrences:
  if o.component.name in before and o.component.name not in [MODEL]:
   if max(abs(a-zp) for a,zp in zip(before[o.component.name],o.transform2.asArray()))>1e-6:raise RuntimeError('Unrelated assembly pose changed '+o.component.name)
 b.stage(start,'Raised_USB_Removable_Wall_Cartridge')
 d.attributes.add('RaisedEntryUSB','built','Raised9mm, rearward19mm; two outside M3x10 screws retain removable cartridge; two M2.5x10 screws retain top strap. Actual PCB population and adapter fit unverified.')
 result={'document':b.doc.name,'adapter_raised_mm':9,'adapter_shift_rearward_mm':19,'adapter_underside_z_mm':34,'adapter_top_z_mm':44.2,'cradle_underside_z_mm':31,'bare_pcb_top_z_mm':12.6,'minimum_support_to_bare_pcb_vertical_gap_mm':18.4,'adapter_to_bare_pcb_gap_mm':21.4,'closed_clearance_checks_pending':True,'physical_adapter_fit_verified':False,'actual_populated_pcb_clearance_verified':False,'hardware':hardware,'timeline_messages':check_health(d),'unrelated_assembly_poses_preserved':True}
 b.report('raised-support-validation.json',result)
 print(json.dumps(result))
