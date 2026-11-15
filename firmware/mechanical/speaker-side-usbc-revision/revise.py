"""User-confirmed replacement speaker and side/lower cable access."""
import sys,os,json,math
HERE=os.path.dirname(__file__)
PREV=os.path.dirname(HERE)+'/final-print-20261105'
sys.path.insert(0,PREV)
from final_revision import B as PriorB,adsk,NEW,JOIN,CUT,health,mate,appearance
from build_mount import rear_holes

class B(PriorB):
 def report(self,n,v):
  with open(HERE+'/'+n,'w',encoding='utf8') as f:json.dump(v,f,indent=2)

MODEL='SPEAKER_UXCELL_B0D9QXMKWG_31_BODY_44_TABSPAN_15_DEPTH_SOURCE_BASED_NOT_EXACT_STEP'

def replace_speaker():
 b=B();d=b.d;d.timeline.moveToEnd();base=b.component('Enclosure_Base')
 if d.attributes.itemByName('SpeakerPortRevision','speaker'):raise RuntimeError('Speaker already revised')
 # Retain old source/history, remove obsolete printed supports and sound slots.
 for f in list(base.features)[::-1]:
  if f.name.startswith(('MiniSpeaker_','Speaker_')):f.isSuppressed=True
 for o in b.root.occurrences:
  if o.component.name.startswith(('SPEAKER_DWEII','Speaker_Removable_','MiniSpeaker_Retainer_','Speaker_Red_Lead','Speaker_Black_Lead','Speaker_Lead_CableTie')):o.isLightBulbOn=False
 params={'ux_speaker_x':'60.5 mm','ux_speaker_y':'103.4 mm','ux_speaker_z':'4 mm','ux_speaker_body':'31 mm','ux_speaker_tabspan':'44 mm','ux_speaker_depth':'15 mm','ux_speaker_fit':'0.3 mm','ux_speaker_holder_wall':'1.2 mm','ux_speaker_wire_length':'100 mm','ux_speaker_tab_thickness_NOMINAL':'1.5 mm','ux_speaker_diaphragm_diameter_VISUAL_ONLY':'20 mm','ux_speaker_surround_diameter_VISUAL_ONLY':'27 mm'}
 for n,e in params.items():b.p(n,e,'uxcell a24060400ux0326 / ASIN B0D9QXMKWG. Body31mm, tabspan44mm, depth15mm, lead100mm from seller dimension image. Tab shape/thickness, cosmetic cone and fit allowances unverified; no invented mounting holes.')
 c=b.newcomponent(MODEL)
 f=b.box(c,'Listing_31x31_Body_15Depth','ux_speaker_x','ux_speaker_y','ux_speaker_z','ux_speaker_body','ux_speaker_depth','ux_speaker_body')
 f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
 front='ux_speaker_y+ux_speaker_depth';cx='ux_speaker_x+ux_speaker_body/2';cz='ux_speaker_z+ux_speaker_body/2'
 # Front details are explicitly cosmetic, not sourced machining dimensions.
 rear_holes(b,c,'VISUAL_ONLY_Front_Surround_Recess',front+'-0.6 mm',[(cx,cz)],'ux_speaker_surround_diameter_VISUAL_ONLY','0.6 mm',CUT)
 f=rear_holes(b,c,'VISUAL_ONLY_Silver_Diaphragm',front+'-0.5 mm',[(cx,cz)],'ux_speaker_diaphragm_diameter_VISUAL_ONLY','0.4 mm',NEW)
 f.bodies.item(0).appearance=appearance(b,'Aluminum - Satin')
 # Overall44mm tabs: nominal triangular silhouette only; no hole locations.
 s=b.sketch(c,'NOMINAL_Tab_Silhouette_No_Hole_Centres',front+'-ux_speaker_tab_thickness_NOMINAL',c.xZConstructionPlane)
 def point(x,z):return s.modelToSketchSpace(adsk.core.Point3D.create(b.ev(x),b.ev(front+'-ux_speaker_tab_thickness_NOMINAL'),b.ev(z)))
 for edge,tip in [('ux_speaker_x','ux_speaker_x-(ux_speaker_tabspan-ux_speaker_body)/2'),('ux_speaker_x+ux_speaker_body','ux_speaker_x+ux_speaker_body+(ux_speaker_tabspan-ux_speaker_body)/2')]:
  pts=[point(edge,'ux_speaker_z+7 mm'),point(tip,cz),point(edge,'ux_speaker_z+ux_speaker_body-7 mm')]
  lines=[]
  for p,q in zip(pts,pts[1:]+pts[:1]):lines.append(s.sketchCurves.sketchLines.addByTwoPoints(p,q))
  for line in lines:line.isFixed=True
 s.isComputeDeferred=False
 from rebuild_simple import profiles_extrude
 profiles_extrude(b,c,'NOMINAL_Tabs_44mm_Span_Not_Drill_Data',s,'ux_speaker_tab_thickness_NOMINAL',JOIN)
 next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
 # Frame rests on two low edge shoes; wire exit remains open centrally.
 for label,x in [('Left','ux_speaker_x'),('Right','ux_speaker_x+ux_speaker_body-3 mm')]:
  b.box(base,'UxcellSpeaker_'+label+'_Integral_Edge_Shoe',x,'ux_speaker_y-0.3 mm','floor_thickness','3 mm','ux_speaker_depth+0.6 mm','ux_speaker_z-floor_thickness',JOIN)
 for label,x in [('Left','ux_speaker_x-ux_speaker_fit-ux_speaker_holder_wall'),('Right','ux_speaker_x+ux_speaker_body+ux_speaker_fit')]:
  b.box(base,'UxcellSpeaker_'+label+'_Lower_Frame_Guide',x,'ux_speaker_y-ux_speaker_fit','floor_thickness','ux_speaker_holder_wall','ux_speaker_depth+2*ux_speaker_fit','8 mm',JOIN)
 # Back-side flex fingers hold the rigid body rear/top edge, away from cone.
 for label,x in [('Left','ux_speaker_x+2 mm'),('Right','ux_speaker_x+ux_speaker_body-5 mm')]:
  b.box(base,'UxcellSpeaker_'+label+'_Floor_Rooted_Back_Finger',x,'ux_speaker_y-ux_speaker_fit-ux_speaker_holder_wall','floor_thickness','3 mm','ux_speaker_holder_wall','ux_speaker_z+ux_speaker_body+ux_speaker_fit-floor_thickness',JOIN)
  b.box(base,'UxcellSpeaker_'+label+'_Top_Rear_Frame_Catch',x,'ux_speaker_y-ux_speaker_fit-ux_speaker_holder_wall','ux_speaker_z+ux_speaker_body+ux_speaker_fit','3 mm','ux_speaker_holder_wall+ux_speaker_fit+1 mm','1.2 mm',JOIN)
 # Two rear-wall bearing pads keep0.8mm acoustic space off the diaphragm.
 for label,x in [('Left','ux_speaker_x'),('Right','ux_speaker_x+ux_speaker_body-2 mm')]:
  b.box(base,'UxcellSpeaker_'+label+'_RearWall_Frame_Bearing',x,front,'ux_speaker_z','2 mm','outside_width-wall_thickness-('+front+')','5 mm',JOIN)
 for i in range(7):
  x='ux_speaker_x+ux_speaker_body/2-11.5 mm+'+str(i*3.5)+' mm'
  b.box(base,'UxcellSpeaker_Acoustic_Slot_'+str(i+1),x,'outside_width-wall_thickness-0.1 mm','ux_speaker_z+ux_speaker_body/2-9 mm','2 mm','wall_thickness+0.2 mm','18 mm',CUT)
 d.timeline.moveToEnd();d.computeAll()
 d.attributes.add('SpeakerPortRevision','speaker','User selected uxcell B0D9QXMKWG. Listing-based31mm body/44mm tabs/15mm depth. Integral floor-rooted frame holder; real tab-hole locations not supplied, not invented. Old mini-speaker hidden and its supports suppressed.')
 out={'speaker':MODEL,'source':'https://www.harfington.com/en-au/products/p-1535048','ASIN':'B0D9QXMKWG','sku':'a24060400ux0326','published_body_square_mm':31,'published_overall_tabspan_mm':44,'published_depth_mm':15,'published_lead_mm':100,'mount_hole_pattern_verified':False,'exact_manufacturer_STEP_found':False,'tab_geometry_and_cone_details_nominal':True,'body_bounds_mm':[[60.5,103.4,4],[91.5,118.4,35]],'mount_integral_with_base':True,'base_bodies':base.bRepBodies.count,'health':health(d),'printed_solid_volume_mm3':sum(q.volume*1000 for n in ['Enclosure_Base','Removable_Lid'] for q in b.component(n).bRepBodies)}
 b.report('speaker-revision.json',out);print(json.dumps(out))

def relocate_ports():
 b=B();d=b.d;d.timeline.moveToEnd();base=b.component('Enclosure_Base')
 for f in list(base.features)[::-1]:
  if f.name.startswith('ESP32_USB_C_Programming_Cable_'):f.isSuppressed=True
 for n,e in {'rear_pc_usb_x':'46 mm','rear_pc_usb_z':'23 mm','rear_power_x':'111 mm','rear_power_z':'23 mm','side_esp_y':'47 mm','side_esp_z':'23 mm','side_esp_width':'18 mm','side_esp_height':'12 mm','side_esp_radius':'3 mm'}.items():b.p(n,e,'User-confirmed lower rear PC/power passages and ESP32 USB-C cable passage on MAX3421E side. Actual plug dimensions and ESP32 connector position unverified; not a flush connector mount.')
 # Side passage goes through the already lightened lower panel beneath MAX.
 px='outside_length-wall_thickness-0.1 mm';plane=b.plane(base,'ESP32_USB_C_Side_Access',px,base.yZConstructionPlane)
 s=base.sketches.add(plane);s.name='ESP32_USB_C_Side_Access_Sketch';s.isComputeDeferred=True
 p0=s.modelToSketchSpace(adsk.core.Point3D.create(b.ev(px),0,0));py=s.modelToSketchSpace(adsk.core.Point3D.create(b.ev(px),1,0));pz=s.modelToSketchSpace(adsk.core.Point3D.create(b.ev(px),0,1))
 if abs(pz.x-p0.x+1)>1e-6 or abs(py.y-p0.y-1)>1e-6:raise RuntimeError('Unexpected YZ sketch axes')
 b.rect(s,'-(side_esp_z+side_esp_height/2)','side_esp_y-side_esp_width/2','side_esp_height','side_esp_width')
 b.extrude(base,'ESP32_USB_C_Through_MAX_Side_Wall',s,'wall_thickness+0.2 mm',CUT)
 edges=adsk.core.ObjectCollection.create();cy,cz=b.ev('side_esp_y'),b.ev('side_esp_z');hw,hh=b.ev('side_esp_width')/2,b.ev('side_esp_height')/2
 for edge in base.bRepBodies.item(0).edges:
  if not edge.startVertex or not edge.endVertex:continue
  p,q=edge.startVertex.geometry,edge.endVertex.geometry
  if abs(p.y-q.y)>1e-6 or abs(p.z-q.z)>1e-6 or abs(p.x-q.x)<b.ev('wall_thickness')-1e-5:continue
  if abs(abs(p.y-cy)-hw)<1e-5 and abs(abs(p.z-cz)-hh)<1e-5:edges.add(edge)
 if edges.count!=4:raise RuntimeError('Expected four side tunnel edges, found'+str(edges.count))
 fi=base.features.filletFeatures.createInput();fi.edgeSetInputs.addConstantRadiusEdgeSet(edges,b.v('side_esp_radius'),False);base.features.filletFeatures.add(fi).name='ESP32_USB_C_Side_Passage_R3'
 d.timeline.moveToEnd();d.computeAll()
 out={'ESP32_USB_C':{'wall':'X=150 MAX3421E side','centre_yz_mm':[47,23],'opening_mm':[18,12],'radius_mm':3},'PC_USB':{'wall':'Y=120 rear','centre_xz_mm':[46,23],'opening_mm':[18,10]},'external_power':{'wall':'Y=120 rear','centre_xz_mm':[111,23],'opening_mm':[18,12]},'old_rear_ESP_passage_removed_by_suppression':True,'actual_plugs_unmeasured':True,'PCB_rear_and_side_cable_access_keepouts_required':True,'base_bodies':base.bRepBodies.count,'health':health(d),'printed_solid_volume_mm3':sum(q.volume*1000 for n in ['Enclosure_Base','Removable_Lid'] for q in b.component(n).bRepBodies)}
 b.report('port-revision.json',out);print(json.dumps(out))
