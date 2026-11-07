"""Save and preview the already validated #5871 assembly, without repeating checks."""
import os,sys,json
sys.path.insert(0,os.path.dirname(__file__))
from build_mount import B,activate,adsk,check_health,FOLDER,MODEL,HOLDER,KEEP

def finish():
 activate();b=B();d=b.d
 report=json.load(open(os.path.join(FOLDER,'validated-checks.json')))
 if report['target_id']!=b.doc.dataFile.id or report['document']!=b.doc.name or b.doc.isModified:raise RuntimeError('Validated document state changed; inspect before delivery')
 if not report.get('removal_verified'):raise RuntimeError('Removal proof missing')
 errors=check_health(d)
 if errors:raise RuntimeError(str(errors))
 prior=json.load(open(os.path.join(FOLDER,'before-mount-state.json')))['poses']
 preserved=all(max(abs(a-z) for a,z in zip(prior[o.component.name],o.transform2.asArray()))<1e-6 for o in b.root.occurrences if o.component.name in prior)
 if not preserved:raise RuntimeError('An unrelated assembly position changed')
 occ=next(o for o in b.root.occurrences if o.component.name==MODEL);boxes=[p.boundingBox for p in occ.bRepBodies]
 lo=[min(getattr(bb.minPoint,k) for bb in boxes)*10 for k in 'xyz'];hi=[max(getattr(bb.maxPoint,k) for bb in boxes)*10 for k in 'xyz']
 def islid(n):return n in ['Removable_Lid','Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP','Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified','NeoPixel1643_Removable_ThreeScrew_Retainer'] or n.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_'))
 def isnew(n):return n in [MODEL,HOLDER] or n.startswith(('5871_Board_M2','5871_RearWall_M3'))
 vis=[(o,o.isLightBulbOn) for o in b.root.occurrences];vp=b.app.activeViewport
 for o,v in vis:o.isLightBulbOn=isnew(o.component.name)
 cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.target=adsk.core.Point3D.create(7.5,9.7,3.8);cam.eye=adsk.core.Point3D.create(3,3,10);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=9;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'5871-source-model-and-carrier.png'),1500,1100)
 for o,v in vis:o.isLightBulbOn=v and not islid(o.component.name)
 cam=vp.camera;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(-10,-12,25);cam.viewExtents=23;vp.camera=cam;vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'5871-installed-in-enclosure.png'),1800,1300)
 for o,v in vis:o.isLightBulbOn=v
 report.update(stage='complete',validation_passed=True,model_bounds_mm=[lo,hi],model_size_mm=[z-a for a,z in zip(lo,hi)],published_overall_mm=[24,20.3,4.9],carrier_to_bare_pcb_gap_mm=b.ev('switch_z-switch_post_height-switch_carrier_thickness')*10-12.6,board_to_bare_pcb_gap_mm=b.ev('switch_z')*10-12.6,header_allowance_to_bare_pcb_gap_mm=b.ev('switch_z-switch_header_service_depth')*10-12.6,wall_screw_engagement_mm=7,board_screw_engagement_mm=6-1.57-.035,timeline_messages=errors,prior_assembly_poses_preserved=preserved,actual_populated_main_pcb_clearance_verified=False,actual_headers_and_cable_verified=False)
 if not b.doc.save('Complete #5871 source-CAD model and removable four-post rear-wall carrier; closed interference, assumed plug/header space and continuous 8mm withdrawal verified; no electronics or firmware changes'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_5871_Switch_And_Removable_Carrier_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Archive failed')
 report.update(document=b.doc.name,archive=archive,archive_bytes=os.path.getsize(archive))
 b.report('validation.json',report);print(json.dumps(report))
