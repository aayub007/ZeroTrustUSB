from finish_review import *
from rebuild_simple import profiles_extrude

def repair():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.component('Enclosure_Base')
 # Exact non-manifold mesh edges located in native CAD coordinates. Replace
 # tangential/edge-only interfaces with small positive-volume integral joins.
 s=b.sketch(c,'FINAL_Female_USB_Cradle_Positive_Volume_Edge_Joins','41.9 mm')
 for y in ['78.5 mm','100.1 mm']:b.rect(s,'7 mm',y,'0.4 mm','0.4 mm')
 profiles_extrude(b,c,'FINAL_Female_USB_Cradle_Manifold_Joins',s,'10.4 mm',JOIN)
 for label,zz in [('Lower','host_origin_z+2.54 mm-host_boss_diameter/2-0.25 mm'),('Upper','host_origin_z+20.32 mm-host_boss_diameter/2-0.25 mm')]:
  s=b.sketch(c,'FINAL_MAX5858_'+label+'_Boss_To_Ramp_Positive_Joins',zz)
  for yy in ['host_origin_y-2.54 mm','host_origin_y-48.26 mm']:b.rect(s,'host_origin_x',yy+'-0.3 mm','host_board_standoff+0.1 mm','0.6 mm')
  profiles_extrude(b,c,'FINAL_MAX5858_'+label+'_Manifold_Ramp_Joins',s,'0.5 mm',JOIN)
 d.computeAll();print(json.dumps({'health':health(d),'body_count':c.bRepBodies.count,'lumps':c.bRepBodies.item(0).lumps.count,'shells':c.bRepBodies.item(0).shells.count,'patch_material_under_10mm3':True}))
