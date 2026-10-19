# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
import sys, importlib,json,os
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
import enclosure_common
importlib.reload(enclosure_common)
from enclosure_common import *

def source_snapshot(b):
 rows={}
 for o in b.root.allOccurrences:
  if 'MFR_' in o.fullPathName:
   for q in o.bRepBodies:
    rows[o.fullPathName[o.fullPathName.index('MFR_'):]+' / '+q.name]={'volume_mm3':q.volume*1000,'area_mm2':q.area*100,'faces':q.faces.count}
 return rows

def baseline():
 b=Builder()
 floor=b.component('Enclosure_Base_PROVISIONAL').features.extrudeFeatures.itemByName('Floor_PrintBed')
 floor.timelineObject.rollTo(True)
 before=source_snapshot(b)
 b.d.timeline.moveToEnd()
 b.report('manufacturer-restoration-baseline.json',before)
 print('Saved original pre-enclosure manufacturer body metrics:',len(before))

def repair(names):
 b=Builder();d=b.d
 for name in names:
  # The sketch's native owner is the explicitly intended cut target.
  candidates=[(c,f) for c in d.allComponents for f in c.features.extrudeFeatures if isinstance(f.profile,adsk.fusion.Profile) and f.profile.parentSketch.name==name+'_Sketch']
  owner=candidates[0][1].profile.parentSketch.parentComponent
  f=next(f for c,f in candidates if c==owner)
  f.timelineObject.rollTo(True)
  targets=list(owner.bRepBodies)
  print('Restricting',name,'to',owner.name,len(targets))
  f.participantBodies=targets
  d.timeline.moveToEnd()
  f=next(f for f in owner.features.extrudeFeatures if isinstance(f.profile,adsk.fusion.Profile) and f.profile.parentSketch.name==name+'_Sketch')
  f.name=name
 d.computeAll()
 b.doc.save('Corrected cross-component cut scopes; preserving original source models')
 print('Saved corrected batch')

def verify():
 b=Builder();before=json.load(open(os.path.join(ROOT,'manufacturer-restoration-baseline.json')));after=source_snapshot(b)
 differences=[]
 for key,a in before.items():
  z=after.get(key)
  if not z or abs(a['volume_mm3']-z['volume_mm3'])>0.0001 or abs(a['area_mm2']-z['area_mm2'])>0.0001 or a['faces']!=z['faces']:differences.append({'body':key,'baseline':a,'current':z})
 b.report('manufacturer-restoration-check.json',{'baseline_body_count':len(before),'current_body_count':len(after),'differences':differences,'source_shapes_preserved':not differences})
 print(json.dumps({'source_shapes_preserved':not differences,'differences':differences}))

