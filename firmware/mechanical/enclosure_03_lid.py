# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
import sys
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
from enclosure_common import *

def run(_context: str):
    b=Builder();d=b.d;start=d.timeline.count
    lid=b.component('Removable_Lid_PROVISIONAL');base=b.component('Enclosure_Base_PROVISIONAL')
    pcb=b.component('CAD_2050_Resistive_PCB_Simplified_Thickness_ASSUMED')
    if any(c.name=='RGB_Diffuser_PROVISIONAL' for c in d.allComponents):raise RuntimeError('Lid interfaces already exist.')
    diffuser=b.newcomponent('RGB_Diffuser_PROVISIONAL');hw=b.newcomponent('Lid_Module_Hardware_ASSUMED')
    b.p('rfid_y','73 mm','PROVISIONAL location clears the optical-baffle skirt and keeps metal mounts away from the tap area.')
    b.p('display_window_length','75 mm','PROVISIONAL aperture based on 73.44 mm raw active width; actual touch-stack alignment unverified.')
    b.p('display_window_width','50.4 mm','PROVISIONAL aperture based on 48.96 mm raw active height.')
    b.p('ring_inner_diameter','35 mm','ASSUMED ring dimensions; actual ring remains unidentified.')
    b.p('diffuser_diameter','48 mm','ASSUMED diffuser interface; translucent print or cut plastic requires trials.')
    b.p('diffuser_clearance','0.3 mm','PROVISIONAL radial mating allowance.')
    b.box(lid,'PROVISIONAL_Display_Bezel_Window','display_pcb_x+(display_pcb_length-display_window_length)/2','display_pcb_y+(display_pcb_width-display_window_width)/2','case_height-lid_thickness+lid_view_offset','display_window_length','display_window_width','lid_thickness',CUT)
    for i,(x,y) in enumerate([('display_pcb_x+2.54 mm','display_pcb_y+2.54 mm'),('display_pcb_x+2.54 mm','display_pcb_y+63.5 mm'),('display_pcb_x+93.98 mm','display_pcb_y+2.54 mm'),('display_pcb_x+93.98 mm','display_pcb_y+63.5 mm')],1):
        b.disk(pcb,'SOURCE_Display_Hole_'+str(i),x,y,'display_pcb_z','3 mm','display_pcb_height',CUT)
        b.disk(lid,'SOURCE_Display_Retaining_Boss_'+str(i),x,y,'display_pcb_z+display_pcb_height','6.5 mm','case_height+lid_view_offset-display_pcb_z-display_pcb_height',JOIN)
        b.disk(lid,'ASSUMED_M2_5_Display_Pilot_'+str(i),x,y,'display_pcb_z+display_pcb_height','2.1 mm','3.3 mm',CUT)
        b.disk(hw,'ASSUMED_M2_5_Display_Shaft_'+str(i),x,y,'display_pcb_z','2.5 mm','4.9 mm')
        b.disk(hw,'ASSUMED_M2_5_Display_Head_'+str(i),x,y,'display_pcb_z-1.5 mm','4.5 mm','1.5 mm')
    # Replace the old ring bounding-box extrusion with an explicitly assumed annular ring.
    ring=b.component('PLACEHOLDER_RGB_Ring_BoundingEnvelope_UNIDENTIFIED')
    old=ring.features.extrudeFeatures.itemByName('ring_ParametricEnvelope')
    if old:old.deleteMe()
    ring.name='PLACEHOLDER_RGB_Ring_ASSUMED_OD50_ID35'
    cx='ring_x+ring_length/2';cy='ring_y+ring_width/2'
    b.disk(ring,'ASSUMED_Editable_RGB_Ring',cx,cy,'ring_z','ring_length','ring_height',inner='ring_inner_diameter')
    # A round window avoids leaving an unsupported island in the printable lid.
    b.disk(lid,'PROVISIONAL_Diffuser_Window',cx,cy,'case_height-lid_thickness+lid_view_offset','diffuser_diameter+2*diffuser_clearance','lid_thickness',CUT)
    b.disk(lid,'PROVISIONAL_Diffuser_Flange_Recess',cx,cy,'case_height-lid_thickness+lid_view_offset','diffuser_diameter+2 mm+2*diffuser_clearance','1 mm',CUT)
    b.disk(diffuser,'PROVISIONAL_Translucent_Diffuser_Flange',cx,cy,'case_height-lid_thickness+lid_view_offset','diffuser_diameter+2 mm','1 mm')
    b.disk(diffuser,'PROVISIONAL_Translucent_Diffuser_Face',cx,cy,'case_height-lid_thickness+1 mm+lid_view_offset','diffuser_diameter','lid_thickness-1 mm',JOIN)
    b.disk(lid,'Opaque_RGB_Separator',cx,cy,'ring_z-1 mm','ring_length+4 mm','case_height-lid_thickness+lid_view_offset-ring_z+1 mm',JOIN,inner='ring_length+0.6 mm')
    b.disk(lid,'PROVISIONAL_RGB_Underedge_Retainer',cx,cy,'ring_z-1 mm','ring_length+4 mm','1 mm',JOIN,inner='ring_length-2 mm')
    for x in ['ring_x-1.5 mm','ring_x+ring_length-1 mm']:
        b.box(lid,'PROVISIONAL_Diffuser_Snap_Ledge_'+x,x,'ring_y+ring_width/2-2 mm','case_height-lid_thickness-0.6 mm+lid_view_offset','2.5 mm','4 mm','0.6 mm',JOIN)
    # The RFID tap surface stays nonmetallic. Only an exterior shallow recess identifies it.
    b.box(lid,'PROVISIONAL_RFID_Tap_Panel','rfid_x-1 mm','rfid_y-1 mm','case_height-0.5 mm+lid_view_offset','rfid_length+2 mm','rfid_width+2 mm','0.5 mm',CUT)
    for x in ['rfid_x-3 mm','rfid_x+rfid_length+1 mm']:
        b.box(lid,'PROVISIONAL_RFID_Polymer_Side_Rail_'+x,x,'rfid_y','rfid_z-1 mm','2 mm','rfid_width','case_height-lid_thickness+lid_view_offset-rfid_z+1 mm',JOIN)
    for x in ['rfid_x-3 mm','rfid_x+rfid_length-1 mm']:
        b.box(lid,'PROVISIONAL_RFID_Underedge_Ledge_'+x,x,'rfid_y','rfid_z-1 mm','4 mm','rfid_width','1 mm',JOIN)
        b.box(lid,'PROVISIONAL_RFID_Top_Retainer_'+x,x,'rfid_y','rfid_z+rfid_height','4 mm','rfid_width','case_height-lid_thickness+lid_view_offset-rfid_z-rfid_height',JOIN)
    # Base-mounted optical chimney with a telescoping lid cap; no permanent outside light window.
    s=b.sketch(base,'VEML_Opaque_Chimney','floor_thickness')
    b.rect(s,'182 mm','117 mm','36 mm','26 mm');b.rect(s,'184 mm','119 mm','32 mm','22 mm')
    b.extrude(base,'VEML_Opaque_Chimney',s,'65 mm-floor_thickness',JOIN,2)
    b.box(base,'PROVISIONAL_VEML_Support_Platform','veml_x-0.5 mm','veml_y-0.5 mm','floor_thickness','veml_length+1 mm','veml_width+1 mm','7 mm',JOIN)
    s=b.sketch(lid,'VEML_Lid_Labyrinth_Skirt','60 mm+lid_view_offset')
    b.rect(s,'179.5 mm','114.5 mm','41 mm','31 mm');b.rect(s,'181.5 mm','116.5 mm','37 mm','27 mm')
    b.extrude(lid,'VEML_Lid_Labyrinth_Skirt',s,'case_height-lid_thickness-60 mm',JOIN,2)
    # Access to the modeled trimmer location; complete physical amplifier revision still requires checking.
    b.disk(lid,'PROVISIONAL_Amplifier_Volume_Access','amp_x+8 mm','amp_y+13 mm','case_height-lid_thickness+lid_view_offset','8.5 mm','lid_thickness',CUT)
    # Disconnectable lid harness anchor pads are outside the display/RFID keep-out areas.
    for i,(x,y) in enumerate([('95 mm','118 mm'),('120 mm','118 mm')],1):
        b.box(lid,'PROVISIONAL_Lid_Harness_Anchor_'+str(i),x,y,'case_height-lid_thickness-3 mm+lid_view_offset','8 mm','8 mm','3 mm',JOIN)
        b.box(lid,'Lid_Harness_Tie_Slot_'+str(i),x+'+2 mm',y+'+2 mm','case_height-lid_thickness-3 mm+lid_view_offset','4 mm','2 mm','3 mm',CUT)
    b.stage(start,'03 - Display bezel, RFID cradle, diffuser and optical labyrinth')
    print(json.dumps({'lid_bodies':lid.bRepBodies.count,'diffuser_bodies':diffuser.bRepBodies.count,'native_lid_interfaces':True}))
