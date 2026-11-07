import os,sys,json,datetime
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\usb-female-B08M5HXDSJ')
from add_visual_adapter import B as PriorB,activate,adsk,check_health
FOLDER=os.path.dirname(__file__)
SOURCE='SOURCE_4090_STEP_REFERENCE_HIDDEN_NOT_INSTALLED'
class B(PriorB):
 def __init__(self):
  self.app=adsk.core.Application.get()
  target='urn:adsk.wipprod:dm.lineage:HuNoXnpKRzaUNEx4vQy8gQ'
  self.doc=next(q for q in self.app.documents if q.dataFile and q.dataFile.id==target)
  self.doc.activate()
  self.d=adsk.fusion.Design.cast(self.doc.products.itemByProductType('DesignProductType'))
  if self.d.designType!=adsk.fusion.DesignTypes.ParametricDesignType:raise RuntimeError('Target mechanical design history is disabled')
  self.root=self.d.rootComponent;self.planes={}
 def report(self,n,v):
  with open(os.path.join(FOLDER,n),'w') as f:json.dump(v,f,indent=2)
def inspect():
 activate();b=B();d=b.d
 if d.snapshots.hasPendingSnapshot:d.snapshots.add()
 if any(c.name==SOURCE for c in d.allComponents):raise RuntimeError('Source already imported')
 archive=os.path.join(FOLDER,'Before_5871_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S')+'.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Backup failed')
 if not b.doc.save('Checkpoint before internal #5871 mechanical model; preserve electronics and firmware'):raise RuntimeError('Checkpoint failed')
 c=b.newcomponent(SOURCE)
 if not b.app.importManager.importToTarget(b.app.importManager.createSTEPImportOptions(os.path.join(FOLDER,'RELATED_4090_USB_C_Breakout.step')),c):raise RuntimeError('Import failed')
 # Remain in the explicitly verified mechanical document. No scratch document.
 if b.app.activeDocument.dataFile.id!=b.doc.dataFile.id:raise RuntimeError('Unexpected document switch')
 rootocc=next(o for o in b.root.occurrences if o.component==c);rootocc.isLightBulbOn=False
 def walk(o):
  out=[]
  for q in o.component.bRepBodies:
   box=q.boundingBox
   out.append({'component':o.component.name,'body':q.name,'transform':list(o.transform2.asArray()),'bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [box.minPoint,box.maxPoint]],'volume_mm3':q.volume*1000})
  for ch in o.childOccurrences:out.extend(walk(ch))
  return out
 result={'source_file':'RELATED_4090_USB_C_Breakout.step','source_component':SOURCE,'bodies':walk(rootocc),'timeline_messages':check_health(d)}
 b.report('connector-source-inspection.json',result)
 print(json.dumps(result))
