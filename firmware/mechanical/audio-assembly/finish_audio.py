import os,json,math
from build_audio import AudioBuilder,adsk,FOLDER,AMP,SPEAKER,BAR,PCB,LCD,PARENT,check_health,amp_points,speaker_points,activate

def verify():
    activate();b=AudioBuilder();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get()
    # Seat the listing-based speaker envelope directly on its ledge.
    ledge=b.component('Enclosure_Base').features.extrudeFeatures.itemByName('MiniSpeaker_Provisional_Bottom_Ledge')
    ledge.extentOne.distance.expression='1.8 mm';d.computeAll()
    def native(name):return b.component(name).bRepBodies.item(0)
    def copy(source,matrix=None):
        q=mgr.copy(source)
        if matrix:mgr.transform(q,matrix)
        return q
    def shift(source,x=0,y=0,z=0):
        m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);return copy(source,m)
    def rootbody(name):
        o=next(o for o in b.root.occurrences if o.component.name==name)
        if o.component.bRepBodies.count:return copy(o.component.bRepBodies.item(0),o.transform2)
        child=o.childOccurrences.item(0);return copy(child.component.bRepBodies.item(0),child.transform2)
    def hit(a,z):
        q=mgr.copy(a)
        if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection failed')
        return q.volume*1000 if q.faces.count else 0
    def cyl(x,y,z1,z2,diam):return mgr.createCylinderOrCone(adsk.core.Point3D.create(x,y,z1),diam/2,adsk.core.Point3D.create(x,y,z2),diam/2)
    rf=next(o.component.name for o in b.root.occurrences if o.component.name.startswith('RFID_RC522_COMMUNITY'))
    off=[b.ev('display_board_origin_'+a) for a in 'xyz']
    physical={'base':native('Enclosure_Base'),'lid':native('Removable_Lid'),'central_pcb':native('PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified'),'display_pcb':shift(native(PCB),*off),'lcd':shift(native(LCD),*off),'rfid':rootbody(rf),'amplifier':rootbody(AMP),'speaker':rootbody(SPEAKER),'speaker_retainer':rootbody(BAR)}
    amp=physical['amplifier'].boundingBox
    actual=[(amp.maxPoint.x-amp.minPoint.x)*10,(amp.maxPoint.y-amp.minPoint.y)*10,(amp.maxPoint.z-amp.minPoint.z)*10]
    if any(abs(x-y)>.001 for x,y in zip(actual,[24.13,15.24,3.1])):raise RuntimeError('Manufacturer amp model placement/scale changed')
    collisions=[]
    for i,(name,a) in enumerate(physical.items()):
        for other,z in list(physical.items())[i+1:]:
            volume=hit(a,z)
            if volume>.001:collisions.append({'a':name,'b':other,'mm3':volume})
    if collisions:raise RuntimeError('Assembly collision: '+str(collisions))
    screws=[]
    for kind,points in [('amp',amp_points()),('speaker',speaker_points())]:
        bearing=b.ev('amp_z+amp_board_thickness') if kind=='amp' else b.ev('speaker_z+speaker_height+0.3 mm+speaker_retainer_thickness')
        top=b.ev('amp_z') if kind=='amp' else b.ev('speaker_z+speaker_height+0.3 mm')
        engagement=top-(bearing-b.ev('audio_screw_length'))
        for i,(x,y) in enumerate(points,1):
            name='PAM8302_M2x6_Screw_'+str(i)+'_NOMINAL_NO_THREADS' if kind=='amp' else 'MiniSpeaker_Retainer_M2x6_Screw_'+str(i)+'_NOMINAL_NO_THREADS'
            screw=rootbody(name);expected=math.pi*((b.ev('audio_screw_diameter')/2)**2-(b.ev('audio_pilot_diameter')/2)**2)*engagement*1000
            receiving=hit(screw,physical['base']);others=sum(hit(screw,z) for n,z in physical.items() if n!='base')
            driver=cyl(b.ev(x),b.ev(y),bearing+b.ev('audio_screw_head_height')+.001,b.ev('closed_height')+.2,b.ev('audio_driver_diameter') if d.userParameters.itemByName('audio_driver_diameter') else .4)
            driver_hits=sum(hit(driver,physical[n]) for n in ['base','central_pcb','amplifier','speaker','speaker_retainer','rfid'])
            if abs(receiving-expected)>.001 or others>.001 or driver_hits>.001:raise RuntimeError('Fastener check '+str([name,receiving,expected,others,driver_hits]))
            screws.append({'name':name,'center_mm':[b.ev(x)*10,b.ev(y)*10],'engagement_mm':engagement*10,'intentional_pilot_annulus_mm3':receiving,'other_intersections_mm3':others,'driver_intersections_mm3':driver_hits})
    lifts=[]
    for lift in [.1,3,10,60]:
        v=sum(hit(shift(physical[n],z=lift/10),physical[k]) for n in ['lid','display_pcb','lcd'] for k in ['base','central_pcb','rfid','amplifier','speaker','speaker_retainer'])
        if v>.001:raise RuntimeError('Lid removal obstructed')
        lifts.append({'lift_mm':lift,'collision_mm3':v})
    bottom=b.ev('floor_thickness+pcb_underside_clearance');top=b.ev('closed_height')+.2
    obb=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(b.ev('outside_length')/2,b.ev('outside_width')/2,(bottom+top)/2),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),b.ev('pcb_length'),b.ev('pcb_width'),top-bottom)
    sweep=mgr.createBox(obb);pcb_hits=sum(hit(sweep,physical[n]) for n in ['base','rfid','amplifier','speaker','speaker_retainer'])
    if pcb_hits>.001:raise RuntimeError('Central PCB removal blocked')
    for lift in [.1,3,10,35]:
        v=sum(hit(shift(physical['amplifier'],z=lift/10),physical[k]) for k in ['base','central_pcb','speaker','speaker_retainer','rfid'])
        if v>.001:raise RuntimeError('Amp removal blocked after its screws/lid removed')
        v=sum(hit(shift(physical['speaker_retainer'],z=lift/10),physical[k]) for k in ['base','central_pcb','speaker','amplifier','rfid'])
        if v>.001:raise RuntimeError('Retainer removal blocked')
        v=sum(hit(shift(physical['speaker'],z=lift/10),physical[k]) for k in ['base','central_pcb','amplifier','rfid'])
        if v>.001:raise RuntimeError('Speaker removal blocked after retainer removed')
    # Conservative installed amplifier connector/adjustment volume, not geometry.
    amp_clear=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(b.ev('amp_x')+1.2065,b.ev('amp_y')+.762,b.ev('amp_z')+.31+.6),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),2.413,1.524,1.2)
    if sum(hit(mgr.createBox(amp_clear),physical[k]) for k in ['lid','central_pcb','display_pcb','lcd','speaker','speaker_retainer','rfid'])>.001:raise RuntimeError('Reserved amplifier connector height obstructed')
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
    before=json.load(open(os.path.join(FOLDER,'pre-audio-state.json')))
    if max(abs(x-y) for x,y in zip(before['lid_pose'],lid.transform2.asArray()))>1e-6:raise RuntimeError('User lid position changed')
    if check_health(d):raise RuntimeError(str(check_health(d)))
    b.report('validation.json',{'outside_mm':[150,120,60],'amplifier_manufacturer_STEP':True,'amp_native_envelope_mm':actual,'amp_origin_mm':[b.ev('amp_'+a)*10 for a in 'xyz'],'amp_mount_coordinates_board_mm':[[21.59,2.286],[21.59,12.954]],'amp_STEP_mount_drill_mm':2.54,'amp_Eagle_mount_drill_mm':2.2,'amp_screw_diameter_mm':2,'speaker_ASIN':'B0D7SC3ZFG','speaker_listing_envelope_mm':[15,10,3.5],'speaker_manufacturer_STEP_found':False,'speaker_is_simplified_envelope':True,'speaker_origin_mm':[b.ev('speaker_'+a)*10 for a in 'xyz'],'speaker_mounting_holes_invented':False,'audio_fastener_checks':screws,'solid_collisions':collisions,'lid_removal':lifts,'pcb_swept_volume_collision_mm3':pcb_hits,'amp_speaker_retainer_removal_clear':True,'reserved_amp_height_above_STEP_mm':12,'installed_connector_geometry_verified':False,'speaker_grille_and_clamping_provisional':True,'audio_performance_tested':False,'lid_pose_preserved':True,'timeline_messages':check_health(d)})
    print(json.dumps({'verified':True,'modeled_collisions':collisions,'audio_screws_checked':len(screws),'PCB_lid_audio_removal_clear':True,'timeline_messages':check_health(d)}))

def deliver():
    b=AudioBuilder();d=b.d;vp=b.app.activeViewport
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');display=next(o for o in b.root.occurrences if o.component.name==PARENT)
    original=[lid.isLightBulbOn,display.isLightBulbOn];lid.isLightBulbOn=False;display.isLightBulbOn=False
    for c in d.allComponents:
        c.isOriginFolderLightBulbOn=False;c.isJointsFolderLightBulbOn=False
        for s in c.sketches:s.isVisible=False
        for p in c.constructionPlanes:p.isLightBulbOn=False
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(-10,-18,23);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'audio-interior.png'),1600,1100):raise RuntimeError('Screenshot failed')
    cam=vp.camera;cam.isSmoothTransition=False;cam.viewOrientation=adsk.core.ViewOrientations.TopViewOrientation;cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'audio-top.png'),1600,1100):raise RuntimeError('Top screenshot failed')
    lid.isLightBulbOn=original[0];display.isLightBulbOn=original[1]
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(1,0,3);cam.eye=adsk.core.Point3D.create(-20,-25,27);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    for g in d.timeline.timelineGroups:g.isCollapsed=False
    if not b.doc.save('Adafruit PAM8302 manufacturer STEP, two screw mounts, selected mini-speaker listing model, removable two-screw retainer and sound slots; modeled fit checked'):raise RuntimeError('Save failed')
    path=os.path.join(FOLDER,'ZeroTrustUSB_Audio_Assembly_EDITABLE.f3d')
    if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Export failed')
    b.report('delivery.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'saved':True,'archive':path,'bytes':os.path.getsize(path),'speaker_choice':'smaller first listing for short notification tones','speaker_geometry_simplified':True,'lid_and_display_visibility_restored':original})
    print(json.dumps({'saved':True,'document':b.doc.name,'archive_bytes':os.path.getsize(path)}))
