"""Unscaled GPL community geometry, explicitly NOT the exact purchased module."""
import os,sys,json,math
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\wide-150x120x60')
from build_wide import B,activate,adsk,RFID,PCB,LCD,PARENT,check_health
FOLDER=os.path.dirname(__file__)
NAME='RFID_RC522_COMMUNITY_STEP_59p9x39p2_NOT_VERIFIED_SUNFOUNDER'

def add():
    activate();b=B();d=b.d
    if d.attributes.itemByName('RFID_Community_STEP','complete'):raise RuntimeError('Already imported')
    backup=os.path.join(FOLDER,'Before_Community_RFID_Import_BACKUP.f3d')
    if not os.path.exists(backup) and not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
    if not b.doc.save('Checkpoint before labelled community RC522 STEP reference import'):raise RuntimeError('Checkpoint save failed')
    if d.snapshots.hasPendingSnapshot:d.snapshots.add()
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');pose=lid.transform2.asArray();start=d.timeline.count
    b.p('rfid_community_model_x','rfid_origin_x','Placement of unscaled COMMUNITY model; not verified exact module.')
    b.p('rfid_community_model_y','rfid_origin_y+rfid_body_thickness/4','Community board 1.5 mm thick centred within user 2 mm reference along depth. Actual protruding pin geometry is community supplied.')
    b.p('rfid_community_model_z','rfid_origin_z+(rfid_documented_vertical_height+39.2 mm)/2','Community board height 39.2 mm centred within documented 39.7 mm envelope. No geometry scaling.')
    t=adsk.core.Matrix3D.create();t.translation=adsk.core.Vector3D.create(*[b.ev('rfid_community_model_'+a) for a in 'xyz'])
    occ=b.root.occurrences.addNewComponent(t);c=occ.component;c.name=NAME;occ.isGroundToParent=False
    if not b.app.importManager.importToTarget(b.app.importManager.createSTEPImportOptions(os.path.join(FOLDER,'rc522-rfid.step')),c):raise RuntimeError('STEP import failed')
    if c.occurrences.count!=1:raise RuntimeError('Unexpected imported STEP structure')
    child=occ.childOccurrences.item(0);child.component.name='SOURCE_RaspbianFrance_RC522_GPL3_BoardAndRightAngleHeader'
    r=adsk.core.Matrix3D.create();r.setToRotation(-math.pi/2,adsk.core.Vector3D.create(1,0,0),adsk.core.Point3D.create(t.translation.x,t.translation.y,t.translation.z))
    entities=adsk.core.ObjectCollection.create()
    for body in child.component.bRepBodies:entities.add(body)
    move=child.component.features.moveFeatures.createInput2(entities);move.defineAsFreeMove(r)
    child.component.features.moveFeatures.add(move).name='Rotate_COMMUNITY_Reference_To_SideWall_NoScaling'
    child.isGroundToParent=True
    base=b.component('Enclosure_Base');base_occ=next(o for o in b.root.occurrences if o.component==base)
    ji=base.jointOrigins.createInput(adsk.fusion.JointGeometry.createByPoint(base.originConstructionPoint))
    ji.offsetX=b.v('rfid_community_model_x');ji.offsetY=b.v('rfid_community_model_y');ji.offsetZ=b.v('rfid_community_model_z')
    origin=base.jointOrigins.add(ji);origin.name='COMMUNITY_RFID_Reference_Parametric_Origin';origin.isLightBulbOn=False
    source=adsk.fusion.JointGeometry.createByPoint(c.originConstructionPoint.createForAssemblyContext(occ))
    inp=b.root.joints.createInput(source,origin.createForAssemblyContext(base_occ));inp.setAsRigidJointMotion();inp.isFlipped=False
    b.root.joints.add(inp).name='COMMUNITY_RFID_Reference_Rigid_Mate_To_Base'
    d.computeAll()
    if max(abs(x-y) for x,y in zip(pose,lid.transform2.asArray()))>1e-6:raise RuntimeError('Existing lid pose changed')
    # Retain the user's 59.9 x 39.7 x 2 fit reference, hidden for display.
    next(o for o in b.root.occurrences if o.component.name==RFID).isLightBulbOn=False
    d.attributes.add('RFID_Community_STEP','complete','Unscaled RaspbianFrance GPL3 source. Width 39.2 differs from 39.7; PCB 1.5 differs from user 2; header unverified.')
    if check_health(d):raise RuntimeError(str(check_health(d)))
    # STEP import owns a native timeline group; do not create a crossing group.
    d.computeAll()
    print('Community RC522 STEP imported unscaled, attached parametrically; measured fit reference retained hidden.')

def verify():
    b=B();d=b.d;mgr=adsk.fusion.TemporaryBRepManager.get()
    occ=next(o for o in b.root.occurrences if o.component.name==NAME)
    if occ.childOccurrences.count!=1:raise RuntimeError('Unexpected assembly structure')
    child=occ.childOccurrences.item(0)
    # Root-context nested occurrence proxy supplies the full world transform.
    raw=child.component.bRepBodies.item(0);body=mgr.copy(raw);mgr.transform(body,child.transform2)
    def hit(a,z):
        v=mgr.copy(a)
        if not mgr.booleanOperation(v,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Intersection failed')
        return v.volume*1000 if v.faces.count else 0
    def shifted(source,x=0,y=0,z=0):
        v=mgr.copy(source);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(x,y,z);mgr.transform(v,m);return v
    def native(n):return b.component(n).bRepBodies.item(0)
    off=[b.ev('display_board_origin_'+a) for a in 'xyz']
    fixed={'base':native('Enclosure_Base'),'lid':native('Removable_Lid'),'main_pcb':native('PCB_Reference_PROVISIONAL_130x80_Mounts_Unverified'),'display_pcb':shifted(native(PCB),*off),'LCD':shifted(native(LCD),*off)}
    collisions=[{'component':n,'mm3':hit(body,z)} for n,z in fixed.items() if hit(body,z)>.001]
    if collisions:raise RuntimeError('Community model collision: '+str(collisions)+' bounds '+str([body.boundingBox.minPoint.asArray(),body.boundingBox.maxPoint.asArray()])+' child transform '+str(child.transform2.asArray())+' parent '+str(occ.transform2.asArray()))
    for lift in [.1,3,10,60]:
        if sum(hit(shifted(fixed[n],z=lift/10),body) for n in ['lid','display_pcb','LCD'])>.001:raise RuntimeError('Lid removal blocked by community model')
    q=body.boundingBox
    if abs(q.minPoint.y*10-3.5)>.001 or abs(q.minPoint.z*10-10.25)>.001:raise RuntimeError('Reference is not at the intended side-wall position')
    if abs((q.maxPoint.x-q.minPoint.x)*10-59.9)>.001 or abs((q.maxPoint.z-q.minPoint.z)*10-39.2)>.001:raise RuntimeError('Reference orientation/scale incorrect')
    result={'source':'https://github.com/RaspbianFrance/rfid-rc522','file':'rc522-rfid.step','license':'GPL-3.0','manufacturer_model':False,'exact_purchased_model_verified':False,'scaled':False,'community_board_mm':[59.9,39.2,1.5],'user_documented_reference_mm':[59.9,39.7,2],'community_overall_depth_mm':8.3,'board_width_difference_mm':.5,'board_thickness_difference_mm':.5,'header_geometry':'Community right-angle 8-pin header; physical match unverified','closed_bounds_mm':{'min':[q.minPoint.x*10,q.minPoint.y*10,q.minPoint.z*10],'max':[q.maxPoint.x*10,q.maxPoint.y*10,q.maxPoint.z*10]},'hidden_fit_reference_retained':True,'collisions':collisions,'lid_removal_clear':True,'timeline_messages':check_health(d),'other_modules_fit_unverified':True}
    with open(os.path.join(FOLDER,'placement-verification.json'),'w') as f:json.dump(result,f,indent=2)
    print(json.dumps(result))

def deliver():
    b=B();d=b.d;vp=b.app.activeViewport
    for c in d.allComponents:
        c.isOriginFolderLightBulbOn=False;c.isJointsFolderLightBulbOn=False
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid');display=next(o for o in b.root.occurrences if o.component.name==PARENT)
    vis=[lid.isLightBulbOn,display.isLightBulbOn];lid.isLightBulbOn=False;display.isLightBulbOn=False
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(7.5,6,3);cam.eye=adsk.core.Point3D.create(22,25,24);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'community-rfid-in-enclosure.png'),1600,1100):raise RuntimeError('Image failed')
    lid.isLightBulbOn=vis[0];display.isLightBulbOn=vis[1]
    cam=vp.camera;cam.isSmoothTransition=False;cam.target=adsk.core.Point3D.create(1,0,3);cam.eye=adsk.core.Point3D.create(-20,-25,27);cam.upVector=adsk.core.Vector3D.create(0,0,1);cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
    for g in d.timeline.timelineGroups:g.isCollapsed=False
    if not b.doc.save('Add unscaled GPL community RC522 STEP reference; not exact SunFounder, 2 mm fit reference retained; lid visible'):raise RuntimeError('Save failed')
    path=os.path.join(FOLDER,'ZeroTrustUSB_Community_RFID_Reference_EDITABLE.f3d')
    if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Export failed')
    with open(os.path.join(FOLDER,'delivery.json'),'w') as f:json.dump({'document':b.doc.name,'id':b.doc.dataFile.id,'saved':True,'archive':path,'bytes':os.path.getsize(path),'lid_visibility_restored':vis,'not_exact_manufacturer_model':True},f,indent=2)
    print(json.dumps({'saved':True,'document':b.doc.name,'archive_bytes':os.path.getsize(path)}))
