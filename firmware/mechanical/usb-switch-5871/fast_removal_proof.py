"""Continuous service-path proof using conservative face bounds, no booleans."""
import os,sys,json
sys.path.insert(0,os.path.dirname(__file__))
from build_mount import B,activate,adsk,FOLDER,MODEL,HOLDER,KEEP

def verify():
 activate();b=B();d=b.d
 source=json.load(open(os.path.join(FOLDER,'validation-in-progress.json')))
 if source.get('stage')!='service_envelopes_checked' or source.get('modeled_closed_intersections') or source.get('assumed_USB_C_35x16x12mm_service_intersections') or source.get('assumed_8mm_header_service_intersections'):raise RuntimeError('Completed fit/service checks unavailable')
 if source['document']!=b.doc.name or b.doc.isModified:raise RuntimeError('Mechanical state differs from completed fit/service checkpoint; inspect first')
 def islid(n):return n in ['Removable_Lid','Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP','Adafruit1643_RGB12_SOURCE_BASED_PCB_Verified_LED_PackageHeightsUnverified','NeoPixel1643_Removable_ThreeScrew_Retainer'] or n.startswith(('NeoPixel1643_M2x5_Clamp_Screw_','Display2050_M2p5x6_Screw_'))
 def bodies(o):
  out=list(o.bRepBodies)
  for child in o.childOccurrences:out.extend(bodies(child))
  return out
 moving=[];fixed=[]
 for o in b.root.occurrences:
  n=o.component.name
  if n in [MODEL,HOLDER] or n.startswith('5871_Board_M2'):moving.extend(bodies(o));continue
  if n.startswith('5871_RearWall_M3') or n==KEEP or islid(n) or not o.isLightBulbOn:continue
  fixed.extend((n,p) for p in bodies(o))
 boxes=[p.boundingBox for p in moving]
 low=[min(getattr(bb.minPoint,k) for bb in boxes) for k in 'xyz'];high=[max(getattr(bb.maxPoint,k) for bb in boxes) for k in 'xyz']
 low[1]-=.8 # All positions from the installed state to 8mm inward withdrawal.
 tol=1e-7
 def enters(bb):return all(getattr(bb.maxPoint,k)>low[i]+tol and getattr(bb.minPoint,k)<high[i]-tol for i,k in enumerate('xyz'))
 candidates=[];inside=[];tested=0;center=adsk.core.Point3D.create(*[(a+z)/2 for a,z in zip(low,high)])
 for name,body in fixed:
  if not enters(body.boundingBox):continue
  # No face boundary in the open prism, plus one outside seed, proves its
  # entire connected volume is outside the fixed solid. Boundary contact is allowed.
  tested+=1
  for face in body.faces:
   if enters(face.boundingBox):candidates.append({'part':name,'face_bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [face.boundingBox.minPoint,face.boundingBox.maxPoint]]})
  if body.pointContainment(center)!=adsk.fusion.PointContainment.PointOutsidePointContainment:inside.append(name)
 result={'target_id':b.doc.dataFile.id,'document':b.doc.name,'continuous_withdrawal_mm':[0,8],'direction':'case -Y; lid and two rear-wall screws removed','swept_containing_prism_mm':[[v*10 for v in low],[v*10 for v in high]],'boundary_candidates':candidates,'inside_solid_seeds':inside,'fixed_bodies_requiring_face_test':tested,'method':'Conservative face bounding boxes exclude every fixed-solid boundary from the open swept prism; outside point containment verifies the free-space region. No reused transient wrappers or expensive Boolean sweeps.'}
 b.report('independent-removal-envelope-proof.json',result)
 if candidates or inside:raise RuntimeError(str(result))
 source.update(removal_proof=result,removal_verified=True)
 b.report('validated-checks.json',source)
 print(json.dumps(result))
