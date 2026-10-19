# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"""Small, checkpointed native modeling batches; never rerun a completed batch."""
import sys, importlib
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
import enclosure_common
importlib.reload(enclosure_common)
from enclosure_common import *

def array(b,c,name,points,z,diameter,height,op=NEW):
    for i,(x,y) in enumerate(points,1):b.disk(c,name+'_'+str(i),x,y,z,diameter,height,op)

def run_stage(index):
    b=Builder();d=b.d;start=d.timeline.count
    if d.attributes.itemByName('ZeroTrustUSB_enclosure',str(index)):raise RuntimeError('Batch already completed: '+str(index))
    base=b.component('Enclosure_Base_PROVISIONAL');lid=b.component('Removable_Lid_PROVISIONAL')
    if index==1:
        hw=b.newcomponent('Mounting_Hardware_ASSUMED')
        b.p('pcb_mount_inset','5 mm','PROVISIONAL mechanical mounting positions; not finalized PCB holes.')
        b.p('module_screw_pilot','1.6 mm')
        b.p('populated_pcb_height','25 mm','ASSUMED whole-board populated keepout; final terminal and part layout unknown.')
        corners=[('corner_offset','corner_offset'),('case_length-corner_offset','corner_offset'),('corner_offset','case_width-corner_offset'),('case_length-corner_offset','case_width-corner_offset')]
        array(b,hw,'ASSUMED_M3_Lid_Shafts',corners,'case_height-13 mm+lid_view_offset','3 mm','11 mm')
        array(b,hw,'ASSUMED_M3_Lid_Heads',corners,'case_height-2 mm+lid_view_offset','5.5 mm','2 mm',JOIN)
    elif index in [11,12]:
        hw=b.component('Mounting_Hardware_ASSUMED')
        points=[('custom_pcb_x+pcb_mount_inset','custom_pcb_y+pcb_mount_inset'),('custom_pcb_x+custom_pcb_length-pcb_mount_inset','custom_pcb_y+pcb_mount_inset'),('custom_pcb_x+pcb_mount_inset','custom_pcb_y+custom_pcb_width-pcb_mount_inset'),('custom_pcb_x+custom_pcb_length-pcb_mount_inset','custom_pcb_y+custom_pcb_width-pcb_mount_inset')]
        points=points[:2] if index==11 else points[2:]
        array(b,base,'PROVISIONAL_PCB_Posts',points,'floor_thickness','7 mm','10 mm-floor_thickness',JOIN)
        array(b,base,'PROVISIONAL_PCB_Pilots',points,'floor_thickness','2.5 mm','10 mm-floor_thickness',CUT)
        pcb=b.component('PROVISIONAL_CustomPCB_Outline_Thickness_ASSUMED')
        array(b,pcb,'PROVISIONAL_PCB_Mechanical_Holes',points,'custom_pcb_z','3.4 mm','custom_pcb_height',CUT)
        array(b,hw,'ASSUMED_M3_PCB_Shafts',points,'custom_pcb_z-5 mm','3 mm','custom_pcb_height+5 mm')
        array(b,hw,'ASSUMED_M3_PCB_Heads',points,'custom_pcb_z+custom_pcb_height','5.5 mm','2 mm',JOIN)
    elif index==2:
        hw=b.component('Mounting_Hardware_ASSUMED')
        host=[('host_x+48.26 mm','host_y+2.54 mm'),('host_x+48.26 mm','host_y+20.32 mm')]
        mux=[('mux_x+2.54 mm','mux_y+6.35 mm'),('mux_x+22.86 mm','mux_y+6.35 mm')]
        amp=[('amp_x+21.59 mm','amp_y+2.286 mm'),('amp_x+21.59 mm','amp_y+12.954 mm')]
        ts3=[('ts3_x+'+str(x)+' mm','ts3_y+'+str(y)+' mm') for x,y in [(20.32,2.54),(20.32,17.78),(2.54,2.54),(2.54,17.78)]]
        points=host+mux+amp+ts3
        array(b,base,'SOURCE_Module_Mount_Posts',points,'floor_thickness','5 mm','10 mm-floor_thickness',JOIN)
        array(b,base,'ASSUMED_M2_Module_Pilots',points,'floor_thickness','module_screw_pilot','10 mm-floor_thickness',CUT)
        array(b,b.component('CAD_5871_TS3USB30_Simplified_PopulatedEnvelope'),'SOURCE_TS3_Holes',ts3,'ts3_z','2.5 mm','ts3_height',CUT)
        for name,pts,z,t in [('Host',host,'host_z','1.57 mm'),('TPS2116',mux,'mux_z','1.016 mm'),('PAM8302',amp,'amp_z','1.6 mm'),('TS3',ts3,'ts3_z','1.6 mm')]:
            array(b,hw,'ASSUMED_M2_'+name+'_Shafts',pts,z+'-5 mm','2 mm',t+'+5 mm')
            array(b,hw,'ASSUMED_M2_'+name+'_Heads',pts,z+'+'+t,'3.6 mm','1.5 mm',JOIN)
    else:raise RuntimeError('Unknown batch')
    b.stage(start,'02.'+str(index)+' - Native mounting provisions and assumed hardware')
    d.attributes.add('ZeroTrustUSB_enclosure',str(index),'complete')
    b.doc.save('Enclosure checkpoint: mounting batch '+str(index)+'; source models and electronics preserved')
    print(json.dumps({'batch':index,'base_bodies':base.bRepBodies.count,'lid_bodies':lid.bRepBodies.count,'saved':True}))
