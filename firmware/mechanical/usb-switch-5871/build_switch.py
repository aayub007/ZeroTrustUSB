"""Source-CAD #5871 reconstruction, using unscaled matched connector STEP."""
import os,sys,json,math
sys.path.insert(0,os.path.dirname(__file__))
from inspect_connector import B,activate,adsk,check_health,FOLDER,SOURCE
from build_audio import mate,appearance
from rebuild_simple import profiles_extrude
NEW=adsk.fusion.FeatureOperations.NewBodyFeatureOperation
CUT=adsk.fusion.FeatureOperations.CutFeatureOperation
MODEL='Adafruit5871_TS3USB30_SOURCE_CAD_Matched_USB_C_STEP_OtherHeightsNominal'

def data():return json.load(open(os.path.join(FOLDER,'source-geometry.json'),encoding='utf-8-sig'))
def point(x,y):return adsk.core.Point3D.create(x/10,y/10,0)
def mapped(p):return (20.32-p[0],22.86-p[1])
def edges(s,rows):
 for row in rows:
  a=mapped(row['a']);z=mapped(row['b']);theta=float(row.get('curve') or 0)*math.pi/180
  if abs(theta)<1e-8:q=s.sketchCurves.sketchLines.addByTwoPoints(point(*a),point(*z))
  else:
   dx=z[0]-a[0];dy=z[1]-a[1];k=1/(2*math.tan(theta/2));center=((a[0]+z[0])/2-dy*k,(a[1]+z[1])/2+dx*k)
   q=s.sketchCurves.sketchArcs.addByCenterStartSweep(point(*center),point(*a),theta)
  q.isFixed=True
def polygon(s,pts):
 for i,p in enumerate(pts):
  q=s.sketchCurves.sketchLines.addByTwoPoints(point(*p),point(*pts[(i+1)%len(pts)]));q.isFixed=True
def circles(s,pts):
 for x,y,dia in pts:
  q=s.sketchCurves.sketchCircles.addByCenterRadius(point(x,y),dia/20);q.isFixed=True
def component_pose(e):
 r=e.get('rot') or 'R0';angle=float(r.replace('R','').replace('M','') or 0)+180
 return (20.32-e['x'],22.86-e['y'],angle*math.pi/180)
def rect_at(e,l,w):
 x,y,a=component_pose(e)
 return [(x+u*math.cos(a)-v*math.sin(a),y+u*math.sin(a)+v*math.cos(a)) for u,v in [(-l/2,-w/2),(l/2,-w/2),(l/2,w/2),(-l/2,w/2)]]

def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('Switch5871','model'):raise RuntimeError('Already built')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if not b.doc.save('Checkpoint before source-CAD #5871 model and matched unscaled USB-C component'):raise RuntimeError('Checkpoint failed')
 source=data();start=d.timeline.count
 for n,e,comment in [('switch_x','65 mm','Provisional installation position'),('switch_y','81 mm','Provisional installation position; USB-C faces case -Y'),('switch_z','39 mm','PCB underside; clearance to populated main PCB unverified'),('switch_pcb_thickness','1.57 mm','Nominal two-layer source stack; physical board unmeasured'),('switch_published_total_height','4.9 mm','Manufacturer published height; reserve independently of modeled packages'),('switch_connector_footprint_y_shift','-5.10793051847112 mm','Align manufacturer STEP tabs to same named PCB package: front/back pair centroid mismatch <=0.0025mm; no scaling')]:b.p(n,e,comment)
 c=b.newcomponent(MODEL)
 s=b.sketch(c,'5871_Exact_Manufacturer_Rounded_Board_Outline','0 mm');edges(s,source['outline'])
 plate=b.extrude(c,'5871_Source_Outline_PCB_Nominal_Stack',s,'switch_pcb_thickness').bodies.item(0);plate.name='5871_PCB_20p32x22p86_R2p54_SOURCE_CAD';plate.appearance=appearance(b,'Plastic - Matte (Black)')
 s=b.sketch(c,'5871_Actual_Plated_Holes_And_USB_Slots','0 mm')
 holes=[]
 for pad in source['pads']:
  if pad['element']=='X1':continue
  x,y=mapped((pad['x'],pad['y']));holes.append((x,y,pad['drill']))
 circles(s,holes);edges(s,source['usb_milled_slots']);profiles_extrude(b,c,'5871_Source_Drilled_Holes_And_Milled_Slots',s,'switch_pcb_thickness',CUT)
 # Thin source-positioned pad solids; these are not routed enclosure wiring.
 s=b.sketch(c,'5871_Source_Annular_Plating','switch_pcb_thickness')
 for pad in source['pads']:
  if pad['element']=='X1':continue
  x,y=mapped((pad['x'],pad['y']));dia=float(pad['diameter'] or 1.8);circles(s,[(x,y,dia),(x,y,pad['drill'])])
 s.isComputeDeferred=False
 ps=adsk.core.ObjectCollection.create()
 for p in s.profiles:
  if p.profileLoops.count==2:ps.add(p)
 inp=c.features.extrudeFeatures.createInput(ps,NEW);inp.setDistanceExtent(False,b.v('0.035 mm'));f=c.features.extrudeFeatures.add(inp);f.name='5871_Source_Annular_Pads_Nominal_Copper';s.isVisible=False
 for q in f.bodies:q.name='Source_Plated_Pad';q.appearance=appearance(b,'Steel - Satin')
 s=b.sketch(c,'5871_Source_SMD_Pad_Positions','switch_pcb_thickness')
 for pad in source['smds']:polygon(s,[mapped(p) for p in pad['corners']])
 f=profiles_extrude(b,c,'5871_Source_SMD_Pads_Nominal_Copper',s,'0.035 mm',NEW)
 for q in f.bodies:q.name='Source_SMD_Pad';q.appearance=appearance(b,'Steel - Satin')
 # Native geometry from Adafruit's STEP, aligned by tab centres instead of its misplaced assembly origin.
 con=next(q for q in d.allComponents if q.name=='USB_C_CUSB31-CFM2AX-01-X')
 res=next(q for q in d.allComponents if q.name=='0603-NO')
 mgr=adsk.fusion.TemporaryBRepManager.get();bf=c.features.baseFeatures.add();bf.name='Unscaled_Manufacturer_USB_C_And_0603_Source_Solids';bf.startEdit()
 m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(1.016,(3.937+b.ev('switch_connector_footprint_y_shift')*10)/10,b.ev('switch_pcb_thickness'))
 temp=mgr.copy(con.bRepBodies.item(0));mgr.transform(temp,m);q=c.bRepBodies.add(temp,bf);q.name='USB_C_CUSB31_CFM2AX_01_X_Manufacturer_STEP_Unscaled_TabsAligned';q.appearance=appearance(b,'Steel - Satin')
 for e in source['components']:
  if not e['name'].startswith('R'):continue
  x,y,angle=component_pose(e);m=adsk.core.Matrix3D.create();m.setToRotation(angle,adsk.core.Vector3D.create(0,0,1),adsk.core.Point3D.create(0,0,0));m.translation=adsk.core.Vector3D.create(x/10,y/10,b.ev('switch_pcb_thickness'))
  temp=mgr.copy(res.bRepBodies.item(0));mgr.transform(temp,m);q=c.bRepBodies.add(temp,bf);q.name=e['name']+'_0603_Manufacturer_Generic_Package_Not_Verified_MPN';q.appearance=appearance(b,'Plastic - Matte (Black)')
 bf.finishEdit()
 # Other package heights remain explicit nominal reconstructions.
 for group,height,color in [('capacitors','1.1 mm','Plastic - Matte (Yellow)'),('U1','0.55 mm','Plastic - Matte (Black)'),('U2','1.45 mm','Plastic - Matte (Black)'),('D1','0.6 mm','Plastic - Matte (Green)')]:
  s=b.sketch(c,'5871_'+group+'_Source_Locations_Nominal_Heights','switch_pcb_thickness')
  for e in source['components']:
   name=e['name']
   if group=='capacitors' and name.startswith('C'):l,w=(2.032,1.27) if e['package'].startswith('0805') else (1.6,.8)
   elif name==group:l,w={'U1':(1.4,1.8),'U2':(2.8448,1.6208),'D1':(.8,1.6)}[group]
   else:continue
   polygon(s,rect_at(e,l,w))
  f=profiles_extrude(b,c,'5871_'+group+'_Bodies_HEIGHTS_NOMINAL',s,height,NEW)
  for q in f.bodies:q.name=group+'_Source_XY_Nominal_Body';q.appearance=appearance(b,color)
 mate(b,c,['switch_x','switch_y','switch_z'],'5871_Source_CAD_Model_Position')
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 b.stage(start,'Adafruit5871_Source_CAD_Model_With_Matched_USB_C_STEP')
 d.attributes.add('Switch5871','model','Source PCB outline and drills; matched unscaled connector STEP from4090; generic0603STEP; other component heights nominal. Not a complete original #5871 STEP.')
 b.report('model-provenance.json',{'source':'Adafruit-TS3USB30-PCB','complete_5871_manufacturer_STEP_found':False,'source_board_outline_mm':[20.32,22.86],'corner_radius_mm':2.54,'mount_drill_mm':2.5,'mount_holes_source_mm':source['mounts'],'usb_connector_source':'Adafruit_CAD_Parts/4090 USB C Breakout; exact same named package; no scaling; tab centroid alignment <=0.0025mm','connector_y_alignment_mm':-5.10793051847112,'pcb_thickness_basis':source['thickness_basis'],'published_overall_mm':[24,20.3,4.9],'other_component_heights_nominal':True,'installed_headers_unverified':True,'timeline_messages':check_health(d)})
 print('Source-CAD #5871 model built in explicitly targeted mechanical document. Mount and final clearance checks next.')
