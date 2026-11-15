"""Source-dimensioned D2F and provisional adjustable USB-shoulder detector."""
import os,sys,json
HERE=os.path.dirname(__file__)
sys.path.insert(0,os.path.dirname(HERE)+'/veml7700-open-mount')
from open_mount import B as ParentB,adsk,health,lidpart
from build_veml import NEW,JOIN,CUT,appearance
from build_audio import mate
MODEL='HARDWARE_D2F_PIN_PLUNGER_SOURCE_DIMENSIONS_FP_NOMINAL'
PLUNGER='HARDWARE_D2F_MOVING_PLUNGER_FREE_POSITION_NOMINAL'
class B(ParentB):
 def report(self,n,v):
  with open(HERE+'/'+n,'w',encoding='utf8') as f:json.dump(v,f,indent=2)

def params(b):
 values={'d2f_y':'entry_usb_origin_y+female_usb_width/2-4.35 mm','d2f_z':'entry_usb_origin_z-6.9 mm','d2f_mount_axis_x':'3.7 mm','d2f_free_height_NOMINAL':'6 mm','d2f_body_height':'6.5 mm','d2f_body_length':'12.8 mm','d2f_body_thickness':'5.8 mm','d2f_slot_travel':'3 mm','d2f_paddle_projection':'5.3 mm','d2f_flexure_thickness':'0.8 mm','d2f_plunger_stop_travel':'0.65 mm','d2f_nominal_click_travel':'0.5 mm','d2f_target_press_travel':'0.6 mm','d2f_paddle_top':'entry_usb_origin_z+1.1 mm','d2f_platform_z':'d2f_z-4.2 mm'}
 for n,e in values.items():b.p(n,e,'D2F USB insertion prototype. Source body/mount pattern; FP, USB shoulder position, flexure and stop require physical calibration. No electronics/code edits.')

def model():
 b=B();d=b.d;d.timeline.moveToEnd();params(b)
 c=b.newcomponent(MODEL)
 b.box(c,'D2F_Source_Body_12p8_by_6p5_by_5p8','d2f_mount_axis_x-5 mm','d2f_y','d2f_z','d2f_body_height','d2f_body_length','d2f_body_thickness')
 for i,(yy,dia) in enumerate([('d2f_y+3.15 mm','2.2 mm'),('d2f_y+9.65 mm','2 mm')],1):b.disk(c,'D2F_Source_Mount_Hole_'+str(i),'d2f_mount_axis_x',yy,'d2f_z',dia,'d2f_body_thickness',CUT)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 for i in range(3):
  f=b.box(c,'D2F_Straight_PCB_Terminal_'+str(i+1)+'_Source_Pitch_Nominal_Detail','d2f_mount_axis_x+1.5 mm',f'd2f_y+0.9 mm+{i}*5.08 mm-0.5 mm','d2f_z+2.7 mm','3.5 mm','1 mm','0.4 mm');f.bodies.item(0).appearance=appearance(b,'Steel - Satin')
 mate(b,c,['0 mm','0 mm','0 mm'],'D2F_Source_Body_Adjustable_Slotted_Mount')
 c=b.newcomponent(PLUNGER)
 b.box(c,'D2F_Plastic_Plunger_FP_6mm_ASSUMED_OP_5p5_Source','d2f_mount_axis_x-d2f_free_height_NOMINAL','d2f_y+3.75 mm','d2f_z+1.45 mm','d2f_free_height_NOMINAL-5 mm','1.2 mm','2.9 mm')
 c.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (White)');mate(b,c,['0 mm','0 mm','0 mm'],'D2F_Plastic_Plunger_Free_Pose_Reference')
 d.computeAll();print(json.dumps({'model_built':True,'health':health(d)}))

def mount():
 b=B();d=b.d;d.timeline.moveToEnd();base=b.component('Enclosure_Base')
 b.box(base,'D2F_Clearance_Pocket_Below_USB_Leaves_Socket_Untouched','-2 mm','d2f_y-0.3 mm','d2f_z-0.3 mm','11 mm','13.4 mm','8.5 mm',CUT)
 b.box(base,'D2F_Integral_Adjustment_Platform','-2 mm','d2f_y-1.2 mm','d2f_platform_z','10.5 mm','15.2 mm','1.2 mm',JOIN)
 for i,yy in enumerate(['d2f_y+3.15 mm','d2f_y+9.65 mm'],1):
  b.box(base,'D2F_M2_Adjustment_Slot_'+str(i),'d2f_mount_axis_x-d2f_slot_travel/2-1.2 mm',yy+'-1.2 mm','d2f_platform_z-0.1 mm','d2f_slot_travel+2.4 mm','2.4 mm','1.4 mm',CUT)
 b.box(base,'D2F_Integral_Flexure_Root','-d2f_paddle_projection','entry_usb_origin_y-1.5 mm','18 mm','d2f_paddle_projection+wall_thickness','24 mm','2 mm',JOIN)
 b.box(base,'D2F_Integral_Vertical_Flexure_Prototype','-d2f_paddle_projection','entry_usb_origin_y-1.5 mm','19.8 mm','d2f_flexure_thickness','24 mm','d2f_paddle_top-19.8 mm',JOIN)
 b.box(base,'D2F_USB_Plastic_Shoulder_Contact_Paddle_Below_Metal_Opening','-d2f_paddle_projection','entry_usb_origin_y+6.5 mm','d2f_paddle_top-2.3 mm','1 mm','8 mm','2.3 mm',JOIN)
 b.box(base,'D2F_Flexure_To_Plastic_Plunger_Contact_Finger','-d2f_paddle_projection+d2f_flexure_thickness-0.1 mm','d2f_y+3.35 mm','d2f_z+2.3 mm','d2f_mount_axis_x-d2f_free_height_NOMINAL+d2f_paddle_projection-d2f_flexure_thickness+0.1 mm','2 mm','1.2 mm',JOIN)
 for n,yy in [('Front','entry_usb_origin_y-0.5 mm'),('Rear','entry_usb_origin_y+19.5 mm')]:
  b.box(base,'D2F_Integral_Plunger_Travel_Stop_'+n,'-d2f_paddle_projection+d2f_flexure_thickness+d2f_plunger_stop_travel',yy,'d2f_platform_z','d2f_paddle_projection-d2f_flexure_thickness-d2f_plunger_stop_travel+wall_thickness','2 mm','d2f_z+3.5 mm-d2f_platform_z',JOIN)
 d.computeAll();print(json.dumps({'integral_platform_flexure_and_stops':True,'base_solids':base.bRepBodies.count,'health':health(d)}))

def fasteners():
 b=B();d=b.d;d.timeline.moveToEnd()
 for i,yy in enumerate(['d2f_y+3.15 mm','d2f_y+9.65 mm'],1):
  c=b.newcomponent('HARDWARE_D2F_M2x12_Screw_'+str(i)+'_NOMINAL')
  b.disk(c,'M2x12_Nominal_Shank','d2f_mount_axis_x',yy,'d2f_platform_z','2 mm','12 mm')
  b.disk(c,'M2_Head_Under_Slotted_Platform','d2f_mount_axis_x',yy,'d2f_platform_z-1.6 mm','3.5 mm','1.6 mm',JOIN)
  for q in c.bRepBodies:q.appearance=appearance(b,'Steel - Satin')
  mate(b,c,['0 mm','0 mm','0 mm'],'D2F_M2_Fastener_'+str(i))
  for name,z,od,ht in [('Spacer','d2f_platform_z+1.2 mm','4.5 mm','3 mm'),('Washer','d2f_z+5.8 mm','4.5 mm','0.3 mm'),('Nut','d2f_z+6.1 mm','4 mm','1.6 mm')]:
   c=b.newcomponent('HARDWARE_D2F_M2_'+name+'_'+str(i)+'_NOMINAL')
   b.disk(c,'Nominal_'+name+'_Round_Envelope','d2f_mount_axis_x',yy,z,od,ht,NEW,'2 mm' if name=='Nut' else '2.2 mm')
   for q in c.bRepBodies:q.appearance=appearance(b,'Steel - Satin')
   mate(b,c,['0 mm','0 mm','0 mm'],'D2F_M2_'+name+'_'+str(i))
 d.computeAll();d.attributes.add('D2FInsertion','prototype','Source D2F plunger. Adjustable slotted mount below femaleUSB; external integral shoulder paddle, flexure return, travel stops. Actual USB/FP/flexure calibration required. No firmware or netlist changes.')
 print(json.dumps({'hardware_built':True,'health':health(d)}))

def fasteners_snapshot():
 """Nominal purchased hardware as native editable BaseFeatures, not prints.
 Mount/flexure and source switch remain parametric sketches/extrusions.
 Regenerate these reference hardware solids if the placement parameters change.
 """
 b=B();d=b.d;d.timeline.moveToEnd();mgr=adsk.fusion.TemporaryBRepManager.get()
 for i,yy in enumerate(['d2f_y+3.15 mm','d2f_y+9.65 mm'],1):
  c=b.newcomponent('HARDWARE_D2F_M2x12_Assembly_'+str(i)+'_NOMINAL_SNAPSHOT')
  f=c.features.baseFeatures.add();f.name='Purchased_M2_Hardware_Reference_Snapshot_Not_Printed';f.startEdit()
  for name,z,od,ht,inner in [('Screw_Shank','d2f_platform_z','2 mm','12 mm',None),('Screw_Head','d2f_platform_z-1.6 mm','3.5 mm','1.6 mm',None),('Spacer','d2f_platform_z+1.2 mm','4.5 mm','3 mm','2.2 mm'),('Washer','d2f_z+5.8 mm','4.5 mm','0.3 mm','2.2 mm'),('Nut_Round_Envelope','d2f_z+6.1 mm','4.6 mm','1.6 mm','2 mm')]:
   x,y,zz=[b.ev(e) for e in ['d2f_mount_axis_x',yy,z]];r=b.ev(od)/2;h=b.ev(ht)
   p=adsk.core.Point3D.create(x,y,zz);q=adsk.core.Point3D.create(x,y,zz+h);t=mgr.createCylinderOrCone(p,r,q,r)
   if inner:
    ir=b.ev(inner)/2;cut=mgr.createCylinderOrCone(p,ir,q,ir)
    if not mgr.booleanOperation(t,cut,adsk.fusion.BooleanTypes.DifferenceBooleanType):raise RuntimeError('Hardware bore failed')
   body=c.bRepBodies.add(t,f);body.name=name+'_Nominal_Not_For_Print';body.appearance=appearance(b,'Steel - Satin')
  f.finishEdit();mate(b,c,['0 mm','0 mm','0 mm'],'D2F_M2_Hardware_Reference_'+str(i))
 d.computeAll();d.attributes.add('D2FInsertion','prototype','Source D2F and parametric integral fully-seated USB shoulder detector. Actual calibration required. Nominal purchased fasteners are BaseFeature snapshots; regenerate after parameter changes. Firmware/electronics unchanged.')
 print(json.dumps({'hardware_built':True,'nominal_hardware_basefeature_snapshots':True,'health':health(d)}))
