# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
import sys
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
from enclosure_common import *

def run(_context: str):
    b=Builder();d=b.d;start=d.timeline.count;base=b.component('Enclosure_Base_PROVISIONAL')
    # YZ sketches: local X=world Y, local Y=world Z, positive extrusion enters the left wall.
    b.box(base,'SOURCE_Device_USB_A_Access','host_y+3.1 mm','10.9 mm','0 mm','16.7 mm','8.4 mm','wall_thickness+1 mm',CUT,base.yZConstructionPlane)
    b.box(base,'PROVISIONAL_Computer_USB_C_Access','ts3_y+5.16 mm','10 mm','0 mm','10 mm','6.5 mm','wall_thickness+1 mm',CUT,base.yZConstructionPlane)
    b.box(base,'PROVISIONAL_ESP32_Programming_Access','37 mm','15 mm','0 mm','16 mm','12 mm','wall_thickness+1 mm',CUT,base.yZConstructionPlane)
    # XZ plane normal is -Y; offset to the rear outside face, then cut inward.
    b.box(base,'SOURCE_ExternalPower_USB_C_Access','mux_x+7.5 mm','10.8 mm','-case_width','10.4 mm','5 mm','wall_thickness+1 mm',CUT,base.xZConstructionPlane)
    b.box(base,'PROVISIONAL_Panel_USB_Adapter_Access','usbpanel_x+4 mm','10 mm','-case_width','17 mm','12 mm','wall_thickness+1 mm',CUT,base.xZConstructionPlane)
    b.box(base,'PROVISIONAL_Switch_Seat','switch_x','switch_y','10 mm','switch_length','switch_width','2 mm',JOIN)
    # A removable polymer clamp over the provisional switch slides parallel to USB insertion (+X).
    bracket=b.newcomponent('PROVISIONAL_Insertion_Microswitch_Adjustable_Clamp')
    b.box(bracket,'Switch_Polymer_Bridge','12 mm','162 mm','switch_z+switch_height+0.4 mm','25 mm','12 mm','2 mm')
    for x in ['12 mm','34 mm']:
        b.box(bracket,'Switch_Clamp_Leg_'+x,x,'162 mm','10 mm','3 mm','12 mm','switch_z+switch_height+0.4 mm-10 mm',JOIN)
    b.p('switch_insertion_stroke','4 mm','PROVISIONAL actuation study only; unknown D2F suffix, USB plug and lever engagement.')
    ref=b.component('Wiring_And_ScrewAccess_PROVISIONAL')
    # Keep legacy cable references hidden and add corrected, named service spaces.
    for body in ref.bRepBodies:
        body.name='REFERENCE_LEGACY_'+body.name
        body.isLightBulbOn=False
    b.box(ref,'PROVISIONAL_Device_Plug_And_Insert_Travel','-35 mm','host_y+2.4 mm','10 mm','38 mm','18 mm','12 mm')
    b.box(ref,'PROVISIONAL_Computer_Plug_Access','-35 mm','ts3_y+2 mm','10 mm','38 mm','16 mm','12 mm')
    b.box(ref,'PROVISIONAL_Power_Plug_Bend_Envelope','mux_x+4.7 mm','case_width','10 mm','16 mm','35 mm','12 mm')
    b.box(ref,'PROVISIONAL_Programming_Plug_Path','3 mm','37 mm','15 mm','12 mm','16 mm','12 mm')
    b.box(ref,'Service_Wiring_Trunk','15 mm','118 mm','floor_thickness','160 mm','14 mm','10 mm')
    b.box(ref,'PROVISIONAL_Switch_Actuation_Travel','12 mm','160.9 mm','14 mm','switch_insertion_stroke','3 mm','4 mm')
    # Cut-section display is created later from actual native analyses, not a decorative image.
    b.stage(start,'04 - External access ports, strain relief and switch adjustment')
    print(json.dumps({'ports':5,'switch_bracket':'provisional adjustable clamp; actuation fit unverified'}))
