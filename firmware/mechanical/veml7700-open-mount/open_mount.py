"""Four open lid bosses, VEML7700 component face down; no optical enclosure."""
import os,sys,json,math
HERE=os.path.dirname(__file__)
sys.path.insert(0,os.path.dirname(HERE)+'/veml7700-5pin-access')
from revise_header import B as ParentB,adsk,health,lidpart,MODEL,HEADER,SOCKET
class B(ParentB):
 def report(self,n,v):
  with open(HERE+'/'+n,'w',encoding='utf8') as f:json.dump(v,f,indent=2)

def simplify():
 b=B();d=b.d;d.timeline.moveToEnd()
 if d.attributes.itemByName('VEMLOpenMount','complete'):raise RuntimeError('Revision already applied')
 prefixes=('VEML7700_Integral_Optical_Chamber_','VEML7700_Seam_Channel_','VEML7700_Integral_Rear_Seam_Occluder','VEML7700_Integral_Occluder_45deg_Print_Ramp','VEML7700_Left_QT_Cable_Access_Slot','VEML7700_Right_QT_Cable_Access_Slot')
 fs=[f for c in [b.component('Enclosure_Base'),b.component('Removable_Lid')] for f in c.features if f.name.startswith(prefixes)]
 retired=[]
 for f in sorted(fs,key=lambda f:f.timelineObject.index,reverse=True):
  if not f.isSuppressed:f.isSuppressed=True
  retired.append(f.name)
 # Old mask references are retained hidden in the history for rollback only.
 # None forms part of the live mount or print exports.
 masks=[]
 for o in b.root.occurrences:
  n=o.component.name
  if n.startswith('HARDWARE_VEML7700') and (any(s in n for s in ['OPAQUE','QT_WIRE_SEAL']) or '_SEAL_' in n):
   o.isLightBulbOn=False;masks.append(n)
 # Native two-feature half turn around the PCB centre. Hole positions are
 # symmetric, so the four existing source-aligned posts remain correct.
 c=b.component(MODEL);bodies=adsk.core.ObjectCollection.create()
 for q in c.bRepBodies:bodies.add(q)
 inp=c.features.moveFeatures.createInput2(bodies)
 rotation=adsk.core.Matrix3D.create();rotation.setToRotation(math.pi,adsk.core.Vector3D.create(0,1,0),adsk.core.Point3D.create(0,0,0))
 if not inp.defineAsFreeMove(rotation):raise RuntimeError('Rotate definition failed')
 c.features.moveFeatures.add(inp).name='VEML7700_Component_Face_Down_180deg_About_Y'
 bodies=adsk.core.ObjectCollection.create()
 for q in c.bRepBodies:bodies.add(q)
 inp=c.features.moveFeatures.createInput2(bodies)
 if not inp.defineAsTranslateXYZ(b.v('2*veml_x+veml_length'),b.v('0 mm'),b.v('2*veml_back_z+veml_thickness'),False):raise RuntimeError('Position definition failed')
 c.features.moveFeatures.add(inp).name='VEML7700_Face_Down_Editable_Centre_Preserved'
 d.timeline.moveToEnd();d.computeAll()
 if health(d):raise RuntimeError(str(health(d)))
 d.attributes.add('VEMLOpenMount','complete','Four open integral lid posts only. Component/sensor face down; five-pin header down. Optical enclosure, seam channel and occluder suppressed; masks hidden. User handles light effects. Firmware/electronics unchanged.')
 for group,name in [('VEML7700Lid','mount'),('VEML5pin','complete')]:
  a=d.attributes.itemByName(group,name)
  if a:a.value='Superseded by VEMLOpenMount: open four-post, component face down, header exposed. No hood, backing or optical sealing required by this mechanical revision.'
 b.report('open-mount-design.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'source_board_mm':[25.4,17.78,1.57],'sensor_component_face':'Down into enclosure','header':'Down, exposed; nominal removable 1x5 plug','mounts':'Four integral lid bosses, D4 outer, D1.6 blind pilot; nominal M2x6 screws with4.43mm engagement','mount_axes_mm':[[47.04,93.54],[67.36,93.54],[47.04,106.24],[67.36,106.24]],'PCB_bottom_top_mm':[63.93,65.5],'post_length_mm':9.5,'suppressed_optical_features':retired,'hidden_retired_masks':masks,'optical_isolation_requested':False,'firmware_electronics_untouched':True,'health':health(d)})
 print(json.dumps({'open_four_post_mount':True,'component_face_down':True,'retired_printed_features':len(retired),'hidden_masks':len(masks),'health':health(d)}))
