"""Targeted exact checks of the changed mechanical interfaces."""
from revise_click import *
sys.path.insert(0,os.path.join(os.path.dirname(FOLDER),'current-limit-4999'))
from validate_integral import physical,overlap,intersect
INA='Adafruit904_INA219_STEMMA_QT_MFR_STEP_TerminalHeightNominal'

def box(mgr,lo,hi):
 return mgr.createBox(adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(*[(a+z)/20 for a,z in zip(lo,hi)]),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),*( [(z-a)/10 for a,z in zip(lo,hi)] )))

def check_access():
 activate();b=B();mgr=adsk.fusion.TemporaryBRepManager.get();items=physical(b);hits=[];tests=[]
 px=b.ev('click_x')*10;py=b.ev('click_y')*10;pz=b.ev('click_z')*10
 # Space immediately behind the pin tips; leaves 0.2mm before actual metal.
 tip=px-10.11019938636;end=tip-0.2
 cases=[('Click_lower_pin_access',[end-14.8,py+2.54,pz-0.8],[end,py+22.86,pz+3.2]),('Click_upper_pin_access',[end-14.8,py+2.54,pz+22],[end,py+22.86,pz+26])]
 back=b.ev('outside_width')*10
 for label,xp,zp in [('PC_USB','rear_pc_usb_x','rear_pc_usb_z'),('ESP_USB','rear_esp_usb_x','rear_esp_usb_z'),('Power','rear_power_x','rear_power_z')]:
  xx,zz=b.ev(xp)*10,b.ev(zp)*10
  cases.append((label+'_nominal_14x8_grip',[xx-7,back-25,zz-4],[xx+7,back+1,zz+4]))
 ix,iy,iz=b.ev('ina_x')*10,b.ev('ina_y')*10,b.ev('ina_board_bottom_z')*10
 cases += [('INA_left_QT_nominal_approach',[ix-15,iy+.5,iz+6.16],[ix,iy+8.5,iz+14.16]),('INA_right_QT_nominal_approach',[ix+25.4,iy+.5,iz+6.16],[ix+40.4,iy+8.5,iz+14.16])]
 for label,lo,hi in cases:
  body=box(mgr,lo,hi);count=0
  for name,bn,q in items:
   if not overlap(body,q):continue
   count+=1;v=intersect(mgr,body,q)
   if v>1e-7:hits.append({'test':label,'part':name+'/'+bn,'volume_mm3':v*1000})
  tests.append({'name':label,'bounds_mm':[lo,hi],'exact_candidates':count})
 out={'tests':tests,'interferences':hits,'actual_plug_fit_verified':False,'display_installed_header_envelope_unverified':True,'feature_messages':check_health(b.d)}
 b.report('access-validation.json',out);print(json.dumps(out))

def check_mounts():
 activate();b=B();mgr=adsk.fusion.TemporaryBRepManager.get();items=physical(b);base=next(q for n,_,q in items if n=='Enclosure_Base');hits=[];count=0
 for n,bn,q in items:
  wanted=(n==INA or n.startswith('HARDWARE_Click_Nylon_CableTie') or n.startswith('PCB_Reference_PROVISIONAL_130x80'))
  # For the Click, its board and header bodies cover the new edge interfaces.
  wanted=wanted or (n==MODEL and ('Board (' in bn or 'PinHeader' in bn))
  if not wanted or not overlap(base,q):continue
  count+=1;v=intersect(mgr,base,q)
  if v>1e-7:hits.append({'a':'Enclosure_Base','b':n+'/'+bn,'volume_mm3':v*1000})
 tie=next(q for n,_,q in items if n.startswith('HARDWARE_Click_Nylon_CableTie'))
 for n,bn,q in items:
  if n!=MODEL or not overlap(tie,q):continue
  count+=1;v=intersect(mgr,tie,q)
  if v>1e-7:hits.append({'a':'Nominal_Click_cable_tie','b':n+'/'+bn,'volume_mm3':v*1000})
 out={'exact_candidates_tested':count,'interferences':hits,'feature_messages':check_health(b.d),'physical_clip_wire_and_hardware_fit_unverified':True}
 b.report('mount-validation.json',out);print(json.dumps(out))
