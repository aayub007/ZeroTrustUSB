from open_mount import *

def finish():
 b=B();d=b.d;d.timeline.moveToEnd()
 for o in b.root.occurrences:
  if o.component.name==SOCKET:o.isLightBulbOn=False
 poses=[(o,list(o.transform2.asArray())) for o in b.root.occurrences if lidpart(o.component.name)]
 vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');iv=lid.transform2.copy();iv.invert();a=list(iv.asArray())
 for o,m in poses:
  v=[sum(a[i*4+k]*m[k*4+j] for k in range(4)) for i in range(4) for j in range(4)];t=adsk.core.Matrix3D.create();t.setWithArray(v);o.transform2=t
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Open_Four_Post_Mount_Closed_Coordinate_Review'
 d.computeAll()
 for o,v in vis:o.isLightBulbOn=o.component.name in ['Removable_Lid',MODEL,HEADER] or o.component.name.startswith('HARDWARE_VEML7700_') and o.component.name.endswith('_M2x6_NOMINAL')
 vp=b.app.activeViewport;cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.eye=adsk.core.Point3D.create(9,4,-4);cam.target=adsk.core.Point3D.create(5.72,9.99,6.5);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=7;vp.camera=cam;vp.refresh();adsk.doEvents();vp.saveAsImageFile(HERE+'/FINAL_Open_Four_Post_Mount.png',1600,1200)
 for o,v in vis:o.isLightBulbOn=v
 for o,m in poses:
  t=adsk.core.Matrix3D.create();t.setWithArray(m);o.transform2=t
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Restore_User_Lid_Pose_Open_Four_Post_Mount'
 d.computeAll()
 if health(d):raise RuntimeError(str(health(d)))
 if max(abs(a-z) for o,m in poses for a,z in zip(m,o.transform2.asArray()))>1e-6:raise RuntimeError('Lid pose changed')
 # Restore a useful assembly view without changing the user's lid placement.
 cam=vp.camera;cam.eye=adsk.core.Point3D.create(28,-20,32);cam.target=adsk.core.Point3D.create(9,8,6);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.viewExtents=30;vp.camera=cam;vp.refresh()
 b.doc.save('Final simple VEML7700 four-post lid mount, sensor face down, pins exposed; optional nominal mating-plug reference hidden. Other components and firmware/electronics preserved')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(HERE+'/ZeroTrustUSB_VEML7700_OpenMount_EDITABLE.f3d')):raise RuntimeError('Archive failed')
 data=json.load(open(HERE+'/final-delivery.json'));data.update(version_observed=b.doc.dataFile.versionNumber,isModified=b.doc.isModified,nominal_female_plug_reference_hidden=True,health=health(d));b.report('final-delivery.json',data)
 print(json.dumps({'saved':not b.doc.isModified,'version':b.doc.dataFile.versionNumber,'health':health(d),'preview':'FINAL_Open_Four_Post_Mount.png'}))
