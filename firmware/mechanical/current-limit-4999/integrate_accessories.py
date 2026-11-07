"""Replace printed removable straps with hardware or an integral clip."""
from build_integral import *

def lid_attach(b,c,name):
 o=next(o for o in b.root.occurrences if o.component==c)
 lid=b.component('Removable_Lid');lo=next(o for o in b.root.occurrences if o.component==lid)
 ji=lid.jointOrigins.createInput(adsk.fusion.JointGeometry.createByPoint(lid.originConstructionPoint));jo=lid.jointOrigins.add(ji);jo.name=name+'_Lid_Origin';jo.isLightBulbOn=False
 src=adsk.fusion.JointGeometry.createByPoint(c.originConstructionPoint.createForAssemblyContext(o))
 inp=b.root.joints.createInput(src,jo.createForAssemblyContext(lo));inp.setAsRigidJointMotion();inp.isFlipped=False;b.root.joints.add(inp).name=name+'_Lid_Rigid_Mate'

def washer(b,name,x,y,z,od,inner,thickness,lid=False):
 c=b.newcomponent(name);b.disk(c,'Nominal_Metal_Large_Washer',x,y,z,od,thickness,NEW,inner)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (White)' if lid else 'Steel - Satin')
 if lid:lid_attach(b,c,name)
 else:mate(b,c,['0 mm','0 mm','0 mm'],name)

def integrate():
 activate();b=B();d=b.d;start=d.timeline.count;base=b.component('Enclosure_Base')
 if d.attributes.itemByName('Integral4999','accessories'):raise RuntimeError('Accessories already integrated')
 for f in base.features:
  if f.name in ['M3_Outside_Access_Wall_Clearance','5871_Two_Rear_Wall_Clearance_Holes']:f.isSuppressed=True
 # At the former entry strap's two screw locations, washers clamp the flat housing.
 # Thickness parameter already drives its original screw bearing height.
 b.p('entry_usb_strap_thickness','1 mm','Now nominal metal washer thickness; former printed strap is hidden, not exported.')
 b.p('entry_usb_strap_screw_length','8 mm','M2.5x8 preserves 7mm nominal engagement with 1mm washer.')
 for i,y in enumerate(['entry_usb_origin_y-3.15 mm','entry_usb_origin_y+female_usb_width+3.15 mm'],1):
  washer(b,'HARDWARE_EntryUSB_M2p5_Large_Washer_'+str(i)+'_10mmOD_NOMINAL','entry_usb_origin_x+26.5 mm',y,'entry_usb_origin_z+female_usb_height','10 mm','2.7 mm','entry_usb_strap_thickness')
 # Three washers reach the back of the ring. The ring remains removable.
 b.p('ring_retainer_thickness','1 mm','Nominal metal large-washer thickness, replacing the separate printed ring retainer.')
 b.p('ring_mount_radius','21.5 mm','Boss centres outside PCB, revised for insulating washers and rim clearance.')
 b.p('ring_screw_length','4 mm','M2x4 preserves 3mm engagement with 1mm insulating washer.')
 for i,(x,y) in enumerate([('ring_x+ring_mount_radius','ring_y'),('ring_x','ring_y+ring_mount_radius'),('ring_x','ring_y-ring_mount_radius')],1):
  washer(b,'HARDWARE_RGB1643_M2_INSULATING_Large_Washer_'+str(i)+'_9mmOD_NOMINAL',x,y,'ring_pcb_back_z-ring_retainer_thickness','9 mm','2.2 mm','ring_retainer_thickness',True)
 for i,(x,y) in enumerate([('ring_x+ring_mount_radius','ring_y'),('ring_x','ring_y+ring_mount_radius')],1):
  b.disk(base,'RGB_Insulating_Washer_Lift_Clearance_Pocket_'+str(i),x,y,'ring_pcb_back_z-ring_retainer_thickness-0.3 mm','9.6 mm','closed_height-lid_thickness-(ring_pcb_back_z-ring_retainer_thickness)+0.4 mm',CUT)
 # Single flexible back clip, rooted on the floor outside the main PCB outline.
 # The lip contacts the rear frame edge, not the sound-emitting face.
 for n,e in [('speaker_clip_x','speaker_x+5 mm'),('speaker_clip_width','5 mm'),('speaker_clip_thickness','1.2 mm'),('speaker_clip_top_gap','0.3 mm')]:b.p(n,e,'PROVISIONAL integral FDM cantilever. Material, speaker frame and flex fit unverified; test before final print.')
 b.box(base,'Speaker_Integral_Floor_Rooted_Flex_Arm','speaker_clip_x','speaker_y-speaker_clip_thickness-0.3 mm','floor_thickness','speaker_clip_width','speaker_clip_thickness','speaker_z+speaker_height+speaker_clip_top_gap+1.2 mm-floor_thickness',JOIN)
 b.box(base,'Speaker_Integral_Frame_Retaining_Lip','speaker_clip_x','speaker_y-speaker_clip_thickness-0.3 mm','speaker_z+speaker_height+speaker_clip_top_gap','speaker_clip_width','speaker_clip_thickness+1.5 mm','1.2 mm',JOIN)
 for o in b.root.occurrences:
  n=o.component.name
  if n in ['Entry_USB_Removable_Top_Strap_PROVISIONAL_FIT','NeoPixel1643_Removable_ThreeScrew_Retainer','Speaker_Removable_Retainer_PROVISIONAL'] or n.startswith('MiniSpeaker_Retainer_M2x6_Screw_'):o.isLightBulbOn=False
  if n.startswith(('5871_RearWall_M3x10_Screw','Entry_USB_Wall_M3x10_Screw')):o.isLightBulbOn=False
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if base.bRepBodies.count!=1:raise RuntimeError('Base lost single-body status')
 b.stage(start,'Integral_Mounts_Replace_Separate_Printed_Retainers')
 d.attributes.add('Integral4999','accessories','USB carriers joined into base with native Combine features. Entry and ring printed straps replaced by nominal large metal washers. Speaker uses integral floor-rooted clip, FDM flex/fit unverified.')
 print('Integral mount conversion built; closed fit and removal validation pending')
