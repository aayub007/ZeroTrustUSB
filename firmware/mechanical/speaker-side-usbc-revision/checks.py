from revise import *
import verify_final as old
from verify_revision import box
import validate_integral as vi

def verify():
 old.B=B;old.HERE=HERE
 old.checks('mounts');old.checks('fit');old.checks('tps');old.alignment()
 b=B();mgr=adsk.fusion.TemporaryBRepManager.get();items=vi.physical(b)
 specs=[('PC_USB_Rear',[39,95,19],[53,121,27]),('External_Power_Rear',[104,95,19],[118,121,27]),('ESP32_USB_C_Side',[125,40,19],[151,54,27])]
 tests=[];hits=[]
 for label,lo,hi in specs:
  env=box(mgr,lo,hi)
  for n,bn,q in items:
   if not vi.overlap(env,q):continue
   v=vi.intersect(mgr,env,q)*1000;row={'clearance':label,'part':n+'/'+bn,'intersection_mm3':v};tests.append(row)
   if v>.001:hits.append(row)
 # Speaker slides vertically into the open holder. With the flexible catches
 # displaced by hand, the rigid frame/body clears the guides; clip flexibility
 # and actual tab shape are physical-fit assumptions, not a certified motion.
 rear_gap=(b.ev('outside_width-wall_thickness-ux_speaker_y-ux_speaker_depth'))*10
 out={'nominal_plug_grip_mm':[14,8],'approach_depth_mm':25,'clearance_boxes_mm':specs,'tests':tests,'interferences':hits,'speaker_to_rear_inner_wall_mm':rear_gap,'speaker_top_to_carrier_underside_mm':b.ev('switch_z-switch_post_height-switch_carrier_thickness-(ux_speaker_z+ux_speaker_body)')*10,'holder_and_speaker_fit_provisional':True,'actual_plug_header_and_wire_sizes_unmeasured':True,'cables_use_part_of_PCB_25mm_wiring_budget':True,'future_PCB_keepouts_local_mm':[{'name':'PC cable','xy_box':[[29,75],[43,80]],'max_component_height_recommendation_mm':6},{'name':'Power cable','xy_box':[[94,75],[108,80]],'max_component_height_recommendation_mm':6},{'name':'ESP cable','xy_box':[[115,20],[130,34]],'max_component_height_recommendation_mm':6}],'no_electronics_or_firmware_changes':True,'health':health(b.d)}
 b.report('cable-and-speaker-access.json',out);print(json.dumps({'plug_tests':len(tests),'interferences':hits,'speaker_rear_gap_mm':rear_gap,'health':health(b.d)}))

def add_access_references():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.newcomponent('LOWER_CABLE_PLUG_ACCESS_ASSUMED_NOT_FOR_PRINT')
 for label,x,y,z,l,w,h in [('PC_USB_Rear',39,95,19,14,26,8),('External_Power_Rear',104,95,19,14,26,8),('ESP32_USB_C_Side',125,40,19,26,14,8)]:b.box(c,label+'_Nominal_Grip_Approach',*[str(v)+' mm' for v in [x,y,z,l,w,h]])
 next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True;next(o for o in b.root.occurrences if o.component==c).isLightBulbOn=False
 d.timeline.moveToEnd();d.computeAll();print('Switchable non-print plug access references added; final PCB layout needs these cable keepouts.')
