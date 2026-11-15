import os,sys,json
HERE=os.path.dirname(__file__)
sys.path.insert(0,os.path.dirname(HERE)+'/veml7700-lid')
from build_veml import B as ParentB,adsk,NEW,JOIN,CUT,health,appearance,lid_mate,lidpart,MODEL
class B(ParentB):
 def report(self,n,v):
  with open(HERE+'/'+n,'w',encoding='utf8') as f:json.dump(v,f,indent=2)

HEADER='HARDWARE_VEML7700_5PIN_DOWNWARD_HEADER_NOMINAL_NOT_FOR_PRINT'
SOCKET='HARDWARE_VEML7700_5PIN_MATING_SOCKET_NOMINAL_NOT_FOR_PRINT'
def build():
 b=B();d=b.d;d.timeline.moveToEnd()
 if d.attributes.itemByName('VEML5pin','complete'):raise RuntimeError('Already built')
 for n,e in {'veml_x':'44.5 mm','veml_header_pitch':'2.54 mm','veml_header_pin_square':'0.64 mm','veml_header_strip_length':'12.7 mm','veml_header_strip_width':'2.54 mm','veml_header_strip_height':'2.54 mm','veml_header_exposed_pin_length':'6 mm','veml_socket_length':'12.7 mm','veml_socket_width':'3 mm','veml_socket_height':'14 mm','veml_header_access_length':'13.3 mm','veml_header_access_width':'3.2 mm'}.items():b.p(n,e,'User confirmed broad-face Adafruit4162. Header/socket dimensions NOMINAL; source hole pitch verified. Check actual purchased connector before fabrication.')
 c=b.newcomponent(HEADER)
 b.box(c,'Nominal_Downward_1x5_Black_Header_Strip','veml_x+12.7 mm-veml_header_strip_length/2','veml_y+2.54 mm-veml_header_strip_width/2','veml_back_z-veml_header_strip_height','veml_header_strip_length','veml_header_strip_width','veml_header_strip_height')
 for i in range(5):
  x=f'veml_x+7.62 mm+{i}*veml_header_pitch-veml_header_pin_square/2';y='veml_y+2.54 mm-veml_header_pin_square/2'
  b.box(c,f'Pin_{i+1}_Hole_In_Header_Strip',x,y,'veml_back_z-veml_header_strip_height','veml_header_pin_square','veml_header_pin_square','veml_header_strip_height',CUT)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 for i in range(5):
  f=b.box(c,f'Pin_{i+1}_Nominal_Metal_Downward_With_Upward_Solder_Tail',f'veml_x+7.62 mm+{i}*veml_header_pitch-veml_header_pin_square/2','veml_y+2.54 mm-veml_header_pin_square/2','veml_back_z-veml_header_strip_height-veml_header_exposed_pin_length','veml_header_pin_square','veml_header_pin_square','veml_header_strip_height+veml_header_exposed_pin_length+veml_thickness+1 mm');f.bodies.item(0).appearance=appearance(b,'Steel - Satin')
 lid_mate(b,c,'VEML7700_Downward_5pin_Header')
 c=b.newcomponent(SOCKET)
 b.box(c,'Nominal_1x5_Female_Plug_Housing_Not_A_Purchased_Part_Model','veml_x+12.7 mm-veml_socket_length/2','veml_y+2.54 mm-veml_socket_width/2','veml_back_z-veml_header_strip_height-veml_socket_height','veml_socket_length','veml_socket_width','veml_socket_height')
 for i in range(5):b.box(c,f'Nominal_Pin_{i+1}_Socket_Bore',f'veml_x+7.62 mm+{i}*veml_header_pitch-0.45 mm','veml_y+2.09 mm','veml_back_z-veml_header_strip_height-veml_socket_height','0.9 mm','0.9 mm','veml_socket_height',CUT)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 lid_mate(b,c,'VEML7700_Removable_Downward_5pin_Plug')
 c=b.component('HARDWARE_VEML7700_FORMED_OPAQUE_BACKING_NOMINAL_NOT_FOR_PRINT')
 b.box(c,'Five_Pin_Access_Through_Opaque_Backing_Leaves_Pin_Ends_Clear','veml_x+12.7 mm-veml_header_access_length/2','veml_y+2.54 mm-veml_header_access_width/2','veml_back_z-1.85 mm','veml_header_access_length','veml_header_access_width','0.35 mm',CUT)
 c=b.newcomponent('HARDWARE_VEML7700_5PIN_OPAQUE_SOFT_COLLAR_NOMINAL_NOT_FOR_PRINT')
 s=b.sketch(c,'Soft_Collar_Seals_Around_Header_Plastic_Not_Pin_Ends','veml_back_z-1.9 mm')
 b.rect(s,'veml_x+12.7 mm-7.25 mm','veml_y+2.54 mm-2.25 mm','14.5 mm','4.5 mm')
 b.rect(s,'veml_x+12.7 mm-veml_header_strip_length/2','veml_y+2.54 mm-veml_header_strip_width/2','veml_header_strip_length','veml_header_strip_width')
 b.extrude(c,'Nominal_Nonconductive_Opaque_Collar_Above_Plug_Insertion_Face',s,'0.3 mm',NEW,2)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 lid_mate(b,c,'VEML7700_5pin_Opaque_Header_Collar')
 for o in b.root.occurrences:
  if o.component.name.startswith('HARDWARE_VEML7700_LEFT_USED_QT'):o.isLightBulbOn=False
 c=b.newcomponent('HARDWARE_VEML7700_LEFT_UNUSED_QT_OPAQUE_BLANK_NOMINAL_NOT_FOR_PRINT')
 b.box(c,'Nominal_Opaque_Blank_For_Unused_Left_QT','veml_chamber_x-0.2 mm','veml_y+4.39 mm','veml_front_z-0.9 mm','0.2 mm','9 mm','5.8 mm')
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (Black)')
 lid_mate(b,c,'VEML7700_Left_Unused_QT_Blank')
 d.timeline.moveToEnd();d.computeAll()
 if health(d):raise RuntimeError(str(health(d)))
 d.attributes.add('VEML5pin','complete','User confirmed4162 broad-face sensor. Downward5pin header; both QT unused/blanked. Nominal plug and soft seal. No firmware/electronics changes.')
 b.report('five-pin-design.json',{'part_confirmed':'Adafruit4162 standard broad-face','header_direction':'Down into enclosure from PCB underside','source_pitch_mm':2.54,'nominal_plug_mm':[12.7,3,14],'header_access_mm':[13.3,3.2],'module_origin_mm':[44.5,91,63.93],'top_view_pin_order_positive_X':['VIN','3Vo regulator output','GND','SCL','SDA'],'underside_view_is_mirrored':True,'actual_header_and_plug_unmeasured':True,'both_QT_ports_unused_opaque_blanks':True,'seal_around_plastic_strip_not_pin_ends':True,'health':health(d)})
 print('Downward header and removable plug built; backing aperture/collar created; both unused QT slots blanked. '+str(health(d)))
