# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
import sys, importlib
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
import enclosure_common
importlib.reload(enclosure_common)
from enclosure_common import *

def run_stage(index):
    b=Builder();d=b.d;start=d.timeline.count
    if d.attributes.itemByName('ZeroTrustUSB_enclosure',str(index)):raise RuntimeError('Batch already completed: '+str(index))
    base=b.component('Enclosure_Base_PROVISIONAL');lid=b.component('Removable_Lid_PROVISIONAL')
    if index in [21,22,23,24,25]:
        hw=b.component('Mounting_Hardware_ASSUMED')
        groups={21:('Host',[('host_x+48.26 mm','host_y+2.54 mm'),('host_x+48.26 mm','host_y+20.32 mm')],'host_z','1.57 mm'),22:('TPS2116',[('mux_x+2.54 mm','mux_y+6.35 mm'),('mux_x+22.86 mm','mux_y+6.35 mm')],'mux_z','1.016 mm'),23:('PAM8302',[('amp_x+21.59 mm','amp_y+2.286 mm'),('amp_x+21.59 mm','amp_y+12.954 mm')],'amp_z','1.6 mm')}
        if index in [24,25]:
            xy=[(20.32,2.54),(20.32,17.78)] if index==24 else [(2.54,2.54),(2.54,17.78)]
            groups[index]=('TS3_'+str(index),[('ts3_x+'+str(x)+' mm','ts3_y+'+str(y)+' mm') for x,y in xy],'ts3_z','1.6 mm')
        name,points,z,t=groups[index]
        for i,(x,y) in enumerate(points,1):
            namei=name+'_'+str(i)
            b.disk(base,'SOURCE_Mount_Post_'+namei,x,y,'floor_thickness','5 mm','10 mm-floor_thickness',JOIN)
            b.disk(base,'ASSUMED_M2_Pilot_'+namei,x,y,'floor_thickness','module_screw_pilot','10 mm-floor_thickness',CUT)
            if index in [24,25]:b.disk(b.component('CAD_5871_TS3USB30_Simplified_PopulatedEnvelope'),'SOURCE_TS3_Hole_'+namei,x,y,z,'2.5 mm','ts3_height',CUT)
            b.disk(hw,'ASSUMED_M2_Shaft_'+namei,x,y,z+'-5 mm','2 mm',t+'+5 mm')
            b.disk(hw,'ASSUMED_M2_Head_'+namei,x,y,z+'+'+t,'3.6 mm','1.5 mm',JOIN)
    elif index==31:
        # End supports beneath the FeatherWing PCB avoid its connector anchor pins.
        b.box(base,'Host_PCB_Front_Support','host_x+1 mm','host_y+0.2 mm','floor_thickness','10 mm','1.2 mm','10 mm-floor_thickness',JOIN)
        # An adjustable tray supports the unverified Click mounting interface without inventing drilled holes.
        b.box(base,'PROVISIONAL_Click_Header_Clearance_Tray','213 mm','10 mm','floor_thickness','32 mm','47 mm','3 mm',JOIN)
        for x in ['213 mm','242.5 mm']:
            b.box(base,'PROVISIONAL_Click_Adjustable_Side_Rail_'+x,x,'12 mm','6 mm','2.5 mm','43 mm','9.6 mm',JOIN)
        for y in ['10 mm','55 mm']:
            b.box(base,'PROVISIONAL_Click_End_Stop_'+y,'213 mm',y,'6 mm','32 mm','2 mm','9.6 mm',JOIN)
    elif index==32:
        # Unknown INA219 and panel adapter: open cradles and tie slots, no invented board holes.
        for key,x,y,l,w in [('INA219','ina_x','ina_y','ina_length','ina_width'),('PanelUSB','usbpanel_x','usbpanel_y','usbpanel_length','usbpanel_width')]:
            b.box(base,'PROVISIONAL_'+key+'_Support_Platform',x+'-1 mm',y+'-1 mm','floor_thickness',l+'+2 mm',w+'+2 mm','7 mm',JOIN)
            for xx in [x+'-3 mm',x+'+'+l+'+1 mm']:
                b.box(base,'PROVISIONAL_'+key+'_Adjustable_Rail_'+xx,xx,y,'floor_thickness','2 mm',w,'10 mm-floor_thickness',JOIN)
    elif index==33:
        # Speaker is outside the whole custom-PCB populated footprint.
        for x in ['speaker_x','speaker_x+speaker_length-4 mm']:
            b.box(base,'PROVISIONAL_Speaker_Underframe_'+x,x,'speaker_y','floor_thickness','4 mm','speaker_width','speaker_z-floor_thickness-module_view_offset',JOIN)
        for x in ['speaker_x-3 mm','speaker_x+speaker_length+1 mm']:
            b.box(base,'PROVISIONAL_Speaker_Adjustable_Rail_'+x,x,'speaker_y','floor_thickness','2 mm','speaker_width','12 mm',JOIN)
        # Switch rail follows insertion +X. Slots and actuator engagement are provisional, not verified Omron geometry.
        b.box(base,'PROVISIONAL_InsertionSwitch_Bracket','10 mm','162 mm','floor_thickness','30 mm','12 mm','7 mm',JOIN)
        for x in ['12 mm','30 mm']:
            b.box(base,'PROVISIONAL_Switch_Adjustment_Slot_'+x,x,'166 mm','floor_thickness','7 mm','2.4 mm','7 mm',CUT)
    elif index==34:
        # Tie-down slots in the service lane provide cable restraint without touching the electronics models.
        for i,(x,y) in enumerate([(85,122),(105,122),(85,127),(105,127),(45,181),(45,191)],1):
            b.box(base,'Wiring_Tie_Slot_'+str(i),str(x)+' mm',str(y)+' mm','0 mm','8 mm','2 mm','floor_thickness',CUT)
        # Floor grille: one real cut feature, short printable bridges between the holes.
        s=b.sketch(base,'PROVISIONAL_Speaker_Grille','0 mm')
        for dx in [-12,-6,0,6,12]:
            for dy in [-12,-6,0,6,12]:
                if dx*dx+dy*dy<=180:
                    circle=s.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create((140+dx)/10,(160+dy)/10,0),.15)
        s.isComputeDeferred=False
        profiles=adsk.core.ObjectCollection.create()
        for p in s.profiles:profiles.add(p)
        f=base.features.extrudeFeatures.addSimple(profiles,b.v('floor_thickness'),CUT);f.name='PROVISIONAL_Speaker_Grille_Cut';s.isVisible=False
        ref=b.component('Wiring_And_ScrewAccess_PROVISIONAL')
        b.box(ref,'ASSUMED_PCB_Populated_Terminal_Keepout','custom_pcb_x','custom_pcb_y','custom_pcb_z+custom_pcb_height','custom_pcb_length','custom_pcb_width','populated_pcb_height')
        b.box(ref,'Disconnectable_Lid_Wiring_Loop','95 mm','118 mm','40 mm','35 mm','12 mm','30 mm')
        for o in b.root.occurrences:
            if o.component==ref:o.isLightBulbOn=False
    elif index==40:
        if any(c.name=='RGB_Diffuser_PROVISIONAL' for c in d.allComponents):raise RuntimeError('Lid interfaces already exist.')
        diffuser=b.newcomponent('RGB_Diffuser_PROVISIONAL');hw=b.newcomponent('Lid_Module_Hardware_ASSUMED')
        b.p('rfid_y','73 mm','PROVISIONAL location clears the optical-baffle skirt and keeps metal mounts away from the tap area.')
        b.p('display_window_length','75 mm','PROVISIONAL aperture based on 73.44 mm raw active width; actual touch-stack alignment unverified.')
        b.p('display_window_width','50.4 mm','PROVISIONAL aperture based on 48.96 mm raw active height.')
        b.p('ring_inner_diameter','35 mm','ASSUMED ring dimensions; actual ring remains unidentified.')
        b.p('diffuser_diameter','48 mm','ASSUMED diffuser interface; translucent print or cut plastic requires trials.')
        b.p('diffuser_clearance','0.3 mm','PROVISIONAL radial mating allowance.')
        b.box(lid,'PROVISIONAL_Display_Bezel_Window','display_pcb_x+(display_pcb_length-display_window_length)/2','display_pcb_y+(display_pcb_width-display_window_width)/2','case_height-lid_thickness+lid_view_offset','display_window_length','display_window_width','lid_thickness',CUT)
    elif index in [41,42]:
        pcb=b.component('CAD_2050_Resistive_PCB_Simplified_Thickness_ASSUMED');hw=b.component('Lid_Module_Hardware_ASSUMED')
        for i,(x,y) in enumerate([('display_pcb_x+2.54 mm','display_pcb_y+2.54 mm'),('display_pcb_x+2.54 mm','display_pcb_y+63.5 mm'),('display_pcb_x+93.98 mm','display_pcb_y+2.54 mm'),('display_pcb_x+93.98 mm','display_pcb_y+63.5 mm')],1):
            if (index==41 and i>2) or (index==42 and i<=2):continue
            b.disk(pcb,'SOURCE_Display_Hole_'+str(i),x,y,'display_pcb_z','3 mm','display_pcb_height',CUT)
            b.disk(lid,'SOURCE_Display_Retaining_Boss_'+str(i),x,y,'display_pcb_z+display_pcb_height','6.5 mm','case_height+lid_view_offset-display_pcb_z-display_pcb_height',JOIN)
            b.disk(lid,'ASSUMED_M2_5_Display_Pilot_'+str(i),x,y,'display_pcb_z+display_pcb_height','2.1 mm','3.3 mm',CUT)
            b.disk(hw,'ASSUMED_M2_5_Display_Shaft_'+str(i),x,y,'display_pcb_z','2.5 mm','4.9 mm')
            b.disk(hw,'ASSUMED_M2_5_Display_Head_'+str(i),x,y,'display_pcb_z-1.5 mm','4.5 mm','1.5 mm')
    elif index==43:
        diffuser=b.component('RGB_Diffuser_PROVISIONAL')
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
    elif index==44:
        # The RFID tap surface stays nonmetallic. Only an exterior shallow recess identifies it.
        b.box(lid,'PROVISIONAL_RFID_Tap_Panel','rfid_x-1 mm','rfid_y-1 mm','case_height-0.5 mm+lid_view_offset','rfid_length+2 mm','rfid_width+2 mm','0.5 mm',CUT)
        for x in ['rfid_x-3 mm','rfid_x+rfid_length+1 mm']:
            b.box(lid,'PROVISIONAL_RFID_Polymer_Side_Rail_'+x,x,'rfid_y','rfid_z-1 mm','2 mm','rfid_width','case_height-lid_thickness+lid_view_offset-rfid_z+1 mm',JOIN)
        for x in ['rfid_x-3 mm','rfid_x+rfid_length-1 mm']:
            b.box(lid,'PROVISIONAL_RFID_Underedge_Ledge_'+x,x,'rfid_y','rfid_z-1 mm','4 mm','rfid_width','1 mm',JOIN)
            b.box(lid,'PROVISIONAL_RFID_Top_Retainer_'+x,x,'rfid_y','rfid_z+rfid_height','4 mm','rfid_width','case_height-lid_thickness+lid_view_offset-rfid_z-rfid_height',JOIN)
    elif index==45:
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
    elif index==51:
        # YZ sketches: local X=world Y, local Y=world Z, positive extrusion enters the left wall.
        b.box(base,'SOURCE_Device_USB_A_Access','-1 mm','host_y+3.1 mm','10.4 mm','wall_thickness+2 mm','16.7 mm','9.1 mm',CUT)
        b.box(base,'PROVISIONAL_Computer_USB_C_Access','-1 mm','ts3_y+5.16 mm','10 mm','wall_thickness+2 mm','10 mm','6.5 mm',CUT)
        b.box(base,'PROVISIONAL_ESP32_Programming_Access','-1 mm','esp32_y+7 mm','15 mm','wall_thickness+2 mm','16 mm','12 mm',CUT)
        # XY cuts span the rear wall; avoid assuming the XZ plane's orientation.
        b.box(base,'SOURCE_ExternalPower_USB_C_Access','mux_x+7.5 mm','case_width-wall_thickness-1 mm','10.8 mm','10.4 mm','wall_thickness+2 mm','5 mm',CUT)
        b.box(base,'PROVISIONAL_Panel_USB_Adapter_Access','usbpanel_x+4 mm','case_width-wall_thickness-1 mm','10 mm','17 mm','wall_thickness+2 mm','12 mm',CUT)
    elif index==52:
        b.box(base,'PROVISIONAL_Switch_Seat','switch_x','switch_y','10 mm','switch_length','switch_width','2 mm',JOIN)
        # A removable polymer clamp over the provisional switch slides parallel to USB insertion (+X).
        bracket=b.newcomponent('PROVISIONAL_Insertion_Microswitch_Adjustable_Clamp')
        b.box(bracket,'Switch_Polymer_Bridge','switch_x-5.5 mm','switch_y-2 mm','switch_z+switch_height+0.4 mm','24 mm','12 mm','2 mm')
        for x in ['switch_x-5.5 mm','switch_x+13.5 mm']:
            b.box(bracket,'Switch_Clamp_Leg_'+x,x,'switch_y-2 mm','10 mm+module_view_offset','5 mm','12 mm','switch_z+switch_height+0.4 mm-10 mm-module_view_offset',JOIN)
        b.p('switch_insertion_stroke','4 mm','PROVISIONAL actuation study only; unknown D2F suffix, USB plug and lever engagement.')
    elif index==53:
        ref=b.component('Wiring_And_ScrewAccess_PROVISIONAL')
        # Keep legacy cable references hidden and add corrected, named service spaces.
        for body in ref.bRepBodies:
            body.name='REFERENCE_LEGACY_'+body.name
            body.isLightBulbOn=False
        b.box(ref,'PROVISIONAL_Device_Plug_And_Insert_Travel','-35 mm','host_y+2.4 mm','10 mm','35 mm','18 mm','12 mm')
        b.box(ref,'PROVISIONAL_Computer_Plug_Access','-35 mm','ts3_y+2 mm','10 mm','35 mm','16 mm','12 mm')
        b.box(ref,'PROVISIONAL_Power_Plug_Bend_Envelope','mux_x+4.7 mm','case_width','10 mm','16 mm','35 mm','12 mm')
        b.box(ref,'PROVISIONAL_Programming_Plug_Path','3 mm','37 mm','15 mm','12 mm','16 mm','12 mm')
        b.box(ref,'ASSUMED_Device_USB_Mating_Nose','0 mm','host_y+3.8 mm','11.4 mm','wall_thickness','15 mm','7 mm')
        b.box(ref,'ASSUMED_Computer_USB_Mating_Nose','0 mm','ts3_y+6 mm','11.5 mm','wall_thickness','8.2 mm','3.2 mm')
        b.box(ref,'Service_Wiring_Trunk','15 mm','118 mm','floor_thickness','160 mm','14 mm','10 mm')
        b.box(ref,'PROVISIONAL_Switch_Actuation_Travel','12 mm','160.9 mm','14 mm','switch_insertion_stroke','3 mm','4 mm')
    elif index==61:
        # Keep the raw display envelope below the bezel rather than embedding it in lid material.
        b.p('usbpanel_y','case_width-wall_thickness-usbpanel_width','Assumed panel adapter mating face meets inner rear wall.')
        b.p('display_pcb_z','case_height-lid_thickness-display_glass_height-display_pcb_height+lid_view_offset','PROVISIONAL centered raw-display stack; touch overlay revision unverified.')
        b.p('display_glass_z','display_pcb_z+display_pcb_height','Raw display envelope front sits at the inner bezel face.')
        b.p('ring_width','ring_length','Assumed circular ring; OD drives both plan dimensions.')
        b.p('display_boss_diameter','5.8 mm','Leaves over 0.4 mm around the centered raw LCD drawing envelope.')
        for sk in lid.sketches:
            if sk.name.startswith('SOURCE_Display_Retaining_Boss_'):sk.sketchDimensions.item(0).parameter.expression='display_boss_diameter'
        # Source board-edge supports clear the Click's underside header-pin rows.
        for i,x in enumerate(['215.5 mm','240.95 mm'],1):
            b.box(base,'SOURCE_Click_Board_Edge_Support_'+str(i),x,'18 mm','6 mm',('1.15 mm' if i==1 else '1.55 mm'),'26 mm','9.89016 mm',JOIN)
        # Provisional cable passage with an offset external baffle; actual sensor connector remains unknown.
        b.box(base,'PROVISIONAL_VEML_Wire_Passage','veml_x-5 mm','veml_y+8 mm','9 mm','5 mm','6 mm','4 mm',CUT)
        b.box(base,'PROVISIONAL_VEML_Wire_Baffle_Outer','veml_x-9 mm','veml_y+5 mm','floor_thickness','6 mm','12 mm','12 mm',JOIN)
        b.box(base,'PROVISIONAL_VEML_Wire_Baffle_Cavity','veml_x-7 mm','veml_y+7 mm','floor_thickness','4 mm','8 mm','10 mm',CUT)
        b.box(base,'PROVISIONAL_VEML_Low_Wire_Exit','veml_x-10 mm','veml_y+8 mm','4 mm','4 mm','6 mm','3 mm',CUT)
    elif index==62:
        # Specify nominal shank lengths and pilot bottom clearance, leaving heads explicitly simplified.
        b.p('lid_screw_length','12 mm','ASSUMED M3 nominal shank; choose and verify actual head hardware.')
        b.p('lid_screw_engagement','12 mm','Pilot depth: 11 mm of shank engagement plus 1 mm bottom clearance.')
        b.p('pcb_screw_length','8 mm','ASSUMED M3 nominal shank, about 6.4 mm post engagement.')
        b.p('module_screw_length','6 mm','ASSUMED M2 nominal shank; about 4.4 to 5 mm engagement.')
        b.p('display_screw_length','5 mm','ASSUMED M2.5 nominal shank; physical hardware still requires checking.')
        hw=b.component('Mounting_Hardware_ASSUMED')
        for f in hw.features.extrudeFeatures:
            if f.name.startswith('ASSUMED_M3_Lid_Shafts_'):adsk.fusion.DistanceExtentDefinition.cast(f.extentOne).distance.expression='lid_screw_length'
            if f.name.startswith('ASSUMED_M3_PCB_Shafts_'):adsk.fusion.DistanceExtentDefinition.cast(f.extentOne).distance.expression='pcb_screw_length'
            if f.name.startswith('ASSUMED_M2_Shaft_'):adsk.fusion.DistanceExtentDefinition.cast(f.extentOne).distance.expression='module_screw_length'
        for plane in hw.constructionPlanes:
            if plane.name.startswith('ASSUMED_M3_Lid_Shafts_'):plane.definition.offset.expression='case_height-2 mm-lid_screw_length+lid_view_offset'
            if plane.name.startswith('ASSUMED_M3_PCB_Shafts_'):plane.definition.offset.expression='custom_pcb_z+custom_pcb_height-pcb_screw_length'
            if plane.name.startswith('ASSUMED_M2_Shaft_'):
                for group,z,t in [('Host','host_z','1.57 mm'),('TPS2116','mux_z','1.016 mm'),('PAM8302','amp_z','1.6 mm'),('TS3','ts3_z','1.6 mm')]:
                    if '_'+group+'_' in plane.name:plane.definition.offset.expression=z+'+'+t+'-module_screw_length'
        for f in b.component('Lid_Module_Hardware_ASSUMED').features.extrudeFeatures:
            if 'Display_Shaft_' in f.name:adsk.fusion.DistanceExtentDefinition.cast(f.extentOne).distance.expression='display_screw_length'
        for f in lid.features.extrudeFeatures:
            if f.name.startswith('ASSUMED_M2_5_Display_Pilot_'):adsk.fusion.DistanceExtentDefinition.cast(f.extentOne).distance.expression='display_screw_length-display_pcb_height+0.5 mm'
        # Keep source hole diameters in the simplified board while reserving head space in its conservative populated envelope.
        ts3=b.component('CAD_5871_TS3USB30_Simplified_PopulatedEnvelope')
        for i,(x,y) in enumerate([(20.32,2.54),(20.32,17.78),(2.54,2.54),(2.54,17.78)],1):
            b.disk(ts3,'ASSUMED_Head_Clearance_in_Simplified_Envelope_'+str(i),'ts3_x+'+str(x)+' mm','ts3_y+'+str(y)+' mm','ts3_z+1.6 mm','4 mm','ts3_height-1.6 mm',CUT)
        # The optical tunnel and cap follow any subsequently identified sensor-board dimensions.
        for c,name,expressions in [(base,'VEML_Opaque_Chimney_Sketch',['veml_length+6 mm','veml_width+6 mm','veml_x-3 mm','veml_y-3 mm','veml_length+2 mm','veml_width+2 mm','veml_x-1 mm','veml_y-1 mm']),(lid,'VEML_Lid_Labyrinth_Skirt_Sketch',['veml_length+11 mm','veml_width+11 mm','veml_x-5.5 mm','veml_y-5.5 mm','veml_length+7 mm','veml_width+7 mm','veml_x-3.5 mm','veml_y-3.5 mm'])]:
            sk=c.sketches.itemByName(name)
            if sk.sketchDimensions.count!=8:raise RuntimeError('Unexpected optical sketch dimension structure')
            for i,expr in enumerate(expressions):sk.sketchDimensions.item(i).parameter.expression=expr
        b.box(lid,'PROVISIONAL_RFID_Polymer_End_Stop','rfid_x-3 mm','rfid_y-2 mm','rfid_z-1 mm','rfid_length+6 mm','2 mm','case_height-lid_thickness+lid_view_offset-rfid_z+1 mm',JOIN)
    elif index==63:
        # Remove the continuous trap lip and snap ledges: diffuser and PCB must install from the inside.
        for f in list(lid.features.extrudeFeatures):
            if f.name=='PROVISIONAL_RGB_Underedge_Retainer' or f.name.startswith('PROVISIONAL_Diffuser_Snap_Ledge_'):f.deleteMe()
        lid.constructionPlanes.itemByName('Opaque_RGB_Separator_Plane').definition.offset.expression='ring_z+0.3 mm'
        adsk.fusion.DistanceExtentDefinition.cast(lid.features.extrudeFeatures.itemByName('Opaque_RGB_Separator').extentOne).distance.expression='case_height-lid_thickness+lid_view_offset-ring_z-0.3 mm'
        b.p('ring_retainer_screw_radius','ring_length/2+6 mm','PROVISIONAL polymer retainer fasteners; no holes in the unknown LED PCB.')
        ret=b.newcomponent('PROVISIONAL_RGB_Removable_Retainer')
        gasket=b.newcomponent('PROVISIONAL_RGB_Foam_Gasket_ASSUMED')
        cx='ring_x+ring_length/2';cy='ring_y+ring_width/2'
        b.disk(ret,'PROVISIONAL_Removable_LED_Retaining_Plate',cx,cy,'ring_z-2 mm','ring_length+18 mm','2 mm',inner='ring_length-2 mm')
        b.box(ret,'Display_Header_Side_Clearance_Flat','ring_x-10 mm','ring_y-10 mm','ring_z-2 mm','3 mm','ring_width+20 mm','2 mm',CUT)
        b.disk(gasket,'ASSUMED_Foam_Outer_Rim_Spacer',cx,cy,'ring_z+ring_height','ring_length','1 mm',inner='ring_length-2 mm')
        b.box(lid,'PROVISIONAL_RGB_Harness_Exit','ring_x+33 mm','ring_y+47.5 mm','ring_z+0.3 mm','6 mm','5 mm','3 mm',CUT)
    elif index in [64,65]:
        ret=b.component('PROVISIONAL_RGB_Removable_Retainer');hw=b.component('Lid_Module_Hardware_ASSUMED')
        cx='ring_x+ring_length/2';cy='ring_y+ring_width/2'
        points=[(cx+'+ring_retainer_screw_radius',cy),(cx,cy+'+ring_retainer_screw_radius'),(cx,cy+'-ring_retainer_screw_radius')]
        for i,(x,y) in enumerate(points,1):
            if (index==64 and i==3) or (index==65 and i!=3):continue
            b.disk(lid,'PROVISIONAL_LED_Retainer_Boss_'+str(i),x,y,'ring_z','6 mm','case_height-lid_thickness+lid_view_offset-ring_z',JOIN)
            b.disk(lid,'ASSUMED_M2_LED_Retainer_Pilot_'+str(i),x,y,'ring_z','1.6 mm','6 mm',CUT)
            b.disk(ret,'PROVISIONAL_M2_LED_Retainer_Hole_'+str(i),x,y,'ring_z-2 mm','2.4 mm','2 mm',CUT)
            b.disk(hw,'ASSUMED_M2_LED_Retainer_Shaft_'+str(i),x,y,'ring_z-2 mm','2 mm','6 mm')
            b.disk(hw,'ASSUMED_M2_LED_Retainer_Head_'+str(i),x,y,'ring_z-3.5 mm','3.6 mm','1.5 mm',JOIN)
    elif index==68:
        b.p('device_port_width','26 mm','PROVISIONAL broad USB-device grip access; verify actual flash drives and plugs.')
        b.p('device_port_height','18 mm','PROVISIONAL grip access height, rather than a socket-only aperture.')
        b.p('cable_grip_width','16 mm','ASSUMED USB-C cable grip width; exact cable assemblies unidentified.')
        b.p('cable_grip_height','12 mm','ASSUMED cable grip height.')
        b.p('connector_clearance','0.3 mm','PROVISIONAL radial grip allowance.')
        for oldname,newname,width,yanchor,z,h in [('SOURCE_Device_USB_A_Access','PROVISIONAL_Device_USB_Grip_Access_SOURCE_Position','device_port_width','host_y+11.43 mm-device_port_width/2','host_z-module_view_offset+4.5 mm-device_port_height/2','device_port_height'),('PROVISIONAL_Computer_USB_C_Access','PROVISIONAL_Computer_USB_Grip_Access','cable_grip_width+2*connector_clearance','ts3_y+10.16 mm-(cable_grip_width+2*connector_clearance)/2','ts3_z-module_view_offset-connector_clearance','cable_grip_height+2*connector_clearance')]:
            sk=base.sketches.itemByName(oldname+'_Sketch')
            sk.sketchDimensions.item(1).parameter.expression=width
            sk.sketchDimensions.item(3).parameter.expression=yanchor
            plane=base.constructionPlanes.itemByName(oldname+'_Plane');plane.definition.offset.expression=z
            f=base.features.extrudeFeatures.itemByName(oldname);adsk.fusion.DistanceExtentDefinition.cast(f.extentOne).distance.expression=h
            sk.name=newname+'_Sketch';plane.name=newname+'_Plane';f.name=newname
        oldname='SOURCE_ExternalPower_USB_C_Access';newname='PROVISIONAL_Power_USB_Grip_Access_SOURCE_Position'
        sk=base.sketches.itemByName(oldname+'_Sketch');sk.sketchDimensions.item(0).parameter.expression='cable_grip_width+2*connector_clearance';sk.sketchDimensions.item(2).parameter.expression='mux_x+12.7 mm-(cable_grip_width+2*connector_clearance)/2'
        plane=base.constructionPlanes.itemByName(oldname+'_Plane');plane.definition.offset.expression='mux_z-module_view_offset-connector_clearance'
        f=base.features.extrudeFeatures.itemByName(oldname);adsk.fusion.DistanceExtentDefinition.cast(f.extentOne).distance.expression='cable_grip_height+2*connector_clearance'
        sk.name=newname+'_Sketch';plane.name=newname+'_Plane';f.name=newname
        ref=b.component('Wiring_And_ScrewAccess_PROVISIONAL')
        for n in ['PROVISIONAL_Device_Plug_And_Insert_Travel','PROVISIONAL_Computer_Plug_Access']:
            sk=ref.sketches.itemByName(n+'_Sketch');sk.sketchDimensions.item(0).parameter.expression='cable_access_length+wall_thickness';sk.sketchDimensions.item(2).parameter.expression='-cable_access_length'
        sk=ref.sketches.itemByName('PROVISIONAL_Power_Plug_Bend_Envelope_Sketch');sk.sketchDimensions.item(1).parameter.expression='cable_access_length+wall_thickness';sk.sketchDimensions.item(3).parameter.expression='case_width-wall_thickness'
        for f in ref.features.extrudeFeatures:
            if f.bodies.count:f.bodies.item(0).name=f.name
    elif index in [69,70]:
        # Provisional cable-tie restraint provisions for modules without identified mounting patterns.
        # Recess the underside tie crossing so a 1 mm assumed tie does not lift the case off its flat base.
        for label,left,right,y in ([('Speaker','speaker_x-5 mm','speaker_x+speaker_length+3 mm','speaker_y+speaker_width/2-2 mm'),('INA219','ina_x-5 mm','ina_x+ina_length+3 mm','ina_y+ina_width/2-2 mm'),('PanelUSB','usbpanel_x-5 mm','usbpanel_x+usbpanel_length+3 mm','usbpanel_y+usbpanel_width/2-2 mm'),('Click','211 mm','245 mm','11.8 mm')][0:2] if index==69 else [('PanelUSB','usbpanel_x-5 mm','usbpanel_x+usbpanel_length+3 mm','usbpanel_y+usbpanel_width/2-2 mm'),('Click','211 mm','245 mm','11.8 mm')]):
            for side,x in [('Left',left),('Right',right)]:b.box(base,'PROVISIONAL_'+label+'_Tie_Entry_'+side,x,y,'0 mm','2 mm','4 mm','floor_thickness',CUT)
            b.box(base,'PROVISIONAL_'+label+'_Underside_Tie_Recess',left,y+'+0.4 mm','0 mm','('+right+')-('+left+')+2 mm','3.2 mm','1.2 mm',CUT)
    elif index==76:
        b.p('rfid_y','72.5 mm','Leaves 0.5 mm between the removable polymer end retainer and the optical skirt.')
        ret=b.newcomponent('PROVISIONAL_RFID_Removable_End_Retainer')
        b.box(ret,'RFID_Removable_Polymer_End_Bar','rfid_x-6 mm','rfid_y+rfid_width+0.3 mm','rfid_z-1 mm','rfid_length+10 mm','1.2 mm','case_height-lid_thickness+lid_view_offset-rfid_z+1 mm')
        for side,x in [('Left','rfid_x-10 mm'),('Right','rfid_x+rfid_length-2 mm')]:
            b.box(ret,'RFID_Retainer_Ear_'+side,x,'rfid_y+rfid_width+0.3 mm','rfid_z-1 mm','6 mm','6 mm','2 mm',JOIN)
        # A small running gap lets the unverified reader slide into its polymer rails.
        for plane in lid.constructionPlanes:
            if plane.name.startswith('PROVISIONAL_RFID_Top_Retainer_'):plane.definition.offset.expression='rfid_z+rfid_height+0.3 mm'
        for f in lid.features.extrudeFeatures:
            if f.name.startswith('PROVISIONAL_RFID_Top_Retainer_'):adsk.fusion.DistanceExtentDefinition.cast(f.extentOne).distance.expression='case_height-lid_thickness+lid_view_offset-rfid_z-rfid_height-0.3 mm'
    elif index in [77,78]:
        ret=b.component('PROVISIONAL_RFID_Removable_End_Retainer');hw=b.component('Lid_Module_Hardware_ASSUMED')
        x='rfid_x-7 mm' if index==77 else 'rfid_x+rfid_length+1 mm';y='rfid_y+rfid_width+3.3 mm'
        label='Left' if index==77 else 'Right'
        b.disk(lid,'PROVISIONAL_RFID_Retainer_Boss_'+label,x,y,'rfid_z+1 mm','6 mm','case_height-lid_thickness+lid_view_offset-rfid_z-1 mm',JOIN)
        b.disk(lid,'ASSUMED_Tapped_Nonmetal_M2_Pilot_'+label,x,y,'rfid_z+1 mm','1.6 mm','6 mm',CUT)
        b.disk(ret,'ASSUMED_Nonmetal_M2_Retainer_Hole_'+label,x,y,'rfid_z-1 mm','2.4 mm','2 mm',CUT)
        b.disk(hw,'ASSUMED_NYLON_M2_RFID_Shaft_'+label,x,y,'rfid_z-1 mm','2 mm','6 mm')
        b.disk(hw,'ASSUMED_NYLON_M2_RFID_Head_'+label,x,y,'rfid_z-2.5 mm','3.6 mm','1.5 mm',JOIN)
    elif index==79:
        b.p('pcb_terminal_overhang','5 mm','ASSUMED populated-board overhang margin, not measured terminal geometry.')
        b.p('custom_pcb_y','17 mm','Clears corner bosses with the assumed 5 mm terminal overhang.')
        b.p('esp32_x','custom_pcb_x','Actual clone remains an unverified mechanical placeholder.')
        b.p('esp32_y','custom_pcb_y+13 mm','PROVISIONAL relative placement on the custom board, not verified headers.')
        b.p('esp32_z','custom_pcb_z+custom_pcb_height+2 mm','ASSUMED board-to-board mounting clearance.')
        ref=b.component('Wiring_And_ScrewAccess_PROVISIONAL')
        sk=ref.sketches.itemByName('ASSUMED_PCB_Populated_Terminal_Keepout_Sketch')
        for i,e in enumerate(['custom_pcb_length+2*pcb_terminal_overhang','custom_pcb_width+2*pcb_terminal_overhang','custom_pcb_x-pcb_terminal_overhang','custom_pcb_y-pcb_terminal_overhang']):sk.sketchDimensions.item(i).parameter.expression=e
        sk=ref.sketches.itemByName('Service_Wiring_Trunk_Sketch');sk.sketchDimensions.item(1).parameter.expression='11 mm';sk.sketchDimensions.item(3).parameter.expression='123 mm'
        sk=ref.sketches.itemByName('PROVISIONAL_Programming_Plug_Path_Sketch');sk.sketchDimensions.item(3).parameter.expression='esp32_y+7 mm'
        # JP2/JP1 positions and the 48.26 mm pad span are extracted from the manufacturer PCB file.
        # The housing width and 12 mm downward height remain assumptions until the actual headers are known.
        for label,x in [('Left','display_pcb_x+0.04 mm'),('Right','display_pcb_x+90.972 mm')]:
            f=b.box(ref,'CAD2050_'+label+'_Header_Service_ASSUMED_H12',x,'display_pcb_y+7.62 mm','display_pcb_z-12 mm','5 mm','50.8 mm','12 mm');f.bodies.item(0).name=f.name
        for name,x,y,z,l,w,h in [('ASSUMED_Display_to_Lid_Loop_Corridor','display_pcb_x','display_pcb_y+58.42 mm','display_pcb_z-12 mm','110 mm','21.58 mm','8 mm'),('ASSUMED_Lid_Harness_Return_Corridor','95 mm','100 mm','display_pcb_z-12 mm','35 mm','30 mm','8 mm'),('ASSUMED_Base_to_Lid_Harness_Riser','95 mm','124 mm','13 mm','35 mm','6 mm','66 mm')]:
            f=b.box(ref,name,x,y,z,l,w,h);f.bodies.item(0).name=f.name
    elif index==80:
        # Reserve a switch position along the USB insertion centerline, beyond the source board.
        # The unknown plunger/lever and required connecting linkage are deliberately not fabricated.
        b.p('switch_x','65 mm','PROVISIONAL position beyond the FeatherWing; actuation linkage remains unverified.')
        b.p('switch_y','host_y+11.43 mm-switch_width/2','Assumed body centered on the source USB insertion axis in plan; actuator position is not verified.')
        sk=base.sketches.itemByName('PROVISIONAL_InsertionSwitch_Bracket_Sketch')
        sk.sketchDimensions.item(2).parameter.expression='switch_x-6 mm';sk.sketchDimensions.item(3).parameter.expression='switch_y-2 mm'
        for name,x in [('PROVISIONAL_Switch_Adjustment_Slot_12 mm','switch_x-4 mm'),('PROVISIONAL_Switch_Adjustment_Slot_30 mm','switch_x+14 mm')]:
            sk=base.sketches.itemByName(name+'_Sketch');sk.sketchDimensions.item(2).parameter.expression=x;sk.sketchDimensions.item(3).parameter.expression='switch_y+2 mm'
        ref=b.component('Wiring_And_ScrewAccess_PROVISIONAL');sk=ref.sketches.itemByName('PROVISIONAL_Switch_Actuation_Travel_Sketch')
        sk.sketchDimensions.item(2).parameter.expression='switch_x-4 mm';sk.sketchDimensions.item(3).parameter.expression='switch_y+switch_width/2-1.5 mm'
        ref.constructionPlanes.itemByName('PROVISIONAL_Switch_Actuation_Travel_Plane').definition.offset.expression='switch_z+2 mm'
    else:raise RuntimeError('Unknown batch '+str(index))
    b.stage(start,'Enclosure stage '+str(index)+' - Native provisional assembly features')
    d.attributes.add('ZeroTrustUSB_enclosure',str(index),'complete')
    b.doc.save('ZeroTrustUSB enclosure assembly checkpoint - stage '+str(index))
    print(json.dumps({'completed':index,'base_bodies':base.bRepBodies.count,'lid_bodies':lid.bRepBodies.count,'saved':True}))
