"""Replace the hanging cradle with native floor/wall-supported printable features."""
import sys,os,json,math
sys.path.insert(0,os.path.dirname(os.path.dirname(__file__)))
from build_host import B as OldB,activate,adsk,check_health,MODEL,HOLDER,JOIN,CUT,profiles_extrude,appearance,holes
from build_audio import mate
FOLDER=os.path.dirname(__file__)
class B(OldB):
 def report(self,n,v):
  with open(os.path.join(FOLDER,n),'w') as f:json.dump(v,f,indent=2)
def yz_sketch(b,c,name,x):
 p=b.plane(c,name,x,c.yZConstructionPlane);s=c.sketches.add(p);s.name=name+'_Sketch'
 p0=s.sketchToModelSpace(adsk.core.Point3D.create(0,0,0));p1=s.sketchToModelSpace(adsk.core.Point3D.create(1,0,0));p2=s.sketchToModelSpace(adsk.core.Point3D.create(0,1,0))
 if abs(p1.z-p0.z+1)>1e-6 or abs(p2.y-p0.y-1)>1e-6:raise RuntimeError('Unexpected YZ sketch orientation')
 s.isComputeDeferred=True;return s
def four_yz(b,c,name,diam,x,length,op):
 s=yz_sketch(b,c,name,x)
 # A construction rectangle drives the verified 45.72 x 17.78 mm pattern.
 ls=b.rect(s,'-(host_origin_z+20.32 mm)','host_origin_y-48.26 mm','17.78 mm','45.72 mm')
 for ln in ls:ln.isConstruction=True
 for ln in ls:
  q=s.sketchCurves.sketchCircles.addByCenterRadius(ln.startSketchPoint,b.ev(diam)/2)
  s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(q.centerSketchPoint.geometry.x+.3,q.centerSketchPoint.geometry.y+.3,0)).parameter.expression=diam
 return profiles_extrude(b,c,name,s,length,op)
def gusset(b,c,name,y,width,ztop):
 # Fusion XZ sketch +Y points toward global -Z; plane normal is +Y.
 s=c.sketches.add(b.plane(c,name,'('+y+')-('+width+')',c.xZConstructionPlane));s.name=name+'_Sketch';s.isComputeDeferred=True
 q=s.sketchToModelSpace(adsk.core.Point3D.create(1,1,0));q0=s.sketchToModelSpace(adsk.core.Point3D.create(0,0,0))
 if abs(q.x-q0.x-1)>1e-6 or abs(q.z-q0.z+1)>1e-6:raise RuntimeError('Unexpected XZ sketch orientation')
 x='host_origin_x';depth='host_board_standoff';z='-('+ztop+')'
 pt=lambda a,v:adsk.core.Point3D.create(b.ev(a),b.ev(v),0)
 l1=s.sketchCurves.sketchLines.addByTwoPoints(pt(x,z),pt(x+'+'+depth,'('+z+')+'+depth))
 l2=s.sketchCurves.sketchLines.addByTwoPoints(l1.endSketchPoint,pt(x+'+'+depth,z))
 l3=s.sketchCurves.sketchLines.addByTwoPoints(l2.endSketchPoint,l1.startSketchPoint)
 s.geometricConstraints.addVertical(l2);s.geometricConstraints.addHorizontal(l3)
 s.sketchDimensions.addDistanceDimension(l3.startSketchPoint,l3.endSketchPoint,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,pt(x,z)).parameter.expression=depth
 s.sketchDimensions.addDistanceDimension(l2.startSketchPoint,l2.endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,pt(x,z)).parameter.expression=depth
 b.anchor(s,l1.startSketchPoint,x,z)
 return profiles_extrude(b,c,name,s,width,JOIN)
def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('Host5858Floor','built'):raise RuntimeError('Floor redesign already built')
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
 lid_was_grounded=lid.isGroundToParent
 b.report('before-state.json',{'lid_pose':lid.transform2.asArray(),'lid_visible':lid.isLightBulbOn,'document':b.doc.name})
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(os.path.join(FOLDER,'Before_Floor_Holder_BACKUP.f3d'))):raise RuntimeError('Backup failed')
 b.doc.save('Checkpoint before replacing hanging USB5858 cradle with floor-supported holder')
 # Retain the old construction as suppressed/hidden design history.
 for j in reversed(list(b.root.joints)):
  if j.name.startswith('USB5858_') and 'Rigid_To_Removable_Lid' in j.name:
   if not j.deleteMe():raise RuntimeError('Cannot remove obsolete USB-to-lid joint')
 for o in b.root.occurrences:
  if o.component.name==HOLDER or o.component.name.startswith('USB5858_Carrier_M2x8_Screw_'):
   o.isLightBulbOn=False;o.component.name='SUPERSEDED_'+o.component.name
 for f in list(b.component('Removable_Lid').features.extrudeFeatures)[::-1]:
  if f.name.startswith('USB5858_Carrier_Two_'):f.isSuppressed=True
 # Source bodies and existing four board screws remain unchanged; only their
 # assembly reference changes from the moving lid to the stationary base.
 c=b.component(MODEL);mate(b,c,['host_origin_x','host_origin_y','host_origin_z'],'USB5858_Floor_Model')
 for i,(x,y) in enumerate(holes(),1):
  c=b.component('USB5858_Board_M2x5_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  mate(b,c,['host_origin_x','host_origin_y-('+x+')','host_origin_z+('+y+')'],'USB5858_Floor_Board_Screw_'+str(i))
 for n,e in [('host_floor_panel_thickness','outside_length-wall_thickness-host_origin_x-host_board_standoff'),('host_floor_panel_bottom','floor_thickness'),('host_floor_frame_margin','host_holder_clearance+host_holder_wall'),('host_floor_panel_y','host_origin_y-host_board_length-host_floor_frame_margin'),('host_floor_panel_span','host_board_length+2*host_floor_frame_margin'),('host_floor_panel_top','host_origin_z+host_board_width+host_floor_frame_margin')]:
  b.p(n,e,'Floor-supported USB5858 holder. Integrated with case side wall and floor; 45-degree gussets avoid horizontal hanging posts. Verify printer/material and physical board/header fit.')
 base=b.component('Enclosure_Base')
 b.box(base,'USB5858_FloorToWall_Support_Panel','host_origin_x+host_board_standoff','host_floor_panel_y','floor_thickness','host_floor_panel_thickness','host_floor_panel_span','host_floor_panel_top-floor_thickness',JOIN)
 four_yz(b,base,'USB5858_Four_Source_Pattern_Mount_Posts','host_boss_diameter','host_origin_x','host_board_standoff',JOIN)
 for i,(x,y) in enumerate(holes(),1):
  gusset(b,base,'USB5858_Post_'+str(i)+'_45deg_Print_Support','host_origin_y-('+x+')+host_boss_diameter/2','host_boss_diameter','host_origin_z+('+y+')-host_boss_diameter/2')
 b.box(base,'USB5858_Lower_Cradle_Edge','host_origin_x','host_floor_panel_y','host_origin_z-host_floor_frame_margin','outside_length-wall_thickness-host_origin_x','host_floor_panel_span','host_holder_wall',JOIN)
 gusset(b,base,'USB5858_Lower_Edge_45deg_Print_Ramp','host_floor_panel_y+host_floor_panel_span','host_floor_panel_span','host_origin_z-host_floor_frame_margin')
 b.box(base,'USB5858_End_Cradle_Guide','host_origin_x','host_floor_panel_y','host_origin_z-host_holder_clearance','host_board_standoff','host_holder_wall','host_board_width+host_holder_clearance+host_floor_frame_margin',JOIN)
 b.box(base,'USB5858_Upper_Cradle_Edge','host_origin_x','host_floor_panel_y','host_origin_z+host_board_width+host_holder_clearance','host_board_standoff','host_floor_panel_span','host_holder_wall',JOIN)
 gusset(b,base,'USB5858_Upper_Edge_45deg_Print_Ramp','host_floor_panel_y+host_floor_panel_span','host_floor_panel_span','host_origin_z+host_board_width+host_holder_clearance')
 four_yz(b,base,'USB5858_Four_Horizontal_M2_Blind_Pilots','host_mount_pilot','host_origin_x','4 mm',CUT)
 d.computeAll()
 if base.bRepBodies.count!=1:raise RuntimeError('Base is not one connected printable solid')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 original=adsk.core.Matrix3D.create();original.setWithArray(json.load(open(os.path.join(FOLDER,'before-state.json')))['lid_pose'])
 if max(abs(x-y) for x,y in zip(original.asArray(),lid.transform2.asArray()))>1e-6:
  lid.transform2=original
  if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Preserve_User_Lid_Position_After_Detaching_USB_Holder'
  d.computeAll()
 # Detached rigid groups can reset the old presentation snapshot. Keep the
 # current valid lid position rather than rolling back the mounting redesign.
 lid.isGroundToParent=False
 d.computeAll()
 b.report('lid-presentation.json',{'original':original.asArray(),'current':lid.transform2.asArray(),'lid_preserved_and_visible':lid.isLightBulbOn})
 d.attributes.add('Host5858Floor','built','Integrated floor/wall cradle, four M2 board mounts, 45 degree support ramps. Remove host first before central PCB. No wiring/cutout.')
 print('Floor-supported cradle built into the single solid base; manufacturer board retained with four accessible screws. Hanging carrier and its lid bosses superseded.')
