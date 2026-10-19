# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
import sys
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
from enclosure_common import *

def run(_context: str):
    b=Builder();d=b.d;start=d.timeline.count
    base=b.component('Enclosure_Base_PROVISIONAL');pcb=b.component('PROVISIONAL_CustomPCB_Outline_Thickness_ASSUMED');ts3=b.component('CAD_5871_TS3USB30_Simplified_PopulatedEnvelope')
    if any(c.name=='Mounting_Hardware_ASSUMED' for c in d.allComponents):raise RuntimeError('Mounting stage already exists.')
    hw=b.newcomponent('Mounting_Hardware_ASSUMED')
    b.p('pcb_mount_inset','5 mm','PROVISIONAL positions in mechanical placeholder only; physical PCB has no finalized mounting pattern.')
    b.p('module_screw_pilot','1.6 mm','ASSUMED M2 plastic pilot; print/material trials required.')
    b.p('populated_pcb_height','25 mm','ASSUMED whole-board terminal/component envelope. Not measured; preserves clearance over the unfinished PCB.')
    for i,(x,y) in enumerate([('corner_offset','corner_offset'),('case_length-corner_offset','corner_offset'),('corner_offset','case_width-corner_offset'),('case_length-corner_offset','case_width-corner_offset')],1):
        b.disk(hw,'ASSUMED_M3_Lid_Shaft_'+str(i),x,y,'case_height-13 mm+lid_view_offset','3 mm','11 mm')
        b.disk(hw,'ASSUMED_M3_Lid_Head_'+str(i),x,y,'case_height-2 mm+lid_view_offset','5.5 mm','2 mm')
    for i,(x,y) in enumerate([('custom_pcb_x+pcb_mount_inset','custom_pcb_y+pcb_mount_inset'),('custom_pcb_x+custom_pcb_length-pcb_mount_inset','custom_pcb_y+pcb_mount_inset'),('custom_pcb_x+pcb_mount_inset','custom_pcb_y+custom_pcb_width-pcb_mount_inset'),('custom_pcb_x+custom_pcb_length-pcb_mount_inset','custom_pcb_y+custom_pcb_width-pcb_mount_inset')],1):
        b.disk(base,'PROVISIONAL_PCB_Post_'+str(i),x,y,'floor_thickness','7 mm','10 mm-floor_thickness',JOIN)
        b.disk(base,'PROVISIONAL_PCB_Pilot_'+str(i),x,y,'floor_thickness','2.5 mm','10 mm-floor_thickness',CUT)
        b.disk(pcb,'PROVISIONAL_PCB_Mechanical_Hole_'+str(i),x,y,'custom_pcb_z','3.4 mm','custom_pcb_height',CUT)
        b.disk(hw,'ASSUMED_M3_PCB_Shaft_'+str(i),x,y,'custom_pcb_z-5 mm','3 mm','custom_pcb_height+5 mm')
        b.disk(hw,'ASSUMED_M3_PCB_Head_'+str(i),x,y,'custom_pcb_z+custom_pcb_height','5.5 mm','2 mm')
    mounts=[]
    # Use the two clear, right-hand verified FeatherWing mounting holes; avoid USB shell fastener obstruction.
    mounts += [('Host_Right_'+str(i),'host_x+48.26 mm','host_y+'+str(y)+' mm','10 mm','1.57 mm','host_z') for i,y in enumerate([2.54,20.32],1)]
    mounts += [('Pololu_'+str(i),'mux_x+'+str(x)+' mm','mux_y+6.35 mm','10 mm','1.016 mm','mux_z') for i,x in enumerate([2.54,22.86],1)]
    mounts += [('PAM8302_'+str(i),'amp_x+21.59 mm','amp_y+'+str(y)+' mm','10 mm','1.6 mm','amp_z') for i,y in enumerate([2.286,12.954],1)]
    for i,(x,y) in enumerate([(20.32,2.54),(20.32,17.78),(2.54,2.54),(2.54,17.78)],1):
        xx='ts3_x+'+str(x)+' mm';yy='ts3_y+'+str(y)+' mm'
        mounts.append(('TS3_'+str(i),xx,yy,'10 mm','1.6 mm','ts3_z'))
        b.disk(ts3,'SOURCE_TS3_Mount_Hole_'+str(i),xx,yy,'ts3_z','2.5 mm','ts3_height',CUT)
    for name,x,y,level,thickness,partz in mounts:
        b.disk(base,'SOURCE_Mount_'+name,x,y,'floor_thickness','5 mm',level+'-floor_thickness',JOIN)
        b.disk(base,'M2_Pilot_'+name,x,y,'floor_thickness','module_screw_pilot',level+'-floor_thickness',CUT)
        b.disk(hw,'ASSUMED_M2_Shaft_'+name,x,y,partz+'-5 mm','2 mm',thickness+'+5 mm')
        b.disk(hw,'ASSUMED_M2_Head_'+name,x,y,partz+'+'+thickness,'3.6 mm','1.5 mm')
    # End supports beneath the FeatherWing PCB avoid its connector anchor pins.
    b.box(base,'Host_PCB_Front_Support','host_x+1 mm','host_y+0.2 mm','floor_thickness','10 mm','1.2 mm','10 mm-floor_thickness',JOIN)
    # An adjustable tray supports the unverified Click mounting interface without inventing drilled holes.
    b.box(base,'PROVISIONAL_Click_Header_Clearance_Tray','213 mm','10 mm','floor_thickness','32 mm','47 mm','3 mm',JOIN)
    for x in ['213 mm','242.5 mm']:
        b.box(base,'PROVISIONAL_Click_Adjustable_Side_Rail_'+x,x,'12 mm','6 mm','2.5 mm','43 mm','9.6 mm',JOIN)
    for y in ['10 mm','55 mm']:
        b.box(base,'PROVISIONAL_Click_End_Stop_'+y,'213 mm',y,'6 mm','32 mm','2 mm','9.6 mm',JOIN)
    # Unknown INA219 and panel adapter: open cradles and tie slots, no invented board holes.
    for key,x,y,l,w in [('INA219','ina_x','ina_y','ina_length','ina_width'),('PanelUSB','usbpanel_x','usbpanel_y','usbpanel_length','usbpanel_width')]:
        b.box(base,'PROVISIONAL_'+key+'_Support_Platform',x+'-1 mm',y+'-1 mm','floor_thickness',l+'+2 mm',w+'+2 mm','5 mm',JOIN)
        for xx in [x+'-3 mm',x+'+'+l+'+1 mm']:
            b.box(base,'PROVISIONAL_'+key+'_Adjustable_Rail_'+xx,xx,y,'floor_thickness','2 mm',w,'10 mm-floor_thickness',JOIN)
    # Speaker is outside the whole custom-PCB populated footprint.
    for x in ['speaker_x','speaker_x+speaker_length-4 mm']:
        b.box(base,'PROVISIONAL_Speaker_Underframe_'+x,x,'speaker_y','floor_thickness','4 mm','speaker_width','speaker_z-floor_thickness-module_view_offset',JOIN)
    for x in ['speaker_x-3 mm','speaker_x+speaker_length+1 mm']:
        b.box(base,'PROVISIONAL_Speaker_Adjustable_Rail_'+x,x,'speaker_y','floor_thickness','2 mm','speaker_width','12 mm',JOIN)
    # Switch rail follows insertion +X. Slots and actuator engagement are provisional, not verified Omron geometry.
    b.box(base,'PROVISIONAL_InsertionSwitch_Bracket','10 mm','162 mm','floor_thickness','30 mm','12 mm','7 mm',JOIN)
    for x in ['12 mm','30 mm']:
        b.box(base,'PROVISIONAL_Switch_Adjustment_Slot_'+x,x,'166 mm','floor_thickness','7 mm','2.4 mm','7 mm',CUT)
    # Tie-down slots in the service lane provide cable restraint without touching the electronics models.
    for i,(x,y) in enumerate([(85,122),(105,122),(85,127),(105,127),(45,181),(45,191)],1):
        b.box(base,'Wiring_Tie_Slot_'+str(i),str(x)+' mm',str(y)+' mm','0 mm','8 mm','2 mm','floor_thickness',CUT)
    # Floor grille: one real cut feature, short printable bridges between the holes.
    s=b.sketch(base,'PROVISIONAL_Speaker_Grille','0 mm')
    for dx in [-12,-6,0,6,12]:
        for dy in [-12,-6,0,6,12]:
            if dx*dx+dy*dy<=180:
                circle=s.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create((140+dx)/10,(160+dy)/10,0),.15)
    profiles=adsk.core.ObjectCollection.create()
    for p in s.profiles:profiles.add(p)
    f=base.features.extrudeFeatures.addSimple(profiles,b.v('floor_thickness'),CUT);f.name='PROVISIONAL_Speaker_Grille_Cut';s.isVisible=False
    ref=b.component('Wiring_And_ScrewAccess_PROVISIONAL')
    b.box(ref,'ASSUMED_PCB_Populated_Terminal_Keepout','custom_pcb_x','custom_pcb_y','custom_pcb_z+custom_pcb_height','custom_pcb_length','custom_pcb_width','populated_pcb_height')
    b.box(ref,'Disconnectable_Lid_Wiring_Loop','95 mm','118 mm','40 mm','35 mm','12 mm','30 mm')
    for o in b.root.occurrences:
        if o.component==ref:o.isLightBulbOn=False
    b.stage(start,'02 - Source module mounts, provisional cradles and hardware')
    print(json.dumps({'base_bodies':base.bRepBodies.count,'hardware_bodies':hw.bRepBodies.count,'source_module_mounts':len(mounts),'pcb_mounts':'4 PROVISIONAL, mechanical placeholder only'}))
