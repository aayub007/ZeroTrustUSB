import os,json,math
from route_speaker_wires import AudioBuilder,activate,adsk,FOLDER,AMP,SPEAKER,BAR,TERMINAL,RED,BLACK,TIE,check_health
from build_audio import PCB,LCD,PARENT

def validate():
    activate();b=AudioBuilder();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get()
    def copy(body,m=None):
        q=mgr.copy(body)
        if m:mgr.transform(q,m)
        return q
    def shift(body,x=0,y=0,z=0):
        m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);return copy(body,m)
    def rootbodies(name):
        o=next(o for o in b.root.occurrences if o.component.name==name)
        if o.component.bRepBodies.count:return [copy(q,o.transform2) for q in o.component.bRepBodies]
        return [copy(q,child.transform2) for child in o.childOccurrences for q in child.component.bRepBodies]
    def native(name):return b.component(name).bRepBodies.item(0)
    def hit(a,z):
        q=mgr.copy(a)
        if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection failed')
        return q.volume*1000 if q.faces.count else 0
    def cyl(x,y,z1,z2,diam):return mgr.createCylinderOrCone(adsk.core.Point3D.create(x,y,z1),diam/2,adsk.core.Point3D.create(x,y,z2),diam/2)
    off=[b.ev('display_board_origin_'+a) for a in 'xyz']
    rf=next(o.component.name for o in b.root.occurrences if o.component.name.startswith('RFID_RC522_COMMUNITY'))
    parts={'base':[native('Enclosure_Base')],'lid':[native('Removable_Lid')],'central_pcb':[native('PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified')],'display_pcb':[shift(native(PCB),*off)],'lcd':[shift(native(LCD),*off)],'rfid':rootbodies(rf),'amp':rootbodies(AMP),'speaker':rootbodies(SPEAKER),'speaker_retainer':rootbodies(BAR),'terminal':rootbodies(TERMINAL),'red':rootbodies(RED),'black':rootbodies(BLACK),'tie':rootbodies(TIE)}
    collisions=[]
    for i,(n,aa) in enumerate(parts.items()):
        for other,bb in list(parts.items())[i+1:]:
            v=sum(hit(a,z) for a in aa for z in bb)
            if v>.001:collisions.append({'a':n,'b':other,'mm3':v})
    if collisions:raise RuntimeError('Harness assembly collision '+str(collisions))
    # Explicit tool checks include the newly represented terminal and wires.
    from build_audio import amp_points,speaker_points
    fasteners=[]
    for kind,points in [('amp',amp_points()),('speaker',speaker_points())]:
        bearing=b.ev('amp_z+amp_board_thickness') if kind=='amp' else b.ev('speaker_z+speaker_height+0.3 mm+speaker_retainer_thickness')
        receiving_top=b.ev('amp_z') if kind=='amp' else b.ev('speaker_z+speaker_height+0.3 mm')
        engagement=receiving_top-bearing+b.ev('audio_screw_length')
        for i,(xx,yy) in enumerate(points,1):
            name='PAM8302_M2x6_Screw_'+str(i)+'_NOMINAL_NO_THREADS' if kind=='amp' else 'MiniSpeaker_Retainer_M2x6_Screw_'+str(i)+'_NOMINAL_NO_THREADS'
            screw=rootbodies(name)[0]
            intended=math.pi*((b.ev('audio_screw_diameter')/2)**2-(b.ev('audio_pilot_diameter')/2)**2)*engagement*1000
            basehit=hit(screw,parts['base'][0]);others=sum(hit(screw,z) for n,bb in parts.items() if n!='base' for z in bb)
            tool=cyl(b.ev(xx),b.ev(yy),bearing+b.ev('audio_screw_head_height')+.001,b.ev('closed_height')+.2,b.ev('audio_driver_diameter'))
            # Lid and display assembly are removed for these internal screws.
            toolhits=sum(hit(tool,z) for n,bb in parts.items() if n not in ['lid','display_pcb','lcd'] for z in bb)
            if abs(basehit-intended)>.001 or others>.001 or toolhits>.001:raise RuntimeError('Updated fastener/tool interference '+str([name,basehit,intended,others,toolhits]))
            fasteners.append({'name':name,'engagement_mm':engagement*10,'other_solid_interference_mm3':others,'3mm_driver_interference_mm3':toolhits})
    lifts=[]
    for lift in [.1,3,10,60]:
        v=sum(hit(shift(a,z=lift/10),z) for n in ['lid','display_pcb','lcd'] for a in parts[n] for k,bb in parts.items() if k not in ['lid','display_pcb','lcd'] for z in bb)
        if v>.001:raise RuntimeError('Wired lid removal blocked')
        lifts.append({'lift_mm':lift,'collision_mm3':v})
    low=b.ev('floor_thickness+pcb_underside_clearance');high=b.ev('closed_height')+.2
    box=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(b.ev('outside_length')/2,b.ev('outside_width')/2,(low+high)/2),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),b.ev('pcb_length'),b.ev('pcb_width'),high-low)
    pcb_sweep=mgr.createBox(box);v=sum(hit(pcb_sweep,z) for n,bb in parts.items() if n not in ['lid','display_pcb','lcd','central_pcb'] for z in bb)
    if v>.001:raise RuntimeError('Wires obstruct central PCB removal')
    red=max(parts['red'],key=lambda x:x.volume);black=max(parts['black'],key=lambda x:x.volume)
    separation=b.app.measureManager.measureMinimumDistance(red,black).value*10
    paths=json.load(open(os.path.join(FOLDER,'harness-paths.json')))
    state=json.load(open(os.path.join(FOLDER,'pre-harness-state.json')));lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
    if max(abs(x-y) for x,y in zip(state['lid_pose'],lid.transform2.asArray()))>1e-6:raise RuntimeError('User lid pose changed')
    if check_health(d):raise RuntimeError(str(check_health(d)))
    b.report('harness-validation.json',{'solid_collisions':collisions,'wire_to_wire_minimum_gap_mm':separation,'nominal_available_wire_length_mm':80,'routes':paths['leads'],'speaker_right_boss_offset_mm':8,'right_boss_center_mm':[93,114.3],'amplifier_speaker_head_diameter_mm':3.5,'driver_diameter_mm':3,'amp_terminal_source_footprint_mm':[7,7],'terminal_height_and_ports_assumed':True,'audio_fasteners':fasteners,'lid_lifts':lifts,'central_pcb_swept_volume_collision_mm3':v,'user_lid_pose_preserved':True,'tie_is_visual_representation_only':True,'speaker_terminals_and_frame_unmeasured':True,'wire_diameter_unmeasured':True,'fabrication_ready':False,'remaining_fit_checks':['Speaker frame/tabs, cable exit and holder contact must be measured.','Wire insulation OD, actual bend limits and final stripped length must be measured.','Installed output terminal height/ports and M2 head dimensions must match the model.','FDM fit and speaker acoustic performance must be tested.'],'timeline_messages':check_health(d)})
    print(json.dumps({'modeled_fit_passed':True,'wire_gap_mm':separation,'timeline_messages':check_health(d),'fabrication_ready':False}))

def deliver():
    b=AudioBuilder();d=b.d;vp=b.app.activeViewport
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');display=next(o for o in b.root.occurrences if o.component.name==PARENT)
    vis=[lid.isLightBulbOn,display.isLightBulbOn];lid.isLightBulbOn=False;display.isLightBulbOn=False
    for c in d.allComponents:
        c.isOriginFolderLightBulbOn=False;c.isJointsFolderLightBulbOn=False
        for s in c.sketches:s.isVisible=False
        for p in c.constructionPlanes:p.isLightBulbOn=False
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(6.2,11,1.7);cam.eye=adsk.core.Point3D.create(5,4,15);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=10;vp.camera=cam;vp.refresh();adsk.doEvents()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'speaker-wiring-closeup.png'),1800,1200):raise RuntimeError('Close-up failed')
    cam=vp.camera;cam.isSmoothTransition=False;cam.viewOrientation=adsk.core.ViewOrientations.TopViewOrientation;cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'speaker-wiring-top.png'),1600,1100):raise RuntimeError('Top view failed')
    lid.isLightBulbOn=vis[0];display.isLightBulbOn=vis[1]
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(1,0,3);cam.eye=adsk.core.Point3D.create(-20,-25,27);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    for g in d.timeline.timelineGroups:g.isCollapsed=False
    if not b.doc.save('Realistic native speaker leads, source-footprint terminal, smooth service loop, wire guide/tie and revised mounts; unmeasured interfaces remain provisional'):raise RuntimeError('Save failed')
    path=os.path.join(FOLDER,'ZeroTrustUSB_Audio_Wiring_REVIEW_EDITABLE.f3d')
    if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Export failed')
    b.report('harness-delivery.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'saved':True,'archive':path,'bytes':os.path.getsize(path),'lid_visibility_restored':vis,'fabrication_ready':False,'electrical_CAD_and_firmware_unchanged':True})
    print(json.dumps({'saved':True,'document':b.doc.name,'editable_archive_bytes':os.path.getsize(path)}))
