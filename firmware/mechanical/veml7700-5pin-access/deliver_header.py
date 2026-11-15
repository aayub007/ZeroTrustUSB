from revise_header import *

def export():
 b=B();d=b.d;d.timeline.moveToEnd();d.computeAll()
 if health(d):raise RuntimeError(str(health(d)))
 for n in ['Enclosure_Base','Removable_Lid']:
  if b.component(n).bRepBodies.count!=1:raise RuntimeError('Printed component must be one solid: '+n)
 validation=json.load(open(HERE+'/mechanical-validation.json'))
 if validation['interferences']:raise RuntimeError('Resolve mechanical interference first')
 poses=[(o,list(o.transform2.asArray())) for o in b.root.occurrences if lidpart(o.component.name)]
 b.report('user-lid-pose-before-previews.json',{o.component.name:m for o,m in poses})
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');iv=lid.transform2.copy();iv.invert();a=list(iv.asArray())
 for o,m in poses:
  v=[sum(a[i*4+k]*m[k*4+j] for k in range(4)) for i in range(4) for j in range(4)];t=adsk.core.Matrix3D.create();t.setWithArray(v);o.transform2=t
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Closed_For_VEML7700_Optical_Mount_Review'
 d.computeAll();vp=b.app.activeViewport;vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 def view(file,eye,target,extent,up=(0,0,1)):
  cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.eye=adsk.core.Point3D.create(*eye);cam.target=adsk.core.Point3D.create(*target);cam.upVector=adsk.core.Vector3D.create(*up);cam.isFitView=False;cam.viewExtents=extent;vp.camera=cam;vp.refresh();adsk.doEvents();vp.saveAsImageFile(HERE+'/'+file,1600,1200)
 view('Closed_Assembly.png',(27,-24,30),(7.5,6,3.8),22)
 for o,v in vis:o.isLightBulbOn=lidpart(o.component.name) and v
 view('Lid_Underside_Sealed_Sensor.png',(11,24,-10),(7.5,6,7),22)
 for o,v in vis:o.isLightBulbOn=o.component.name==MODEL or o.component.name.startswith('HARDWARE_VEML7700_OPAQUE_LED')
 view('VEML7700_Source_Board_Model.png',(6.7,7.5,15),(5.72,9.99,6.1),6)
 for o,v in vis:o.isLightBulbOn=o.component.name=='Removable_Lid'
 view('Lid_Integral_Hood_And_Seam_Channel.png',(6,16,-2),(5.72,10.5,7),9)
 for o,v in vis:o.isLightBulbOn=(lidpart(o.component.name) and v and not o.component.name.startswith('HARDWARE_VEML7700_FORMED_OPAQUE_BACKING'))
 view('Sensor_Mount_Backing_Removed_For_Service.png',(7,16,-4),(5.72,9.99,6.1),10)
 for o,v in vis:o.isLightBulbOn=v and not lidpart(o.component.name)
 view('Open_Base_Seam_Occluder.png',(24,25,42),(7.5,6,3.8),21)
 for o,v in vis:o.isLightBulbOn=o.component.name==MODEL or o.component.name in [HEADER,SOCKET] or o.component.name.startswith(('HARDWARE_VEML7700_FORMED','HARDWARE_VEML7700_5PIN_OPAQUE'))
 view('Downward_Header_And_Plug.png',(9,5,-3),(5.72,9.6,6.1),6)
 for o,v in vis:
  if o.component.name==SOCKET:o.isLightBulbOn=False
 view('Exposed_Downward_Five_Pins.png',(9,5,-3),(5.72,9.6,6.1),6)
 for o,v in vis:o.isLightBulbOn=v
 # Return all linked lid parts to the user's existing inspection pose.
 for o,m in poses:
  t=adsk.core.Matrix3D.create();t.setWithArray(m);o.transform2=t
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Restore_User_Lid_Inspection_Pose_With_VEML7700_Attached'
 d.computeAll();pose_ok=max(abs(a-z) for o,m in poses for a,z in zip(m,o.transform2.asArray()))<1e-6
 if not pose_ok:raise RuntimeError('Lid assembly pose failed to restore')
 view('Assembly_User_Lid_Position.png',(28,-20,32),(9,8,6),30)
 parts=[]
 for name,filename in [('Enclosure_Base','Base_native_mm.stl'),('Removable_Lid','Lid_native_mm.stl')]:
  c=b.component(name);q=c.bRepBodies.item(0);opt=d.exportManager.createSTLExportOptions(c);opt.meshRefinement=adsk.fusion.MeshRefinementSettings.MeshRefinementHigh;opt.filename=HERE+'/'+filename
  if not d.exportManager.execute(opt):raise RuntimeError('STL export failed')
  if not d.exportManager.execute(d.exportManager.createSTEPExportOptions(HERE+'/'+name+'_INTERCHANGE.step',c)):raise RuntimeError('STEP export failed')
  parts.append({'component':name,'solid':q.isSolid,'volume_mm3':q.volume*1000,'native_bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [q.boundingBox.minPoint,q.boundingBox.maxPoint]]})
 total=sum(p['volume_mm3'] for p in parts)
 if total>98322.384:raise RuntimeError('Material limit exceeded')
 b.doc.save('Adafruit4162 confirmed broad-face, exposed underside five-pin header, nominal removable plug and opaque collar; both QT ports unused/blanked; preserve electronics/firmware and lid inspection pose')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(HERE+'/ZeroTrustUSB_VEML7700_5pin_EDITABLE.f3d')):raise RuntimeError('Fusion archive export failed')
 out={'document':b.doc.name,'document_id':b.doc.dataFile.id,'version_observed':b.doc.dataFile.versionNumber,'isModified':b.doc.isModified,'outside_mm':[b.ev(p)*10 for p in ['outside_length','outside_width','closed_height']],'capture_design_history':True,'timeline_features':d.timeline.count,'health':health(d),'parts':parts,'combined_printed_solid_mm3':total,'material_limit_mm3':98322.384,'print_parts':['Enclosure_Base','Removable_Lid'],'opaque_masks_are_hardware_not_printed':True,'user_lid_inspection_pose_preserved':pose_ok,'no_firmware_or_electronics_edits':True,'physical_optical_test_performed':False,'RGB_immunity_NOT_guaranteed_without_opaque_seals_and_tests':True,'firmware_low_light_trigger_conflict_preserved':True}
 b.report('final-delivery.json',out);print(json.dumps(out))
