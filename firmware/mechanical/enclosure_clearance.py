# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"""Exact transient-solid checks of reserved packaging and wiring volumes."""
import sys,importlib,json,os
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
import enclosure_common
importlib.reload(enclosure_common)
from enclosure_common import *

def overlaps(a,b):
 return all(getattr(a.maxPoint,k)>getattr(b.minPoint,k)+1e-7 and getattr(b.maxPoint,k)>getattr(a.minPoint,k)+1e-7 for k in ['x','y','z'])

def worldcopy(body,mgr):
 q=mgr.copy(body.nativeObject or body)
 if body.assemblyContext:mgr.transform(q,body.assemblyContext.transform2)
 expected=body.boundingBox;actual=q.boundingBox
 delta=max(abs(getattr(getattr(expected,end),axis)-getattr(getattr(actual,end),axis)) for end in ['minPoint','maxPoint'] for axis in ['x','y','z'])
 if delta>0.002:raise RuntimeError('World-copy bounds differ from source proxy: '+body.name+' delta cm '+str(delta))
 return q

def run_checks():
 b=Builder();mgr=adsk.fusion.TemporaryBRepManager.get()
 ref=next(o for o in b.root.allOccurrences if o.component.name=='Wiring_And_ScrewAccess_PROVISIONAL')
 targets=[body for o in b.root.allOccurrences if o.component.bRepBodies.count and not any(k in o.fullPathName for k in ['Wiring_And_ScrewAccess','Hidden_References','EnclosureEnvelope']) for body in o.bRepBodies]
 names=['ASSUMED_PCB_Populated_Terminal_Keepout','Service_Wiring_Trunk','CAD2050_Left_Header_Service_ASSUMED_H12','CAD2050_Right_Header_Service_ASSUMED_H12','ASSUMED_Display_to_Lid_Loop_Corridor','ASSUMED_Lid_Harness_Return_Corridor','ASSUMED_Base_to_Lid_Harness_Riser','PROVISIONAL_Device_Plug_And_Insert_Travel','PROVISIONAL_Computer_Plug_Access','PROVISIONAL_Power_Plug_Bend_Envelope']
 rows=[]
 for name in names:
  body=next(q for q in ref.bRepBodies if q.name==name)
  hits=[]
  for target in targets:
   path=target.assemblyContext.fullPathName if target.assemblyContext else target.parentComponent.name
   if name.startswith('ASSUMED_PCB') and any(k in path for k in ['Custom_PCB','CustomPCB','ESP32','Hardware']):continue
   if not overlaps(body.boundingBox,target.boundingBox):continue
   intersection=worldcopy(body,mgr);other=worldcopy(target,mgr)
   if not mgr.booleanOperation(intersection,other,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Transient boolean failed')
   if intersection.faces.count and intersection.volume*1000>0.0001:hits.append({'component':path,'body':target.name,'volume_mm3':intersection.volume*1000})
  rows.append({'reserved_volume':name,'intersections':hits})
 b.report('reserved-space-validation.json',{'method':'Exact transient BRep intersection; bounding-box broad phase; source bodies not modified','checks':rows,'limitations':['PCB population is an assumed 25 mm height plus 5 mm plan overhang; actual components unknown.','Cable dimensions and populated headers remain assumptions; physical cable and tool fit require confirmation.']})
 print(json.dumps(rows))


def driver_and_lid_checks():
 b=Builder();mgr=adsk.fusion.TemporaryBRepManager.get()
 physical=[body for o in b.root.allOccurrences if o.component.bRepBodies.count and not any(k in o.fullPathName for k in ['Hidden_References','Wiring_And_ScrewAccess','EnclosureEnvelope']) for body in o.bRepBodies]
 def intersect(temp,other):
  if not overlaps(temp.boundingBox,other.boundingBox):return 0
  q=mgr.copy(temp);z=worldcopy(other,mgr)
  if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Transient intersection failed')
  return q.volume*1000 if q.faces.count else 0
 checks=[]
 for o in b.root.allOccurrences:
  if o.component.name!='Mounting_Hardware_ASSUMED':continue
  for body in o.bRepBodies:
   if 'Lid' in body.name:continue
   bb=body.boundingBox;x=(bb.minPoint.x+bb.maxPoint.x)/2;y=(bb.minPoint.y+bb.maxPoint.y)/2;z=bb.maxPoint.z
   shaft=mgr.createCylinderOrCone(adsk.core.Point3D.create(x,y,z+0.001),0.15,adsk.core.Point3D.create(x,y,8.3),0.15)
   hits=[]
   for q in physical:
    path=q.assemblyContext.fullPathName
    if any(k in path for k in ['Hardware','Removable_Lid','Display_Assembly','RFID_Assembly','RGB_Assembly']):continue
    v=intersect(shaft,q)
    if v>0.001:hits.append({'component':path,'body':q.name,'volume_mm3':v})
   checks.append({'fastener':body.name,'assumed_driver_shaft_diameter_mm':3,'reach_to_open_rim_mm':max(0,82-z*10),'intersections':hits})
 lid=[]
 moving=[q for q in physical if any(k in q.assemblyContext.fullPathName for k in ['Removable_Lid','Display_Assembly','RFID_Assembly','RGB_Assembly','Lid_Module_Hardware'])]
 stationary=[q for q in physical if q not in moving and 'Hardware' not in q.assemblyContext.fullPathName]
 for dz in [0.2,1,5,12]:
  hits=[];matrix=adsk.core.Matrix3D.create();matrix.translation=adsk.core.Vector3D.create(0,0,dz/10)
  for q in moving:
   temp=worldcopy(q,mgr);mgr.transform(temp,matrix)
   for target in stationary:
    v=intersect(temp,target)
    if v>0.001:hits.append({'moving':q.assemblyContext.fullPathName,'stationary':target.assemblyContext.fullPathName,'volume_mm3':v})
  lid.append({'lift_mm':dz,'intersections':hits})
 b.report('assembly-access-validation.json',{'assumed_driver_checks':checks,'vertical_lid_removal_checks':lid,'limitations':['Driver tested as a 3 mm shaft only; actual tip and handle, insertion sequence and switch actuation remain unverified.','Rigid geometric lid lifts do not simulate flexible wires; disconnectable harness loop is reserved separately.']})
 print(json.dumps({'driver_collisions':[r for r in checks if r['intersections']],'lid_lift_collisions':[r for r in lid if r['intersections']]}))
