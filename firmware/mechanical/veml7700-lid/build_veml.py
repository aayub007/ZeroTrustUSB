"""Confirmed Adafruit4162 QT PCB with lid-mounted, seam-viewing optical chamber."""
import os,sys,json,math
HERE=os.path.dirname(__file__)
sys.path.insert(0,os.path.dirname(HERE)+'/final-print-20261105')
from final_revision import B as PriorB,adsk,NEW,JOIN,CUT,health,appearance
MODEL='Adafruit4162_VEML7700_QT_SOURCE_PCB_DatasheetChip_HeightsPartlyNominal'
SOURCE='SOURCE_5378_RIGHTANGLE_NOT_INSTALLED_CONNECTORS_ONLY'

class B(PriorB):
 def report(self,n,v):
  with open(HERE+'/'+n,'w',encoding='utf8') as f:json.dump(v,f,indent=2)

def lidpart(n):
 return n in ['Removable_Lid','Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP','Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified','NeoPixel1643_Removable_ThreeScrew_Retainer',MODEL] or n.startswith(('Display2050_M2p5x6_Screw','NeoPixel1643_M2','HARDWARE_RGB1643','HARDWARE_VEML7700','VEML7700_OPTICAL'))

def lid_mate(b,c,name):
 lid=b.component('Removable_Lid');lo=next(o for o in b.root.occurrences if o.component==lid);oc=next(o for o in b.root.occurrences if o.component==c);oc.isGroundToParent=False
 ji=lid.jointOrigins.createInput(adsk.fusion.JointGeometry.createByPoint(lid.originConstructionPoint));jo=lid.jointOrigins.add(ji);jo.name=name+'_Lid_Origin';jo.isLightBulbOn=False
 src=adsk.fusion.JointGeometry.createByPoint(c.originConstructionPoint.createForAssemblyContext(oc));inp=b.root.joints.createInput(src,jo.createForAssemblyContext(lo));inp.setAsRigidJointMotion();inp.isFlipped=False;b.root.joints.add(inp).name=name+'_Rigid_To_Removable_Lid'
 return oc

def inspect_connectors():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.newcomponent(SOURCE)
 if not b.app.importManager.importToTarget(b.app.importManager.createSTEPImportOptions(HERE+'/5378 VEML7700 Lux Sensor.step'),c):raise RuntimeError('Reference import failed')
 o=next(o for o in b.root.occurrences if o.component==c);o.isLightBulbOn=False;out=[]
 def walk(o):
  for q in o.bRepBodies:out.append({'path':o.fullPathName,'component':o.component.name,'body':q.name,'bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [q.boundingBox.minPoint,q.boundingBox.maxPoint]],'volume_mm3':q.volume*1000})
  for ch in o.childOccurrences:walk(ch)
 walk(o);b.report('reference-step-inspection.json',out);print(json.dumps(out))

def parameters(b):
 params={'veml_x':'25 mm','veml_y':'91 mm','veml_length':'25.4 mm','veml_width':'17.78 mm','veml_thickness':'1.57 mm','veml_front_z':'closed_height-lid_thickness-9.5 mm','veml_back_z':'veml_front_z-veml_thickness','veml_source_mount_diameter':'2.5 mm','veml_boss_diameter':'4.5 mm','veml_pilot_diameter':'1.6 mm','veml_pilot_depth':'5 mm','veml_screw_length':'6 mm','veml_seal_gap':'0.25 mm','veml_shield_wall':'0.8 mm','veml_chamber_x':'veml_x+5 mm','veml_chamber_y':'veml_y+4.2 mm','veml_chamber_length':'14.8 mm','veml_chamber_width':'13.1 mm','veml_channel_x':'veml_x+10.7 mm','veml_channel_y':'veml_y+16.5 mm','veml_channel_width':'4 mm','veml_channel_floor_z':'veml_front_z+2 mm','veml_channel_end_y':'outside_width-wall_thickness-0.3 mm','veml_occluder_fit':'0.3 mm','veml_header_up_allowance':'8.5 mm'}
 for n,e in params.items():b.p(n,e,'Adafruit4162 QT source PCB dimensions/positions; native lid mount and optical allowances. Grey PLA opacity, gasket compression, actual headers and light performance require testing. Firmware untouched.')

def mounts():return [('BL','2.54 mm','2.54 mm'),('BR','22.86 mm','2.54 mm'),('TL','2.54 mm','15.24 mm'),('TR','22.86 mm','15.24 mm')]

def build_model():
 b=B();d=b.d;d.timeline.moveToEnd();parameters(b)
 c=b.newcomponent(MODEL)
 f=b.box(c,'Source_PCB_25p4x17p78_Nominal_Stack_1p57','veml_x','veml_y','veml_back_z','veml_length','veml_width','veml_thickness');f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
 edges=adsk.core.ObjectCollection.create()
 for e in c.bRepBodies.item(0).edges:
  if not e.startVertex or not e.endVertex:continue
  p,q=e.startVertex.geometry,e.endVertex.geometry
  if abs(p.x-q.x)<1e-7 and abs(p.y-q.y)<1e-7 and abs(p.z-q.z)>.15:edges.add(e)
 inp=c.features.filletFeatures.createInput();inp.edgeSetInputs.addConstantRadiusEdgeSet(edges,b.v('2.54 mm'),False);c.features.filletFeatures.add(inp).name='Source_PCB_Outline_R2p54'
 for label,x,y in mounts():b.disk(c,'Source_Mount_'+label+'_D2p5','veml_x+'+x,'veml_y+'+y,'veml_back_z','veml_source_mount_diameter','veml_thickness',CUT)
 # Sensor body source footprint 6.8x3; Vishay package 6.8x2.35x3mm.
 f=b.box(c,'Vishay_VEML7700_TopView_Package_Datasheet_6p8x2p35x3','veml_x+9.3 mm','veml_y+12.541 mm','veml_front_z','6.8 mm','2.35 mm','3 mm');f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (White)')
 # Noncritical component bodies follow exact source XY; heights nominal.
 data=json.load(open(HERE+'/source-pcb-geometry.json'))
 sizes={'0805-NO':(2,1.25,1.2),'0603-NO':(1.6,.8,.8),'RESPACK_4X0603':(3.2,1.6,.8),'SOT363':(2,1.25,1.1),'SOT23-5':(3,1.7,1.1),'CHIPLED_0603_NOOUTLINE':(1.6,.8,.8)}
 for e in data['elements']:
  if e['package'] not in sizes:continue
  dx,dy,h=sizes[e['package']]
  if e.get('rot') in ['R90','R270']:dx,dy=dy,dx
  x,y=float(e['x']),float(e['y']);f=b.box(c,e['name']+'_Source_XY_Nominal_Height',f'veml_x+{x-dx/2} mm',f'veml_y+{y-dy/2} mm','veml_front_z',str(dx)+' mm',str(dy)+' mm',str(h)+' mm')
  f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (Green)' if e['name']=='D1' else 'Plastic - Matte (Black)')
 # Header row holes retained; assembled header/cable height is not verified.
 for i,x in enumerate([7.62,10.16,12.7,15.24,17.78],1):b.disk(c,'Source_Header_Pin_'+str(i)+'_Hole',f'veml_x+{x} mm','veml_y+2.54 mm','veml_back_z','1 mm','veml_thickness',CUT)
 lid_mate(b,c,'VEML7700_Source_Board_Components_Toward_Lid')
 d.timeline.moveToEnd();d.computeAll();b.report('sensor-model.json',{'model':MODEL,'board_mm':[25.4,17.78,1.57],'PCB_source':'https://github.com/adafruit/Adafruit-VEML7700-PCB','IC_source':'https://www.vishay.com/docs/84286/veml7700.pdf','board_thickness_assumed_from_2layer_stack':True,'non_sensor_component_heights_nominal':True,'complete_4162_STEP_not_available_in_official_tree':True,'sensor_faces_up_into_lid_chamber':True,'own_power_LED_outside_chamber':True,'mounts_mm':[(n,float(x.split()[0]),float(y.split()[0])) for n,x,y in mounts()],'health':health(d)});print('Source-based4162 QT geometry, four exact source holes and5pin row built. Standard top-view sensor; no substitution of5378 board.')

def build_hybrid_model():
 b=B();d=b.d;d.timeline.moveToEnd();parameters(b);c=b.newcomponent(MODEL)
 f=b.box(c,'4162_Source_PCB_Outline','0 mm','0 mm','0 mm','veml_length','veml_width','veml_thickness');f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
 edges=adsk.core.ObjectCollection.create()
 for e in c.bRepBodies.item(0).edges:
  if not e.startVertex or not e.endVertex:continue
  p,q=e.startVertex.geometry,e.endVertex.geometry
  if abs(p.x-q.x)<1e-7 and abs(p.y-q.y)<1e-7 and abs(p.z-q.z)>.15:edges.add(e)
 fi=c.features.filletFeatures.createInput();fi.edgeSetInputs.addConstantRadiusEdgeSet(edges,b.v('2.54 mm'),False);c.features.filletFeatures.add(fi).name='4162_Source_Corner_R2p54'
 for label,x,y in mounts():b.disk(c,'4162_Exact_Source_Mount_'+label,x,y,'0 mm','2.5 mm','veml_thickness',CUT)
 for i,x in enumerate([7.62,10.16,12.7,15.24,17.78],1):b.disk(c,'4162_Exact_Source_Header_Drill_'+str(i),str(x)+' mm','2.54 mm','0 mm','1 mm','veml_thickness',CUT)
 # Only common packages whose source XY/package matches4162 are reused.
 # The5378 board and right-angle sensor are explicitly excluded.
 common=[]
 for o in b.root.allOccurrences:
  if not o.fullPathName.startswith(SOURCE+':') or o.component.name.startswith('Board') or o.component.name=='VEML7700':continue
  for q in o.bRepBodies:common.append((o.component.name,q))
 mgr=adsk.fusion.TemporaryBRepManager.get();bf=c.features.baseFeatures.add();bf.name='MFR_Common_JST_And_Passives_Only_Not_5378_Board_Or_Sensor';bf.startEdit();provenance=[]
 for n,q in common:
  copy=c.bRepBodies.add(mgr.copy(q),bf);copy.name='MFR_Common_'+n+'_'+q.name;copy.appearance=q.appearance;provenance.append({'part':n,'source_volume_mm3':q.volume*1000})
 bf.finishEdit()
 f=b.box(c,'4162_TopView_Sensor_SOURCE_Footprint_Conservative_3mm_Height','9.3 mm','12.216 mm','veml_thickness','6.8 mm','3 mm','3 mm');f.bodies.item(0).appearance=appearance(b,'Plastic - Matte (White)')
 bodies=adsk.core.ObjectCollection.create()
 for q in c.bRepBodies:bodies.add(q)
 inp=c.features.moveFeatures.createInput2(bodies);inp.defineAsTranslateXYZ(b.v('veml_x'),b.v('veml_y'),b.v('veml_back_z'),False);c.features.moveFeatures.add(inp).name='VEML7700_Editable_Lid_Position'
 lid_mate(b,c,'VEML7700_Components_Into_Shielded_Lid_Chamber');d.timeline.moveToEnd();d.computeAll()
 b.report('sensor-model.json',{'model':MODEL,'part':'Adafruit4162 QT confirmed by user sockets+5pin row','PCB_mm':[25.4,17.78,1.57],'mount_holes_mm':[[2.54,2.54],[22.86,2.54],[2.54,15.24],[22.86,15.24]],'mount_hole_diameter_mm':2.5,'PCB_source':'https://github.com/adafruit/Adafruit-VEML7700-PCB','sensor_source':'https://www.vishay.com/docs/84286/veml7700.pdf','sensor_XY_footprint_mm':[6.8,3],'sensor_conservative_height_mm':3,'sensor_window_geometry_simplified':True,'not_complete_4162_manufacturer_STEP':True,'5378_board_and_right_angle_sensor_excluded':True,'shared_step_parts':provenance,'shared_XY_and_package_match_checked':True,'physical_revision_and_header_height_unverified':True,'sensor_faces_lid_chamber':True,'power_LED_outside_chamber':True,'health':health(d)})
 print(json.dumps({'common_manufacturer_bodies':len(common),'sensor_board_created':True,'health':health(d)}))

def build_optical_mount():
 b=B();d=b.d;d.timeline.moveToEnd();parameters(b);lid=b.component('Removable_Lid');base=b.component('Enclosure_Base')
 if d.attributes.itemByName('VEML7700Lid','mount'):raise RuntimeError('Mount already built')
 for n,x,y in mounts():
  xx='veml_x+'+x;yy='veml_y+'+y
  b.disk(lid,'VEML7700_'+n+'_Integral_Lid_Boss',xx,yy,'veml_front_z','veml_boss_diameter','closed_height-lid_thickness-veml_front_z',JOIN)
  b.disk(lid,'VEML7700_'+n+'_Blind_M2_Pilot',xx,yy,'veml_front_z','veml_pilot_diameter','veml_pilot_depth',CUT)
  c=b.newcomponent('HARDWARE_VEML7700_'+n+'_M2x6_NOMINAL')
  b.disk(c,'M2_Shank_Upward',xx,yy,'veml_back_z','2 mm','veml_screw_length')
  b.disk(c,'M2_Head_Below_PCB',xx,yy,'veml_back_z-1.6 mm','3.5 mm','1.6 mm',JOIN)
  for q in c.bRepBodies:q.appearance=appearance(b,'Steel - Satin')
  lid_mate(b,c,'VEML7700_'+n+'_Removable_Fastener')
 # PCB closes the bottom of the chamber. A0.25mm compressed opaque seal is
 # required at the chamber/board boundary; no power-LED jumper is cut.
 z='veml_front_z+veml_seal_gap';h='closed_height-lid_thickness-('+z+')'
 for n,x,y,l,w in [('Left','veml_chamber_x','veml_chamber_y','veml_shield_wall','veml_chamber_width'),('Right','veml_chamber_x+veml_chamber_length-veml_shield_wall','veml_chamber_y','veml_shield_wall','veml_chamber_width'),('Front','veml_chamber_x','veml_chamber_y','veml_chamber_length','veml_shield_wall'),('Rear','veml_chamber_x','veml_chamber_y+veml_chamber_width-veml_shield_wall','veml_chamber_length','veml_shield_wall')]:
  b.box(lid,'VEML7700_Integral_Optical_Chamber_'+n,x,y,z,l,w,h,JOIN)
 # Channel faces the rear seam. Its floor stops short of the fixed base
 # occluder, so lifting the lid does not trap the occluder in a closed slot.
 for n,x in [('Left','veml_channel_x-veml_shield_wall'),('Right','veml_channel_x+veml_channel_width')]:
  b.box(lid,'VEML7700_Seam_Channel_'+n,x,'veml_channel_y','veml_channel_floor_z-veml_shield_wall','veml_shield_wall','veml_channel_end_y-veml_channel_y','closed_height-lid_thickness-veml_channel_floor_z+veml_shield_wall',JOIN)
 b.box(lid,'VEML7700_Seam_Channel_Floor_Stops_Before_Occluder','veml_channel_x-veml_shield_wall','veml_channel_y','veml_channel_floor_z-veml_shield_wall','veml_channel_width+2*veml_shield_wall','veml_channel_end_y-veml_channel_y-2.6 mm','veml_shield_wall',JOIN)
 b.box(lid,'VEML7700_Seam_Channel_Opening_Through_Chamber_And_Lip','veml_channel_x','veml_channel_y','veml_channel_floor_z','veml_channel_width','veml_channel_end_y-veml_channel_y+0.1 mm','closed_height-lid_thickness-veml_channel_floor_z',CUT)
 b.box(base,'VEML7700_Integral_Rear_Seam_Occluder','veml_channel_x+veml_occluder_fit','veml_channel_end_y-2.3 mm','veml_channel_floor_z+veml_occluder_fit','veml_channel_width-2*veml_occluder_fit','outside_width-wall_thickness-veml_channel_end_y+2.5 mm','closed_height-lid_thickness-veml_occluder_fit-veml_channel_floor_z-veml_occluder_fit',JOIN)
 # A45degree underside ramp prints the small seam occluder from the rear wall.
 s=base.sketches.add(b.plane(base,'VEML7700_Occluder_45deg_Ramp','veml_channel_x+veml_occluder_fit',base.yZConstructionPlane));s.name='VEML7700_Occluder_45deg_Ramp_Sketch'
 depth='outside_width-wall_thickness-veml_channel_end_y+2.5 mm';u='-(veml_channel_floor_z+veml_occluder_fit)';v='veml_channel_end_y-2.3 mm'
 pt=lambda x,y:adsk.core.Point3D.create(b.ev(x),b.ev(y),0)
 l1=s.sketchCurves.sketchLines.addByTwoPoints(pt(u,v),pt(u,'('+v+')+('+depth+')'));l2=s.sketchCurves.sketchLines.addByTwoPoints(l1.endSketchPoint,pt('('+u+')+('+depth+')','('+v+')+('+depth+')'));l3=s.sketchCurves.sketchLines.addByTwoPoints(l2.endSketchPoint,l1.startSketchPoint)
 s.geometricConstraints.addVertical(l1);s.geometricConstraints.addHorizontal(l2);s.geometricConstraints.addEqual(l1,l2);b.anchor(s,l1.startSketchPoint,u,v);s.sketchDimensions.addDistanceDimension(l1.startSketchPoint,l1.endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,pt(u,v)).parameter.expression=depth
 b.extrude(base,'VEML7700_Integral_Occluder_45deg_Print_Ramp',s,'veml_channel_width-2*veml_occluder_fit',JOIN)
 # Nominal compressed nonconductive opaque foam seal, not a printed part.
 c=b.newcomponent('HARDWARE_VEML7700_OPAQUE_SEAL_0p25_COMPRESSED_NOMINAL_NOT_FOR_PRINT')
 s=b.sketch(c,'Nominal_Compressed_Optical_Seal','veml_front_z');b.rect(s,'veml_chamber_x','veml_chamber_y','veml_chamber_length','veml_chamber_width');b.rect(s,'veml_chamber_x+veml_shield_wall','veml_chamber_y+veml_shield_wall','veml_chamber_length-2*veml_shield_wall','veml_chamber_width-2*veml_shield_wall');b.extrude(c,'Nominal_Compressed_Optical_Seal',s,'veml_seal_gap',NEW,2)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 lid_mate(b,c,'VEML7700_Optical_Seal')
 d.timeline.moveToEnd();d.computeAll();d.attributes.add('VEML7700Lid','mount','4162 QT, component side into central opaque chamber; power LED excluded. Rear seam channel and removable base occluder; foam seal/opaque lining and optical tests required. No firmware/electronics changes.')
 out={'sensor_board_mm':[25.4,17.78,1.57],'sensor_board_back_z_mm':b.ev('veml_back_z')*10,'sensor_front_z_mm':b.ev('veml_front_z')*10,'chamber_mm':[b.ev('veml_chamber_length')*10,b.ev('veml_chamber_width')*10,b.ev(h)*10],'print_parts':['Enclosure_Base','Removable_Lid'],'base_solids':base.bRepBodies.count,'lid_solids':lid.bRepBodies.count,'total_print_solid_mm3':sum(q.volume*1000 for c in [base,lid] for q in c.bRepBodies),'screws':'Four nominal M2x6,4.43mm engagement in5mm pilots','gasket':'Nominal0.25mm compressed nonconductive opaque foam ring, not printed; actual material/thickness/compression unverified','opaque_lining_needed':'Thin grey PLA may transmit light; line chamber with opaque matte black nonconductive material and seal gaps. Not optically tested.','no_external_always_open_sensor_window':True,'rear_channel_closed_by_base_wall_and_occluder':True,'lid_removal_path_must_be_verified':True,'firmware_conflict':'Current source triggerslux<3, unlike light rise on opening. Preserved unchanged.','health':health(d)}
 b.report('mount-design.json',out);print(json.dumps(out))

def full_board_hood_revision():
 b=B();d=b.d;d.timeline.moveToEnd();lid=b.component('Removable_Lid')
 # Full-board hood avoids the sub0.7mm gaps between the actual QT socket,
 # resistor and LED. The own LED is masked with nonconductive opaque tape.
 for n,e in {'veml_boss_diameter':'4.5 mm','veml_chamber_x':'veml_x-1.1 mm','veml_chamber_y':'veml_y-1.1 mm','veml_chamber_length':'veml_length+2.2 mm','veml_chamber_width':'veml_width+2.2 mm','veml_channel_y':'veml_y+veml_width+0.3 mm','veml_channel_floor_z':'veml_front_z+2 mm','veml_shield_bottom_z':'veml_back_z-0.1 mm','veml_qt_access_height':'4.8 mm','veml_qt_access_width':'8 mm'}.items():b.p(n,e,'Full-board optical hood.0.3mm edge fit; actual nonconductive opaque sealing and RGB/ambient tests required. No LED electrical modification.')
 for p in lid.constructionPlanes:
  if p.name.startswith('VEML7700_Integral_Optical_Chamber_'):p.definition.offset.expression='veml_shield_bottom_z'
 for f in lid.features.extrudeFeatures:
  if f.name.startswith('VEML7700_Integral_Optical_Chamber_'):f.extentOne.distance.expression='closed_height-lid_thickness-veml_shield_bottom_z'
 for o in b.root.occurrences:
  if o.component.name.startswith('HARDWARE_VEML7700_OPAQUE_SEAL_0p25'):o.isLightBulbOn=False
 # Side slots retain access to the actual side-entry JST connectors.
 for label,x in [('Left','veml_chamber_x-0.1 mm'),('Right','veml_chamber_x+veml_chamber_length-veml_shield_wall-0.1 mm')]:
  p=b.plane(lid,'VEML7700_'+label+'_QT_Access',x,lid.yZConstructionPlane);s=lid.sketches.add(p);s.name='VEML7700_'+label+'_QT_Access_Sketch'
  b.rect(s,'-(veml_front_z+4.4 mm)','veml_y+8.89 mm-veml_qt_access_width/2','veml_qt_access_height','veml_qt_access_width')
  b.extrude(lid,'VEML7700_'+label+'_QT_Cable_Access_Slot',s,'veml_shield_wall+0.2 mm',CUT)
 # A clearly labelled nominal tape cover demonstrates required LED masking.
 c=b.newcomponent('HARDWARE_VEML7700_OPAQUE_LED_TAPE_COVER_NOMINAL_NOT_FOR_PRINT')
 b.box(c,'Nominal_0p15mm_Opaque_LED_Tape_Cover','veml_x+2.556 mm','veml_y+11.973 mm','veml_front_z','2 mm','1.2 mm','0.9 mm')
 b.box(c,'LED_Package_Clearance_Inside_Tape_Cover','veml_x+2.706 mm','veml_y+12.123 mm','veml_front_z','1.7 mm','0.9 mm','0.75 mm',CUT)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 lid_mate(b,c,'VEML7700_Opaque_Power_LED_Cover')
 d.timeline.moveToEnd();d.computeAll()
 out=json.load(open(HERE+'/mount-design.json'));out.update(full_board_hood=True,chamber_mm=[b.ev('veml_chamber_length')*10,b.ev('veml_chamber_width')*10,b.ev('closed_height-lid_thickness-veml_shield_bottom_z')*10],own_power_LED_inside_hood_requires_opaque_cover=True,nominal_LED_cover_modelled_not_printed=True,underside_closure='Nonconductive opaque tape/foam closure around PCB and hood perimeter, opaque PCB backing; actual seal shape/compression to fit real hardware. The initial sensor-only seal reference is hidden.',QT_entry_sealing='Opaque collars around used QT cable; blank/cover unused slot. No always-open leak to the case interior.',channel_floor_z_mm=b.ev('veml_channel_floor_z')*10,total_print_solid_mm3=sum(q.volume*1000 for n in ['Enclosure_Base','Removable_Lid'] for q in b.component(n).bRepBodies),base_solids=b.component('Enclosure_Base').bRepBodies.count,lid_solids=lid.bRepBodies.count,health=health(d))
 b.report('mount-design.json',out);model=json.load(open(HERE+'/sensor-model.json'));model['power_LED_outside_chamber']=False;model['power_LED_is_masked_instead']=True;b.report('sensor-model.json',model);print(json.dumps(out))

def optical_mask_references():
 b=B();d=b.d;d.timeline.moveToEnd()
 c=b.newcomponent('HARDWARE_VEML7700_RIGHT_UNUSED_QT_OPAQUE_BLANK_NOMINAL_NOT_FOR_PRINT')
 b.box(c,'Nominal_Opaque_Tape_Over_Unused_Right_QT','veml_chamber_x+veml_chamber_length','veml_y+4.39 mm','veml_front_z-0.9 mm','0.2 mm','9 mm','5.8 mm')
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 lid_mate(b,c,'VEML7700_Right_QT_Opaque_Blank')
 c=b.newcomponent('HARDWARE_VEML7700_LEFT_USED_QT_WIRE_SEAL_NOMINAL_NOT_FOR_PRINT')
 p=b.plane(c,'Nominal_Left_Cable_Seal','veml_chamber_x-0.2 mm',c.yZConstructionPlane);s=c.sketches.add(p);s.name='Nominal_Left_QT_Wire_Seal_Sketch'
 b.rect(s,'-(veml_front_z+4.9 mm)','veml_y+4.39 mm','5.8 mm','9 mm');b.rect(s,'-(veml_front_z+2.25 mm)','veml_y+6.89 mm','1.5 mm','4 mm');b.extrude(c,'Nominal_Soft_Seal_Around_Actual_Wires_After_Plugging',s,'0.2 mm',NEW,2)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 lid_mate(b,c,'VEML7700_Left_QT_Soft_Wire_Seal')
 # Formed opaque tape backing wraps outside the printed skirt and below
 # the screw heads. It is a consumable reference, not an extra printed lid.
 c=b.newcomponent('HARDWARE_VEML7700_FORMED_OPAQUE_BACKING_NOMINAL_NOT_FOR_PRINT')
 b.box(c,'Nominal_Opaque_Back_Mask_Below_Screw_Heads','veml_chamber_x-0.15 mm','veml_chamber_y-0.15 mm','veml_back_z-1.75 mm','veml_chamber_length+0.3 mm','veml_chamber_width+0.3 mm','0.15 mm')
 for n,x,y,l,w in [('Left','veml_chamber_x-0.15 mm','veml_chamber_y-0.15 mm','0.15 mm','veml_chamber_width+0.3 mm'),('Right','veml_chamber_x+veml_chamber_length','veml_chamber_y-0.15 mm','0.15 mm','veml_chamber_width+0.3 mm'),('Front','veml_chamber_x-0.15 mm','veml_chamber_y-0.15 mm','veml_chamber_length+0.3 mm','0.15 mm'),('Rear','veml_chamber_x-0.15 mm','veml_chamber_y+veml_chamber_width','veml_chamber_length+0.3 mm','0.15 mm')]:
  b.box(c,'Nominal_Formed_Opaque_Backing_'+n,x,y,'veml_back_z-1.75 mm',l,w,'1.8 mm',JOIN)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 lid_mate(b,c,'VEML7700_Opaque_Back_And_Perimeter_Closure')
 d.attributes.itemByName('VEML7700Lid','mount').value='4162 QT whole-board lid hood; actual source PCB holes and common manufacturer connector models. Power LED masked with opaque nonconductive tape, unused right QT blank, left wire seal and formed opaque backing required. Rear seam light channel/base occluder. Physical optical testing and lining required; firmware/electronics unchanged.'
 d.timeline.moveToEnd();d.computeAll();out=json.load(open(HERE+'/mount-design.json'));out.update(gasket='Initial central-ring reference hidden/superseded. Final nonconductive opaque backing, cable seal/blank and LED mask are nominal consumable references, not printed parts.',opaque_masks_required=['own power LED cover','unused right QT port blank','left used QT wire collar after plugging','opaque formed PCB back/perimeter closure','matte opaque chamber lining and rear occluder interface seal as physically required'],nominal_cover_materials_unverified=True,header_clearance_note='9.5mm above front PCB; nominal8.5mm header allowance only. Actual installed headers, underside solder tails and cable housings must be checked; left QT connection is the intended low-profile route.',health=health(d));b.report('mount-design.json',out);print(json.dumps({'opaque_references_added':3,'printed_parts_unchanged':True,'health':health(d)}))
