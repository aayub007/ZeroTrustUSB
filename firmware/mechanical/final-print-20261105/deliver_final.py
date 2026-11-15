from verify_final import *

def close_and_export():
 b=B();d=b.d;d.timeline.moveToEnd();d.computeAll()
 if health(d):raise RuntimeError(str(health(d)))
 for n in ['Enclosure_Base','Removable_Lid']:
  if b.component(n).bRepBodies.count!=1:raise RuntimeError(n+' is not one solid')
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');inv=lid.transform2.copy();inv.invert();a=list(inv.asArray())
 for o in b.root.occurrences:
  if not lidpart(o.component.name):continue
  m=list(o.transform2.asArray());z=[sum(a[i*4+k]*m[k*4+j] for k in range(4)) for i in range(4) for j in range(4)];t=adsk.core.Matrix3D.create();t.setWithArray(z);o.transform2=t
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Final_Print_Revision_Closed_Lid_Assembly'
 d.computeAll()
 # Restore the actual retained RGB screw visibility; historical printed
 # retainer and all superseded/source references remain hidden.
 for o in b.root.occurrences:
  if o.component.name.startswith('NeoPixel1643_M2x4_Clamp_Screw'):o.isLightBulbOn=True
 for name,filename in [('Enclosure_Base','Base_native_mm.stl'),('Removable_Lid','Lid_native_mm.stl')]:
  opt=d.exportManager.createSTLExportOptions(b.component(name));opt.meshRefinement=adsk.fusion.MeshRefinementSettings.MeshRefinementHigh;opt.filename=HERE+'/'+filename
  if not d.exportManager.execute(opt):raise RuntimeError('STL export failed')
  opt=d.exportManager.createSTEPExportOptions(HERE+'/'+name+'_INTERCHANGE.step',b.component(name))
  if not d.exportManager.execute(opt):raise RuntimeError('STEP export failed')
 vp=b.app.activeViewport
 def view(file,eye,target,extent):
  cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.eye=adsk.core.Point3D.create(*eye);cam.target=adsk.core.Point3D.create(*target);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=extent;vp.camera=cam;vp.refresh();adsk.doEvents();vp.saveAsImageFile(HERE+'/'+file,1600,1200)
 view('Closed_Assembly.png',(27,-24,30),(7.5,6,3.8),22)
 vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 for o,_ in vis:
  if lidpart(o.component.name):o.isLightBulbOn=False
 view('Open_Assembly.png',(24,25,42),(7.5,6,3.8),21)
 # User can switch this non-print reference component on in the browser.
 wire=next(o for o in b.root.occurrences if o.component.name.startswith('WIRING_ACCESS_ASSUMPTIONS'))
 wire.isLightBulbOn=True
 view('Physical_Routing_Assumptions.png',(24,25,42),(7.5,6,3.8),21)
 wire.isLightBulbOn=False
 for o,v in vis:o.isLightBulbOn=v
 view('Closed_Rear.png',(7.5,35,14),(7.5,11.8,3.8),20)
 view('Closed_Assembly.png',(27,-24,30),(7.5,6,3.8),22)
 parts=[]
 for n in ['Enclosure_Base','Removable_Lid']:
  q=b.component(n).bRepBodies.item(0);lo=q.boundingBox.minPoint;hi=q.boundingBox.maxPoint
  parts.append({'component':n,'solid':q.isSolid,'volume_mm3':q.volume*1000,'native_bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [lo,hi]]})
 out={'document':b.doc.name,'document_id':b.doc.dataFile.id,'outside_mm':[150,120,76],'capture_design_history':d.designType==adsk.fusion.DesignTypes.ParametricDesignType,'timeline_features':d.timeline.count,'health':health(d),'parts':parts,'combined_printed_solid_mm3':sum(p['volume_mm3'] for p in parts),'material_limit_mm3':98322.384,'physical_print_tested':False,'live_latest_electronics_verified':False,'parameters':{p.name:p.expression for p in d.userParameters},'screw_hardware_physically_confirmed':False,'fully_populated_PCB_removal_path_not_verified':True}
 if out['combined_printed_solid_mm3']>98322.384:raise RuntimeError('Material limit exceeded')
 b.doc.save('Final compact print revision: exact asymmetric user PCB mounts, Pololu3729 source model, thin PLA skins and lightened supports; electrical and populated-board verification gaps documented')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(HERE+'/ZeroTrustUSB_Compact_EDITABLE.f3d')):raise RuntimeError('Editable archive export failed')
 out.update(version_observed=b.doc.dataFile.versionNumber,isModified=b.doc.isModified)
 b.report('final-delivery.json',out);print(json.dumps({k:v for k,v in out.items() if k!='parameters'}))
