import os,json
from build_wide import B,activate,adsk,FOLDER,RFID,check_health
from add_display import appearance
from add_rfid_cable_space import SPACE

def update():
    activate();b=B();d=b.d
    c=b.component('RFID_SideWall_MFRC522_UserPDF_59p9x39p7_DepthAndMountsUnverified')
    backup=os.path.join(FOLDER,'Before_RFID_2mm_Thickness_BACKUP.f3d')
    if not os.path.exists(backup) and not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
    if not b.doc.save('Checkpoint before user-reported 2 mm RFID body thickness'):raise RuntimeError('Checkpoint failed')
    b.p('rfid_body_thickness','2 mm','User reports module thickness 0.2 cm = 2 mm. Applied to simplified reader body; actual protruding pins/components and plug geometry remain unverified and are separately reserved.')
    b.p('rfid_connection_space_depth','10 mm','ASSUMED pin, plug and cable allowance depth retained independently of the user-reported 2 mm body. Actual header orientation is unverified.')
    # Keep the plug reservations thick enough while making the body/cradle thin.
    space=b.component(SPACE)
    changed=0
    for s in space.sketches:
        for dim in s.sketchDimensions:
            if dim.parameter.expression.replace(' ','')=='rfid_assumed_populated_depth':
                dim.parameter.expression='rfid_connection_space_depth';changed+=1
    if changed!=2:raise RuntimeError('Expected two connection-space depth dimensions')
    d.userParameters.itemByName('rfid_assumed_populated_depth').expression='rfid_body_thickness'
    d.userParameters.itemByName('rfid_assumed_populated_depth').comment='Legacy name retained for model compatibility. Reader body is 2 mm per user. Does not represent verified pin/plug or complete populated depth.'
    c.name=RFID;c.opacity=1
    c.bRepBodies.item(0).name='RFID_BODY_59p9x39p7x2mm_UserThickness_NoPinsModeled'
    c.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (Green)')
    c.features.extrudeFeatures.item(0).name='RFID_Documented_Face_USER_REPORTED_2mm_Body'
    # The right rear lip would enter the retained 10 mm connector allowance
    # after narrowing the cradle to the 2 mm body; suppress it reversibly.
    b.component('Enclosure_Base').features.extrudeFeatures.itemByName('PROVISIONAL_RFID_Right_Rear_Channel_Lip').isSuppressed=True
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    q=c.bRepBodies.item(0).boundingBox
    size=[(q.maxPoint.x-q.minPoint.x)*10,(q.maxPoint.z-q.minPoint.z)*10,(q.maxPoint.y-q.minPoint.y)*10]
    if any(abs(a-z)>.001 for a,z in zip(size,[59.9,39.7,2])):raise RuntimeError('Wrong RFID body dimensions')
    with open(os.path.join(FOLDER,'rfid-body-thickness.json'),'w') as f:json.dump({'body_face_and_thickness_mm':size,'thickness_source':'User reports 0.2 cm','connection_space_depth_mm':10,'extra_connector_length_mm':15,'extra_wire_length_mm':10,'appearance':'Opaque green for clarity, illustrative material only','right_rear_clip_suppressed_for_connector_access':True,'final_retention_and_populated_geometry_unverified':True},f,indent=2)
    print(json.dumps({'reader_body_mm':size,'opaque_green':True,'connection_allowance_retained':True}))

def show_and_save():
    b=B();d=b.d;vp=b.app.activeViewport
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
    display=next(o for o in b.root.occurrences if o.component.name.startswith('Adafruit2050_Display_'))
    space=next(o for o in b.root.occurrences if o.component.name==SPACE)
    # Leave a clear interior inspection view visible for the user. No pose changes.
    lid.isLightBulbOn=False;display.isLightBulbOn=False;space.isLightBulbOn=False
    b.component('PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified').opacity=.55
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(-10,24,24);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'rfid-green-2mm-interior.png'),1600,1100):raise RuntimeError('Image failed')
    # Close-up from the interior includes the full green face and its thin edge.
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,.5,3);cam.eye=adsk.core.Point3D.create(17,16,12);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=False;cam.viewExtents=9;vp.camera=cam;vp.refresh();adsk.doEvents()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'rfid-green-2mm-closeup.png'),1600,1100):raise RuntimeError('Close-up failed')
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(-10,24,24);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    for g in d.timeline.timelineGroups:g.isCollapsed=False
    if not b.doc.save('RFID body 59.9 x 39.7 x 2 mm per user, opaque green; 25 mm connection allowance retained; interior view shown'):raise RuntimeError('Save failed')
    path=os.path.join(FOLDER,'ZeroTrustUSB_150x120x60_RFID_PROVISIONAL_EDITABLE.f3d')
    if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Export failed')
    with open(os.path.join(FOLDER,'delivery.json'),'w') as f:json.dump({'document':b.doc.name,'saved':True,'archive':path,'bytes':os.path.getsize(path),'RFID_body_mm':[59.9,39.7,2],'shown_view':'Lid and display hidden; opaque green RFID; main PCB temporarily transparent for inspection','connection_space_hidden':True},f,indent=2)
    print(json.dumps({'saved':True,'document':b.doc.name,'reader_visible_interior':True,'editable_archive_bytes':os.path.getsize(path)}))
