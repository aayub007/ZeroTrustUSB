"""Prepared PCB headroom revision. Apply only after the user's size decision."""
from revise_click import *

def apply_approved_85mm():
 activate();b=B();d=b.d
 if d.attributes.itemByName('PCBHeadroom','applied'):raise RuntimeError('Headroom revision already applied')
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
 b.report('before-headroom-user-lid-pose.json',list(lid.transform2.asArray()))
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(FOLDER+'/Before_Approved_PCB_Headroom.f3d')):raise RuntimeError('Headroom backup failed')
 b.p('pcb_overhead_clearance','25 mm','User-approved protected height above the bare PCB for components, pin headers and wiring; actual populated heights must stay within it.')
 b.p('pcb_keepout_top_z','floor_thickness+pcb_underside_clearance+pcb_thickness+pcb_overhead_clearance','Top of protected PCB airspace; no physical reference solid is added.')
 changes=[('closed_height','pcb_keepout_top_z+47.4 mm'),('click_z','pcb_keepout_top_z+click_fit+click_rail_wall+1.6 mm'),('ina_board_bottom_z','pcb_keepout_top_z+0.9 mm'),('host_origin_z','pcb_keepout_top_z+5.4 mm'),('entry_usb_origin_z','pcb_keepout_top_z+entry_usb_cradle_floor+1.4 mm'),('switch_z','pcb_keepout_top_z+switch_post_height+switch_carrier_thickness+1.4 mm'),('rear_pc_usb_z','pcb_keepout_top_z+24.4 mm'),('rear_esp_usb_z','pcb_keepout_top_z+24.4 mm'),('rear_power_z','pcb_keepout_top_z+7.4 mm')]
 for n,e in changes:b.p(n,e,'Raised only to preserve the requested PCB component/header/wiring airspace. Existing footprint and PCB mounting height retained.')
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if b.component('Enclosure_Base').bRepBodies.count!=1:raise RuntimeError('Base lost single-body status')
 d.attributes.add('PCBHeadroom','applied','User approved 85mm case height and 25mm PCB airspace; 150x120mm footprint retained. Only overhanging modules/mounts and their cable openings raised. No extra physical components.')
 b.report('headroom-applied.json',{'outside_mm':[150,120,b.ev('closed_height')*10],'pcb_reference_mm':[130,80,1.6],'protected_height_mm':25,'protected_top_z_mm':b.ev('pcb_keepout_top_z')*10,'values_mm':{n:b.ev(n)*10 for n,e in changes}})
 print('25mm protected PCB airspace parameters applied; exact clearance audit and user lid-pose restoration pending')
