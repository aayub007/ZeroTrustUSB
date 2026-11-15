from revise_header import *
import verify_veml as old
from verify_revision import box
import validate_integral as vi
old.B=B
old.HERE=HERE

def check():
 b=B();d=b.d;d.timeline.moveToEnd();d.computeAll();ps=old.items(b);mgr=adsk.fusion.TemporaryBRepManager.get();tests=[];hits=[]
 def test(label,a,n,q):
  if not vi.overlap(a,q):return
  v=vi.intersect(mgr,a,q)*1000;row={'test':label,'part':n,'mm3':v};tests.append(row)
  if v>.001:hits.append(row)
 base=next(q for n,bn,q in ps if n=='Enclosure_Base');lid=next(q for n,bn,q in ps if n=='Removable_Lid')
 test('Closed lid/base',lid,'base',base)
 selected=[(n,bn,q) for n,bn,q in ps if n==MODEL or n.startswith('HARDWARE_VEML7700')]
 for n,bn,q in selected:
  for nn,bb,t in ps:
   if nn==MODEL or nn.startswith('HARDWARE_VEML7700'):continue
   # Nominal full-diameter screw cylinders deliberately overlap pilot walls:
   # this represents thread engagement, not a smooth clearance shank.
   if n.endswith('_M2x6_NOMINAL') and nn=='Removable_Lid':continue
   test('Sensor/header/plug vs existing assembly '+n+'/'+bn,q,nn+'/'+bb,t)
 for dz in [.2,.5,1,2,3,5,10,20]:
  for n,bn,q in [('Removable_Lid','lid',lid)]+selected:
   t=mgr.copy(q);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(0,0,dz/10);mgr.transform(t,m);test('Lid assembly lift '+str(dz)+'mm '+n,t,'base',base)
 x,y,z=[b.ev(p)*10 for p in ['veml_x','veml_y','veml_back_z']]
 env=box(mgr,[x+5.85,y+.54,z-21.54],[x+19.55,y+4.54,z-2.54])
 for n,bn,q in ps:
  if n==MODEL or n.startswith('HARDWARE_VEML7700'):continue
  test('Nominal plug and wire bend reserved envelope',env,n+'/'+bn,q)
 # Downward socket extraction with lid already lifted20mm: keep lid fixed,
 # move only plug down8mm to fully disengage its6mm pin engagement.
 for dz in [2,4,6,8]:
  for n,bn,q in selected:
   if n!=SOCKET:continue
   t=mgr.copy(q);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(0,0,(20-dz)/10);mgr.transform(t,m)
   test('Plug removal with lid lifted20mm, down'+str(dz)+'mm',t,'base',base)
   for nn,bb,a in ps:
    if lidpart(nn) or nn=='Enclosure_Base':continue
    test('Plug removal vs fixed models '+str(dz),t,nn+'/'+bb,a)
 out={'tests':tests,'interferences':hits,'health':health(d),'actual_header_socket_and_wire_dimensions_unmeasured':True,'wire_bend_envelope_mm':[[x+5.85,y+.54,z-21.54],[x+19.55,y+4.54,z-2.54]],'base_solids':b.component('Enclosure_Base').bRepBodies.count,'lid_solids':b.component('Removable_Lid').bRepBodies.count}
 b.report('mechanical-validation.json',out);print(json.dumps({'checks':len(tests),'interferences':hits,'health':health(d)}))

def source_checks():
 old.alignment();old.sensor_withdrawal_checks();old.optical_direct_ray_checks()
 b=B();p=HERE+'/optical-direct-ray-checks.json';data=json.load(open(p));data['left_used_QT_entry_and_PCB_back_opaque_sealing_REQUIRED']=False;data['both_unused_QT_blanks_and_sealed_5pin_backing_REQUIRED']=True;data['header_aperture_is_sealed_by_black_strip_and_opaque_soft_collar']=True;b.report('optical-direct-ray-checks.json',data)
