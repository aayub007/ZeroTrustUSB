"""Resize native parameters only; the electronics board is never edited."""
import sys,os,json,math
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\display-2050-lid')
from add_display import B,PCB,LCD,PARENT,activate,check_health,adsk,mounts
from rebuild_simple import lid_points,pcb_points
FOLDER=os.path.dirname(__file__)
PCB_NAME='PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified'

def resize():
    activate();b=B();d=b.d
    if d.attributes.itemByName('Compact150','complete'):raise RuntimeError('Resize already completed')
    if check_health(d):raise RuntimeError('Existing timeline errors: '+str(check_health(d)))
    if d.snapshots.hasPendingSnapshot:d.snapshots.add()
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
    pose=lid.transform2.asArray()
    backup=os.path.join(FOLDER,'Before_Compact_Resize_CURRENT_BACKUP.f3d')
    if not os.path.exists(backup) and not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
    if not b.doc.save('Checkpoint before compact enclosure parameter resize'):raise RuntimeError('Checkpoint failed')
    pcb=b.component('PCB_Reference_PROVISIONAL_160x100_Mounts_Unverified')
    original={p.name:p.expression for p in d.userParameters}
    # 6 mm corner offsets give the 130 x 80 board corners 0.657 mm clearance
    # to the 10 mm bosses; the former 7 mm offset intersects these corners.
    for name,value in [('pcb_length','130 mm'),('pcb_width','80 mm'),('outside_length','150 mm'),('outside_width','100 mm'),('closed_height','60 mm'),('lid_boss_offset','6 mm')]:
        d.userParameters.itemByName(name).expression=value
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    if max(abs(x-y) for x,y in zip(pose,lid.transform2.asArray()))>1e-6:raise RuntimeError('Resize changed user lid pose')
    pcb.name=PCB_NAME;pcb.bRepBodies.item(0).name=PCB_NAME
    for p in d.userParameters:
        if p.name.startswith('pcb_'):p.comment='PROVISIONAL 130 x 80 x 1.6 mm mechanical reference, user approved. Four 5 mm inset mounting positions are UNVERIFIED. Actual electronics PCB is unchanged.'
    for c in [b.component('Enclosure_Base'),pcb]:
        for f in c.features:
            f.name=f.name.replace('160x100','130x80')
    d.attributes.add('Compact150','complete','150 x 100 x 60 enclosure; provisional PCB 130 x 80')
    with open(os.path.join(FOLDER,'resize-state.json'),'w') as f:json.dump({'document':b.doc.name,'original_parameters':original,'lid_pose':pose,'changes':{'outside_length':150,'outside_width':100,'closed_height':60,'pcb_length':130,'pcb_width':80,'lid_boss_offset':6}},f,indent=2)
    print('Resize recomputed without feature errors; user lid pose preserved.')

def validate():
    b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get()
    def body(n):return b.component(n).bRepBodies.item(0)
    def translate(source,x=0,y=0,z=0):
        q=mgr.copy(source);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);mgr.transform(q,m);return q
    def intersection(a,z):
        q=mgr.copy(a)
        if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection failed')
        return q.volume*1000 if q.faces.count else 0
    def cyl(x,y,z1,z2,diam):return mgr.createCylinderOrCone(adsk.core.Point3D.create(x,y,z1),diam/2,adsk.core.Point3D.create(x,y,z2),diam/2)
    offset=[b.ev('display_board_origin_'+a) for a in 'xyz']
    bodies={'base':body('Enclosure_Base'),'lid':body('Removable_Lid'),'pcb':body(PCB_NAME),'display_pcb':translate(body(PCB),*offset),'lcd':translate(body(LCD),*offset)}
    collisions=[]
    for i,(n,a) in enumerate(bodies.items()):
        for other,z in list(bodies.items())[i+1:]:
            v=intersection(a,z)
            if v>.001:collisions.append({'a':n,'b':other,'mm3':v})
    if collisions:raise RuntimeError('Closed fit: '+str(collisions))
    screws=[]
    for kind,points in [('lid',lid_points()),('pcb',pcb_points()),('display',mounts())]:
        for xx,yy in points:
            x,y=b.ev(xx),b.ev(yy)
            if kind=='display':
                z=offset[2];end=z+b.ev('display_screw_length');shank=cyl(x,y,z,end,.25);head=cyl(x,y,z-.15,z,.45)
                receiving='lid';engagement=b.ev('display_screw_length-display_pcb_thickness');major=.25;pilot=b.ev('display_pilot_diameter')
                driver=cyl(x,y,z-.5,z-.1501,b.ev('display_driver_diameter'));driver_bodies=['lid','display_pcb','lcd']
            else:
                bearing=b.ev('closed_height-lid_counterbore_depth') if kind=='lid' else b.ev('floor_thickness+pcb_underside_clearance+pcb_thickness')
                length=b.ev('lid_screw_length' if kind=='lid' else 'pcb_screw_length');support=b.ev('closed_height-lid_thickness') if kind=='lid' else b.ev('floor_thickness+pcb_underside_clearance')
                shank=cyl(x,y,bearing-length,bearing,.3);head=cyl(x,y,bearing,bearing+b.ev('button_head_height'),b.ev('button_head_diameter'))
                receiving='base';engagement=support-(bearing-length);major=.3;pilot=b.ev('m3_pilot_diameter')
                driver=cyl(x,y,bearing+b.ev('button_head_height')+.0001,b.ev('closed_height')+.2,b.ev('lid_driver_diameter' if kind=='lid' else 'tool_clearance_diameter'))
                driver_bodies=['base','lid','pcb','display_pcb','lcd'] if kind=='lid' else ['base','pcb']
            expected=math.pi*((major/2)**2-(pilot/2)**2)*engagement*1000
            measured=intersection(shank,bodies[receiving]);others=sum(intersection(shank,q) for n,q in bodies.items() if n!=receiving);heads=sum(intersection(head,q) for q in bodies.values());drivers=sum(intersection(driver,bodies[n]) for n in driver_bodies)
            if abs(measured-expected)>.001 or others>.001 or heads>.001 or drivers>.001:raise RuntimeError('Screw check '+kind+str([x,y,measured,expected,others,heads,drivers]))
            screws.append({'set':kind,'center_mm':[x*10,y*10],'engagement_mm':engagement*10,'head_collision_mm3':heads,'other_shank_collision_mm3':others,'driver_collision_mm3':drivers})
    lifts=[]
    for lift in [.1,3,10,60]:
        v=sum(intersection(translate(bodies[n],z=lift/10),bodies[k]) for n in ['lid','display_pcb','lcd'] for k in ['base','pcb'])
        if v>.001:raise RuntimeError('Lid removal collision')
        lifts.append({'lift_mm':lift,'collision_mm3':v})
    # Filled full-height prism checks removal of the complete PCB outline,
    # including its four edges, against base walls and corner screw bosses.
    bottom=b.ev('floor_thickness+pcb_underside_clearance');top=b.ev('closed_height')+.2
    obb=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(b.ev('outside_length')/2,b.ev('outside_width')/2,(bottom+top)/2),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),b.ev('pcb_length'),b.ev('pcb_width'),top-bottom)
    sweep=intersection(mgr.createBox(obb),bodies['base'])
    if sweep>.001:raise RuntimeError('PCB vertical removal blocked')
    lid_occ=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');parent=next(o for o in b.root.occurrences if o.component.name==PARENT)
    expected=adsk.core.Point3D.create(*offset);expected.transformBy(lid_occ.transform2);t=parent.transform2.translation
    if expected.distanceTo(adsk.core.Point3D.create(t.x,t.y,t.z))>1e-5:raise RuntimeError('Display did not follow size parameters')
    state=json.load(open(os.path.join(FOLDER,'resize-state.json')))
    if max(abs(x-y) for x,y in zip(state['lid_pose'],lid_occ.transform2.asArray()))>1e-6:raise RuntimeError('User pose changed')
    if check_health(d):raise RuntimeError(str(check_health(d)))
    bounds={}
    for n,q in bodies.items():
        box=q.boundingBox;bounds[n]={'min_mm':[box.minPoint.x*10,box.minPoint.y*10,box.minPoint.z*10],'max_mm':[box.maxPoint.x*10,box.maxPoint.y*10,box.maxPoint.z*10]}
    result={'document':b.doc.name,'outside_mm':[150,100,60],'pcb_reference_mm':[130,80,1.6],'pcb_mounting_unverified':True,'pcb_local_mounting_centers_mm':[[5,5],[125,5],[5,75],[125,75]],'pcb_mount_pitch_mm':[120,70],'lid_boss_offset_mm':6,'pcb_corner_to_lid_boss_gap_mm':math.sqrt(4**2+4**2)-5,'inside_walls_mm':[144,94],'pcb_to_walls_mm':7,'pcb_underside_clearance_mm':8,'display_real_outline_unchanged':True,'bounds':bounds,'collisions':collisions,'fasteners':screws,'lid_removal':lifts,'pcb_sweep_base_collision_mm3':sweep,'timeline_messages':check_health(d),'user_lid_pose_preserved':True,'history_enabled':d.designType==adsk.fusion.DesignTypes.ParametricDesignType}
    with open(os.path.join(FOLDER,'validation.json'),'w') as f:json.dump(result,f,indent=2)
    print(json.dumps({'checks_passed':True,'fasteners_checked':len(screws),'collisions':collisions,'pcb_removal_clear':True,'timeline_messages':check_health(d)}))

def deliver():
    b=B();d=b.d;vp=b.app.activeViewport
    for group in d.timeline.timelineGroups:group.isCollapsed=False
    for c in d.allComponents:
        c.isOriginFolderLightBulbOn=False;c.isJointsFolderLightBulbOn=False
        for s in c.sketches:s.isVisible=False
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
    parent=next(o for o in b.root.occurrences if o.component.name==PARENT)
    old_pose=lid.transform2.copy();grounded=lid.isGroundToParent
    # Review views close the freely movable lid temporarily. Restore the
    # user's pose before the final document save and editable archive.
    lid.isGroundToParent=False;lid.transform2=adsk.core.Matrix3D.create()
    if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Review_Compact_Enclosure_Closed_Position'
    d.computeAll()
    if max(abs(x-y) for x,y in zip(lid.transform2.asArray(),adsk.core.Matrix3D.create().asArray()))>1e-6:raise RuntimeError('Closed review pose was not applied')
    cam=vp.camera;cam.target=adsk.core.Point3D.create(7.5,5,3);cam.eye=adsk.core.Point3D.create(-14,-19,23);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'compact-closed-isometric.png'),1600,1100):raise RuntimeError('Closed screenshot failed')
    lid.isLightBulbOn=False;parent.isLightBulbOn=False
    b.component(PCB_NAME).opacity=.4
    cam=vp.camera;cam.viewOrientation=adsk.core.ViewOrientations.TopViewOrientation;cam.isFitView=True;vp.camera=cam;vp.fit()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'compact-central-pcb.png'),1600,1100):raise RuntimeError('PCB screenshot failed')
    b.component(PCB_NAME).opacity=1;lid.isLightBulbOn=True;parent.isLightBulbOn=True
    lid.transform2=old_pose
    if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Restore_User_Lid_Position_After_Compact_Review'
    lid.isGroundToParent=grounded;d.computeAll()
    if max(abs(x-y) for x,y in zip(old_pose.asArray(),lid.transform2.asArray()))>1e-6:raise RuntimeError('View operation failed to restore lid pose')
    cam=vp.camera;cam.target=adsk.core.Point3D.create(1,0,3);cam.eye=adsk.core.Point3D.create(-20,-25,27);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'compact-assembly-user-pose.png'),1600,1100):raise RuntimeError('Assembly screenshot failed')
    if not b.doc.save('Compact 150 x 100 x 60 mm enclosure; approved provisional 130 x 80 PCB; display and fit verified'):raise RuntimeError('Final save failed')
    path=os.path.join(FOLDER,'ZeroTrustUSB_150x100x60_EDITABLE.f3d')
    if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Editable export failed')
    result={'document':b.doc.name,'id':b.doc.dataFile.id,'saved':True,'editable_archive':path,'archive_bytes':os.path.getsize(path),'outside_mm':[150,100,60],'pcb_reference_mm':[130,80,1.6]}
    with open(os.path.join(FOLDER,'delivery.json'),'w') as f:json.dump(result,f,indent=2)
    print(json.dumps(result))
