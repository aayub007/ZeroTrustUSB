import os,sys,json,math
HERE=os.path.dirname(__file__)
OLD=os.path.dirname(HERE)+'/print-review-20261115'
sys.path.insert(0,OLD)
import finish_review as f
from fix_click import MODEL,KEEPER,NEW,JOIN,CUT,yz_disk,appearance,health,adsk
class B(f.B):
 def report(self,n,v):
  with open(HERE+'/'+n,'w') as fp:json.dump(v,fp,indent=2)

def base():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.component('Enclosure_Base')
 b.p('click_front_screw_y','5 mm','Front retainer support relocated clear of terminal wire-entry path. Other module and screw positions unchanged.')
 b.p('click_terminal_service_length','17 mm','Nominal unobstructed -Y terminal approach; actual wire/plug dimensions unmeasured.')
 b.box(c,'TERMINAL_ACCESS_Remove_Obstructing_Front_Support_Only','wall_thickness','18.7 mm','27.9 mm','34 mm-wall_thickness','6.1 mm','35.2 mm',CUT)
 # Native XZ plane is +Y normal, and its sketch Y axis is world -Z.
 s=b.sketch(c,'TERMINAL_ACCESS_Relocated_Front_45deg_Brace','click_front_screw_y-0.6 mm',c.xZConstructionPlane)
 def pt(x,z):return adsk.core.Point3D.create(b.ev(x),-b.ev(z),0)
 ls=s.sketchCurves.sketchLines;a=ls.addByTwoPoints(pt('0.3 mm','28.3 mm'),pt('0.3 mm','58 mm'));q=ls.addByTwoPoints(a.endSketchPoint,pt('30 mm','58 mm'));r=ls.addByTwoPoints(q.endSketchPoint,a.startSketchPoint)
 s.geometricConstraints.addVertical(a);s.geometricConstraints.addHorizontal(q);s.geometricConstraints.addEqual(a,q);b.anchor(s,a.startSketchPoint,'0.3 mm','-28.3 mm')
 s.sketchDimensions.addDistanceDimension(a.startSketchPoint,a.endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,pt('1 mm','30 mm')).parameter.expression='29.7 mm'
 b.extrude(c,'TERMINAL_ACCESS_Front_Brace_At_Case_Front',s,'1.2 mm',JOIN)
 b.box(c,'TERMINAL_ACCESS_Front_Boss_Load_Plate','22 mm','click_front_screw_y-2.5 mm','57.8 mm','8 mm','5 mm','1.2 mm',JOIN)
 yz_disk(b,c,'TERMINAL_ACCESS_Front_M2_Boss','22 mm','click_front_screw_y','click_retainer_mid_z','5 mm','8 mm',JOIN)
 yz_disk(b,c,'TERMINAL_ACCESS_Front_M2_Blind_Pilot','24 mm','click_front_screw_y','click_retainer_mid_z','click_retainer_pilot','6 mm',CUT)
 d.computeAll();print(json.dumps({'stage':'base','body_count':c.bRepBodies.count,'lumps':c.bRepBodies.item(0).lumps.count,'health':health(d)}))

def retainer():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.component(KEEPER)
 b.box(c,'TERMINAL_ACCESS_Remove_Old_Retainer_Front_Ear','29.9 mm','18.7 mm','57.4 mm','2.2 mm','6.1 mm','6.2 mm',CUT)
 b.box(c,'TERMINAL_ACCESS_Retainer_Extension_To_Relocated_Screw','30 mm','click_front_screw_y-3 mm','58.5 mm','2 mm','24.9 mm-(click_front_screw_y-3 mm)','4 mm',JOIN)
 b.box(c,'TERMINAL_ACCESS_New_Front_Screw_Ear','30 mm','click_front_screw_y-3 mm','57.5 mm','2 mm','6 mm','6 mm',JOIN)
 yz_disk(b,c,'TERMINAL_ACCESS_New_Front_M2_Clearance','29.9 mm','click_front_screw_y','click_retainer_mid_z','click_retainer_hole','2.2 mm',CUT)
 # End stop moved onto the retainer, above the green terminal's entire body.
 b.box(c,'TERMINAL_ACCESS_Board_Edge_Stop_Above_Terminal','click_x-click_source_board_thickness','24.1 mm','61 mm','32 mm-(click_x-click_source_board_thickness)','0.6 mm','1.5 mm',JOIN)
 hw=b.component('HARDWARE_Click_Retainer_M2x8_Front_NOMINAL_NOT_FOR_PRINT');bs=adsk.core.ObjectCollection.create()
 for q in hw.bRepBodies:bs.add(q)
 inp=hw.features.moveFeatures.createInput2(bs);inp.defineAsTranslateXYZ(b.v('0 mm'),b.v('click_front_screw_y-(click_y-3.2 mm)'),b.v('0 mm'),False);hw.features.moveFeatures.add(inp).name='TERMINAL_ACCESS_Front_Screw_Follows_Relocated_Hole'
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (White)')
 d.computeAll();print(json.dumps({'stage':'retainer','body_count':c.bRepBodies.count,'lumps':c.bRepBodies.item(0).lumps.count,'health':health(d)}))

def verify():
 b=B();mgr=adsk.fusion.TemporaryBRepManager.get();ps=f.prior.items(b);rows=[];hits=[]
 original=json.load(open(HERE+'/click-bodies.json'));live=list(b.component(MODEL).bRepBodies)
 if len(original)!=len(live):raise RuntimeError('Electronic module body count changed')
 pose_error=max(abs(getattr(p,k)*10-row['bbox_mm'][i][j]) for row,q in zip(original,live) for i,p in enumerate([q.boundingBox.minPoint,q.boundingBox.maxPoint]) for j,k in enumerate('xyz'))
 if pose_error>1e-6:raise RuntimeError('Electronic module placement changed')
 for name,lo,hi in [('Green terminal -Y plug wire approach',[17.2799637,8.0622656,47.6359906],[28.029964,25.0622656,59.7640034]),('Green terminal screw approach -X',[2,24.5622656,47.6359906],[17.7799637,31.7622657,59.7640034]),('New front M2 screwdriver',[33.6,3,58.5],[53.6,7,62.5])]:
  env=f.box(mgr,lo,hi)
  for n,bn,q in ps:
   if n==MODEL or n.startswith('HARDWARE_Click_'):continue
   if not f.vi.overlap(env,q):continue
   vv=f.vi.intersect(mgr,env,q)*1000;row={'corridor':name,'part':n+'/'+bn,'overlap_mm3':vv};rows.append(row)
   if vv>.001:hits.append(row)
 base=b.component('Enclosure_Base').bRepBodies.item(0);ret=b.component(KEEPER).bRepBodies.item(0);align=[]
 for name,body,r in [('base',base,.8),('retainer',ret,1.2)]:
  aa=f.axes(body,r)
  for label,y in [('front',5),('rear',71.126)]:
   ds=[math.hypot(p[1]-y,p[2]-60.5) for p,u in aa if abs(u[0])>.999];dist=min(ds) if ds else None;align.append({'body':name,'screw':label,'axis_yz_mm':[y,60.5],'offset_mm':dist})
 hw=b.component('HARDWARE_Click_Retainer_M2x8_Front_NOMINAL_NOT_FOR_PRINT');aa=[axis for q in hw.bRepBodies for axis in f.axes(q,1)]
 ds=[math.hypot(p[1]-5,p[2]-60.5) for p,u in aa if abs(u[0])>.999];align.append({'body':'nominal front screw model','screw':'front','axis_yz_mm':[5,60.5],'offset_mm':min(ds) if ds else None})
 if any(r['offset_mm'] is None or r['offset_mm']>.001 for r in align):raise RuntimeError(str(align))
 b.report('terminal-access-verification.json',{'tests':rows,'interferences':hits,'screw_alignment':align,'nominal_terminal_approach_mm':17,'component_and_pin_pose_unchanged':True,'maximum_source_pose_change_mm':pose_error,'actual_wire_plug_and_tool_unmeasured':True,'health':health(b.d)})
 print(json.dumps({'terminal_access_interferences':hits,'screw_alignment':align,'health':health(b.d)}))
 if hits:raise RuntimeError('Terminal or tool approach still blocked')

def contextual_checks():
 f.B=B;f.HERE=HERE
 # Reuse validated routines; the old front screwdriver corridor now lies in
 # the deliberately free terminal space. The new corridor is tested above.
 for stage in ['click','fit','headers','service']:f.checks(stage)

def export():
 b=B();d=b.d;d.timeline.moveToEnd();d.computeAll()
 if health(d):raise RuntimeError(str(health(d)))
 for s in ['click','fit','headers','service']:
  if json.load(open(HERE+'/validation-'+s+'.json'))['interferences']:raise RuntimeError('Unresolved '+s)
 if json.load(open(HERE+'/terminal-access-verification.json'))['interferences']:raise RuntimeError('Terminal access blocked')
 parts=[]
 for name,fn in [('Enclosure_Base','Base_native_mm.stl'),('Removable_Lid','Lid_native_mm.stl'),(KEEPER,'Retainer_native_mm.stl')]:
  c=b.component(name)
  if c.bRepBodies.count!=1 or not c.bRepBodies.item(0).isSolid or c.bRepBodies.item(0).lumps.count!=1:raise RuntimeError('Not one connected solid '+name)
  op=d.exportManager.createSTLExportOptions(c);op.unitType=adsk.fusion.DistanceUnits.MillimeterDistanceUnits;op.meshRefinement=adsk.fusion.MeshRefinementSettings.MeshRefinementHigh;op.filename=HERE+'/'+fn
  if not d.exportManager.execute(op):raise RuntimeError('STL export failed')
  q=c.bRepBodies.item(0);parts.append({'component':name,'file':fn,'volume_mm3':q.volume*1000,'CAD_connected_lumps':q.lumps.count,'CAD_boundary_shells':q.shells.count,'native_bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [q.boundingBox.minPoint,q.boundingBox.maxPoint]]})
 b.doc.save('Targeted Click terminal correction: relocate front support/retainer screw to Y5mm, 17mm terminal wire approach, screw approach clear. Module/pins, lid, PCB and unrelated mounts preserved.')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(HERE+'/ZeroTrustUSB_Terminal_Access_EDITABLE.f3d')):raise RuntimeError('Archive export failed')
 b.report('delivery.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'version':b.doc.dataFile.versionNumber,'saved':not b.doc.isModified,'parts':parts,'no_firmware_or_electronics_changes':True,'terminal_approach_mm':17,'screw_hardware':'same 2xM2x8, front moved to Y5, rear unchanged','scope':'Current Limit front terminal access only'})
 print(json.dumps({'saved':not b.doc.isModified,'version':b.doc.dataFile.versionNumber,'parts':parts}))

def view():
 b=B();vis=[(o,o.isLightBulbOn) for o in b.root.occurrences];vp=b.app.activeViewport
 for o,v in vis:o.isLightBulbOn=o.component.name in ['Enclosure_Base',MODEL,KEEPER] or o.component.name.startswith('HARDWARE_Click_Retainer_')
 cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.eye=adsk.core.Point3D.create(1,.9,10);cam.target=adsk.core.Point3D.create(2.4,2.5,5.5);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=8;vp.camera=cam;vp.refresh();adsk.doEvents();vp.saveAsImageFile(HERE+'/Terminal_Clearance_After.png',1400,1100)
 for o,v in vis:o.isLightBulbOn=v
