"""INA219 source STEP and source-pattern integral front service-band frame."""
from revise_click import *
import math
sys.path.insert(0,os.path.join(os.path.dirname(FOLDER),'usb-switch-5871'))
from build_mount import rear_holes
SOURCE='SOURCE_Adafruit904_STEMMA_QT_MANUFACTURER_STEP_RevisionUnconfirmed'
INA='Adafruit904_INA219_STEMMA_QT_MFR_STEP_TerminalHeightNominal'

def model():
 activate();b=B();d=b.d
 if any(c.name==INA for c in d.allComponents):raise RuntimeError('INA model exists')
 params=[('ina_x','90 mm'),('ina_y','27 mm'),('ina_board_bottom_z','22 mm'),('ina_source_length','25.4 mm'),('ina_source_width','20.32 mm'),('ina_pcb_thickness','1.57 mm'),('ina_terminal_height_nominal','8.5 mm'),('ina_mount_diameter','4.5 mm'),('ina_pilot_diameter','1.6 mm'),('ina_screw_length','6 mm')]
 for n,e in params:b.p(n,e,'Manufacturer source dimension or provisional installation/terminal/hardware allowance; physical revision not confirmed.')
 c=b.newcomponent(INA);sources=[]
 for o in b.root.allOccurrences:
  if o.fullPathName.startswith(SOURCE+':'):
   for q in o.bRepBodies:sources.append((o.component.name,q))
 mgr=adsk.fusion.TemporaryBRepManager.get();bf=c.features.baseFeatures.add();bf.name='Adafruit904_Unscaled_Manufacturer_STEP_Bodies';bf.startEdit();vol=[]
 for n,q in sources:
  p=c.bRepBodies.add(mgr.copy(q),bf);p.name='MFR_'+n+'_'+q.name;p.appearance=q.appearance;vol.append(q.volume)
 bf.finishEdit()
 # Source STEP omits J1. XY is from its exact rotated PCB footprint;
 # populated terminal height and detailed molding remain explicit assumptions.
 f=b.box(c,'J1_Source_Footprint_Terminal_HEIGHT_NOMINAL','9.1 mm','13.11 mm','ina_pcb_thickness','7 mm','7 mm','ina_terminal_height_nominal')
 f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (Green)')
 for i,x in enumerate(['10.9 mm','14.4 mm'],1):
  b.disk(c,'J1_Nominal_Screw_Recess_'+str(i),x,'16.51 mm','ina_pcb_thickness+ina_terminal_height_nominal-0.5 mm','2.8 mm','0.5 mm',CUT)
  f=b.disk(c,'J1_Nominal_Terminal_Screw_'+str(i),x,'16.51 mm','ina_pcb_thickness+ina_terminal_height_nominal-0.45 mm','2.4 mm','0.4 mm')
  f.bodies.item(0).appearance=appearance(b,'Steel - Satin')
 for label in ['rotate','translate']:
  bodies=adsk.core.ObjectCollection.create()
  for q in c.bRepBodies:bodies.add(q)
  inp=c.features.moveFeatures.createInput2(bodies)
  if label=='rotate':
   m=adsk.core.Matrix3D.create();m.setToRotation(-math.pi/2,adsk.core.Vector3D.create(1,0,0),adsk.core.Point3D.create(0,0,0));inp.defineAsFreeMove(m)
  else:inp.defineAsTranslateXYZ(b.v('ina_x'),b.v('ina_y'),b.v('ina_board_bottom_z+ina_source_width'),False)
  c.features.moveFeatures.add(inp).name='INA219_'+label+'_Editable_Placement'
 next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 b.report('ina219-model-provenance.json',{'source_STEP':'https://github.com/adafruit/Adafruit_CAD_Parts/tree/main/904%20INA219%20Stemma','source_PCB':'https://github.com/adafruit/Adafruit-INA219-Current-Sensor-PCB','source_body_count':len(sources),'source_volumes_cm3':vol,'source_step_size_mm':[25.4,20.32,4.54],'actual_revision_confirmed':False,'terminal_in_source_step':False,'terminal_XY_source_footprint_mm':[[9.1,13.11],[16.1,20.11]],'terminal_height_nominal_mm':8.5,'mount_holes_mm':json.load(open(FOLDER+'/source-pcb-geometry.json'))['mounts']})
 print('INA219 current QT source model built; terminal height and delivered revision explicitly unverified')

def mount():
 activate();b=B();d=b.d;base=b.component('Enclosure_Base');start=d.timeline.count
 if d.attributes.itemByName('PinAccessRevision','ina_mount'):raise RuntimeError('INA mount exists')
 # Columns and shoes are ahead of the provisional PCB edge, not through it.
 for i,x in enumerate(['ina_x+2.54 mm','ina_x+22.86 mm'],1):
  b.box(base,'INA219_Integral_Frame_Column_'+str(i),x+'-ina_mount_diameter/2','16 mm','floor_thickness','ina_mount_diameter','3 mm','ina_board_bottom_z+17.78 mm+ina_mount_diameter/2-floor_thickness',JOIN)
  b.box(base,'INA219_Front_Service_Band_Foot_'+str(i),x+'-ina_mount_diameter/2','12 mm','floor_thickness','ina_mount_diameter','7 mm','2 mm',JOIN)
 b.box(base,'INA219_Frame_Crossmember','ina_x+2.54 mm-ina_mount_diameter/2','16 mm','ina_board_bottom_z+13.5 mm','20.32 mm+ina_mount_diameter','3 mm','2 mm',JOIN)
 for row,z in enumerate(['ina_board_bottom_z+2.54 mm','ina_board_bottom_z+17.78 mm'],1):
  points=[('ina_x+2.54 mm',z),('ina_x+22.86 mm',z)]
  rear_holes(b,base,'INA219_Source_Pattern_Standoffs_Row_'+str(row),'16 mm',points,'ina_mount_diameter','ina_y-16 mm',JOIN)
  rear_holes(b,base,'INA219_M2_Blind_Pilots_Row_'+str(row),'ina_y-5 mm',points,'ina_pilot_diameter','5 mm',CUT)
  for col,(x,z) in enumerate(points,1):
   c=b.newcomponent('HARDWARE_INA219_M2x6_Screw_'+str(row)+'_'+str(col)+'_NOMINAL')
   y='ina_y+ina_pcb_thickness'
   rear_holes(b,c,'M2_Nominal_Shank',y+'-ina_screw_length',[(x,z)],'2 mm','ina_screw_length',NEW)
   rear_holes(b,c,'M2_Nominal_Pan_Head',y,[(x,z)],'3.5 mm','1.6 mm',JOIN)
   for q in c.bRepBodies:q.appearance=appearance(b,'Steel - Satin')
   mate(b,c,['0 mm','0 mm','0 mm'],'INA219_Source_Pattern_Fastener_'+str(row)+'_'+str(col))
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if base.bRepBodies.count!=1:raise RuntimeError('Base is not one body')
 b.stage(start,'INA219_Integral_Front_Frame_Source_Four_Hole_Pattern')
 d.attributes.add('PinAccessRevision','ina_mount','Provisional STEMMA QT four-hole source pattern, integral front service-band frame. No electronics/firmware edits. Revision and header/cable population unverified.')
 print('INA219 integral frame and four nominal M2 screws built')
