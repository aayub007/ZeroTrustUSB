"""Provisional right-edge connection allowance, not a model of actual pins."""
import os,json
from build_wide import B,activate,adsk,FOLDER,RFID,check_health,PCB,LCD

SPACE='RFID_CONNECTOR_AND_WIRE_SPACE_PROVISIONAL_RightEdgeExit'

def add():
    activate();b=B();d=b.d
    if d.attributes.itemByName('RFID_Connection_Space','complete'):raise RuntimeError('Already complete')
    backup=os.path.join(FOLDER,'Before_RFID_Connection_Space_BACKUP.f3d')
    if not os.path.exists(backup) and not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
    if not b.doc.save('Checkpoint before provisional RFID connector and wire allowance'):raise RuntimeError('Checkpoint failed')
    start=d.timeline.count
    for n,e in [('rfid_connector_extra_length','15 mm'),('rfid_wire_access_extra_length','10 mm')]:b.p(n,e,'ASSUMED allowance beyond right (+X) edge of RFID module for pin/header/plug and wire access. Actual header position/orientation and cable dimensions are UNVERIFIED; this is not a pin model. Change after checking physical assembly.')
    # This full-height reservation avoids inventing a header pin position.
    c=b.newcomponent(SPACE);c.opacity=.22
    b.box(c,'ASSUMED_Header_And_Plug_15mm_Allowance','rfid_origin_x+rfid_documented_length','rfid_origin_y','rfid_origin_z','rfid_connector_extra_length','rfid_assumed_populated_depth','rfid_documented_vertical_height')
    b.box(c,'ASSUMED_Wire_And_Plug_Access_10mm_Allowance','rfid_origin_x+rfid_documented_length+rfid_connector_extra_length','rfid_origin_y','rfid_origin_z','rfid_wire_access_extra_length','rfid_assumed_populated_depth','rfid_documented_vertical_height')
    for q in c.bRepBodies:q.name='REFERENCE_ONLY_'+q.name
    occ=next(o for o in b.root.occurrences if o.component==c);occ.isGroundToParent=True
    # The old right end wall crossed the new connector reservation. Suppress
    # it reversibly; the bottom ledge and rear edge lip remain provisional.
    f=b.component('Enclosure_Base').features.extrudeFeatures.itemByName('PROVISIONAL_RFID_Right_Side_Channel')
    f.isSuppressed=True
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    b.stage(start,'07 - PROVISIONAL RFID header, plug and wire access allowance')
    d.attributes.add('RFID_Connection_Space','complete','15 mm plug plus 10 mm wire access, assumed +X edge exit')
    print('Added 25 mm provisional connection allowance; board remains 59.9 x 39.7 mm.')

def verify():
    b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get()
    def shift(source,x=0,y=0,z=0):
        q=mgr.copy(source);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);mgr.transform(q,m);return q
    def hit(a,z):
        q=mgr.copy(a)
        if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection failed')
        return q.volume*1000 if q.faces.count else 0
    def body(n):return b.component(n).bRepBodies.item(0)
    offset=[b.ev('display_board_origin_'+a) for a in 'xyz']
    bodies={'base':body('Enclosure_Base'),'lid':body('Removable_Lid'),'pcb':body('PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified'),'display_pcb':shift(body(PCB),*offset),'lcd':shift(body(LCD),*offset),'rfid':body(RFID)}
    reservation=list(b.component(SPACE).bRepBodies)
    collisions=[]
    for i,q in enumerate(reservation):
        for name,z in bodies.items():
            v=hit(q,z)
            if v>.001:collisions.append({'reservation':i,'component':name,'mm3':v})
    if collisions:raise RuntimeError(str(collisions))
    # Straight withdrawal of an assumed plug along +X must also clear the
    # removed end wall and corner bosses while the lid is removed.
    unplug=[]
    for mm in [0,5,10]:
        q=shift(reservation[0],x=mm/10);v=sum(hit(q,bodies[k]) for k in ['base','pcb','rfid'])
        if v>.001:raise RuntimeError('Provisional plug withdrawal blocked')
        unplug.append({'travel_mm':mm,'collision_mm3':v})
    result={'reader_face_mm':[59.9,39.7],'assumed_populated_depth_mm':10,'assumed_header_and_plug_extra_length_mm':15,'assumed_wire_access_extra_length_mm':10,'total_longitudinal_envelope_mm':84.9,'assumed_connector_exit':'+X / right edge, full-height band; actual pins unverified','board_position_and_size_unchanged':True,'case_outside_mm':[150,120,60],'connection_space_bounds_mm':{'min':[104.95,4,10],'max':[129.95,14,49.7]},'space_to_right_inner_wall_mm':17.05,'unplug_tests':unplug,'collisions':collisions,'right_channel_suppressed_for_access':True,'final_board_retention_unverified':True,'timeline_messages':check_health(d)}
    if d.userParameters.itemByName('rfid_body_thickness'):
        result.pop('assumed_populated_depth_mm',None);result.pop('board_position_and_size_unchanged',None)
        result['user_reported_reader_body_thickness_mm']=b.ev('rfid_body_thickness')*10
        result['assumed_connection_space_depth_mm']=b.ev('rfid_connection_space_depth')*10
        result['reader_face_dimensions_unchanged']=True
    with open(os.path.join(FOLDER,'rfid-connection-space.json'),'w') as f:json.dump(result,f,indent=2)
    print(json.dumps({'connection_allowance_clear':True,'extra_mm':25,'board_unchanged':True,'timeline_messages':check_health(d)}))

def screenshot():
    b=B();vp=b.app.activeViewport
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
    display=next(o for o in b.root.occurrences if o.component.name.startswith('Adafruit2050_Display_'))
    old=[lid.isLightBulbOn,display.isLightBulbOn];camera=vp.camera
    lid.isLightBulbOn=False;display.isLightBulbOn=False
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(-10,24,24);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'rfid-connector-wire-allowance.png'),1600,1100):raise RuntimeError('Image failed')
    lid.isLightBulbOn=old[0];display.isLightBulbOn=old[1];vp.camera=camera;vp.refresh()
    # Keep this nonphysical reservation hidden in the normal saved view.
    next(o for o in b.root.occurrences if o.component.name==SPACE).isLightBulbOn=False
    if not b.doc.save('RFID documented 59.9 x 39.7 mm; separate assumed 15 mm plug plus 10 mm wire space; clearances checked'):raise RuntimeError('Save failed')
    path=os.path.join(FOLDER,'ZeroTrustUSB_150x120x60_RFID_PROVISIONAL_EDITABLE.f3d')
    if not b.d.exportManager.execute(b.d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Export failed')
    with open(os.path.join(FOLDER,'delivery.json'),'w') as f:json.dump({'document':b.doc.name,'id':b.doc.dataFile.id,'saved':True,'archive':path,'bytes':os.path.getsize(path),'rfid_connection_space_extra_mm':25,'connection_geometry_unverified':True},f,indent=2)
    print(json.dumps({'saved':True,'document':b.doc.name,'archive_bytes':os.path.getsize(path)}))
