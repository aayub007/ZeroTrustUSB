"""Targeted exact CAD tests, source extraction, and a portable delivery."""
from final_revision import *
import validate_integral as vi
from verify_revision import box
from deliver_revision import lidpart

def inspect_available_clone():
 b=B();out=[]
 for doc in b.app.documents:
  if not doc.dataFile or doc.dataFile.id!='urn:adsk.wipprod:dm.lineage:lobx0iKRRbW20slFRIzz1g':continue
  ds=next((adsk.fusion.Design.cast(p) for p in doc.products if p.objectType=='adsk::fusion::Design'),None)
  if not ds:
   out.append({'document':doc.name,'products':[p.objectType for p in doc.products],'no_accessible_Design_product':True});continue
  for c in ds.allComponents:
   for q in c.bRepBodies:
    out.append({'document':doc.name,'component':c.name,'body':q.name,'bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [q.boundingBox.minPoint,q.boundingBox.maxPoint]],'volume_mm3':q.volume*1000})
 b.report('available-ESP32-model.json',out);print(json.dumps(out))

def checks(stage):
 b=B();d=b.d;d.timeline.moveToEnd();d.computeAll();mgr=adsk.fusion.TemporaryBRepManager.get();items=vi.physical(b);hits=[];tests=[]
 def test(label,a,n,q):
  if not vi.overlap(a,q):return
  v=vi.intersect(mgr,a,q)*1000;tests.append({'test':label,'part':n,'overlap_mm3':v})
  if v>0.001:hits.append(tests[-1])
 if stage=='fit':
  base=next(q for n,_,q in items if n=='Enclosure_Base');lid=next(q for n,_,q in items if n=='Removable_Lid');test('Closed base/lid',base,'Removable_Lid',lid)
  # Every modeled non-fastener component against the closed lid.
  for n,bn,q in items:
   if n in ['Enclosure_Base','Removable_Lid'] or lidpart(n) or 'Screw' in n or n.startswith('HARDWARE_'):continue
   test('Closed lid vs installed model',lid,n+'/'+bn,q)
  x,y,z=[b.ev(v)*10 for v in ['pcb_origin_x','pcb_origin_y','floor_thickness+pcb_underside_clearance+pcb_thickness']]
  protected=box(mgr,[x,y,z],[x+130,y+80,z+25])
  for n,bn,q in items:
   if n.startswith(('PCB_Reference','HARDWARE_PCB_')):continue
   test('25mm full PCB headroom',protected,n+'/'+bn,q)
 elif stage=='tps':
  model=next(q for n,_,q in items if n=='Pololu3729_TPS2116_usb09b_OFFICIAL_STEP')
  for n,bn,q in items:
   if n=='Pololu3729_TPS2116_usb09b_OFFICIAL_STEP' or n.startswith('HARDWARE_TPS'):continue
   test('TPS installed',model,n+'/'+bn,q)
  x=b.ev('tps_x')*10;z=b.ev('tps_bottom_z')*10
  envelopes=[('TPS installed headers and wire allowance',[x,6.02,z],[x+25.4,18,z+12.7]),('TPS USB-C plug downward approach nominal',[x+6,3,z-20],[x+19.4,14,z+1]),('TPS screwdriver left',[x+2.54-1.5,7.7,z+6.35-1.5],[x+2.54+1.5,28,z+6.35+1.5]),('TPS screwdriver right',[x+22.86-1.5,7.7,z+6.35-1.5],[x+22.86+1.5,28,z+6.35+1.5])]
  for label,lo,hi in envelopes:
   env=box(mgr,lo,hi)
   for n,bn,q in items:
    if n.startswith(('Pololu3729','HARDWARE_TPS')):continue
    test(label,env,n+'/'+bn,q)
 elif stage=='mounts':
  base=next(q for n,_,q in items if n=='Enclosure_Base')
  # Check relocated PCB mounts against all physical electronic models.
  for n,bn,q in items:
   if n.startswith(('PCB_Reference','HARDWARE_')) or n=='Enclosure_Base' or 'Screw' in n:continue
   test('Final base vs model',base,n+'/'+bn,q)
  pcb=next(q for n,_,q in items if n.startswith('PCB_Reference'))
  test('PCB vs base',pcb,'Enclosure_Base',base)
  # Exact PCB reference can rise 12mm before entering the reserved overhead
  # region; this is only the first removal step, not a fully populated exit.
  for dz in [1,4,8,12]:
   q=mgr.copy(pcb);t=adsk.core.Matrix3D.create();t.translation=adsk.core.Vector3D.create(0,0,dz/10);mgr.transform(q,t)
   test('Bare PCB initial lift '+str(dz)+'mm',q,'Base',base)
 out={'stage':stage,'tests':tests,'interferences':hits,'health':health(d),'actual_headers_plugs_populated_PCB_unmeasured':True}
 b.report('validation-'+stage+'.json',out);print(json.dumps({'stage':stage,'exact_tests':len(tests),'interferences':hits,'health':health(d)}))

def alignment():
 b=B();d=b.d;pcb=next(c for c in d.allComponents if c.name.startswith('PCB_Reference'));base=b.component('Enclosure_Base')
 def axes(c,r):
  out=[]
  for q in c.bRepBodies:
   for f in q.faces:
    g=f.geometry
    if g.objectType=='adsk::core::Cylinder' and abs(g.radius*10-r)<1e-5 and abs(g.axis.z)>.999:out.append([g.origin.x*10,g.origin.y*10])
  return out
 pa=axes(pcb,2.54);ba=axes(base,1.25);out=[]
 for n in ['BL','BR','TL','TR']:
  x=b.ev('pcb_origin_x+pcb_mount_'+n+'_x')*10;y=b.ev('pcb_origin_y+pcb_mount_'+n+'_y')*10
  p=min(pa,key=lambda p:math.hypot(p[0]-x,p[1]-y));q=min(ba,key=lambda p:math.hypot(p[0]-x,p[1]-y))
  out.append({'mount':n,'assembly_xy_mm':[x,y],'PCB_hole_axis_xy_mm':p,'base_pilot_axis_xy_mm':q,'misalignment_mm':math.dist(p,q),'PCB_drill_mm':5.08})
 result={'PCB':out,'independent_asymmetric_constraints':True,'fully_constrained_mount_sketches':[{'name':s.name,'fully_constrained':s.isFullyConstrained} for s in base.sketches if 'Aligned_Integral' in s.name or ('PCB_' in s.name and 'Blind_Pilot' in s.name)],'TPS_source_centres_mm':[[2.54,6.35],[22.86,6.35003]],'TPS_mount_design_centres_mm':[[2.54,6.35],[22.86,6.35]],'TPS_axis_misalignment_mm':[0,0.00003],'TPS_report_rounded_3dp_mm':['0.000','0.000'],'actual_board_and_hardware_verification_pending':True}
 b.report('mounting-alignment.json',result);print(json.dumps(result))

def wiring_and_headers():
 b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get();items=vi.physical(b);tests=[];hits=[]
 specs=json.load(open(HERE+'/wiring-envelopes.json'))['assumptions']
 for n,lo,sz in specs:
  env=box(mgr,lo,[a+z for a,z in zip(lo,sz)])
  for part,bn,q in items:
   if not vi.overlap(env,q):continue
   vv=vi.intersect(mgr,env,q)*1000;tests.append([n,part+'/'+bn,vv])
   if vv>.001:hits.append(tests[-1])
 # Display header rows derived from source PCB, dimensions explicitly assumed.
 z=b.ev('display_board_origin_z')*10;y=b.ev('display_board_origin_y')*10+33.02
 for localx in [2.54,93.472]:
  x=b.ev('display_board_origin_x')*10+localx;env=box(mgr,[x-1.5,y-25.4,z-8],[x+1.5,y+25.4,z])
  for part,bn,q in items:
   if lidpart(part) or not vi.overlap(env,q):continue
   vv=vi.intersect(mgr,env,q)*1000;tests.append(['Display8mmHeaderAssumption',part+'/'+bn,vv])
   if vv>.001:hits.append(tests[-1])
 b.report('validation-wiring-and-headers.json',{'tests':tests,'interferences':hits,'actual_installed_stack_not_measured':True});print(json.dumps({'tests':len(tests),'hits':hits}))
