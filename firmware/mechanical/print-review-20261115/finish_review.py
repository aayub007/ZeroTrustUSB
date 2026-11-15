from fix_click import *
from verify_revision import box

def hardware():
 b=B();d=b.d;d.timeline.moveToEnd();mgr=adsk.fusion.TemporaryBRepManager.get()
 for label,y in [('Front',b.ev('click_y-3.2 mm')),('Rear',b.ev('click_y+click_board_length+3.2 mm'))]:
  c=b.newcomponent('HARDWARE_Click_Retainer_M2x8_'+label+'_NOMINAL_NOT_FOR_PRINT')
  f=c.features.baseFeatures.add();f.name='Nominal_Purchased_M2x8_Reference';f.startEdit()
  for nm,x0,x1,r in [('M2x8_Shank',24,32,1),('Nominal_M2_Screw_Head',32,33.6,1.75)]:
   q=mgr.createCylinderOrCone(adsk.core.Point3D.create(x0/10,y,6.05),r/10,adsk.core.Point3D.create(x1/10,y,6.05),r/10);p=c.bRepBodies.add(q,f);p.name=nm;p.appearance=appearance(b,'Steel - Satin')
  f.finishEdit();mate(b,c,['0 mm','0 mm','0 mm'],'Click_Retainer_'+label+'_Fastener')
 print('Two nominal purchased M2x8 screws added; six mm nominal pilot engagement; no Click PCB holes')

def checks(stage):
 b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get();ps=prior.items(b);tests=[];hits=[];calls=0
 base=next(q for n,bn,q in ps if n=='Enclosure_Base');lid=next(q for n,bn,q in ps if n=='Removable_Lid')
 def check(label,a,n,q):
  nonlocal calls
  calls+=1
  if not vi.overlap(a,q):return
  v=vi.intersect(mgr,a,q)*1000;row={'test':label,'other':n,'overlap_mm3':v};tests.append(row)
  if v>.001:hits.append(row)
 if stage=='click':
  src=[(bn,q) for n,bn,q in ps if n==MODEL];ret=next(q for n,bn,q in ps if n==KEEPER)
  crop=mgr.copy(base);roi=box(mgr,[16,18,38],[38,75,69]);mgr.booleanOperation(crop,roi,adsk.fusion.BooleanTypes.IntersectionBooleanType)
  for bn,q in src:
   check('Flipped source board vs integral holder',q,'cropped base',crop);check('Flipped source board vs removable retainer',q,'printed retainer',ret)
   for n,bb,t in ps:
    if n in [MODEL,KEEPER,'Enclosure_Base'] or n.startswith('HARDWARE_Click_'):continue
    check('Flipped source board vs existing assembly',q,n+'/'+bb,t)
  for n,bn,q in ps:
   if n in [MODEL,KEEPER] or n.startswith('HARDWARE_Click_'):continue
   check('Printed retainer vs assembly',ret,n+'/'+bn,q)
  before=json.load(open(HERE+'/click-source-volume-before.json'));after=[q.volume for q in b.component(MODEL).bRepBodies]
  if len(before)!=len(after) or max(abs(a-z) for a,z in zip(before,after))>1e-8:raise RuntimeError('Source solid volumes changed')
  b.report('click-source-shapes-preserved.json',{'solids':len(after),'max_volume_difference_mm3':max(abs(a-z)*1000 for a,z in zip(before,after)),'only_rigid_rotation_translation':True})
 elif stage=='fit':
  check('Closed base lid',lid,'base',base)
  for n,bn,q in ps:
   if n in ['Enclosure_Base','Removable_Lid',MODEL] or lidpart(n) or 'Screw' in n or n.startswith('HARDWARE_'):continue
   check('Base vs installed model',base,n+'/'+bn,q);check('Closed lid vs installed model',lid,n+'/'+bn,q)
  env=box(mgr,[10,20,12.6],[140,100,37.6])
  for n,bn,q in ps:
   if n.startswith(('PCB_Reference','HARDWARE_PCB_')):continue
   check('25mm PCB header wiring space',env,n+'/'+bn,q)
  for dz in [.5,1,3,5,10]:
   t=mgr.copy(lid);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(0,0,dz/10);mgr.transform(t,m);check('Printed lid lifts '+str(dz)+'mm',t,'base',base)
  pcb=next(q for n,bn,q in ps if n.startswith('PCB_Reference'))
  for dz in [1,4,8,12]:
   t=mgr.copy(pcb);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(0,0,dz/10);mgr.transform(t,m);check('Bare PCB initial lift '+str(dz)+'mm',t,'base',base)
 elif stage=='headers':
  # Source long-pin bounds after the half turn; nominal 15mm jumper bodies.
  # No assertion that the user's actual jumpers equal this nominal envelope.
  for name,lo,hi in [('Click upper 8pin jumper allowance',[28.5,45.066,63.607],[51.4,65.386,66.527]),('Click lower 8pin jumper allowance',[28.5,45.066,40.747],[51.4,65.386,43.667]),('Click screw front screwdriver',[33.6,19.8,58.5],[53.6,23.8,62.5]),('Click screw rear screwdriver',[33.6,69.126,58.5],[53.6,73.126,62.5])]:
   env=box(mgr,lo,hi)
   for n,bn,q in ps:
    if n==MODEL or n.startswith('HARDWARE_Click_'):continue
    check(name,env,n+'/'+bn,q)
  z=b.ev('display_board_origin_z')*10;y=b.ev('display_board_origin_y')*10+33.02
  for localx in [2.54,93.472]:
   x=b.ev('display_board_origin_x')*10+localx;env=box(mgr,[x-1.5,y-25.4,z-8],[x+1.5,y+25.4,z])
   for n,bn,q in ps:
    if lidpart(n):continue
    check('Display nominal 8mm header allowance',env,n+'/'+bn,q)
 elif stage=='service':
  for n,bn,q in ps:
   if lidpart(n) and n!='Removable_Lid' and not ('Screw' in n or n.startswith('HARDWARE_')):check('Lid and its installed model',lid,n+'/'+bn,q)
   if n.startswith('HARDWARE_D2F'):
    for nn,bb,t in ps:
     if nn.startswith('HARDWARE_D2F'):continue
     check('Preserved USB insertion switch hardware',q,nn+'/'+bb,t)
  ret=next(q for n,bn,q in ps if n==KEEPER)
  for dx in [1,3,6,10]:
   m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(dx/10,0,0);r=mgr.copy(ret);mgr.transform(r,m);check('Retainer removal +X '+str(dx)+'mm',r,'base',base)
  for dx in [1,3,6]:
   m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(dx/10,0,0)
   for n,bn,q in ps:
    if n!=MODEL:continue
    r=mgr.copy(q);mgr.transform(r,m);check('Click removal retainer removed +X '+str(dx)+'mm',r,'base',base)
  y=b.ev('entry_usb_origin_y+female_usb_width/2')*10;z=b.ev('entry_usb_origin_z+female_usb_height/2')*10
  env=box(mgr,[-8,y-7.25,z-3.5],[.9,y+7.25,z+3.5]);check('Female USB mouth remains open',env,'base',base)
 else:raise RuntimeError(stage)
 out={'stage':stage,'candidate_pairs':calls,'exact_bbox_candidates':len(tests),'tests':tests,'interferences':hits,'health':health(d),'clearance_limits':'Exact closed-position CAD intersections; nominal cable/header envelopes, not physical measured fit. Lid transforms normalized in temporary copies only.'}
 b.report('validation-'+stage+'.json',out);print(json.dumps({k:v for k,v in out.items() if k not in ['tests']}))

def audit():
 b=B();ps=prior.items(b);base=next(q for n,bn,q in ps if n=='Enclosure_Base');lid=next(q for n,bn,q in ps if n=='Removable_Lid');ret=next(q for n,bn,q in ps if n==KEEPER)
 def V(s):return b.ev(s)*10
 rows=[]
 def run(name,targets,axis,hole,pilot,parent,source):
  ax=axes(parent,pilot/2);ss=[(bn,q) for n,bn,q in ps if n.startswith(source)] if source else []
  for i,p in enumerate(targets,1):
   def dist(t):return math.sqrt(sum((a-z)**2 for j,(a,z) in enumerate(zip(t,p)) if j!=axis))
   candidates=[pnt for pnt,u in ax if abs(u[axis])>.999];near=min(candidates,key=dist) if candidates else None
   actual=[]
   for bn,q in ss:
    for rad in [hole/2,1.25,1.27]:
     for pt,u in axes(q,rad):
      if abs(u[axis])>.999 and dist(pt)<.05:actual.append({'diameter':rad*2,'offset_mm':dist(pt)})
   rows.append({'mount':name+' '+str(i),'source_CAD_pattern_axis_point_mm':p,'reference_clearance_diameter_mm':hole,'source_is_electronic_PCB':bool(source),'printed_pilot_or_clearance_mm':pilot,'support_axis_point_mm':near,'axis_offset_mm':dist(near) if near else None,'source_analytic_cylinder_matches':actual,'source_geometry_method':'source analytic cylinder' if actual else ('dimensioned source PCB coordinate pattern; source curved-face representation not matched' if source else 'printed joint design-axis parameters; not a drill in an electronic PCB'),'physical_fit_not_certified':True})
 pcb=[[V('pcb_origin_x+pcb_mount_'+n+'_x'),V('pcb_origin_y+pcb_mount_'+n+'_y'),11] for n in ['BL','BR','TL','TR']]
 run('MainPCB',pcb,2,5.08,2.5,base,'PCB_Reference_')
 run('Lid corner',[[x,y,75] for x in [6,144] for y in [6,114]],2,3.4,2.5,base,None)
 run('Lid screw clearance',[[x,y,75] for x in [6,144] for y in [6,114]],2,3.4,3.4,lid,None)
 run('RGB ring clamp',[[V('ring_x+ring_mount_radius'),V('ring_y'),72],[V('ring_x'),V('ring_y+ring_mount_radius'),72],[V('ring_x'),V('ring_y-ring_mount_radius'),72]],2,2.2,1.6,lid,None)
 run('Display2050',[[V('display_board_origin_x')+x,V('display_board_origin_y')+y,V('display_board_origin_z')] for x in [2.54,93.98] for y in [2.54,63.5]],2,3.0,2.1,lid,'Adafruit2050_Display')
 run('MAX5858',[[V('host_origin_x'),V('host_origin_y')-x,V('host_origin_z')+y] for x in [2.54,48.26] for y in [2.54,20.32]],0,2.54,1.6,base,'MFR_Adafruit_5858')
 run('TS5871',[[V('switch_x')+x,V('switch_y')+y,V('switch_z')] for x in [2.54,17.78] for y in [2.54,20.32]],2,2.5,1.6,base,'Adafruit5871')
 run('INA904',[[V('ina_x')+x,V('ina_y'),V('ina_board_bottom_z')+z] for x in [2.54,22.86] for z in [2.54,17.78]],1,2.5,1.6,base,'Adafruit904')
 run('TPS3729',[[V('tps_x')+x,V('tps_y'),V('tps_bottom_z')+6.35] for x in [2.54,22.86]],1,2.1844,1.6,base,'Pololu3729')
 run('PAM2130',[[V('amp_x')+21.59,V('amp_y')+y,V('amp_z')] for y in [2.286,12.954]],2,2.5,1.6,base,'MFR_Adafruit_2130')
 run('VEML4162',[[V('veml_x')+x,V('veml_y')+y,V('veml_front_z')] for x in [2.54,22.86] for y in [2.54,15.24]],2,2.5,1.6,lid,'Adafruit4162')
 rr=[[30,V(y),60.5] for y in ['click_y-3.2 mm','click_y+click_board_length+3.2 mm']]
 run('ClickRetainer base',rr,0,2.4,1.6,base,None);run('ClickRetainer clearance',rr,0,2.4,2.4,ret,None)
 b.report('mount-hole-audit.json',{'mount_axes':rows,'failure_axes':[r for r in rows if r['axis_offset_mm'] is None or r['axis_offset_mm']>.05],'units':'mm','rule':'Source board drill is clearance. Printed pilot is intentionally smaller for thread forming. Actual FDM shrinkage, hole ovality and actual hardware unmeasured.'});print(json.dumps({'axes':len(rows),'failures':[r for r in rows if r['axis_offset_mm'] is None or r['axis_offset_mm']>.05]}))

def export():
 b=B();d=b.d;d.timeline.moveToEnd();d.computeAll()
 if health(d):raise RuntimeError(str(health(d)))
 for s in ['click','fit','headers','service']:
  v=json.load(open(HERE+'/validation-'+s+'.json'))
  if v['interferences']:raise RuntimeError('Unresolved '+s+' interferences')
 if json.load(open(HERE+'/mount-hole-audit.json'))['failure_axes']:raise RuntimeError('Mount alignment failures')
 parts=[]
 for name,fn in [('Enclosure_Base','Base_native_mm.stl'),('Removable_Lid','Lid_native_mm.stl'),(KEEPER,'Retainer_native_mm.stl')]:
  c=b.component(name)
  if c.bRepBodies.count!=1 or not c.bRepBodies.item(0).isSolid:raise RuntimeError('Expected one solid '+name)
  opt=d.exportManager.createSTLExportOptions(c);opt.unitType=adsk.fusion.DistanceUnits.MillimeterDistanceUnits;opt.meshRefinement=adsk.fusion.MeshRefinementSettings.MeshRefinementHigh;opt.filename=HERE+'/'+fn
  if not d.exportManager.execute(opt):raise RuntimeError('STL export failed')
  if not d.exportManager.execute(d.exportManager.createSTEPExportOptions(HERE+'/'+name+'.step',c)):raise RuntimeError('STEP export failed')
  q=c.bRepBodies.item(0);parts.append({'component':name,'file':fn,'volume_mm3':q.volume*1000,'CAD_connected_lumps':q.lumps.count,'CAD_boundary_shells':q.shells.count,'native_bounds_mm':[[getattr(p,k)*10 for k in 'xyz'] for p in [q.boundingBox.minPoint,q.boundingBox.maxPoint]]})
 b.doc.save('Print review: Current Limit long pins inward, source solids retained; integral wall supports and removable edge retainer M2x8. Source-pattern mount axes and nominal PCB25mm service clearance verified. Physical fits unmeasured. Firmware/electronics preserved.')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(HERE+'/ZeroTrustUSB_PrintReview_EDITABLE.f3d')):raise RuntimeError('Archive export failed')
 b.report('delivery.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'version':b.doc.dataFile.versionNumber,'saved':not b.doc.isModified,'history_enabled':True,'timeline_count':d.timeline.count,'health':health(d),'parts':parts,'outside_case_mm':[V*10 for V in [b.ev('outside_length'),b.ev('outside_width'),b.ev('closed_height')]],'PCB_reference_mm':[130,80,1.6],'PCB_clearance_mm':25,'printer_nozzle_mm':.4,'reported_layer_mm':.2,'PrusaSlicer_executed':False,'printer_model_material_unknown':True,'physical_fit_verified':False,'Click_screws':'2xM2x8 nominal thread-forming; retainer D2.4, base blind pilots D1.6x6, no holes in Click PCB','no_firmware_or_electronics_edits':True})
 print(json.dumps({'saved':not b.doc.isModified,'parts':parts,'health':health(d)}))

def views():
 b=B();vp=b.app.activeViewport;vis=[(o,o.isLightBulbOn) for o in b.root.occurrences]
 def view(file,eye,target,ext):
  c=vp.camera;c.isSmoothTransition=False;c.isPerspective=False;c.eye=adsk.core.Point3D.create(*eye);c.target=adsk.core.Point3D.create(*target);c.upVector=adsk.core.Vector3D.create(0,0,1);c.isFitView=False;c.viewExtents=ext;vp.camera=c;vp.refresh();adsk.doEvents();vp.saveAsImageFile(HERE+'/'+file,1600,1200)
 for o,v in vis:o.isLightBulbOn=v and not lidpart(o.component.name)
 view('Open_Base_Reviewed.png',(24,-18,24),(7.5,6,4),25)
 for o,v in vis:o.isLightBulbOn=o.component.name in ['Enclosure_Base',MODEL,KEEPER] or o.component.name.startswith('HARDWARE_Click_Retainer_')
 view('Click_Retainer_Pins_Inward.png',(12,10,10),(2.8,4.6,5.4),9)
 for o,v in vis:o.isLightBulbOn=v
 print('Saved live reviewed base and Click holder views; visibility restored')
