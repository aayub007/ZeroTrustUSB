from open_mount import *
import check_header as previous
import verify_veml as source_check
import validate_integral as vi
previous.B=B
source_check.B=B

def verify(run_external=True):
 if run_external:previous.check()
 b=B();ps=source_check.items(b);mgr=adsk.fusion.TemporaryBRepManager.get();tests=[];hits=[]
 for n,bn,q in ps:
  if n!=MODEL:continue
  for nn,bb,t in ps:
   if not nn.startswith('HARDWARE_VEML7700') or not vi.overlap(q,t):continue
   v=vi.intersect(mgr,q,t)*1000;row={'source_body':bn,'hardware':nn+'/'+bb,'mm3':v};tests.append(row)
   if v>.001:hits.append(row)
 b.report('board-header-screw-clearance.json',{'tests':tests,'interferences':hits})
 # Sensor package occupies the underside of the plate after the half turn.
 c=b.component(MODEL)
 bodies=[{'name':q.name,'bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [q.boundingBox.minPoint,q.boundingBox.maxPoint]]} for q in c.bRepBodies]
 b.report('face-down-geometry.json',{'bodies':bodies,'board_plate_bottom_top_mm':[b.ev('veml_back_z')*10,b.ev('veml_front_z')*10],'component_rotation':'180 degrees about Y, then parameterized centre translation','components_point_down':True})
 source_check.alignment();source_check.sensor_withdrawal_checks()
 b.report('open-mount-verification.json',{'internal_tests':len(tests),'internal_interferences':hits,'health':health(b.d)})
 if hits:raise RuntimeError(str(hits))
 print(json.dumps({'internal_model_hardware_candidates':len(tests),'internal_interferences':hits,'health':health(b.d)}))
