from add_d2f import *
import verify_veml as old
import validate_integral as vi
from verify_revision import box

def verify():
 b=B();d=b.d;d.timeline.moveToEnd();d.computeAll();mgr=adsk.fusion.TemporaryBRepManager.get();ps=old.items(b);tests=[];hits=[]
 def test(label,a,n,q):
  if not vi.overlap(a,q):return
  v=vi.intersect(mgr,a,q)*1000;row={'test':label,'other':n,'mm3':v};tests.append(row)
  if v>.001:hits.append(row)
 base=next(q for n,bn,q in ps if n=='Enclosure_Base')
 for n,bn,q in ps:
  if not n.startswith('HARDWARE_D2F'):continue
  for nn,bb,t in ps:
   if nn.startswith('HARDWARE_D2F'):continue
   test(n,q,nn+'/'+bb,t)
 # Check the unchanged port mouth and exterior male-shell approach. This does
 # not verify unknown internal mating geometry of the reconstructed adapter.
 y=b.ev('entry_usb_origin_y+female_usb_width/2')*10;z=b.ev('entry_usb_origin_z+(female_usb_height)/2')*10
 for name,lo,hi in [('Unobstructed female socket mouth',[-8,y-7.25,z-3.5],[.9,y+7.25,z+3.5]),('Exterior USB metal insertion corridor',[-35,y-6,z-2.25],[-.6,y+6,z+2.25]),('Preserved PCB25mm overhead budget',[10,20,12.6],[140,100,37.6])]:
  q=box(mgr,lo,hi)
  if 'PCB' not in name:test(name,q,'base',base)
  for n,bn,t in ps:
   if n.startswith('HARDWARE_D2F'):test(name,q,n,t)
 for yy in [b.ev('d2f_y+3.15 mm')*10,b.ev('d2f_y+9.65 mm')*10]:
  q=box(mgr,[1.7,yy-2,14.3],[5.7,yy+2,29.2]);test('Screwdriver below M2 head',q,'base',base)
 lid=next(q for n,bn,q in ps if n=='Removable_Lid');test('Closed lid/base',lid,'base',base)
 if health(d):raise RuntimeError(str(health(d)))
 out={'checks':tests,'interferences':hits,'health':health(d),'unchanged_socket_mouth_clear':not any('socket' in r['test'] for r in hits),'PCB25mm_component_header_budget_clear_of_new_hardware':not any('PCB25' in r['test'] for r in hits),'nominal_plunger_press_mm':.6,'nominal_stop_mm':.65,'free_plunger_height6mm_ASSUMED':True,'switch_free_height_operating_point_and_USB_plug_shoulder_require_physical_calibration':True,'elastic_FEA_or_cycle_testing_performed':False,'positive_press_hold_release_NOT_physically_verified':True,'internal_USB_mating_geometry_NOT_verified':True,'base_solids':b.component('Enclosure_Base').bRepBodies.count,'lid_solids':b.component('Removable_Lid').bRepBodies.count}
 b.report('verification.json',out);print(json.dumps({'candidates':len(tests),'interferences':hits,'health':health(d)}))
 if hits:raise RuntimeError('Resolve interference before export')

def export():
 b=B();d=b.d;d.timeline.moveToEnd();d.computeAll();v=json.load(open(HERE+'/verification.json'))
 if v['interferences'] or health(d):raise RuntimeError('Validation failed')
 vp=b.app.activeViewport;vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 for o,vv in vis:
  if lidpart(o.component.name):o.isLightBulbOn=False
 def view(name,eye,target,ext):
  cam=vp.camera;cam.isSmoothTransition=False;cam.isPerspective=False;cam.eye=adsk.core.Point3D.create(*eye);cam.target=adsk.core.Point3D.create(*target);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=ext;vp.camera=cam;vp.refresh();adsk.doEvents();vp.saveAsImageFile(HERE+'/'+name,1600,1200)
 view('USB_D2F_External_Paddle_And_Port.png',(-18,5,10),(0,8.95,3.8),9)
 view('USB_D2F_Interior_Slotted_Mount.png',(15,13,13),(.5,8.95,3.8),8)
 view('USB_D2F_Whole_Base.png',(-20,-20,28),(7.5,6,3.8),25)
 for o,vv in vis:o.isLightBulbOn=vv
 view('Assembly_Preserved_Lid_Position.png',(28,-20,32),(9,8,6),30)
 parts=[]
 for name,file in [('Enclosure_Base','Base_native_mm.stl'),('Removable_Lid','Lid_native_mm.stl')]:
  c=b.component(name)
  if c.bRepBodies.count!=1:raise RuntimeError('Expected one solid '+name)
  opt=d.exportManager.createSTLExportOptions(c);opt.meshRefinement=adsk.fusion.MeshRefinementSettings.MeshRefinementHigh;opt.filename=HERE+'/'+file
  if not d.exportManager.execute(opt):raise RuntimeError('STL failed')
  if not d.exportManager.execute(d.exportManager.createSTEPExportOptions(HERE+'/'+name+'.step',c)):raise RuntimeError('STEP failed')
  q=c.bRepBodies.item(0);parts.append({'component':name,'volume_mm3':q.volume*1000,'bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [q.boundingBox.minPoint,q.boundingBox.maxPoint]]})
 b.doc.save('Add D2F USB insertion prototype: external shoulder paddle below femaleUSB, integral return flexure and travel stops, adjustable slotted switch mount. Calibration required; firmware and electronics preserved')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(HERE+'/ZeroTrustUSB_D2F_Insertion_Prototype_EDITABLE.f3d')):raise RuntimeError('Archive failed')
 b.report('delivery.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'version':b.doc.dataFile.versionNumber,'saved':not b.doc.isModified,'native_history':True,'parts':parts,'total_print_solid_volume_mm3':sum(p['volume_mm3'] for p in parts),'outside_case_mm':[150,120,76],'external_paddle_projection_mm':b.ev('d2f_paddle_projection')*10,'manufacturing_model':'PROTOTYPE_REQUIRES_PHYSICAL_PLUG_AND_SWITCH_CALIBRATION','hardware_model':'Source-dimensioned simplified D2F, not a manufacturer STEP; terminals simplified; free height nominal','no_electronics_or_firmware_edits':True,'health':health(d)})
 print(json.dumps({'saved':not b.doc.isModified,'version':b.doc.dataFile.versionNumber,'parts':parts,'health':health(d)}))
