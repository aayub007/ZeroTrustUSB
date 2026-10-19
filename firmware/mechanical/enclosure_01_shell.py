# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
import sys
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
from enclosure_common import *

def run(_context: str):
    b=Builder();d=b.d;start=d.timeline.count
    base=b.component('Enclosure_Base_GEOMETRY_PENDING');lid=b.component('Removable_Lid_GEOMETRY_PENDING')
    if base.bRepBodies.count or lid.bRepBodies.count:raise RuntimeError('Shell already exists; do not duplicate.')
    base.name='Enclosure_Base_PROVISIONAL';lid.name='Removable_Lid_PROVISIONAL'
    for n,e in [('case_length','250 mm'),('case_width','210 mm'),('case_height','85 mm'),('wall_thickness','3 mm'),('floor_thickness','3 mm'),('lid_thickness','3 mm'),('lid_clearance','0.3 mm'),('lip_depth','4 mm'),('lip_thickness','2 mm'),('lid_view_offset','0 mm'),('pcb_view_offset','0 mm'),('module_view_offset','0 mm'),('boss_diameter','10 mm'),('lid_screw_clearance','3.4 mm'),('lid_screw_pilot','2.5 mm'),('lid_screw_engagement','10 mm'),('corner_offset','7 mm'),('edge_fillet','2 mm')]:b.p(n,e)
    # Retain the existing components; edit their existing parametric placements.
    edits={'custom_pcb_x':'15 mm','custom_pcb_y':'15 mm','custom_pcb_z':'10 mm + pcb_view_offset','esp32_x':'15 mm','esp32_y':'30 mm','esp32_z':'13.6 mm + pcb_view_offset','speaker_x':'115 mm','speaker_y':'135 mm','speaker_z':'8 mm + module_view_offset','host_x':'3.41374 mm','host_y':'138 mm','host_z':'10 mm + module_view_offset','ts3_x':'3 mm','ts3_y':'182 mm','ts3_length':'22.86 mm','ts3_width':'20.32 mm','ts3_z':'10 mm + module_view_offset','amp_x':'170 mm','amp_y':'165 mm','amp_z':'10 mm + module_view_offset','mux_x':'case_length - 43.4 mm','mux_y':'case_width - wall_thickness - 13.695 mm','mux_z':'10 mm + module_view_offset','limiter_x':'217.39699 mm','limiter_y':'15.81 mm','limiter_z':'18.1102 mm + module_view_offset','ina_x':'200 mm','ina_y':'150 mm','ina_z':'10 mm + module_view_offset','veml_x':'185 mm','veml_y':'120 mm','veml_z':'10 mm + module_view_offset','switch_x':'16 mm','switch_y':'164 mm','switch_z':'12 mm + module_view_offset','usbpanel_x':'65 mm','usbpanel_y':'182 mm','usbpanel_z':'10 mm + module_view_offset','display_pcb_z':'case_height - 5.4 mm + lid_view_offset','display_glass_z':'case_height - 3.8 mm + lid_view_offset','rfid_x':'182 mm','rfid_y':'75 mm','rfid_z':'case_height - lid_thickness - rfid_height - 1 mm + lid_view_offset','ring_x':'125 mm','ring_y':'25 mm','ring_z':'case_height - lid_thickness - ring_height - 1 mm + lid_view_offset'}
    for n,e in edits.items():b.p(n,e,'PROVISIONAL arrangement; shape accuracy still follows component source record.')
    # Rotate the source-based TS3 mounting reference pattern with its simplified envelope.
    for i,(x,y) in enumerate([(20.32,2.54),(20.32,17.78),(2.54,2.54),(2.54,17.78)],1):
        b.p('ts3_mounts_'+str(i)+'_x','ts3_x + '+str(x)+' mm','Source hole pattern rotated 90 degrees; not a manufacturer STEP.')
        b.p('ts3_mounts_'+str(i)+'_y','ts3_y + '+str(y)+' mm','Source hole pattern rotated 90 degrees.')
    b.box(base,'Floor_PrintBed','0 mm','0 mm','0 mm','case_length','case_width','floor_thickness')
    s=b.sketch(base,'Perimeter_Walls','floor_thickness');b.rect(s,'0 mm','0 mm','case_length','case_width');b.rect(s,'wall_thickness','wall_thickness','case_length-2*wall_thickness','case_width-2*wall_thickness')
    b.extrude(base,'Perimeter_Walls',s,'case_height-lid_thickness-floor_thickness',JOIN,2)
    b.box(lid,'Lid_Plate','0 mm','0 mm','case_height-lid_thickness+lid_view_offset','case_length','case_width','lid_thickness')
    s=b.sketch(lid,'Locating_Lip','case_height-lid_thickness-lip_depth+lid_view_offset')
    b.rect(s,'wall_thickness+lid_clearance','wall_thickness+lid_clearance','case_length-2*(wall_thickness+lid_clearance)','case_width-2*(wall_thickness+lid_clearance)')
    b.rect(s,'wall_thickness+lid_clearance+lip_thickness','wall_thickness+lid_clearance+lip_thickness','case_length-2*(wall_thickness+lid_clearance+lip_thickness)','case_width-2*(wall_thickness+lid_clearance+lip_thickness)')
    b.extrude(lid,'Locating_Lip',s,'lip_depth',JOIN,2)
    for i,(x,y) in enumerate([('0 mm','0 mm'),('case_length-14 mm','0 mm'),('0 mm','case_width-14 mm'),('case_length-14 mm','case_width-14 mm')],1):b.box(lid,'Lip_Corner_Boss_Relief_'+str(i),x,y,'case_height-lid_thickness-lip_depth+lid_view_offset','14 mm','14 mm','lip_depth',CUT)
    for i,(x,y) in enumerate([('corner_offset','corner_offset'),('case_length-corner_offset','corner_offset'),('corner_offset','case_width-corner_offset'),('case_length-corner_offset','case_width-corner_offset')],1):
        b.disk(base,'Lid_Boss_'+str(i),x,y,'floor_thickness','boss_diameter','case_height-lid_thickness-floor_thickness',JOIN)
        b.disk(base,'Lid_Boss_Pilot_'+str(i),x,y,'case_height-lid_thickness-lid_screw_engagement','lid_screw_pilot','lid_screw_engagement',CUT)
        b.disk(lid,'Lid_Fastener_Through_'+str(i),x,y,'case_height-lid_thickness+lid_view_offset','lid_screw_clearance','lid_thickness',CUT)
        b.disk(lid,'Lid_Fastener_Recess_'+str(i),x,y,'case_height-2 mm+lid_view_offset','6.4 mm','2 mm',CUT)
    # Source-matched fillets on the four outside vertical edges only.
    for c,label in [(base,'Base'),(lid,'Lid')]:
        es=adsk.core.ObjectCollection.create()
        for e in c.bRepBodies.item(0).edges:
            box=e.boundingBox;dx=box.maxPoint.x-box.minPoint.x;dy=box.maxPoint.y-box.minPoint.y;dz=box.maxPoint.z-box.minPoint.z
            if dx<1e-6 and dy<1e-6 and dz>0.2 and (abs(box.minPoint.x)<1e-6 or abs(box.minPoint.x-b.ev('case_length'))<1e-6) and (abs(box.minPoint.y)<1e-6 or abs(box.minPoint.y-b.ev('case_width'))<1e-6):es.add(e)
        if es.count:
            fi=c.features.filletFeatures.createInput();fi.edgeSetInputs.addConstantRadiusEdgeSet(es,b.v('edge_fillet'),False)
            c.features.filletFeatures.add(fi).name=label+'_Outer_Corner_Fillets'
    b.stage(start,'01 - Enclosure shell, locating lip and lid fasteners')
    print(json.dumps({'shell_bodies':[base.bRepBodies.count,lid.bRepBodies.count],'size_mm':[250,210,85],'timeline':d.timeline.count}))
