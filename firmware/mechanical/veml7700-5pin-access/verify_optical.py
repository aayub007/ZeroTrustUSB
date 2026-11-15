import math
from revise_header import *
from build_veml import mounts
import validate_integral as vi
from verify_revision import box

def items(b):
 vi.lidpart=lidpart
 return vi.physical(b)

def mechanical_checks():
 b=B();d=b.d;d.timeline.moveToEnd();d.computeAll();mgr=adsk.fusion.TemporaryBRepManager.get();ps=items(b);tests=[];hits=[]
 def check(label,a,n,q):
  if not vi.overlap(a,q):return
  v=vi.intersect(mgr,a,q)*1000;row={'test':label,'part':n,'mm3':v};tests.append(row)
  if v>.001:hits.append(row)
 base=next(q for n,bn,q in ps if n=='Enclosure_Base');lid=next(q for n,bn,q in ps if n=='Removable_Lid')
 check('Closed lid/base',lid,'base',base)
 for n,bn,q in ps:
  if n==MODEL:
   check('VEML vs lid',q,'lid',lid);check('VEML vs base',q,'base',base)
   for nn,bb,t in ps:
    if nn in [MODEL,'Enclosure_Base','Removable_Lid'] or nn.startswith('HARDWARE_VEML7700'):continue
    check('VEML vs existing assembly',q,nn+'/'+bb,t)
 # Rigid printed lid withdrawal must clear the base tongue at every sample.
 for dz in [.2,.5,1,2,3,5,10,20]:
  q=mgr.copy(lid);t=adsk.core.Matrix3D.create();t.translation=adsk.core.Vector3D.create(0,0,dz/10);mgr.transform(q,t);check('Lid lift '+str(dz)+'mm',q,'base',base)
 # Full module assembly, including source model and fasteners, initial removal.
 for dz in [1,5,20]:
  for n,bn,q in ps:
   if n!=MODEL and not n.startswith('HARDWARE_VEML7700'):continue
   t=mgr.copy(q);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(0,0,dz/10);mgr.transform(t,m);check('Sensor assembly lifts '+str(dz)+'mm',t,'base',base)
 # Both QT cable approaches: nominal8wide x4high,15mm insertion length.
 x,y,z=[b.ev(p)*10 for p in ['veml_x','veml_y','veml_front_z']]
 for label,lo,hi in [('left QT',[x-15,y+4.89,z],[x+.192,y+12.89,z+4]),('right QT',[x+25.208,y+4.89,z],[x+40.208,y+12.89,z+4]),('5pin straight-header allowance',[x+6.35,y+1.27,z],[x+19.05,y+3.81,z+8.5])]:
  env=box(mgr,lo,hi)
  for n,bn,q in ps:
   if n==MODEL or n.startswith('HARDWARE_VEML7700'):continue
   check(label,env,n+'/'+bn,q)
 out={'tests':tests,'interferences':hits,'base_solids':b.component('Enclosure_Base').bRepBodies.count,'lid_solids':b.component('Removable_Lid').bRepBodies.count,'health':health(d),'actual_QT_cables_and_header_height_unmeasured':True,'QT_seals_must_be_removed_for_unplugging':True}
 b.report('mechanical-validation.json',out);print(json.dumps({'checks':len(tests),'interferences':hits,'health':health(d)}))

def alignment():
 b=B();d=b.d;c=b.component(MODEL);lid=b.component('Removable_Lid')
 def axes(comp,rad):
  out=[]
  for q in comp.bRepBodies:
   for f in q.faces:
    g=f.geometry
    if g.objectType=='adsk::core::Cylinder' and abs(g.radius*10-rad)<1e-5 and abs(g.axis.z)>.99:out.append([g.origin.x*10,g.origin.y*10])
  return out
 holes=axes(c,1.25);pilots=axes(lid,.8);out=[]
 for n,x,y in mounts():
  target=[b.ev('veml_x+'+x)*10,b.ev('veml_y+'+y)*10];p=min(holes,key=lambda p:math.dist(p,target));q=min(pilots,key=lambda p:math.dist(p,target));out.append({'mount':n,'PCB_axis_mm':p,'lid_axis_mm':q,'misalignment_mm':math.dist(p,q)})
 b.report('mount-alignment.json',out);print(json.dumps(out))

def sensor_withdrawal_checks():
 b=B();mgr=adsk.fusion.TemporaryBRepManager.get();ps=items(b);lid=next(q for n,bn,q in ps if n=='Removable_Lid');hits=[];count=0
 for dz in [.2,1,3,6,12]:
  for n,bn,q in ps:
   if n!=MODEL:continue
   t=mgr.copy(q);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(0,0,-dz/10);mgr.transform(t,m)
   if not vi.overlap(t,lid):continue
   count+=1;v=vi.intersect(mgr,t,lid)*1000
   if v>.001:hits.append({'withdrawal_down_mm':dz,'body':bn,'intersection_mm3':v})
 b.report('sensor-service-removal.json',{'sampled_downward_movements_mm':[.2,1,3,6,12],'exact_tests':count,'interferences':hits,'conditions':'Lid removed from base,4screws removed, QT cable unplugged, opaque backing/cable seal peeled. Sensor parts translated as a group; deformable tape not simulated.'});print(json.dumps({'withdrawal_tests':count,'interferences':hits}))

def optical_direct_ray_checks():
 b=B();mgr=adsk.fusion.TemporaryBRepManager.get();ps=items(b)
 # Analytic segment/AABB tests are geometric line-of-sight checks ONLY.
 # They are not light simulation, measured lux, reflection or opacity tests.
 x,y,z=[b.ev(p)*10 for p in ['veml_x','veml_y','veml_front_z']]
 left=b.ev('veml_chamber_x')*10;front=b.ev('veml_chamber_y')*10;L=b.ev('veml_chamber_length')*10;W=b.ev('veml_chamber_width')*10;bottom=b.ev('veml_shield_bottom_z')*10;roof=b.ev('closed_height-lid_thickness')*10
 walls=[('hood front',[left,front,bottom],[left+L,front+.8,roof])]
 # Split each actual side wall around its QT slot, rather than pretending
 # the cut-outs are solid. The required opaque cable masks close these leaks.
 qy0,qy1=y+4.89,y+12.89;qz0,qz1=z-.4,z+4.4
 for name,x0,x1 in [('hood left',left,left+.8),('hood right',left+L-.8,left+L)]:
  walls.extend([(name+' before QT',[x0,front,bottom],[x1,qy0,roof]),(name+' after QT',[x0,qy1,bottom],[x1,front+W,roof]),(name+' below QT',[x0,qy0,bottom],[x1,qy1,qz0]),(name+' above QT',[x0,qy0,qz1],[x1,qy1,roof])])
 # The opaque blank is required because the right QT entry otherwise
 # provides an unwanted direct sightline from several RGB positions.
 right_mask=('required opaque right QT blank',[left+L,y+4.39,z-.9],[left+L+.2,y+13.39,z+4.9])
 def crosses(a,c,lo,hi):
  t0,t1=0.,1.
  for p in range(3):
   dv=c[p]-a[p]
   if abs(dv)<1e-12:
    if a[p]<lo[p] or a[p]>hi[p]:return False
   else:
    t,u=sorted(((lo[p]-a[p])/dv,(hi[p]-a[p])/dv));t0=max(t0,t);t1=min(t1,u)
    if t0>t1:return False
  return t1>=0 and t0<=1
 sources=[]
 for n,bn,q in ps:
  bb=q.boundingBox;lo=[getattr(bb.minPoint,k)*10 for k in 'xyz'];hi=[getattr(bb.maxPoint,k)*10 for k in 'xyz']
  if n.startswith('Adafruit1643') and 1.3<hi[2]-lo[2]<1.5:sources.append(('RGB '+bn,[(a+c)/2 for a,c in zip(lo,hi)]))
  if n=='Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP' and 'LCD' in bn:
   for xx,yy in [(lo[0],lo[1]),(lo[0],hi[1]),(hi[0],lo[1]),(hi[0],hi[1]),((lo[0]+hi[0])/2,(lo[1]+hi[1])/2)]:sources.append(('LCD sample',[xx,yy,hi[2]]))
 sources.append(('own power LED requiring opaque cover',[x+3.556,y+12.573,z+.70866]))
 masks=[('required opaque left unused QT blank',[left-.2,y+4.39,z-.9],[left,y+13.39,z+4.9]),right_mask,('LED cover roof',[x+2.556,y+11.973,z+.75],[x+4.556,y+13.173,z+.9]),('LED cover right',[x+4.406,y+11.973,z],[x+4.556,y+13.173,z+.75]),('LED cover left',[x+2.556,y+11.973,z],[x+2.706,y+13.173,z+.75]),('LED cover front',[x+2.556,y+11.973,z],[x+4.556,y+12.123,z+.75]),('LED cover rear',[x+2.556,y+13.023,z],[x+4.556,y+13.173,z+.75])]
 targets=[[x+12.7+dx,y+13.716+dy,z+3] for dx,dy in [(0,0),(-2.5,-.8),(-2.5,.8),(2.5,-.8),(2.5,.8)]]
 results=[]
 for name,a in sources:
  for target in targets:
   blockers=[n for n,lo,hi in walls+masks if crosses(a,target,lo,hi)];results.append({'source':name,'source_mm':a,'target_mm':target,'blocked_by':blockers})
 # A representative ambient ray becomes available with a3mm lid lift.
 target=[x+12.7,y+13.716,z+3];oclo=[b.ev('veml_channel_x+veml_occluder_fit')*10,b.ev('veml_channel_end_y-2.3 mm')*10,b.ev('veml_channel_floor_z+veml_occluder_fit')*10];ochi=[b.ev('veml_channel_x+veml_channel_width-veml_occluder_fit')*10,b.ev('outside_width-wall_thickness+0.2 mm')*10,roof-.3]
 closed_source=[target[0],121,roof-.5];wall=([0,119.2,0],[150,120,roof]);closed_blocked=crosses(closed_source,target,*wall)
 opened_target=[target[0],target[1],target[2]+3];opened_source=[target[0],121,roof+2.5];open_blocked=crosses(opened_source,opened_target,*wall) or crosses(opened_source,opened_target,oclo,ochi)
 floor_lo=[b.ev('veml_channel_x-veml_shield_wall')*10,b.ev('veml_channel_y')*10,b.ev('veml_channel_floor_z-veml_shield_wall')*10+3];floor_hi=[b.ev('veml_channel_x+veml_channel_width+veml_shield_wall')*10,b.ev('veml_channel_end_y-2.6 mm')*10,b.ev('veml_channel_floor_z')*10+3];open_blocked=open_blocked or crosses(opened_source,opened_target,floor_lo,floor_hi)
 out={'method':'Analytic direct segment vs nominal opaque surfaces; not optical simulation','sources':len(sources),'rays':len(results),'unblocked_internal_rays':[r for r in results if not r['blocked_by']],'results':results,'right_QT_opaque_blank_REQUIRED':True,'both_unused_QT_blanks_and_sealed_header_backing_REQUIRED':True,'own_LED_opaque_cover_REQUIRED':True,'closed_ambient_ray_blocked_by_rear_wall':closed_blocked,'open_3mm_representative_ambient_ray_clear':not open_blocked,'opening_ray_mm':[opened_source,opened_target],'material_transmission_reflections_scattering_AND_real_lux_not_tested':True}
 b.report('optical-direct-ray-checks.json',out);print(json.dumps({k:v for k,v in out.items() if k not in ['results']}))
