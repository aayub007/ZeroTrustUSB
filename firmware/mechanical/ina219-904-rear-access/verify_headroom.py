"""Verify the approved empty PCB space with transient geometry only."""
from revise_click import *
import importlib
import validate_integral
importlib.reload(validate_integral)
from verify_revision import box
from deliver_revision import lidpart

def restore_lid_offset():
 activate();b=B();desired=json.load(open(FOLDER+'/before-headroom-user-lid-pose.json'))
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');inverse=lid.transform2.copy();inverse.invert();q=list(inverse.asArray())
 delta=[sum(desired[i*4+k]*q[k*4+j] for k in range(4)) for i in range(4) for j in range(4)]
 poses=[(o,list(o.transform2.asArray())) for o in b.root.occurrences if lidpart(o.component.name)]
 for o,m in poses:
  a=[sum(delta[i*4+k]*m[k*4+j] for k in range(4)) for i in range(4) for j in range(4)];t=adsk.core.Matrix3D.create();t.setWithArray(a);o.transform2=t
 if b.d.snapshots.hasPendingSnapshot:b.d.snapshots.add().name='Keep_User_Lid_Inspection_Offset_After_Headroom_Change'
 b.d.computeAll();print('User lid inspection offset restored with updated lid assembly geometry')

def verify():
 activate();b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get();items=validate_integral.physical(b)
 x=b.ev('pcb_origin_x')*10;y=b.ev('pcb_origin_y')*10;top=b.ev('floor_thickness+pcb_underside_clearance+pcb_thickness')*10
 lo=[x,y,top];hi=[x+b.ev('pcb_length')*10,y+b.ev('pcb_width')*10,top+b.ev('pcb_overhead_clearance')*10]
 reserved=box(mgr,lo,hi);hits=[];candidates=[]
 for n,bn,q in items:
  if n.startswith('PCB_Reference_'):continue
  if not validate_integral.overlap(reserved,q):continue
  candidates.append(n+'/'+bn);v=validate_integral.intersect(mgr,reserved,q)
  if v>1e-7:hits.append({'component':n,'body':bn,'intersection_mm3':v*1000})
 sizes={n:b.ev(n)*10 for n in ['outside_length','outside_width','closed_height','pcb_length','pcb_width','pcb_thickness','pcb_overhead_clearance']}
 out={'protected_box_mm':[lo,hi],'dimensions_mm':sizes,'exact_candidates':candidates,'interferences':hits,'feature_messages':check_health(d),'base_bodies':b.component('Enclosure_Base').bRepBodies.count,'lid_bodies':b.component('Removable_Lid').bRepBodies.count,'no_physical_keepout_solid_added':True,'actual_populated_PCB_and_wires_not_supplied':True}
 b.report('pcb-headroom-validation.json',out);print(json.dumps(out))

def check_lid_and_header_allowances():
 activate();b=B();mgr=adsk.fusion.TemporaryBRepManager.get();items=validate_integral.physical(b)
 base=next(q for n,_,q in items if n=='Enclosure_Base');lid=next(q for n,_,q in items if n=='Removable_Lid')
 hits=[];v=validate_integral.intersect(mgr,base,lid)
 if v>1e-7:hits.append({'part':'Base / closed lid','volume_mm3':v*1000})
 # Source PCB rows, rotated into the existing display orientation. Header
 # depth/width are explicit service allowances, not measured installed parts.
 y=b.ev('display_board_origin_y')*10+33.02;z=b.ev('display_board_origin_z')*10
 depth=b.ev('display_header_assumed_depth')*10;half=b.ev('display_header_assumed_halfwidth')*10
 allowances=[]
 for localx in [2.54,93.472]:
  x=b.ev('display_board_origin_x')*10+localx
  lo=[x-half,y-25.4,z-depth];hi=[x+half,y+25.4,z]
  body=box(mgr,lo,hi);allowances.append([lo,hi])
  for n,bn,q in items:
   if lidpart(n) or not validate_integral.overlap(body,q):continue
   vv=validate_integral.intersect(mgr,body,q)
   if vv>1e-7:hits.append({'part':n+'/'+bn,'allowance':'assumed display header','volume_mm3':vv*1000})
 out={'closed_base_lid_interference_mm3':v*1000,'assumed_display_header_boxes_mm':allowances,'interferences':hits,'installed_headers_not_measured':True,'feature_messages':check_health(b.d)}
 b.report('lid-header-clearance-validation.json',out);print(json.dumps(out))
