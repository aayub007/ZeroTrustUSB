"""Hole-free Click cradle with an open header-connection window."""
import os,sys,json
FOLDER=os.path.dirname(__file__)
sys.path.insert(0,os.path.join(os.path.dirname(FOLDER),'current-limit-4999'))
from build_integral import B as PriorB,activate,adsk,appearance,mate,MODEL,NEW,JOIN,CUT,check_health

class B(PriorB):
 def report(self,n,v):
  with open(os.path.join(FOLDER,n),'w') as f:json.dump(v,f,indent=2)

def build():
 activate();b=B();d=b.d;base=b.component('Enclosure_Base')
 if d.attributes.itemByName('PinAccessRevision','click'):raise RuntimeError('Already revised')
 # Suppress cuts before their old bosses. Keep editable history and source PCB.
 old=list(reversed([f for f in base.features if f.name.startswith('Click_')]))
 for f in old:f.isSuppressed=True
 for o in b.root.occurrences:
  if o.component.name.startswith('HARDWARE_Click_'):o.isLightBulbOn=False
 b.p('click_x','28.5 mm','Open pin access: 15.39mm from the manufacturer pin tips to the 3mm inner wall. Header plugs/wire bend envelope remains provisional.')
 for n,e in [('click_tie_width','2.5 mm'),('click_tie_thickness','0.8 mm'),('click_tie_front_y','click_y-1.2 mm'),('click_pin_service_depth','15 mm')]:b.p(n,e,'Nominal removable nylon cable-tie or pin-service allowance; not a measured purchased part.')
 start=d.timeline.count
 for label,z in [('Lower','click_z-click_fit-click_rail_wall'),('Upper','click_z+click_board_width+click_fit')]:
  b.box(base,'OpenClick_'+label+'_Rear_Edge_Ledge','wall_thickness-0.5 mm','click_y+30 mm',z,'click_x-wall_thickness+2 mm','click_rail_length','click_rail_wall',JOIN)
  lipz=z if label=='Lower' else 'click_z+click_board_width-1.5 mm'
  b.box(base,'OpenClick_'+label+'_Outer_Edge_Lip','click_x+click_fit','click_y+30 mm',lipz,'click_rail_wall','click_rail_length','click_rail_wall+1.5 mm+click_fit',JOIN)
  backz='click_z' if label=='Lower' else 'click_z+click_board_width-1.5 mm'
  b.box(base,'OpenClick_'+label+'_Back_Edge_Guide','wall_thickness-0.5 mm','click_y+30 mm',backz,'click_x-click_source_board_thickness-click_fit-wall_thickness+0.5 mm','click_rail_length','1.5 mm',JOIN)
  b.box(base,'OpenClick_'+label+'_Integral_Tie_Anchor','wall_thickness-0.5 mm','click_y-2.7 mm',z,'click_x-wall_thickness+2 mm','4.9 mm','click_rail_wall',JOIN)
  b.box(base,'OpenClick_'+label+'_Tie_Back_Slot','click_x-4.7 mm','click_y-1.5 mm',z+'-0.1 mm','2.3 mm','3.1 mm','click_rail_wall+0.2 mm',CUT)
  b.box(base,'OpenClick_'+label+'_Tie_Front_Notch','click_x-0.7 mm','click_y-1.5 mm',z+'-0.1 mm','3 mm','3.1 mm','click_rail_wall+0.2 mm',CUT)
 # Contact only the empty leading margin, not either header row or ICs.
 b.box(base,'OpenClick_Front_Margin_Back_Bearing','wall_thickness-0.5 mm','click_y+1.4 mm','click_z+10 mm','click_x-click_source_board_thickness-wall_thickness+0.5 mm','0.8 mm','8 mm',JOIN)
 b.box(base,'OpenClick_Rear_Edge_Stop','wall_thickness-0.5 mm','click_y+click_board_length+click_fit','click_z+10 mm','click_x-wall_thickness+0.5 mm','1.5 mm','5 mm',JOIN)
 # Nominal tie visual. A real flexible nylon tie, cut for removal, is hardware.
 c=b.newcomponent('HARDWARE_Click_Nylon_CableTie_2p5mm_NOMINAL_NOT_FOR_PRINT')
 tie_sign=1 if c.xZConstructionPlane.geometry.normal.y>0 else -1
 s=b.sketch(c,'Nominal_Tie_Loop',str(tie_sign)+'*(click_y-1.2 mm)',c.xZConstructionPlane)
 # XZ plane native sketch axes verified by projection.
 def rect_world(x,z,l,h):
  p=s.modelToSketchSpace(adsk.core.Point3D.create(b.ev(x),b.ev('click_y-1.2 mm'),b.ev(z)))
  q=s.modelToSketchSpace(adsk.core.Point3D.create(b.ev(x+'+'+l),b.ev('click_y-1.2 mm'),b.ev(z+'+'+h)))
  b.rect(s,str(min(p.x,q.x)*10)+' mm',str(min(p.y,q.y)*10)+' mm',l,h)
 rect_world('click_x-3.9 mm','click_z-click_fit-click_rail_wall-1 mm','4.7 mm','click_board_width+2*click_fit+2*click_rail_wall+2 mm')
 rect_world('click_x-3.1 mm','click_z-click_fit-click_rail_wall-0.2 mm','3.1 mm','click_board_width+2*click_fit+2*click_rail_wall+0.4 mm')
 b.extrude(c,'Nominal_Flexible_Nylon_Loop',s,str(tie_sign)+'*click_tie_width',NEW,2)
 for q in c.bRepBodies:q.appearance=appearance(b,'Plastic - Matte (White)')
 mate(b,c,['0 mm','0 mm','0 mm'],'OpenClick_Nominal_Nylon_Tie')
 if base.bRepBodies.count!=1:raise RuntimeError('Base must remain one printed body')
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 b.stage(start,'Open_Pin_Access_Click_Edge_Cradle_No_Component_Holes')
 d.attributes.add('PinAccessRevision','click','Open header window; 15.39mm pin-tip to wall gap; integral edge cradle, blank-margin bearing and removable nylon cable tie. No holes or screws in PCB.')
 print('Open Click cradle built; actual plug and cable dimensions unverified')
