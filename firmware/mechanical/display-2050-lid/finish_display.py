import os,json,math
from add_display import B,PCB,LCD,PARENT,FOLDER,mounts,check_health,adsk

def finish():
    b=B();d=b.d;root=b.root;mgr=adsk.fusion.TemporaryBRepManager.get()
    lid_occ=next(o for o in root.occurrences if o.component.name=='Removable_Lid')
    parent=next(o for o in root.occurrences if o.component.name==PARENT)
    lid_pose=lid_occ.transform2.asArray()
    def body(name):return b.component(name).bRepBodies.item(0)
    def translated(source,x=0,y=0,z=0):
        q=mgr.copy(source);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);mgr.transform(q,m);return q
    def intersect(a,z):
        q=mgr.copy(a)
        if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection failed')
        return q.volume*1000 if q.faces.count else 0
    def cyl(x,y,z1,z2,diam):return mgr.createCylinderOrCone(adsk.core.Point3D.create(x,y,z1),diam/2,adsk.core.Point3D.create(x,y,z2),diam/2)
    original=d.userParameters.itemByName('display_board_origin_x').expression
    d.userParameters.itemByName('display_board_origin_x').expression='('+original+')+1 mm';d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    expected=adsk.core.Point3D.create(b.ev('display_board_origin_x'),b.ev('display_board_origin_y'),b.ev('display_board_origin_z'));expected.transformBy(lid_occ.transform2)
    t=parent.transform2.translation
    if expected.distanceTo(adsk.core.Point3D.create(t.x,t.y,t.z))>1e-5:raise RuntimeError('Parametric joint did not follow dimension change')
    d.userParameters.itemByName('display_board_origin_x').expression=original;d.computeAll()
    if max(abs(x-y) for x,y in zip(lid_pose,lid_occ.transform2.asArray()))>1e-6:raise RuntimeError('Lid pose changed during parameter verification')
    offset=[b.ev('display_board_origin_'+a) for a in 'xyz']
    bodies={'base':body('Enclosure_Base'),'lid':body('Removable_Lid'),'central_PCB':body('PCB_Reference_PROVISIONAL_160x100_Mounts_Unverified'),'display_PCB':translated(body(PCB),*offset),'LCD':translated(body(LCD),*offset)}
    collisions=[]
    for i,(name,a) in enumerate(bodies.items()):
        for other,z in list(bodies.items())[i+1:]:
            v=intersect(a,z)
            if v>0.001:collisions.append({'a':name,'b':other,'mm3':v})
    if collisions:raise RuntimeError(str(collisions))
    screws=[]
    for xx,yy in mounts():
        x,y=b.ev(xx),b.ev(yy);bearing=offset[2];length=b.ev('display_screw_length')
        shank=cyl(x,y,bearing,bearing+length,.25);head=cyl(x,y,bearing-.15,bearing,.45)
        engagement=length-b.ev('display_pcb_thickness')
        expected=math.pi*((.25/2)**2-(b.ev('display_pilot_diameter')/2)**2)*engagement*1000
        measured=intersect(shank,bodies['lid'])
        others=sum(intersect(shank,z) for n,z in bodies.items() if n!='lid')
        heads=sum(intersect(head,z) for z in bodies.values())
        if abs(measured-expected)>.001 or others>.001 or heads>.001:raise RuntimeError('Display screw interference')
        screws.append({'center_mm':[x*10,y*10],'engagement_mm':engagement*10,'intentional_thread_annulus_mm3':measured,'head_collision_mm3':heads,'other_shank_collision_mm3':others})
    lifts=[]
    for lift in [.1,3,10]:
        v=sum(intersect(translated(bodies[n],z=lift/10),bodies[k]) for n in ['lid','display_PCB','LCD'] for k in ['base','central_PCB'])
        if v>.001:raise RuntimeError('Removal collision')
        lifts.append({'lift_mm':lift,'collision_mm3':v})
    pre=json.load(open(os.path.join(FOLDER,'pre-display-state.json')))
    if b.component('Enclosure_Base').features.count!=pre['base_features'] or b.component('PCB_Reference_PROVISIONAL_160x100_Mounts_Unverified').features.count!=pre['main_pcb_features']:raise RuntimeError('Original component features changed')
    if check_health(d):raise RuntimeError(str(check_health(d)))
    b.report('validation.json',{'history_enabled':True,'timeline_messages':check_health(d),'closed_alignment_collisions':collisions,'display_fasteners':screws,'lid_assembly_lift_checks':lifts,'parameter_edit_restore_passed':True,'user_lid_pose_preserved':True,'source_based_not_manufacturer_STEP':True,'mounting_pitch_mm':[91.44,60.96],'mounting_hole_diameter_mm':3,'board_outline_bounds_mm':[96.52,66.04],'unverified_stack':{'pcb_thickness_mm':2,'panel_gap_mm':.3,'front_recess_mm':1.4},'sketch_constraints':[{'component':c.name,'sketch':s.name,'fully_constrained':s.isFullyConstrained} for c in d.allComponents for s in c.sketches]})
    for c in d.allComponents:
        c.isOriginFolderLightBulbOn=False;c.isJointsFolderLightBulbOn=False
        for s in c.sketches:s.isVisible=False
        for p in c.constructionPlanes:p.isLightBulbOn=False
    for group in d.timeline.timelineGroups:group.isCollapsed=False
    vp=b.app.activeViewport
    original_visibility={o.component.name:o.isLightBulbOn for o in root.occurrences}
    for o in root.occurrences:o.isLightBulbOn=o.component.name in ['Removable_Lid',PARENT]
    target=adsk.core.Point3D.create(11,9.25,7.5);target.transformBy(lid_occ.transform2)
    cam=vp.camera;cam.target=target;cam.eye=adsk.core.Point3D.create(target.x-12,target.y-16,target.z+28);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'display-lid-isometric.png'),1600,1100):raise RuntimeError('Screenshot failed')
    for o in root.occurrences:o.isLightBulbOn=original_visibility[o.component.name]
    cam=vp.camera;cam.eye=adsk.core.Point3D.create(-25,-30,40);cam.target=adsk.core.Point3D.create(5,3,5);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'display-and-enclosure.png'),1600,1100):raise RuntimeError('Assembly screenshot failed')
    if not b.doc.save('Source-based Adafruit 2050 fitted to lid; parametric opening, bosses, rigid mate and clearances verified'):raise RuntimeError('Save failed')
    path=os.path.join(FOLDER,'ZeroTrustUSB_Display_On_Lid_SOURCE_BASED.f3d')
    if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Archive failed')
    b.report('delivery.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'save_succeeded':True,'editable_export':path,'export_bytes':os.path.getsize(path),'lid_pose_preserved':True})
    print(json.dumps({'document':b.doc.name,'verified':True,'archive_bytes':os.path.getsize(path)}))
