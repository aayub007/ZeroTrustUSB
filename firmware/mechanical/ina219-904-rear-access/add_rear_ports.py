"""Three editable, provisional rear cable plug pass-throughs."""
from revise_click import *

def build():
 activate();b=B();d=b.d;base=b.component('Enclosure_Base');start=d.timeline.count
 if d.attributes.itemByName('PinAccessRevision','ports'):raise RuntimeError('Rear ports already exist')
 for n,e in [('rear_pass_width','18 mm'),('rear_pass_height','12 mm'),('rear_pc_pass_height','10 mm'),('rear_pass_corner_radius','3 mm'),('rear_pc_usb_x','47 mm'),('rear_pc_usb_z','48.6 mm'),('rear_esp_usb_x','110 mm'),('rear_esp_usb_z','45 mm'),('rear_power_x','110 mm'),('rear_power_z','28 mm')]:
  b.p(n,e,'PROVISIONAL cable plug pass-through. User confirms complete plugs pass through; actual plug housings/grommets unmeasured. No panel socket is implied.')
 out=[]
 for label,x,z in [('PC_USB_Cable','rear_pc_usb_x','rear_pc_usb_z'),('ESP32_USB_C_Programming_Cable','rear_esp_usb_x','rear_esp_usb_z'),('External_Power_Cable','rear_power_x','rear_power_z')]:
  height='rear_pc_pass_height' if label=='PC_USB_Cable' else 'rear_pass_height'
  sy='outside_width-wall_thickness-0.1 mm';sign=1 if base.xZConstructionPlane.geometry.normal.y>0 else -1
  plane=b.plane(base,label+'_PassThrough',str(sign)+'*('+sy+')',base.xZConstructionPlane)
  s=base.sketches.add(plane);s.name=label+'_PassThrough_Sketch';s.isComputeDeferred=True
  # XZ sketch uses X and Z; derive signs from model space instead of guessing.
  px=s.modelToSketchSpace(adsk.core.Point3D.create(1,b.ev(sy),0));pz=s.modelToSketchSpace(adsk.core.Point3D.create(0,b.ev(sy),1));dx=round(px.x);dz=round(pz.y)
  left=x+'-rear_pass_width/2';bottom=z+'-'+height+'/2'
  sx='('+left+')' if dx>0 else '-('+x+'+rear_pass_width/2)';sz='('+bottom+')' if dz>0 else '-('+z+'+'+height+'/2)'
  b.rect(s,sx,sz,'rear_pass_width',height)
  b.extrude(base,label+'_Through_Rear_Wall',s,str(sign)+'*(wall_thickness+0.2 mm)',CUT)
  edges=adsk.core.ObjectCollection.create();cx,cz=b.ev(x),b.ev(z);hw,hh=b.ev('rear_pass_width')/2,b.ev(height)/2
  for edge in base.bRepBodies.item(0).edges:
   if not edge.startVertex or not edge.endVertex:continue
   p,q=edge.startVertex.geometry,edge.endVertex.geometry
   if abs(p.x-q.x)>1e-6 or abs(p.z-q.z)>1e-6 or abs(p.y-q.y)<b.ev('wall_thickness')-1e-5:continue
   if abs(abs(p.x-cx)-hw)<1e-5 and abs(abs(p.z-cz)-hh)<1e-5:edges.add(edge)
  if edges.count!=4:raise RuntimeError('Expected four rear tunnel corner edges for '+label+', found '+str(edges.count))
  inp=base.features.filletFeatures.createInput();inp.edgeSetInputs.addConstantRadiusEdgeSet(edges,b.v('rear_pass_corner_radius'),False)
  base.features.filletFeatures.add(inp).name=label+'_R3_PassThrough_Corners'
  out.append({'purpose':label,'centre_xz_mm':[b.ev(x)*10,b.ev(z)*10],'width_mm':18,'height_mm':b.ev(height)*10,'corner_radius_mm':3,'rear_wall_y_mm':120,'plug_fit_verified':False})
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if base.bRepBodies.count!=1:raise RuntimeError('Base must remain one body')
 b.stage(start,'Three_Rear_Cable_Plug_PassThroughs_PROVISIONAL')
 b.report('rear-openings.json',out);d.attributes.add('PinAccessRevision','ports','User-confirmed cable pass-throughs. Provisional 18x12mm R3, actual plugs unmeasured; no panel connector or sealing/strain relief implied.')
 print(json.dumps(out))

def refine_cradle():
 activate();b=B();base=b.component('Enclosure_Base')
 # Keep the strap's rear leg clear of its PCB bearing.
 for s in base.sketches:
  if s.name=='OpenClick_Front_Margin_Back_Bearing_Sketch':
   for dim in s.sketchDimensions:
    e=dim.parameter.expression.replace(' ','')
    if e=='click_y':dim.parameter.expression='click_y+1.4 mm'
    if e=='1.3mm':dim.parameter.expression='0.8 mm'
 # More clearance for the source header housings during forward insertion.
 for f in base.features.extrudeFeatures:
  if f.name=='OpenClick_Lower_Integral_Tie_Anchor':f.extentOne.distance.expression='1 mm'
 b.box(base,'OpenClick_Upper_Header_Housing_Slide_Clearance','click_x-4.9 mm','click_y-2.8 mm','click_z+click_board_width+0.2 mm','3.6 mm','5.1 mm','0.4 mm',CUT)
 b.d.computeAll()
 if check_health(b.d):raise RuntimeError(str(check_health(b.d)))
 if base.bRepBodies.count!=1:raise RuntimeError('Cradle refinement split base')
 print('Cable-tie rear leg and header housing withdrawal clearances refined')
