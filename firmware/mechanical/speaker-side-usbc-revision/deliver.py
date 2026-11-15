from revise import *
import deliver_final as old

def export():
 old.B=B;old.HERE=HERE
 old.close_and_export()
 b=B();vp=b.app.activeViewport
 vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 def view(file,eye,target,extent):
  cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.eye=adsk.core.Point3D.create(*eye);cam.target=adsk.core.Point3D.create(*target);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=extent;vp.camera=cam;vp.refresh();adsk.doEvents();vp.saveAsImageFile(HERE+'/'+file,1500,1100)
 view('ESP32_Side_Opening.png',(34,4.7,8),(14.8,4.7,2.7),15)
 for o,v in vis:o.isLightBulbOn=o.component.name==MODEL
 view('Speaker_Listing_Based_Model.png',(15,24,11),(7.6,11.1,2),9)
 for o,v in vis:o.isLightBulbOn=v
 for o,v in vis:
  if old.lidpart(o.component.name):o.isLightBulbOn=False
 view('Speaker_Integral_Holder.png',(5,6,10),(7.6,11.1,2),10)
 for o,v in vis:o.isLightBulbOn=v
 view('Closed_Assembly.png',(27,-24,30),(7.5,6,3.8),22)
 b.doc.save('Replacement uxcell speaker with integral floor holder; ESP32 side cable access and two lower rear openings. Preserve all other assembly geometry, electronics and firmware.')
 b.d.exportManager.execute(b.d.exportManager.createFusionArchiveExportOptions(HERE+'/ZeroTrustUSB_Compact_EDITABLE.f3d'))
 out=json.load(open(HERE+'/final-delivery.json'));out.update(speaker=json.load(open(HERE+'/speaker-revision.json')),ports=json.load(open(HERE+'/port-revision.json')),new_access_checks=json.load(open(HERE+'/cable-and-speaker-access.json')),saved=True,isModified=b.doc.isModified,version_observed=b.doc.dataFile.versionNumber,print_parts=['Enclosure_Base','Removable_Lid'],all_new_mounts_integral_with_base=True)
 b.report('final-delivery.json',out);print(json.dumps({'saved':not b.doc.isModified,'version':b.doc.dataFile.versionNumber,'volume_mm3':out['combined_printed_solid_mm3'],'print_parts':out['print_parts']}))
