"""Exact manufacturer solids; native editable lid-carried USB host cradle."""
import sys,os,json,math
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\audio-assembly')
from build_audio import AudioBuilder,activate,adsk,check_health,NEW,JOIN,CUT,pair,appearance
from rebuild_simple import circles_feature,profiles_extrude
FOLDER=os.path.dirname(__file__)
MODEL='MFR_Adafruit_5858_STEP_RevisionAndInstalledHeadersUnverified'
HOLDER='USB5858_Removable_Lid_Carrier'
class B(AudioBuilder):
 def report(self,n,v):
  with open(os.path.join(FOLDER,n),'w') as f:json.dump(v,f,indent=2)
def rotation():
 m=adsk.core.Matrix3D.create()
 m.setWithCoordinateSystem(adsk.core.Point3D.create(0,0,0),adsk.core.Vector3D.create(0,-1,0),adsk.core.Vector3D.create(0,0,1),adsk.core.Vector3D.create(-1,0,0))
 return m
def rotate(c):
 q=adsk.core.ObjectCollection.create()
 for body in c.bRepBodies:q.add(body)
 inp=c.features.moveFeatures.createInput2(q);inp.defineAsFreeMove(rotation())
 c.features.moveFeatures.add(inp).name='Orient_Source_X_Toward_Front_Source_Z_Inward'
def mate_lid(b,c,name,x='host_origin_x',y='host_origin_y',z='host_origin_z'):
 o=next(o for o in b.root.occurrences if o.component==c)
 lid=b.component('Removable_Lid');lo=next(o for o in b.root.occurrences if o.component==lid)
 ji=lid.jointOrigins.createInput(adsk.fusion.JointGeometry.createByPoint(lid.originConstructionPoint))
 ji.offsetX=b.v(x);ji.offsetY=b.v(y);ji.offsetZ=b.v(z)
 jo=lid.jointOrigins.add(ji);jo.name=name+'_Parametric_Lid_Origin';jo.isLightBulbOn=False
 inp=b.root.joints.createInput(adsk.fusion.JointGeometry.createByPoint(c.originConstructionPoint.createForAssemblyContext(o)),jo.createForAssemblyContext(lo));inp.setAsRigidJointMotion();inp.isFlipped=False
 b.root.joints.add(inp).name=name+'_Rigid_To_Removable_Lid'
def disk(b,c,name,z,diam,h,op):
 s=b.sketch(c,name,z);q=s.sketchCurves.sketchCircles.addByCenterRadius(s.originPoint,b.ev(diam)/2)
 s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(.3,.3,0)).parameter.expression=diam
 return profiles_extrude(b,c,name,s,h,op)
def holes():return [('2.54 mm','2.54 mm'),('48.26 mm','2.54 mm'),('2.54 mm','20.32 mm'),('48.26 mm','20.32 mm')]
def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('Host5858','built'):raise RuntimeError('Already built')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
 b.report('before-state.json',{'document':b.doc.name,'lid_pose':lid.transform2.asArray(),'lid_visible':lid.isLightBulbOn})
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(os.path.join(FOLDER,'Before_USB5858_BACKUP.f3d'))):raise RuntimeError('Backup failed')
 b.doc.save('Checkpoint before internal Adafruit 5858 manufacturer model and removable holder')
 params=[('host_origin_x','outside_length-8.5 mm'),('host_origin_y','100 mm'),('host_origin_z','20 mm'),('host_board_length','50.8 mm'),('host_board_width','22.86 mm'),('host_board_thickness','1.57 mm'),('host_holder_clearance','0.3 mm'),('host_holder_wall','1.5 mm'),('host_board_standoff','3 mm'),('host_back_thickness','2 mm'),('host_boss_diameter','4.5 mm'),('host_mount_pilot','1.6 mm'),('host_board_screw_diameter','2 mm'),('host_board_screw_length','5 mm'),('host_screw_head_diameter','3.5 mm'),('host_screw_head_height','1.6 mm'),('host_lid_screw_length','8 mm'),('host_lid_flange_thickness','3 mm'),('host_lid_boss_diameter','6 mm'),('host_lid_clearance_hole','2.2 mm'),('host_lid_boss_bottom','51 mm'),('host_lid_flange_bottom','host_lid_boss_bottom-host_lid_flange_thickness'),('host_future_plug_length','35 mm'),('host_future_plug_width','18 mm'),('host_future_plug_height','12 mm')]
 for n,e in params:b.p(n,e,'5858 manufacturer CAD board dimensions. Holder/fasteners/FDM fit and future plug envelope PROVISIONAL. Physical revision and installed headers unverified. Source +X maps case -Y; source +Y maps case +Z; source +Z maps case -X.')
 # Import only into a temporary unsaved inspection document, copy exact solids
 # without scaling, and close it. The enclosure remains in the existing document.
 scratch=b.app.importManager.importToNewDocument(b.app.importManager.createSTEPImportOptions(os.path.join(FOLDER,'5858-current.step')))
 sd=adsk.fusion.Design.cast(b.app.activeProduct);mgr=adsk.fusion.TemporaryBRepManager.get();copies=[]
 for o in sd.rootComponent.allOccurrences:
  for body in o.component.bRepBodies:
   q=mgr.copy(body);mgr.transform(q,o.transform2);copies.append((o.component.name+'__'+body.name,q))
 for body in sd.rootComponent.bRepBodies:copies.append((body.name,mgr.copy(body)))
 scratch.close(False);b.doc.activate()
 c=b.newcomponent(MODEL);bf=c.features.baseFeatures.add();bf.name='Unscaled_Manufacturer_STEP_Imported_Solids';bf.startEdit()
 for name,q in copies:c.bRepBodies.add(q,bf).name=name
 bf.finishEdit();rotate(c);mate_lid(b,c,'USB5858_Manufacturer_Model')
 b.report('manufacturer-import.json',{'bodies':len(copies),'source':'Adafruit_CAD_Parts/5858 USB Host FeatherWing','scaled':False,'source_bbox_mm':[-.41374,0,0,50.8,22.86,8.5]})
 c=b.newcomponent(HOLDER)
 b.box(c,'Carrier_Back_Plate','-host_holder_clearance-host_holder_wall','-host_holder_clearance-host_holder_wall','-host_board_standoff-host_back_thickness','host_board_length+2*(host_holder_clearance+host_holder_wall)','host_board_width+2*(host_holder_clearance+host_holder_wall)','host_back_thickness')
 circles_feature(b,c,'Four_Verified_Source_Hole_Bosses',holes(),'-host_board_standoff','host_boss_diameter','host_board_standoff',JOIN)
 # Three low walls surround the board. USB end intentionally stays open.
 for label,y in [('Lower','-host_holder_clearance-host_holder_wall'),('Upper','host_board_width+host_holder_clearance')]:
  b.box(c,'Cradle_'+label+'_Edge_Wall','-host_holder_clearance-host_holder_wall',y,'-host_board_standoff','host_board_length+2*(host_holder_clearance+host_holder_wall)','host_holder_wall','host_board_standoff',JOIN)
 b.box(c,'Cradle_Rear_End_Wall','host_board_length+host_holder_clearance','-host_holder_clearance-host_holder_wall','-host_board_standoff','host_holder_wall','host_board_width+2*(host_holder_clearance+host_holder_wall)','host_board_standoff',JOIN)
 circles_feature(b,c,'Four_M2_Blind_Pilots',holes(),'-4 mm','host_mount_pilot','4 mm',CUT)
 for label,x in [('Front','host_board_length-2.2 mm'),('Rear','-1.8 mm')]:
  b.box(c,label+'_Hanger_Offset_Bridge',x,'host_board_width+host_holder_clearance','-host_board_standoff-host_back_thickness','4 mm','2 mm','host_board_standoff+host_back_thickness+1.5 mm',JOIN)
  b.box(c,label+'_Hanger_Vertical_Strap',x,'host_board_width+host_holder_clearance','-1.5 mm','4 mm','host_lid_boss_bottom-host_origin_z-host_board_width-host_holder_clearance','3 mm',JOIN)
 rotate(c)
 # Feet remain under the lid lip, with screw heads accessible from below.
 for label,y in [('Rear','-2.2 mm'),('Front','-host_board_length-5.8 mm')]:
  b.box(c,label+'_Lid_Attachment_Flange','-6.5 mm',y,'host_lid_flange_bottom-host_origin_z','8 mm','8 mm','host_lid_flange_thickness',JOIN)
 feet=[('-3.5 mm','-host_board_length-3.8 mm'),('-3.5 mm','3.8 mm')]
 pair(b,c,'Carrier_Two_M2_Clearance_Holes',feet,'host_lid_flange_bottom-host_origin_z','host_lid_clearance_hole','host_lid_flange_thickness',CUT)
 c.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
 mate_lid(b,c,'USB5858_Removable_Carrier')
 # Native removable board screws, using the source mounting pattern.
 for i,(x,y) in enumerate(holes(),1):
  c=b.newcomponent('USB5858_Board_M2x5_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  disk(b,c,'M2_Nominal_Shank','host_board_thickness-host_board_screw_length','host_board_screw_diameter','host_board_screw_length',NEW)
  disk(b,c,'M2_Nominal_Head','host_board_thickness','host_screw_head_diameter','host_screw_head_height',JOIN)
  b.box(c,'Illustrative_Slot','-1.1 mm','-0.25 mm','host_board_thickness+host_screw_head_height-0.5 mm','2.2 mm','0.5 mm','0.5 mm',CUT)
  rotate(c);mate_lid(b,c,'USB5858_Board_Fastener_'+str(i),'host_origin_x','host_origin_y-('+x+')','host_origin_z+('+y+')')
 # Lid bosses and blind pilots; all cuts explicitly limited to the lid body.
 lc=b.component('Removable_Lid')
 points=[('host_origin_x-3.5 mm','host_origin_y-host_board_length-3.8 mm'),('host_origin_x-3.5 mm','host_origin_y+3.8 mm')]
 pair(b,lc,'USB5858_Carrier_Two_Lid_Bosses',points,'host_lid_boss_bottom','host_lid_boss_diameter','closed_height-lid_thickness-host_lid_boss_bottom',JOIN)
 pair(b,lc,'USB5858_Carrier_Two_Blind_M2_Pilots',points,'host_lid_boss_bottom','host_mount_pilot','5.5 mm',CUT)
 for i,(x,y) in enumerate(points,1):
  c=b.newcomponent('USB5858_Carrier_M2x8_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  disk(b,c,'M2_Upward_Shank','0 mm','host_board_screw_diameter','host_lid_screw_length',NEW)
  disk(b,c,'M2_Underside_Head','-host_screw_head_height','host_screw_head_diameter','host_screw_head_height',JOIN)
  b.box(c,'Illustrative_Underside_Slot','-1.1 mm','-0.25 mm','-host_screw_head_height','2.2 mm','0.5 mm','0.5 mm',CUT)
  mate_lid(b,c,'USB5858_Carrier_Fastener_'+str(i),x,y,'host_lid_flange_bottom')
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if max(abs(x-y) for x,y in zip(json.load(open(os.path.join(FOLDER,'before-state.json')))['lid_pose'],lid.transform2.asArray()))>1e-6:raise RuntimeError('Lid pose changed')
 d.attributes.add('Host5858','built','Unscaled manufacturer STEP; lid-carried internal holder, four board screws and two lid screws. No electrical connections or external cutout.')
 print('USB5858 model, cradle and six removable fasteners built. Timeline healthy; lid pose preserved.')
