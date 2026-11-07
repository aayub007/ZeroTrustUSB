"""Manufacturer Click geometry and integral mounts; mechanical document only."""
import os, sys, json, math
HERE=os.path.dirname(__file__)
sys.path.insert(0,os.path.join(os.path.dirname(HERE),'usb-switch-5871'))
from inspect_connector import B as PriorB, activate, adsk, check_health
from build_audio import appearance, mate
NEW=adsk.fusion.FeatureOperations.NewBodyFeatureOperation
JOIN=adsk.fusion.FeatureOperations.JoinFeatureOperation
CUT=adsk.fusion.FeatureOperations.CutFeatureOperation
MODEL='MFR_MIKROE_4999_Current_Limit_5_STEP_v101'

class B(PriorB):
 def report(self,n,v):
  with open(os.path.join(HERE,n),'w') as f:json.dump(v,f,indent=2)

def yz_disk(b,c,name,x,y,z,diam,length,op=NEW,inner=None):
 # YZ plane normal is +X; derive its sketch axes explicitly.
 s=b.sketch(c,name,x,c.yZConstructionPlane)
 origin=adsk.core.Point3D.create(b.ev(x),b.ev(y),b.ev(z))
 p=s.modelToSketchSpace(origin)
 q=s.sketchCurves.sketchCircles.addByCenterRadius(p,b.ev(diam)/2)
 zero=s.modelToSketchSpace(adsk.core.Point3D.create(b.ev(x),0,0))
 yy=s.modelToSketchSpace(adsk.core.Point3D.create(b.ev(x),1,0));zz=s.modelToSketchSpace(adsk.core.Point3D.create(b.ev(x),0,1))
 ex='('+y+')*'+str(round(yy.x-zero.x))+'+('+z+')*'+str(round(zz.x-zero.x))
 ey='('+y+')*'+str(round(yy.y-zero.y))+'+('+z+')*'+str(round(zz.y-zero.y))
 b.anchor(s,q.centerSketchPoint,ex,ey)
 s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(p.x+.2,p.y+.2,0)).parameter.expression=diam
 if inner:
  q=s.sketchCurves.sketchCircles.addByCenterRadius(q.centerSketchPoint,b.ev(inner)/2)
  s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(p.x+.3,p.y+.3,0)).parameter.expression=inner
 return b.extrude(c,name,s,length,op,2 if inner else 1)

def build_model():
 activate();b=B();d=b.d;c=b.component(MODEL)
 if c.bRepBodies.count:raise RuntimeError('Model already flattened/positioned')
 for n,e in [('click_x','14 mm'),('click_y','25 mm'),('click_z','24 mm'),('click_fit','0.3 mm'),('click_source_board_thickness','2.2200362 mm'),('click_board_width','25.4 mm'),('click_board_length','42.926 mm'),('click_rail_length','5 mm'),('click_rail_wall','1.5 mm'),('click_clamp_pilot','2 mm'),('click_clamp_screw_length','8 mm')]:
  b.p(n,e,'Current Limit 5 source CAD dimensions or provisional mount/clearance. Installed wiring and FDM tolerance require physical verification.')
 start=d.timeline.count
 sources=[]
 for o in b.root.allOccurrences:
  if o.fullPathName.startswith(MODEL+':'):
   for q in o.bRepBodies:sources.append((o.fullPathName,q))
 if not sources:raise RuntimeError('Imported STEP geometry missing')
 mgr=adsk.fusion.TemporaryBRepManager.get();bf=c.features.baseFeatures.add();bf.name='Unscaled_Manufacturer_STEP_Solids_No_Shape_Changes';bf.startEdit()
 volumes=[]
 for path,src in sources:
  q=c.bRepBodies.add(mgr.copy(src),bf);q.name=(path.split('+')[-1]+'_'+src.name)[:150];q.appearance=src.appearance;volumes.append(src.volume)
 bf.finishEdit()
 for o in c.occurrences:o.isLightBulbOn=False
 for mode in ['rotate','translate']:
  bodies=adsk.core.ObjectCollection.create()
  for q in c.bRepBodies:bodies.add(q)
  inp=c.features.moveFeatures.createInput2(bodies)
  if mode=='rotate':
   m=adsk.core.Matrix3D.create();m.setToRotation(math.pi/2,adsk.core.Vector3D.create(0,1,0),adsk.core.Point3D.create(0,0,0));inp.defineAsFreeMove(m)
  else:inp.defineAsTranslateXYZ(b.v('click_x'),b.v('click_y+3.81 mm'),b.v('click_z+24.129999160767 mm'),False)
  c.features.moveFeatures.add(inp).name='Click4999_'+mode+'_Editable_Placement'
 next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
 d.computeAll()
 b.report('model-provenance.json',{'source':'https://download.mikroe.com/documents/2d-3d-files/Current_Limit_5_click_2d_3d_files.zip','model':'Current_Limit_5_click_v101.step','body_count':len(volumes),'source_volumes_cm3':volumes,'mount_holes_verified':False,'unchanged_source_shape':True,'source_extent_mm':[25.779986,42.926001,18.6102],'board_outline_mm':[25.4,42.926],'assumed_mount_clearance_mm':0.3})
 b.stage(start,'CurrentLimit4999_Manufacturer_Model_And_Editable_Placement')
 print('Click model positioned; native STEP shapes preserved')

def mount():
 activate();b=B();d=b.d;base=b.component('Enclosure_Base');start=d.timeline.count
 if d.attributes.itemByName('Integral4999','mount'):raise RuntimeError('Mount already exists')
 # Two open channels touch only side edges beyond the modeled header rows.
 for label,z in [('Lower','click_z-click_fit-click_rail_wall'),('Upper','click_z+click_board_width+click_fit')]:
  b.box(base,'Click_'+label+'_Integral_Wall_Ledge','wall_thickness-0.5 mm','click_y+30 mm',z,'click_x-wall_thickness+2 mm','click_rail_length','click_rail_wall',JOIN)
  lipz=z if label=='Lower' else 'click_z+click_board_width-1.5 mm'
  b.box(base,'Click_'+label+'_Edge_Channel_Front_Lip','click_x+click_fit','click_y+30 mm',lipz,'click_rail_wall','click_rail_length','click_rail_wall+1.5 mm+click_fit',JOIN)
  # Rear support ends short of the board's underside.
  backz='click_z' if label=='Lower' else 'click_z+click_board_width-1.5 mm'
  b.box(base,'Click_'+label+'_Rear_Edge_Guide','wall_thickness-0.5 mm','click_y+30 mm',backz,'click_x-click_source_board_thickness-click_fit-wall_thickness+0.5 mm','click_rail_length','1.5 mm',JOIN)
 # Blank front margin is clamped without drilling this electronic board.
 for i,z in enumerate(['click_z+10 mm','click_z+18 mm'],1):
  yz_disk(b,base,'Click_Integral_Clamp_Boss_'+str(i),'wall_thickness-0.5 mm','click_y-2 mm',z,'7 mm','click_x-click_source_board_thickness-wall_thickness+0.5 mm',JOIN)
  yz_disk(b,base,'Click_Blind_M2p5_Pilot_'+str(i),'click_x-click_source_board_thickness-5 mm','click_y-2 mm',z,'click_clamp_pilot','5 mm',CUT)
  c=b.newcomponent('HARDWARE_Click_M2p5_Large_Washer_'+str(i)+'_8mmOD_NOMINAL')
  yz_disk(b,c,'Metal_Edge_Clamping_Washer','click_x','click_y-2 mm',z,'8 mm','1 mm',NEW,'2.7 mm')
  for q in c.bRepBodies:q.appearance=appearance(b,'Steel - Satin')
  mate(b,c,['0 mm','0 mm','0 mm'],'Click_Metal_Washer_'+str(i))
  c=b.newcomponent('HARDWARE_Click_M2p5x8_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  yz_disk(b,c,'Nominal_Shank','click_x+1 mm-click_clamp_screw_length','click_y-2 mm',z,'2.5 mm','click_clamp_screw_length')
  yz_disk(b,c,'Nominal_Pan_Head','click_x+1 mm','click_y-2 mm',z,'4.5 mm','1.7 mm',JOIN)
  for q in c.bRepBodies:q.appearance=appearance(b,'Steel - Satin')
  mate(b,c,['0 mm','0 mm','0 mm'],'Click_Clamp_Screw_'+str(i))
 # No separate printed stop. This contacts a bare edge with fit allowance.
 b.box(base,'Click_Rear_Integral_End_Stop','wall_thickness-0.5 mm','click_y+click_board_length+click_fit','click_z+10 mm','click_x-wall_thickness+0.5 mm','1.5 mm','5 mm',JOIN)
 d.computeAll()
 if base.bRepBodies.count!=1:raise RuntimeError('Base must be one body')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 b.stage(start,'CurrentLimit4999_Integral_Base_Channels_And_Metal_Edge_Clamps')
 d.attributes.add('Integral4999','mount','Integral wall channels, two removable nominal M2.5x8 screws and 8mm large washers; no invented PCB holes. Fit provisional. No separate printed bracket.')
 print('Integral base channels and metal edge clamps built; validation pending')
