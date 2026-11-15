from review import *
from build_veml import NEW,JOIN,CUT,appearance
from build_audio import mate
from build_integral import yz_disk
MODEL='MFR_MIKROE_4999_Current_Limit_5_STEP_v101'
KEEPER='Click4999_REMOVABLE_PRINTED_RETAINER_M2x8'

def begin():
 b=B();d=b.d;d.timeline.moveToEnd();base=b.component('Enclosure_Base')
 if d.attributes.itemByName('PrintReview1115','orientation'):raise RuntimeError('Already reoriented')
 fs=[]
 for i in range(d.timeline.count-1,-1,-1):
  f=d.timeline.item(i).entity
  if f and hasattr(f,'isSuppressed') and not f.isSuppressed and (f.name.startswith(('OpenClick_','Click_Upper_','Click_Rear_')) or f.name=='Display_Header_Access_Window_Through_Click_Upper_Support'):
   f.isSuppressed=True;fs.append(f.name)
 for o in b.root.occurrences:
  if o.component.name.startswith('HARDWARE_Click_'):o.isLightBulbOn=False
 c=b.component(MODEL);before=[q.volume for q in c.bRepBodies]
 bs=adsk.core.ObjectCollection.create()
 for q in c.bRepBodies:bs.add(q)
 m=adsk.core.Matrix3D.create();m.setToRotation(math.pi,adsk.core.Vector3D.create(0,0,1),adsk.core.Point3D.create(0,0,0))
 inp=c.features.moveFeatures.createInput2(bs);inp.defineAsFreeMove(m);c.features.moveFeatures.add(inp).name='Click4999_Turn_Long_Header_Pins_Toward_Interior'
 bs=adsk.core.ObjectCollection.create()
 for q in c.bRepBodies:bs.add(q)
 inp=c.features.moveFeatures.createInput2(bs);inp.defineAsTranslateXYZ(b.v('2*click_x-click_source_board_thickness'),b.v('2*click_y+click_board_length'),b.v('0 mm'),False);c.features.moveFeatures.add(inp).name='Click4999_Preserve_Board_Outline_Position_After_HalfTurn'
 b.p('click_retainer_mid_z','60.5 mm','Keeps 45-degree wall braces above PCB25mm wiring budget and below lid/display.')
 b.p('click_retainer_clearance','0.3 mm','Nominal FDM fit, physical print tolerance unmeasured.')
 b.p('click_retainer_hole','2.4 mm','M2 screw clearance in separate printed retainer; not a hole in the electronic board.')
 b.p('click_retainer_pilot','1.6 mm','M2 blind pilot in integral base bosses. Actual screw/printed fit to verify.')
 d.computeAll();d.attributes.add('PrintReview1115','orientation','Whole manufacturer module rotated180deg aboutZ; long header pins inward; original solid shapes/volumes retained. Component side faces wall.')
 b.report('click-source-volume-before.json',before)
 print(json.dumps({'retired_features':len(fs),'health':health(d)}))

def base_mount():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.component('Enclosure_Base')
 for label,yy in [('Front','click_y-3.2 mm'),('Rear','click_y+click_board_length+3.2 mm')]:
  # XZ construction plane normal is -Y, hence negative extrusion to grow+Y.
  y0=yy+'-1 mm';end='click_x+1.5 mm';top='click_retainer_mid_z-2.5 mm';rootx='0.3 mm';rootz=top+'-('+end+'-'+rootx+')'
  s=b.sketch(c,'Click4999_'+label+'_45deg_Wall_Brace','-('+y0+')',c.xZConstructionPlane)
  def pt(x,z):return adsk.core.Point3D.create(b.ev(x),b.ev(z),0)
  ls=s.sketchCurves.sketchLines
  a=ls.addByTwoPoints(pt(rootx,rootz),pt(rootx,top));q=ls.addByTwoPoints(a.endSketchPoint,pt(end,top));r=ls.addByTwoPoints(q.endSketchPoint,a.startSketchPoint)
  s.geometricConstraints.addVertical(a);s.geometricConstraints.addHorizontal(q);s.geometricConstraints.addEqual(a,q);b.anchor(s,a.startSketchPoint,rootx,rootz)
  s.sketchDimensions.addDistanceDimension(a.startSketchPoint,a.endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,pt('1 mm',rootz)).parameter.expression=end+'-'+rootx
  b.extrude(c,'Click4999_'+label+'_Integral_45deg_Brace',s,'-2 mm',JOIN)
  b.box(c,'Click4999_'+label+'_Boss_Load_Spread_Plate','click_x-4 mm',yy+'-2.5 mm',top,'5.5 mm','5 mm','1 mm',JOIN)
  yz_disk(b,c,'Click4999_'+label+'_M2_Print_Boss','click_x-4 mm',yy,'click_retainer_mid_z','5 mm','5.5 mm',JOIN)
  yz_disk(b,c,'Click4999_'+label+'_M2_Blind_Pilot','click_x-4.5 mm',yy,'click_retainer_mid_z','click_retainer_pilot','6 mm',CUT)
 # Contact only the source's clear strip, away from soldered headers/ICs.
 b.box(c,'Click4999_Blank_Strip_Back_Bearing','0.3 mm','click_y+8 mm','click_retainer_mid_z-2 mm','click_x-click_source_board_thickness-click_retainer_clearance-0.3 mm','2 mm','4 mm',JOIN)
 for name,yy in [('Front','click_y-0.9 mm'),('Rear','click_y+click_board_length+0.3 mm')]:
  b.box(c,'Click4999_'+name+'_PCB_Edge_End_Stop','0.3 mm',yy,'click_retainer_mid_z-1 mm','click_x-0.3 mm','0.6 mm','2 mm',JOIN)
 d.computeAll();print(json.dumps({'base_solids':c.bRepBodies.count,'health':health(d)}))

def retainer():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.newcomponent(KEEPER)
 b.box(c,'Retainer_Flat_Printing_Crossbar','click_x+1.5 mm','click_y-6.2 mm','click_retainer_mid_z-2 mm','2 mm','click_board_length+12.4 mm','4 mm')
 for name,yy in [('Front','click_y-6.2 mm'),('Rear','click_y+click_board_length+0.2 mm')]:
  b.box(c,'Retainer_'+name+'_Wide_Screw_Ear','click_x+1.5 mm',yy,'click_retainer_mid_z-3 mm','2 mm','6 mm','6 mm',JOIN)
 b.box(c,'Retainer_Central_Front_Bearing_Spine','click_x+click_retainer_clearance','click_y+8 mm','click_z-1.8 mm','3.5 mm-click_retainer_clearance','2 mm','click_board_width+3.6 mm',JOIN)
 for name,zz in [('Bottom','click_z-1.8 mm'),('Top','click_z+click_board_width+click_retainer_clearance')]:
  b.box(c,'Retainer_'+name+'_Board_Edge_Capture','click_x-click_source_board_thickness-click_retainer_clearance','click_y+8 mm',zz,'click_source_board_thickness+3.5 mm+click_retainer_clearance','2 mm','1.5 mm',JOIN)
 for name,yy in [('Front','click_y-3.2 mm'),('Rear','click_y+click_board_length+3.2 mm')]:yz_disk(b,c,'Retainer_'+name+'_M2_Clearance','click_x+1.4 mm',yy,'click_retainer_mid_z','click_retainer_hole','2.2 mm',CUT)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (White)')
 mate(b,c,['0 mm','0 mm','0 mm'],'Click4999_Removable_Printed_Retainer')
 d.computeAll();print(json.dumps({'retainer_solids':c.bRepBodies.count,'volume_mm3':sum(q.volume*1000 for q in c.bRepBodies),'health':health(d)}))

def retire_and_correct_braces():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.component('Enclosure_Base');names=[]
 for f in list(c.features.extrudeFeatures)[::-1]:
  if not f.isSuppressed and (f.name.startswith('OpenClick_') or f.name in ['Click4999_Front_Integral_45deg_Brace','Click4999_Rear_Integral_45deg_Brace']):
   f.isSuppressed=True;names.append(f.name)
 print('Retired',names)
 for label,yy in [('Front','click_y-3.2 mm'),('Rear','click_y+click_board_length+3.2 mm')]:
  # Verified native XZ plane: normal +Y, sketch +Y points toward world -Z.
  end='click_x+1.5 mm';top='click_retainer_mid_z-2.5 mm';rootx='0.3 mm';rootz=top+'-('+end+'-'+rootx+')'
  s=b.sketch(c,'Click4999_'+label+'_Correct_45deg_Wall_Brace',yy+'-1 mm',c.xZConstructionPlane)
  def pt(x,z):return adsk.core.Point3D.create(b.ev(x),-b.ev(z),0)
  ls=s.sketchCurves.sketchLines;a=ls.addByTwoPoints(pt(rootx,rootz),pt(rootx,top));q=ls.addByTwoPoints(a.endSketchPoint,pt(end,top));r=ls.addByTwoPoints(q.endSketchPoint,a.startSketchPoint)
  s.geometricConstraints.addVertical(a);s.geometricConstraints.addHorizontal(q);s.geometricConstraints.addEqual(a,q);b.anchor(s,a.startSketchPoint,rootx,'-('+rootz+')')
  s.sketchDimensions.addDistanceDimension(a.startSketchPoint,a.endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,pt('1 mm',rootz)).parameter.expression=end+'-'+rootx
  b.extrude(c,'Click4999_'+label+'_CONNECTED_45deg_Brace',s,'2 mm',JOIN)
 d.computeAll();print(json.dumps({'base_solids':c.bRepBodies.count,'base_bodies':[(q.name,q.volume*1000,[[getattr(p,k)*10 for k in 'xyz'] for p in [q.boundingBox.minPoint,q.boundingBox.maxPoint]]) for q in c.bRepBodies],'health':health(d)}))
