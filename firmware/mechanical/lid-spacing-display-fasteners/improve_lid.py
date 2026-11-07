"""Practical lid spacing and explicit removable display fasteners."""
import sys,os,json,math
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\neopixel-1643')
from add_ring import B as PriorB,activate,adsk,check_health,origin_disk,mate_lid,NEW,JOIN,CUT,RING,RETAINER
from add_display import mounts,PCB,LCD,PARENT
FOLDER=os.path.dirname(__file__)
class B(PriorB):
 def report(self,n,v):
  with open(os.path.join(FOLDER,n),'w') as f:json.dump(v,f,indent=2)
def build():
 activate();b=B();d=b.d
 if d.attributes.itemByName('LidServiceSpacing','built'):raise RuntimeError('Already built')
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
 b.report('before-state.json',{'document':b.doc.name,'lid_pose':lid.transform2.asArray(),'display_y':d.userParameters.itemByName('display_board_origin_y').expression,'ring_y':d.userParameters.itemByName('ring_y').expression,'old_retainer_edge_gap_mm':.38})
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(os.path.join(FOLDER,'Before_Practical_Lid_Spacing_BACKUP.f3d'))):raise RuntimeError('Backup failed')
 if not b.doc.save('Checkpoint before increasing display/ring service spacing and adding four display screws'):raise RuntimeError('Checkpoint failed')
 for n,e in [('lid_minimum_service_gap','4 mm'),('display_screw_diameter','2.5 mm'),('display_screw_head_diameter','5 mm'),('display_screw_head_height','1.6 mm'),('display_service_driver_diameter','4 mm'),('display_service_driver_length','20 mm'),('display_header_assumed_depth','8 mm'),('display_header_assumed_halfwidth','1.5 mm'),('display_header_assumed_wire_space','5 mm')]:b.p(n,e,'Nominal mechanical service/fastener design choice. M2.5 x 6 screw, source PCB D3 holes and existing D2.1 pilots. Header profile/depth/wire space ASSUMED; verify actual connector and hardware.')
 d.userParameters.itemByName('display_board_origin_y').expression='12 mm'
 d.userParameters.itemByName('ring_y').expression='outside_width-27.8 mm'
 d.computeAll()
 for i,(x,y) in enumerate(mounts(),1):
  c=b.newcomponent('Display2050_M2p5x6_Screw_'+str(i)+'_NOMINAL_NO_THREADS')
  origin_disk(b,c,'M2p5_Nominal_Shank','0 mm','display_screw_diameter','display_screw_length')
  origin_disk(b,c,'M2p5_Nominal_Pan_Head','-display_screw_head_height','display_screw_head_diameter','display_screw_head_height',JOIN)
  b.box(c,'Illustrative_Slotted_Drive','-1.5 mm','-0.3 mm','-display_screw_head_height','3 mm','0.6 mm','0.6 mm',CUT)
  mate_lid(b,c,'Display2050_Removable_Fastener_'+str(i),x,y,'display_board_origin_z')
 d.computeAll()
 if check_health(d):raise RuntimeError(str(check_health(d)))
 if max(abs(x-y) for x,y in zip(json.load(open(os.path.join(FOLDER,'before-state.json')))['lid_pose'],lid.transform2.asArray()))>1e-6:raise RuntimeError('Lid presentation changed')
 d.attributes.add('LidServiceSpacing','built','Diagonal ring/display layout, target >=4 mm service gap, four explicit M2.5x6 display screws, headers reserved provisionally.')
 print('Diagonal layout and four display screws built; case dimensions and electrical design unchanged.')
