"""Removable rear-wall open carrier, preserving main-PCB population space."""
import os,sys,json
sys.path.insert(0,os.path.dirname(__file__))
from build_switch import B,activate,adsk,check_health,FOLDER,MODEL,data
from build_audio import mate,appearance
from rebuild_simple import profiles_extrude,circles_feature
NEW=adsk.fusion.FeatureOperations.NewBodyFeatureOperation
JOIN=adsk.fusion.FeatureOperations.JoinFeatureOperation
CUT=adsk.fusion.FeatureOperations.CutFeatureOperation
HOLDER='5871_Removable_RearWall_Open_Carrier_FIT_PROVISIONAL'
KEEP='5871_USB_C_SERVICE_SPACE_ASSUMED_NOT_PHYSICAL'

def mounts():return [('switch_x+2.54 mm','switch_y+2.54 mm'),('switch_x+17.78 mm','switch_y+2.54 mm'),('switch_x+2.54 mm','switch_y+20.32 mm'),('switch_x+17.78 mm','switch_y+20.32 mm')]
def rear_holes(b,c,name,plane_y,points,dia,length_world,op):
 sign=1 if c.xZConstructionPlane.geometry.normal.y>0 else -1
 s=b.sketch(c,name,'('+plane_y+')*'+str(sign),c.xZConstructionPlane)
 # Derive native sketch-axis signs rather than assuming the XZ orientation.
 dx=s.modelToSketchSpace(adsk.core.Point3D.create(1,b.ev(plane_y),0)).x
 dz=s.modelToSketchSpace(adsk.core.Point3D.create(0,b.ev(plane_y),1)).y
 if len(points)==2:
  (x1,z1),(x2,z2)=points
  ln=s.sketchCurves.sketchLines.addByTwoPoints(adsk.core.Point3D.create(b.ev(x1)*dx,b.ev(z1)*dz,0),adsk.core.Point3D.create(b.ev(x2)*dx,b.ev(z2)*dz,0));ln.isConstruction=True;s.geometricConstraints.addHorizontal(ln)
  b.anchor(s,ln.startSketchPoint,'('+x1+')*'+str(dx),'('+z1+')*'+str(dz))
  s.sketchDimensions.addDistanceDimension(ln.startSketchPoint,ln.endSketchPoint,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,adsk.core.Point3D.create(b.ev(x1)*dx,b.ev(z1)*dz+.3,0)).parameter.expression='('+x2+')-('+x1+')'
  for pt in [ln.startSketchPoint,ln.endSketchPoint]:
   q=s.sketchCurves.sketchCircles.addByCenterRadius(pt,b.ev(dia)/2);s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(pt.geometry.x+.2,pt.geometry.y+.2,0)).parameter.expression=dia
 else:
  x,z=points[0];b.circles(s,'('+x+')*'+str(dx),'('+z+')*'+str(dz),[dia])
 return profiles_extrude(b,c,name,s,'('+length_world+')*'+str(sign),op)

def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('Switch5871','mount'):raise RuntimeError('Already mounted')
 if not d.attributes.itemByName('Switch5871','model'):raise RuntimeError('Source model missing')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 b.report('before-mount-state.json',{'document':b.doc.name,'poses':{o.component.name:list(o.transform2.asArray()) for o in b.root.occurrences}})
 if not b.doc.save('Checkpoint before removable #5871 rear-wall open carrier'):raise RuntimeError('Checkpoint failed')
 start=d.timeline.count
 params=[('switch_carrier_thickness','3 mm'),('switch_post_height','4.5 mm'),('switch_post_diameter','4.5 mm'),('switch_mount_pilot','1.6 mm'),('switch_board_screw_diameter','2 mm'),('switch_board_screw_length','6 mm'),('switch_wall_screw_diameter','3 mm'),('switch_wall_screw_length','10 mm'),('switch_wall_clearance','3.4 mm'),('switch_wall_pilot','2.5 mm'),('switch_future_plug_length','35 mm'),('switch_future_plug_width','16 mm'),('switch_future_plug_height','12 mm'),('switch_header_service_depth','8 mm')]
 for n,e in params:b.p(n,e,'Provisional mechanical mounting, fastener or service allowance; exact PCB mounting pattern from manufacturer CAD. Verify actual screw, header and cable dimensions.')
 floor='switch_z-switch_post_height-switch_carrier_thickness';post='switch_z-switch_post_height'
 c=b.newcomponent(HOLDER)
 b.box(c,'Carrier_Left_Rail','switch_x-3.5 mm','switch_y-3.2 mm',floor,'3.2 mm','outside_width-wall_thickness-switch_y+3.2 mm','switch_carrier_thickness')
 b.box(c,'Carrier_Right_Rail','switch_x+20.62 mm','switch_y-3.2 mm',floor,'3.2 mm','outside_width-wall_thickness-switch_y+3.2 mm','switch_carrier_thickness')
 # Join both rails, leaving a large central opening for solder/header access.
 for n,y in [('Front','switch_y-3.2 mm'),('Rear','switch_y+23.16 mm')]:
  b.box(c,'Carrier_'+n+'_Crossmember','switch_x-3.5 mm',y,floor,'27.32 mm','3 mm','switch_carrier_thickness',JOIN)
 for i,(x,y) in enumerate(mounts(),1):
  xx='switch_x-0.3 mm' if i in [1,3] else 'switch_x+15.53 mm'
  b.box(c,'Corner_Post_Support_'+str(i),xx,y+'-switch_post_diameter/2',floor,'5.09 mm','switch_post_diameter','switch_carrier_thickness',JOIN)
 circles_feature(b,c,'Four_Source_Pattern_M2_Posts',mounts(),post,'switch_post_diameter','switch_post_height',JOIN)
 circles_feature(b,c,'Four_Blind_M2_Pilots',mounts(),'switch_z-5 mm','switch_mount_pilot','5 mm',CUT)
 wallpoints=[('switch_x-3.5 mm',floor+'+6 mm'),('switch_x+23.8 mm',floor+'+6 mm')]
 for i,(x,z) in enumerate(wallpoints,1):
  b.box(c,'Rear_Wall_Attachment_Ear_'+str(i),x+'-3.5 mm','outside_width-wall_thickness-8 mm',floor,'7 mm','8 mm','12 mm',JOIN)
 rear_holes(b,c,'Two_M3_Blind_Thread_Forming_Pilots','outside_width-wall_thickness-7.5 mm',wallpoints,'switch_wall_pilot','7.5 mm',CUT)
 base=b.component('Enclosure_Base')
 rear_holes(b,base,'5871_Two_Rear_Wall_Clearance_Holes','outside_width-wall_thickness-0.1 mm',wallpoints,'switch_wall_clearance','wall_thickness+0.2 mm',CUT)
 if c.bRepBodies.count!=1:raise RuntimeError('Carrier must be one printable body')
 c.bRepBodies.item(0).name='Single_Printable_Open_Carrier_5871';c.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (Gray)')
 mate(b,c,['0 mm','0 mm','0 mm'],'5871_Removable_RearWall_Carrier_Attachment')
 for i,(x,y) in enumerate(mounts(),1):
  screw=b.newcomponent('5871_Board_M2x6_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  top='switch_z+switch_pcb_thickness+0.035 mm'
  b.disk(screw,'M2_Nominal_Shank',x,y,top+'-switch_board_screw_length','switch_board_screw_diameter','switch_board_screw_length')
  b.disk(screw,'M2_Nominal_Pan_Head',x,y,top,'3.5 mm','1.6 mm',JOIN)
  screw.bRepBodies.item(0).appearance=appearance(b,'Steel - Satin');mate(b,screw,['0 mm','0 mm','0 mm'],'5871_Removable_Board_Fastener_'+str(i))
 for i,p in enumerate(wallpoints,1):
  screw=b.newcomponent('5871_RearWall_M3x10_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  rear_holes(b,screw,'M3_Nominal_Shank','outside_width-switch_wall_screw_length',[p],'switch_wall_screw_diameter','switch_wall_screw_length',NEW)
  rear_holes(b,screw,'M3_Nominal_Pan_Head','outside_width',[p],'5.5 mm','2 mm',JOIN)
  screw.bRepBodies.item(0).appearance=appearance(b,'Steel - Satin');mate(b,screw,['0 mm','0 mm','0 mm'],'5871_RearWall_Fastener_'+str(i))
 keep=b.newcomponent(KEEP)
 # Connector nose from aligned manufacturer solid is local Y=-1.1400mm.
 b.box(keep,'Unverified_USB_C_Plug_And_Cable_Approach','switch_x+10.16 mm-switch_future_plug_width/2','switch_y-1.14 mm-switch_future_plug_length','switch_z+switch_pcb_thickness+1.6 mm-switch_future_plug_height/2','switch_future_plug_width','switch_future_plug_length','switch_future_plug_height')
 ko=mate(b,keep,['0 mm','0 mm','0 mm'],'5871_Provisional_Service_Envelope');ko.isLightBulbOn=False
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if base.bRepBodies.count!=1:raise RuntimeError('Base must remain one printable body')
 b.stage(start,'Adafruit5871_Removable_Open_Carrier_And_Fasteners')
 d.attributes.add('Switch5871','mount','Separate rear-wall carrier: M3x10 outside screws, M2x6 board screws at actual source mounting pattern. Wiring not added. PCB population/header/cable fit unverified.')
 print('Manufacturer-pattern removable carrier and nominal fasteners built. Closed geometry and service-space validation next.')
