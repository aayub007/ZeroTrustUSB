"""Wider enclosure and explicitly assumed side-facing RFID packaging study."""
import sys,os,json
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\display-2050-lid')
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\compact-150x100x60')
from add_display import B,PCB,LCD,PARENT,activate,check_health,adsk,JOIN
import resize_compact
FOLDER=os.path.dirname(__file__)
RFID='RFID_SideWall_MFRC522_59p9x39p7x2mm_UserThickness_MountsUnverified'

def build():
    activate();b=B();d=b.d;os.makedirs(FOLDER,exist_ok=True)
    if d.attributes.itemByName('Wide120_RFID','complete'):raise RuntimeError('Already completed')
    if check_health(d):raise RuntimeError('Existing feature messages')
    if d.snapshots.hasPendingSnapshot:d.snapshots.add()
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');pose=lid.transform2.asArray()
    backup=os.path.join(FOLDER,'Before_Width120_RFID_BACKUP.f3d')
    if not os.path.exists(backup) and not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
    if not b.doc.save('Checkpoint before 120 mm width and provisional side-wall RFID study'):raise RuntimeError('Checkpoint save failed')
    d.userParameters.itemByName('outside_width').expression='120 mm';d.computeAll();start=d.timeline.count
    params=[('rfid_assumed_length','60 mm'),('rfid_assumed_vertical_height','40 mm'),('rfid_assumed_populated_depth','10 mm'),('rfid_wall_air_gap','1 mm'),('rfid_origin_x','(outside_length-rfid_assumed_length)/2'),('rfid_origin_y','wall_thickness+rfid_wall_air_gap'),('rfid_origin_z','10 mm'),('rfid_cradle_clearance','0.3 mm'),('rfid_cradle_thickness','1.5 mm'),('rfid_ledge_thickness','1.7 mm')]
    for n,v in params:b.p(n,v,'ASSUMED RFID packaging envelope and provisional polymer channel dimensions. ASIN B07VLDSYRW physical board outline, populated depth, header, hole pattern and RF performance are UNVERIFIED. No source-accurate mounting claim.')
    c=b.newcomponent(RFID)
    # XZ face is parallel to the long front side wall. Antenna direction -Y.
    b.box(c,'ASSUMED_RFID_Populated_Envelope_Antenna_Faces_Front','rfid_origin_x','rfid_origin_y','rfid_origin_z','rfid_assumed_length','rfid_assumed_populated_depth','rfid_assumed_vertical_height')
    c.bRepBodies.item(0).name='ASSUMED_60x40x10_RFID_Envelope_Not_Manufacturer_Geometry'
    c.opacity=.65
    next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
    base=b.component('Enclosure_Base')
    # Open-top polymer channels avoid inventing any board mounting holes.
    # Channel fit and retention require the actual board before fabrication.
    b.box(base,'PROVISIONAL_RFID_SideWall_Bottom_Ledge','rfid_origin_x-rfid_cradle_clearance-rfid_cradle_thickness','wall_thickness','rfid_origin_z-rfid_cradle_clearance-rfid_ledge_thickness','rfid_assumed_length+2*(rfid_cradle_clearance+rfid_cradle_thickness)','rfid_wall_air_gap+rfid_assumed_populated_depth+rfid_cradle_clearance+rfid_cradle_thickness','rfid_ledge_thickness',JOIN)
    for side,x in [('Left','rfid_origin_x-rfid_cradle_clearance-rfid_cradle_thickness'),('Right','rfid_origin_x+rfid_assumed_length+rfid_cradle_clearance')]:
        b.box(base,'PROVISIONAL_RFID_'+side+'_Side_Channel',x,'wall_thickness','rfid_origin_z-rfid_cradle_clearance-rfid_ledge_thickness','rfid_cradle_thickness','rfid_wall_air_gap+rfid_assumed_populated_depth+rfid_cradle_clearance+rfid_cradle_thickness','rfid_assumed_vertical_height+rfid_cradle_clearance+rfid_ledge_thickness',JOIN)
    for side,x in [('Left','rfid_origin_x-rfid_cradle_clearance-rfid_cradle_thickness'),('Right','rfid_origin_x+rfid_assumed_length-rfid_cradle_thickness')]:
        b.box(base,'PROVISIONAL_RFID_'+side+'_Rear_Channel_Lip',x,'rfid_origin_y+rfid_assumed_populated_depth+rfid_cradle_clearance','rfid_origin_z-rfid_cradle_clearance-rfid_ledge_thickness','2*rfid_cradle_thickness+rfid_cradle_clearance','rfid_cradle_thickness','rfid_assumed_vertical_height+rfid_cradle_clearance+rfid_ledge_thickness',JOIN)
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    if max(abs(x-y) for x,y in zip(pose,lid.transform2.asArray()))>1e-6:raise RuntimeError('Lid moved')
    b.stage(start,'06 - 120 mm width and PROVISIONAL side-wall RFID channels')
    d.attributes.add('Wide120_RFID','complete','150x120x60; RFID assumed 60x40x10 envelope')
    with open(os.path.join(FOLDER,'build-state.json'),'w') as f:json.dump({'lid_pose':pose,'document':b.doc.name},f,indent=2)
    print('Width 120 mm and side-wall RFID study built; geometry remains provisional.')

def verify():
    # Reuse the existing base/lid/PCB/display screw and removal checks.
    with open(os.path.join(FOLDER,'resize-state.json'),'w') as f:json.dump(json.load(open(os.path.join(FOLDER,'build-state.json'))),f)
    previous=resize_compact.FOLDER;resize_compact.FOLDER=FOLDER
    resize_compact.validate()
    resize_compact.FOLDER=previous
    b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get()
    def body(n):return b.component(n).bRepBodies.item(0)
    def shift(source,x=0,y=0,z=0):
        q=mgr.copy(source);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);mgr.transform(q,m);return q
    def hit(a,z):
        q=mgr.copy(a)
        if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection failed')
        return q.volume*1000 if q.faces.count else 0
    offset=[b.ev('display_board_origin_'+a) for a in 'xyz']
    bodies={'base':body('Enclosure_Base'),'lid':body('Removable_Lid'),'pcb':body(resize_compact.PCB_NAME),'display_pcb':shift(body(PCB),*offset),'lcd':shift(body(LCD),*offset),'rfid':body(RFID)}
    collisions=[]
    for i,(n,a) in enumerate(bodies.items()):
        for other,z in list(bodies.items())[i+1:]:
            v=hit(a,z)
            if v>.001:collisions.append({'a':n,'b':other,'mm3':v})
    if collisions:raise RuntimeError(str(collisions))
    rfid_lifts=[]
    for lift in [.1,3,10,50]:
        v=sum(hit(shift(bodies['rfid'],z=lift/10),bodies[k]) for k in ['base','pcb'])
        if v>.001:raise RuntimeError('RFID slide-out interference')
        rfid_lifts.append({'lift_mm':lift,'collision_mm3':v})
    for lift in [.1,3,10,60]:
        if sum(hit(shift(bodies[n],z=lift/10),bodies['rfid']) for n in ['lid','display_pcb','lcd'])>.001:raise RuntimeError('Lid removal hits RFID')
    # The bare PCB can still pass the full-height RFID channels vertically.
    bottom=b.ev('floor_thickness+pcb_underside_clearance');top=b.ev('closed_height')+.2
    box=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(b.ev('outside_length')/2,b.ev('outside_width')/2,(bottom+top)/2),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),b.ev('pcb_length'),b.ev('pcb_width'),top-bottom)
    if hit(mgr.createBox(box),bodies['rfid'])>.001:raise RuntimeError('PCB removal hits RFID')
    path=os.path.join(FOLDER,'validation.json');data=json.load(open(path))
    data.update({'outside_mm':[150,120,60],'inside_walls_mm':[144,114],'pcb_to_walls_mm':{'x':7,'y':17},'collisions':collisions,'rfid_envelope_assumed_mm':[60,40,10],'rfid_antenna_orientation':'XZ plane; outward toward -Y through uncut front wall','rfid_mounting_verified':False,'rfid_wall_air_gap_mm':1,'wall_thickness_at_tap_area_mm':3,'rfid_bounds_mm':{'min':[45,4,10],'max':[105,14,50]},'rfid_slide_out_lid_removed':rfid_lifts,'rfid_envelope_to_bare_pcb_gap_mm':6,'cradle_back_to_bare_pcb_gap_mm':4.2,'rfid_header_and_wiring_unverified':True,'rf_performance_tested':False,'all_other_modules_fit_established':False})
    data['bounds']['rfid']=data['rfid_bounds_mm']
    actual_dims=[b.ev('rfid_assumed_length')*10,b.ev('rfid_assumed_vertical_height')*10,b.ev('rfid_assumed_populated_depth')*10]
    q=bodies['rfid'].boundingBox
    data['rfid_bounds_mm']={'min':[q.minPoint.x*10,q.minPoint.y*10,q.minPoint.z*10],'max':[q.maxPoint.x*10,q.maxPoint.y*10,q.maxPoint.z*10]}
    data['bounds']['rfid']=data['rfid_bounds_mm']
    data.pop('rfid_envelope_assumed_mm',None)
    data['rfid_envelope_mm']=actual_dims
    data['rfid_depth_assumed']=True
    if d.userParameters.itemByName('rfid_body_thickness'):
        data['rfid_depth_assumed']=False
        data['rfid_body_thickness_source']='User reported 0.2 cm = 2 mm; pins, plug and protruding parts not included in this body.'
        data['right_rear_lip_suppressed_for_connection_space']=True
        data['cradle_back_to_bare_pcb_gap_mm']=12.2
    data['rfid_outline_source']='User-supplied SunFounder MFRC522 PDF, page 2: 59.9 x 39.7 mm; no detailed mechanical drawing'
    with open(path,'w') as f:json.dump(data,f,indent=2)
    print(json.dumps({'all_modeled_collisions':collisions,'rfid_slide_out_clear':True,'timeline_messages':check_health(d)}))

def deliver():
    b=B();d=b.d;vp=b.app.activeViewport
    for c in d.allComponents:
        c.isOriginFolderLightBulbOn=False;c.isJointsFolderLightBulbOn=False
        for s in c.sketches:s.isVisible=False
        for p in c.constructionPlanes:p.isLightBulbOn=False
    for g in d.timeline.timelineGroups:g.isCollapsed=False
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');parent=next(o for o in b.root.occurrences if o.component.name==PARENT)
    pose=lid.transform2.copy();grounded=lid.isGroundToParent
    lid.isGroundToParent=False;lid.transform2=adsk.core.Matrix3D.create()
    if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Review_150x120x60_Closed_Lid'
    d.computeAll()
    if max(abs(x-y) for x,y in zip(lid.transform2.asArray(),adsk.core.Matrix3D.create().asArray()))>1e-6:raise RuntimeError('Closed review pose failed')
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(-14,-19,23);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    vp.saveAsImageFile(os.path.join(FOLDER,'wide-closed.png'),1600,1100)
    lid.isLightBulbOn=False;parent.isLightBulbOn=False
    b.component(resize_compact.PCB_NAME).opacity=.45
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(-10,24,24);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    vp.saveAsImageFile(os.path.join(FOLDER,'wide-side-rfid-interior.png'),1600,1100)
    # Additional top view makes the new 20 mm service strip visible.
    cam=vp.camera;cam.isSmoothTransition=False;cam.viewOrientation=adsk.core.ViewOrientations.TopViewOrientation;cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    vp.saveAsImageFile(os.path.join(FOLDER,'wide-rfid-top.png'),1600,1100)
    b.component(resize_compact.PCB_NAME).opacity=1;lid.isLightBulbOn=True;parent.isLightBulbOn=True
    lid.transform2=pose
    if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Restore_User_Lid_Position_After_RFID_Review'
    lid.isGroundToParent=grounded;d.computeAll()
    if max(abs(x-y) for x,y in zip(pose.asArray(),lid.transform2.asArray()))>1e-6:raise RuntimeError('User lid pose changed')
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(1,0,3);cam.eye=adsk.core.Point3D.create(-20,-25,27);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    vp.saveAsImageFile(os.path.join(FOLDER,'wide-assembly.png'),1600,1100)
    if check_health(d):raise RuntimeError(str(check_health(d)))
    if not b.doc.save('150 x 120 x 60 mm enclosure; provisional side-facing RFID envelope and slide channels; modeled clearances verified'):raise RuntimeError('Save failed')
    path=os.path.join(FOLDER,'ZeroTrustUSB_150x120x60_RFID_PROVISIONAL_EDITABLE.f3d')
    if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Export failed')
    with open(os.path.join(FOLDER,'delivery.json'),'w') as f:json.dump({'document':b.doc.name,'id':b.doc.dataFile.id,'saved':True,'archive':path,'bytes':os.path.getsize(path),'rfid_physical_fit_unverified':True},f,indent=2)
    print(json.dumps({'saved':True,'document':b.doc.name,'archive':path,'bytes':os.path.getsize(path)}))

