"""Independent containing-envelope proof at each sampled service position."""
import os,sys,json
sys.path.insert(0,os.path.dirname(__file__))
from build_mount import B,activate,adsk,FOLDER,MODEL,HOLDER,KEEP

def verify():
 activate();b=B();mgr=adsk.fusion.TemporaryBRepManager.get()
 def islid(n):return n in ['Removable_Lid','Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP','Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified','NeoPixel1643_Removable_ThreeScrew_Retainer'] or n.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_'))
 def solids(o):
  out=[]
  for p in o.component.bRepBodies:
   q=mgr.copy(p);mgr.transform(q,o.transform2);out.append(q)
  for child in o.childOccurrences:out.extend(solids(child))
  return out
 moving=[];fixed=[]
 for o in b.root.occurrences:
  n=o.component.name
  if n in [MODEL,HOLDER] or n.startswith('5871_Board_M2'):moving.extend(solids(o));continue
  if n.startswith('5871_RearWall_M3') or n==KEEP or islid(n) or not o.isLightBulbOn:continue
  fixed.extend(solids(o))
 moving_boxes=[p.boundingBox for p in moving]
 low=[min(getattr(box.minPoint,k) for box in moving_boxes) for k in 'xyz'];high=[max(getattr(box.maxPoint,k) for box in moving_boxes) for k in 'xyz']
 fixed_bounds=[]
 for p in fixed:
  box=p.boundingBox;fixed_bounds.append((p,[getattr(box.minPoint,k) for k in 'xyz'],[getattr(box.maxPoint,k) for k in 'xyz']))
 hits=[]
 for mm in [1,2,4,8]:
  a=list(low);z=list(high);a[1]-=mm/10;z[1]-=mm/10
  ob=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(*[(v+w)/2 for v,w in zip(a,z)]),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),*[w-v for v,w in zip(a,z)])
  envelope=mgr.createBox(ob)
  for p,pa,pz in fixed_bounds:
   if any(z[i]<=pa[i]+1e-8 or pz[i]<=a[i]+1e-8 for i in range(3)):continue
   q=mgr.copy(envelope)
   if not mgr.booleanOperation(q,mgr.copy(p),adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Removal-envelope boolean failed')
   if q.faces.count and q.volume*1000>.001:hits.append({'step_mm':mm,'volume_mm3':q.volume*1000})
 result={'target_id':b.doc.dataFile.id,'sampled_positions_mm':[1,2,4,8],'envelope_intersections':hits,'entire_cartridge_enclosed':True,'lid_and_two_rear_wall_screws_removed':True}
 b.report('independent-removal-envelope-proof.json',result)
 if hits:raise RuntimeError(str(hits))
 path=os.path.join(FOLDER,'validation.json');report=json.load(open(path));report['independent_removal_envelope_proof']=result;json.dump(report,open(path,'w'),indent=2)
 print(json.dumps(result))
