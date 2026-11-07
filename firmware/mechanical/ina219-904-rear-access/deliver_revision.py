"""Real viewport views, two print meshes and portable editable archive."""
from revise_click import *

def lidpart(n):
 return n in ['Removable_Lid','Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP','Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified','NeoPixel1643_Removable_ThreeScrew_Retainer'] or n.startswith(('Display2050_M2p5x6_Screw','NeoPixel1643_M2','HARDWARE_RGB1643'))

def deliver():
 activate();b=B();d=b.d;vp=b.app.activeViewport
 vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
 poses=[(o,list(o.transform2.asArray())) for o in b.root.occurrences if lidpart(o.component.name)]
 def view(file,eye,target,extent):
  cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.eye=adsk.core.Point3D.create(*eye);cam.target=adsk.core.Point3D.create(*target);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=extent;vp.camera=cam;vp.refresh();adsk.doEvents();vp.saveAsImageFile(FOLDER+'/'+file,1600,1200)
 for o,v in vis:
  if lidpart(o.component.name):o.isLightBulbOn=False
 height=b.ev('closed_height')
 view('open-interior.png',(24,25,height+34),(7.5,6,height/2-.2),22)
 for o,v in vis:o.isLightBulbOn=o.component.name in ['Enclosure_Base',MODEL] or o.component.name.startswith('HARDWARE_Click_Nylon')
 tz=b.ev('click_z+12.7 mm');tx=b.ev('click_x');ty=b.ev('click_y+21.5 mm')
 view('click-open-pin-access.png',(tx-7.85,ty-1.65,tz+20.3),(tx,ty,tz),10)
 for o,v in vis:o.isLightBulbOn=o.component.name in ['Enclosure_Base','Adafruit904_INA219_STEMMA_QT_MFR_STEP_TerminalHeightNominal'] or o.component.name.startswith('HARDWARE_INA219')
 iz=b.ev('ina_board_bottom_z+ina_source_width/2')
 view('ina219-installed-frame.png',(13,15,iz+8.6),(b.ev('ina_x+12.7 mm'),b.ev('ina_y+3 mm'),iz),10)
 for o,v in vis:o.isLightBulbOn=v
 inv=lid.transform2.copy();inv.invert();a=list(inv.asArray())
 for o,m in poses:
  transformed=[sum(a[i*4+k]*m[k*4+j] for k in range(4)) for i in range(4) for j in range(4)];t=adsk.core.Matrix3D.create();t.setWithArray(transformed);o.transform2=t
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Closed_Lid_For_Port_And_Clearance_Previews'
 d.computeAll()
 view('closed-rear-pass-throughs.png',(7.5,35,height+5),(7.5,b.ev('outside_width')-.3,height/2),20)
 view('closed-assembly.png',(25,-20,height+20),(7.5,6,height/2),23)
 for o,m in poses:
  t=adsk.core.Matrix3D.create();t.setWithArray(m);o.transform2=t
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Restore_User_Lid_Inspection_Position_After_Port_Previews'
 d.computeAll()
 for o,v in vis:o.isLightBulbOn=v
 preserved=max(abs(a-z) for o,m in poses for a,z in zip(m,o.transform2.asArray()))<1e-6
 if not preserved:raise RuntimeError('User lid inspection positions did not restore')
 for name,file in [('Enclosure_Base','ZeroTrustUSB_Base_PIN_ACCESS_INA219_REAR_PORTS_PROVISIONAL.stl'),('Removable_Lid','ZeroTrustUSB_Lid_PIN_ACCESS_INA219_REAR_PORTS_PROVISIONAL.stl')]:
  opt=d.exportManager.createSTLExportOptions(b.component(name));opt.meshRefinement=adsk.fusion.MeshRefinementSettings.MeshRefinementHigh;opt.filename=FOLDER+'/'+file
  if not d.exportManager.execute(opt):raise RuntimeError('STL export failed')
 view('assembly-user-lid-position.png',(35,-20,height+36),(12,11,height/2+1.8),36)
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if not b.doc.save('Deliver open-pin Click cradle, source-model INA219 QT with integral frame and three rear cable passages; preserve user lid inspection pose; no electronics or firmware changes'):raise RuntimeError('Save failed')
 archive=FOLDER+'/ZeroTrustUSB_PinAccess_INA219_RearPassThroughs_EDITABLE.f3d'
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Archive failed')
 out={'document':b.doc.name,'document_id':b.doc.dataFile.id,'version_observed_before_async_save':b.doc.dataFile.versionNumber,'capture_design_history':True,'outside_mm':[b.ev(n)*10 for n in ['outside_length','outside_width','closed_height']],'pcb_reference_mm':[b.ev(n)*10 for n in ['pcb_length','pcb_width','pcb_thickness']],'base_bodies':b.component('Enclosure_Base').bRepBodies.count,'lid_bodies':b.component('Removable_Lid').bRepBodies.count,'pin_tip_to_inner_wall_mm':b.ev('click_x')*10-10.11019938636-b.ev('wall_thickness')*10,'user_lid_inspection_pose_preserved':preserved,'INA219_QT_four_hole_version_user_confirmed':True,'pass_through_purpose_user_confirmed':True,'actual_plug_dimensions_verified':False,'terminal_height_verified':False,'actual_populated_main_pcb_verified':False,'source_manufacturer_body_volumes_preserved':True,'feature_messages':check_health(d),'print_parts':['Enclosure_Base','Removable_Lid'],'archive':archive,'archive_bytes':os.path.getsize(archive),'images':['open-interior.png','click-open-pin-access.png','ina219-installed-frame.png','closed-rear-pass-throughs.png','closed-assembly.png','assembly-user-lid-position.png'],'PCB_headroom_revision_applied':bool(d.attributes.itemByName('PCBHeadroom','applied'))}
 if out['PCB_headroom_revision_applied']:
  audit=json.load(open(FOLDER+'/pcb-headroom-validation.json'))
  if audit['interferences'] or audit['feature_messages']:raise RuntimeError('PCB headroom audit is not clear')
  out.update(protected_PCB_height_mm=b.ev('pcb_overhead_clearance')*10,PCB_headroom_validation_passed=True,PCB_headroom_status='Approved 25mm PCB component/header/wiring space verified clear in the modeled assembly')
  openings=json.load(open(FOLDER+'/rear-openings.json'))
  for row,x,z,h in zip(openings,['rear_pc_usb_x','rear_esp_usb_x','rear_power_x'],['rear_pc_usb_z','rear_esp_usb_z','rear_power_z'],['rear_pc_pass_height','rear_pass_height','rear_pass_height']):
   row.update(centre_xz_mm=[b.ev(x)*10,b.ev(z)*10],width_mm=b.ev('rear_pass_width')*10,height_mm=b.ev(h)*10,rear_wall_y_mm=b.ev('outside_width')*10)
  b.report('rear-openings.json',openings)
  proposal=json.load(open(FOLDER+'/pcb-headroom-proposal.json'));proposal.update(clearance_user_approval_pending=False,user_approved=True,changes_applied=True,approved_clearance_mm=25,final_case_mm=out['outside_mm']);b.report('pcb-headroom-proposal.json',proposal)
 b.report('delivery.json',out);print(json.dumps(out))
