"""Explicitly targeted, reversible final mechanical revision stages."""
import sys,os,json,math,importlib
HERE=os.path.dirname(__file__)
sys.path.insert(0,os.path.dirname(HERE)+'/ina219-904-rear-access')
from revise_click import B as PriorB,adsk,NEW,JOIN,CUT,check_health,mate,appearance

class B(PriorB):
 def report(self,n,v):
  with open(HERE+'/'+n,'w',encoding='utf8') as f:json.dump(v,f,indent=2)

def trial_lightweight():
 b=B();d=b.d
 changes={'wall_thickness':'1.2 mm','floor_thickness':'1.2 mm','lid_thickness':'1.6 mm','outside_corner_radius':'1 mm','lid_counterbore_depth':'0.4 mm','pcb_underside_clearance':'9.8 mm'}
 old={n:d.userParameters.itemByName(n).expression for n in changes};b.report('before-lightweight-parameters.json',old)
 for n,e in changes.items():b.p(n,e)
 d.computeAll()
 out={'changes':changes,'health':check_health(d),'volumes':{n:b.component(n).bRepBodies.item(0).volume*1000 for n in ['Enclosure_Base','Removable_Lid']}}
 b.report('lightweight-trial.json',out);print(json.dumps(out))

def inspect_source():
 b=B();c=b.newcomponent('SOURCE_POLOLU_3729_usb09b_OFFICIAL_STEP_HIDDEN')
 if not b.app.importManager.importToTarget(b.app.importManager.createSTEPImportOptions(HERE+'/tps2116-official.step'),c):raise RuntimeError('STEP import failed')
 o=next(o for o in b.root.occurrences if o.component==c);o.isLightBulbOn=False
 out=[]
 def walk(o):
  for q in o.bRepBodies:
   out.append({'path':o.fullPathName,'body':q.name,'mm_bounds':[[getattr(p,k)*10 for k in 'xyz'] for p in [q.boundingBox.minPoint,q.boundingBox.maxPoint]],'volume_mm3':q.volume*1000})
  for ch in o.childOccurrences:walk(ch)
 walk(o);b.report('tps-source-geometry.json',out);print(json.dumps(out))

def lighten_stage2():
 b=B();d=b.d;base=b.component('Enclosure_Base');lid=b.component('Removable_Lid')
 for f in base.features:
  if f.name.startswith('RGB_Insulating_Washer_Lift_Clearance_Pocket'):f.isSuppressed=True
 for f in lid.features:
  if f.name=='Four_Lid_Button_Head_Counterbores':f.isSuppressed=True
 for n,e in {'wall_thickness':'0.8 mm','floor_thickness':'0.8 mm','pcb_underside_clearance':'10.2 mm','lid_thickness':'1.2 mm','closed_height':'80 mm','lip_thickness':'1.2 mm','outside_corner_radius':'0.6 mm','lid_boss_diameter':'7 mm'}.items():b.p(n,e,'Final FDM mass-limited revision: 0.4mm nozzle, thin skins reinforced locally. PCB bottom remains Z11mm.')
 d.computeAll()
 print(json.dumps({'health':check_health(d),'volumes':{n:b.component(n).bRepBodies.item(0).volume*1000 for n in ['Enclosure_Base','Removable_Lid']}}))

def health(d):
 return [{'component':c.name,'feature':f.name,'message':f.errorOrWarningMessage} for c in d.allComponents for f in c.features if not f.isSuppressed and f.errorOrWarningMessage]

def mounts_and_pockets():
 b=B();d=b.d;base=b.component('Enclosure_Base');lid=b.component('Removable_Lid');pcb=next(c for c in d.allComponents if c.name.startswith('PCB_Reference_'))
 d.timeline.moveToEnd()
 for f in lid.features:
  if f.name=='Display2050_Provisional_Underside_Panel_Pocket':f.isSuppressed=True
 for f in list(base.features)[::-1]:
  if f.name in ['Four_PCB_M3_Tap_Pilots_PROVISIONAL','Four_Central_PCB_Standoffs_PROVISIONAL']:f.isSuppressed=True
 for f in pcb.features:
  if f.name=='Four_PCB_Clearance_Holes_PROVISIONAL':f.isSuppressed=True
 b.p('closed_height','76 mm','Compact revision. Full 25mm main PCB space retained; source models and assumed headers must be checked closed.')
 b.p('lid_thickness','1 mm','Five 0.2mm layers plus integral locating rim/display mount/ring reinforcement; PLA nozzle0.4. Slicer review required.')
 b.p('pcb_mount_hole_diameter','5.08 mm','User supplied current-board drill; latest local board file differs.')
 b.p('pcb_mount_washer_od','8 mm','Nominal M3 large washer; actual purchased hardware unconfirmed.')
 start=d.timeline.count
 coords=[('BL',9.13,8.415),('BR',120.89,8.415),('TL',10.0726,71.915),('TR',120.89,71.915)]
 for label,x,y in coords:
  b.p('pcb_mount_'+label+'_x',str(x)+' mm','Top/component view, PCB bottom-left origin; user supplied actual asymmetric pattern.')
  b.p('pcb_mount_'+label+'_y',str(y)+' mm','Top/component view, +Y upward; no mirror.')
  xx='pcb_origin_x+pcb_mount_'+label+'_x';yy='pcb_origin_y+pcb_mount_'+label+'_y';top='floor_thickness+pcb_underside_clearance'
  b.disk(base,'PCB_'+label+'_Aligned_Integral_Standoff',xx,yy,'floor_thickness','pcb_standoff_diameter','pcb_underside_clearance',JOIN)
  b.disk(base,'PCB_'+label+'_M3_Blind_Pilot',xx,yy,top+'-pcb_pilot_depth','m3_pilot_diameter','pcb_pilot_depth',CUT)
  b.disk(pcb,'PCB_'+label+'_UserPattern_D5p08',xx,yy,top,'pcb_mount_hole_diameter','pcb_thickness',CUT)
  c=b.newcomponent('HARDWARE_PCB_'+label+'_M3x8_And_8mm_Washer_NOMINAL')
  b.disk(c,'M3_Plain_Shank',xx,yy,top+'+pcb_thickness+1 mm-pcb_screw_length','3 mm','pcb_screw_length')
  b.disk(c,'M3_Pan_Head',xx,yy,top+'+pcb_thickness+1 mm','5.5 mm','2 mm',JOIN)
  b.disk(c,'Large_Washer_Over_D5p08_BoardHole',xx,yy,top+'+pcb_thickness','pcb_mount_washer_od','1 mm',NEW,'3.2 mm')
  mate(b,c,['0 mm','0 mm','0 mm'],'PCB_'+label+'_Removable_M3_Fastener')
 pcb.name='PCB_Reference_130x80_USER_COORDINATES_LatestBoardVerificationPending'
 # Open weight-saving cores below the blind screw engagement zones.
 for i,(x,y) in enumerate([('lid_boss_offset','lid_boss_offset'),('outside_length-lid_boss_offset','lid_boss_offset'),('lid_boss_offset','outside_width-lid_boss_offset'),('outside_length-lid_boss_offset','outside_width-lid_boss_offset')],1):
  b.disk(base,'Lid_Boss_'+str(i)+'_OpenBottom_Lightweight_Core',x,y,'-0.1 mm','4.6 mm','closed_height-lid_thickness-lid_pilot_depth-1.5 mm',CUT)
 # Remove redundant thick back panel while retaining the outer skin, end
 # columns, mounting crossmembers, floor attachment and existing 45deg ramps.
 b.box(base,'USB5858_Lower_Panel_Lightening_Window','host_origin_x+host_board_standoff','host_floor_panel_y+5 mm','floor_thickness+2 mm','host_floor_panel_thickness-0.05 mm','host_floor_panel_span-10 mm','host_origin_z-host_floor_frame_margin-floor_thickness-4 mm',CUT)
 b.box(base,'USB5858_Central_Panel_Lightening_Window','host_origin_x+host_board_standoff','host_floor_panel_y+7 mm','host_origin_z+6 mm','host_floor_panel_thickness-0.05 mm','host_floor_panel_span-14 mm','10 mm',CUT)
 d.timeline.moveToEnd();d.computeAll()
 out={'health':health(d),'volume_mm3':{n:b.component(n).bRepBodies.item(0).volume*1000 for n in ['Enclosure_Base','Removable_Lid']},'board_pattern_source':'User supplied, not matched to old local board','coordinates':coords}
 b.report('mounts-and-pockets.json',out);print(json.dumps(out))

def tps_model_and_mount():
 b=B();d=b.d;d.timeline.moveToEnd();base=b.component('Enclosure_Base')
 params={'tps_x':'114.5 mm','tps_y':'5 mm','tps_bottom_z':'42 mm','tps_board_length':'25.4 mm','tps_board_width':'12.7 mm','tps_board_thickness':'1.02 mm','tps_hole_left_x':'2.54 mm','tps_hole_right_x':'22.86 mm','tps_hole_y':'6.35 mm','tps_hole_diameter':'2.1844 mm','tps_mount_od':'4.5 mm','tps_pilot_diameter':'1.6 mm','tps_screw_length':'5 mm'}
 for n,e in params.items():b.p(n,e,'Pololu3729 usb09b: source STEP/drawing/DXF geometry; nominal M2x5 hardware and mounting allowances must be physically verified.')
 c=b.newcomponent('Pololu3729_TPS2116_usb09b_OFFICIAL_STEP')
 src=next(o for o in b.root.allOccurrences if o.component.name=='usb09a' and o.fullPathName.startswith('SOURCE_POLOLU_3729'))
 mgr=adsk.fusion.TemporaryBRepManager.get();bf=c.features.baseFeatures.add();bf.name='Pololu_Official_3728_3729_Shared_Mechanical_STEP_Unscaled';bf.startEdit()
 q=c.bRepBodies.add(mgr.copy(src.bRepBodies.item(0)),bf);q.name='Official_Pololu_usb09_Mechanical_Model';bf.finishEdit()
 for mode in ['rotate','translate']:
  oc=adsk.core.ObjectCollection.create();oc.add(c.bRepBodies.item(0));inp=c.features.moveFeatures.createInput2(oc)
  if mode=='rotate':
   t=adsk.core.Matrix3D.create();t.setToRotation(-math.pi/2,adsk.core.Vector3D.create(1,0,0),adsk.core.Point3D.create(0,0,0));inp.defineAsFreeMove(t)
  else:inp.defineAsTranslateXYZ(b.v('tps_x'),b.v('tps_y'),b.v('tps_bottom_z+tps_board_width'),False)
  c.features.moveFeatures.add(inp).name='TPS2116_Editable_'+mode
 next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
 # Exact official holes: centres2.54/22.86,6.35mm. Drawing D2.18;
 # DXF crosshair span0.086inch=2.1844mm. Intended for M2/#2 screws.
 from build_mount import rear_holes
 for i,lx in enumerate(['tps_hole_left_x','tps_hole_right_x'],1):
  x='tps_x+'+lx;z='tps_bottom_z+tps_board_width-tps_hole_y'
  rear_holes(b,base,'TPS2116_Source_Hole_'+str(i)+'_Integral_FrontWall_Boss','wall_thickness-0.2 mm',[(x,z)],'tps_mount_od','tps_y-wall_thickness+0.2 mm',JOIN)
  rear_holes(b,base,'TPS2116_M2_Blind_Pilot_'+str(i),'tps_y-4 mm',[(x,z)],'tps_pilot_diameter','4 mm',CUT)
  hw=b.newcomponent('HARDWARE_TPS2116_M2x5_'+str(i)+'_NOMINAL')
  rear_holes(b,hw,'Nominal_M2_Shank','tps_y+tps_board_thickness-tps_screw_length',[(x,z)],'2 mm','tps_screw_length',NEW)
  rear_holes(b,hw,'Nominal_M2_Head','tps_y+tps_board_thickness',[(x,z)],'3.5 mm','1.6 mm',JOIN)
  mate(b,hw,['0 mm','0 mm','0 mm'],'TPS2116_Removable_Fastener_'+str(i))
 d.timeline.moveToEnd();d.computeAll()
 b.report('tps-installation.json',{'source_STEP':'https://www.pololu.com/file/0J2237/tps2116-power-mux-with-usb-type-c.step','drawing':'https://www.pololu.com/file/0J2236/tps2116-power-mux-with-usb-type-c-dimensions.pdf','DXF':'https://www.pololu.com/file/0J2238/usb09-drill.dxf','source_STEP_name_usb09a_shared_for_3728_and_3729':True,'installed_electrical_variant':'3729 usb09b USB VBUS internally VIN2','source_volume_mm3':433.6728316302554,'installed_volume_mm3':c.bRepBodies.item(0).volume*1000,'hole_centres_mm':[[2.54,6.35],[22.86,6.35]],'CAD_axis_misalignment_mm':[0,0],'hardware':'Two nominal M2x5, assumed1.02mm board,3.98mm engagement in4mm pilots','populated_headers_and_plug_not_measured':True,'health':health(d)})
 print(json.dumps({'health':health(d),'print_volume_mm3':sum(b.component(n).bRepBodies.item(0).volume*1000 for n in ['Enclosure_Base','Removable_Lid'])}))

def tps_access_correction():
 b=B();d=b.d;d.timeline.moveToEnd();base=b.component('Enclosure_Base')
 b.p('tps_bottom_z','46 mm','Raised4mm to keep both M2 screwdriver approaches clear of the MAX3421E fasteners.')
 b.p('tps_header_projection_allowance','12 mm','Nominal installed header/socket/wire approach; actual purchased headers unmeasured.')
 # The reserved header volume grazes0.61mm of the INA frame column outer
 # edge. Relieve only that edge, leaving the M2 pilot and3.8mm column width.
 b.box(base,'INA219_Column_Outer_Edge_Relief_For_TPS_Header_Access','tps_x-0.1 mm','15.9 mm','tps_bottom_z-0.2 mm','0.9 mm','3.2 mm','tps_board_width+0.4 mm',CUT)
 d.timeline.moveToEnd();d.computeAll()
 print(json.dumps({'health':health(d),'print_volume_mm3':sum(b.component(n).bRepBodies.item(0).volume*1000 for n in ['Enclosure_Base','Removable_Lid'])}))

def wiring_envelopes():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.newcomponent('WIRING_ACCESS_ASSUMPTIONS_NOT_FOR_PRINT_SWITCH_VISIBILITY')
 specs=[('Front_Logic_Bundle_Nominal_6mm',[35,8,34],[65,6,6]),('Rear_Power_Bundle_Nominal_5mm',[55,105,30],[75,5,5]),('USB_Data_Pair_Approach_Nominal_4mm',[50.5,87,48],[13.5,4,4])]
 for n,lo,sz in specs:b.box(c,n,*[str(v)+' mm' for v in lo+sz])
 mate(b,c,['0 mm','0 mm','0 mm'],'Switchable_Wiring_Assumptions');next(o for o in b.root.occurrences if o.component==c).isLightBulbOn=False
 d.timeline.moveToEnd();d.computeAll();b.report('wiring-envelopes.json',{'assumptions':specs,'not_physical_wires':True,'excluded_from_print':True,'individual_wires_not_added':True});print('Three switchable nominal bundle corridors; no printable wiring geometry.')

def header_access_relief():
 b=B();d=b.d;d.timeline.moveToEnd();base=b.component('Enclosure_Base')
 # Bridge the upper Click edge guide around the display-header corridor.
 # Its front-edge beam connects the existing front anchor and rear guide;
 # the local window then clears the assumed display header without detaching
 # the rear guide from the single printed base.
 b.box(base,'Click_Upper_Guide_Integral_FrontEdge_Bypass_Beam','click_x+click_fit','click_y+1 mm','click_z+click_board_width','click_rail_wall','31 mm','1.8 mm',JOIN)
 b.box(base,'Display_Header_Access_Window_Through_Click_Upper_Support','display_board_origin_x+2.54 mm-2 mm','display_board_origin_y+33.02 mm-25.9 mm','display_board_origin_z-display_header_assumed_depth-0.3 mm','4 mm','51.8 mm','display_header_assumed_depth+0.6 mm',CUT)
 c=b.component('WIRING_ACCESS_ASSUMPTIONS_NOT_FOR_PRINT_SWITCH_VISIBILITY')
 s=next(s for s in c.sketches if s.name=='Front_Logic_Bundle_Nominal_6mm_Sketch')
 for dim in s.sketchDimensions:
  val=dim.parameter.expression.replace(' ','')
  if val=='65mm':dim.parameter.expression='55 mm'
  elif val=='6mm':dim.parameter.expression='5 mm'
  elif val=='8mm':dim.parameter.expression='10 mm'
 env=json.load(open(HERE+'/wiring-envelopes.json'));env['assumptions'][0]=['Front_Logic_Bundle_Nominal_5mm',[35,10,34],[55,5,6]];b.report('wiring-envelopes.json',env)
 d.timeline.moveToEnd();d.computeAll();print(json.dumps({'health':health(d),'base_bodies':base.bRepBodies.count,'print_volume_mm3':sum(b.component(n).bRepBodies.item(0).volume*1000 for n in ['Enclosure_Base','Removable_Lid'])}))
