"""Validate and deliver only the three-component rebuild."""
import sys, os, json, math
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\simple-rebuild-20261023')
from rebuild_simple import SimpleBuilder, FOLDER, lid_points, pcb_points, adsk

def health(d):
    return [{'component':c.name,'feature':f.name,'message':f.errorOrWarningMessage} for c in d.allComponents for f in c.features if f.errorOrWarningMessage]

def bounds(body):
    q=body.boundingBox
    return {'min_mm':[q.minPoint.x*10,q.minPoint.y*10,q.minPoint.z*10],'max_mm':[q.maxPoint.x*10,q.maxPoint.y*10,q.maxPoint.z*10]}

def validate():
    b=SimpleBuilder();d=b.d;b.p('lid_driver_diameter','4 mm','ASSUMED driver shaft for recessed lid screws; verify actual hex driver.');d.computeAll()
    expected=['Enclosure_Base','Removable_Lid','PCB_Reference_PROVISIONAL_160x100_Mounts_Unverified']
    actual=[o.component.name for o in b.root.occurrences]
    if sorted(expected)!=sorted(actual):raise RuntimeError('Unexpected components: '+str(actual))
    if sum(c.joints.count for c in d.allComponents):raise RuntimeError('Old joints remain')
    if health(d):raise RuntimeError(str(health(d)))
    # Perturb existing parameters, then restore their expressions before evaluating fit.
    original={n:d.userParameters.itemByName(n).expression for n in ['wall_thickness','lid_fit_clearance','pcb_length']}
    for n,e in [('wall_thickness','3.2 mm'),('lid_fit_clearance','0.35 mm'),('pcb_length','162 mm')]:d.userParameters.itemByName(n).expression=e
    d.computeAll();changed_health=health(d)
    changed_pcb=bounds(b.component(expected[2]).bRepBodies.item(0))
    for n,e in original.items():d.userParameters.itemByName(n).expression=e
    d.computeAll()
    if changed_health or health(d):raise RuntimeError('Parameter edit/restore errors')
    if abs(changed_pcb['min_mm'][0]-29)>0.001 or abs(changed_pcb['max_mm'][0]-191)>0.001:raise RuntimeError('PCB failed to remain centered')
    bodies=[b.component(n).bRepBodies.item(0) for n in expected]
    if any(b.component(n).bRepBodies.count!=1 for n in expected):raise RuntimeError('Expected one solid per component')
    entities=adsk.core.ObjectCollection.create()
    for o in b.root.occurrences:entities.add(o.bRepBodies.item(0))
    inp=d.createInterferenceInput(entities);inp.areCoincidentFacesIncluded=False
    inter=d.analyzeInterference(inp)
    collisions=[{'a':r.entityOne.name,'b':r.entityTwo.name,'volume_mm3':r.interferenceBody.volume*1000} for r in inter if r.interferenceBody.volume*1000>0.00001]
    mgr=adsk.fusion.TemporaryBRepManager.get()
    def intersection(a,z):
        q=mgr.copy(a)
        if not mgr.booleanOperation(q,z,adsk.fusion.BooleanTypes.IntersectionBooleanType):raise RuntimeError('Transient intersection failed')
        return q.volume*1000 if q.faces.count else 0
    def cyl(x,y,z1,z2,diam):
        return mgr.createCylinderOrCone(adsk.core.Point3D.create(x,y,z1),diam/2,adsk.core.Point3D.create(x,y,z2),diam/2)
    base,lid,pcb=bodies
    # Conservative solid swept volume of the entire board, with its holes filled.
    bottom=b.ev('floor_thickness+pcb_underside_clearance');height=b.ev('pcb_thickness')+6.4
    box=adsk.core.OrientedBoundingBox3D.create(adsk.core.Point3D.create(b.ev('outside_length')/2,b.ev('outside_width')/2,bottom+height/2),adsk.core.Vector3D.create(1,0,0),adsk.core.Vector3D.create(0,1,0),b.ev('pcb_length'),b.ev('pcb_width'),height)
    pcb_sweep_interference=intersection(mgr.createBox(box),base)
    lifts=[]
    for lift in [.1,1,3,10]:
        q=mgr.copy(lid);m=adsk.core.Matrix3D.create();m.translation=adsk.core.Vector3D.create(0,0,lift/10);mgr.transform(q,m)
        lifts.append({'lift_mm':lift,'base_interference_mm3':intersection(q,base),'pcb_interference_mm3':intersection(q,pcb)})
    screws=[]
    for kind,points in [('Lid',lid_points()),('PCB',pcb_points())]:
        bearing=b.ev('closed_height-lid_counterbore_depth') if kind=='Lid' else b.ev('floor_thickness+pcb_underside_clearance+pcb_thickness')
        length=b.ev('lid_screw_length' if kind=='Lid' else 'pcb_screw_length')
        support_top=b.ev('closed_height-lid_thickness') if kind=='Lid' else bottom
        engagement=support_top-(bearing-length)
        pilot=b.ev('m3_pilot_diameter');major=.3
        expected_volume=math.pi*((major/2)**2-(pilot/2)**2)*engagement*1000
        for i,(xx,yy) in enumerate(points,1):
            x,y=b.ev(xx),b.ev(yy);shaft=cyl(x,y,bearing-length,bearing,major)
            head=cyl(x,y,bearing,bearing+b.ev('button_head_height'),b.ev('button_head_diameter'))
            measured=intersection(shaft,base)
            head_hits=sum(intersection(head,z) for z in bodies)
            shaft_other=sum(intersection(shaft,z) for z in [lid,pcb])
            tool=cyl(x,y,bearing+b.ev('button_head_height')+.001,b.ev('closed_height')+.2,b.ev('lid_driver_diameter' if kind=='Lid' else 'tool_clearance_diameter'))
            # Lid screws are driven from outside; PCB screws are driven with lid removed.
            tool_hits=intersection(tool,base)+intersection(tool,pcb)
            if kind=='Lid':tool_hits+=intersection(tool,lid)
            print('Screw check',kind,i,'volume',measured,'expected',expected_volume,'head',head_hits,'shaft other',shaft_other,'tool',tool_hits)
            if abs(measured-expected_volume)>.0001 or head_hits>.0001 or shaft_other>.0001 or tool_hits>.0001:raise RuntimeError('Fastener clearance failed: '+kind+str(i))
            screws.append({'set':kind,'index':i,'center_mm':[x*10,y*10],'engagement_mm':engagement*10,'intentional_pilot_overlap_mm3':measured,'expected_annulus_mm3':expected_volume,'head_interference_mm3':head_hits,'other_shank_interference_mm3':shaft_other,'tool_interference_mm3':tool_hits})
    if collisions or pcb_sweep_interference>.0001 or any(r['base_interference_mm3']>.0001 or r['pcb_interference_mm3']>.0001 for r in lifts):raise RuntimeError('Assembly/removal collision found')
    data={'document':b.doc.name,'id':b.doc.dataFile.id,'history_enabled':True,'components':actual,'old_joints_remaining':0,'user_parameters':d.userParameters.count,'timeline_messages':health(d),'fully_constrained_sketches':[{'component':c.name,'sketch':s.name,'fully_constrained':s.isFullyConstrained} for c in d.allComponents for s in c.sketches],'outside_dimensions_mm':[220,185,75],'bounds':{n:bounds(body) for n,body in zip(expected,bodies)},'solid_interferences':collisions,'pcb_outline_and_thickness_mm':[160,100,1.6],'pcb_pattern_verified':False,'provisional_hole_coordinates_board_local_mm':[[5,5],[155,5],[5,95],[155,95]],'provisional_hole_pitch_mm':[150,90],'pcb_underside_clearance_above_floor_mm':8,'pcb_side_clearance_to_inner_walls_mm':[27,39.5],'pcb_conservative_vertical_sweep_mm':64,'pcb_sweep_base_interference_mm3':pcb_sweep_interference,'lid_lift_checks':lifts,'nominal_fastener_checks':screws,'parameter_edit_restore':{'changed_wall_mm':3.2,'changed_lid_clearance_mm':.35,'changed_pcb_length_mm':162,'changed_pcb_bounds':changed_pcb,'changed_messages':changed_health,'restored_messages':health(d)},'limitations':['PCB outline and thickness are provisional; no verified final mounting pattern is available.','Screws are transient check envelopes only; the saved model contains exactly three components.','M3 pilot diameters, printed/tapped threads, button-head envelopes and printer/material fit require physical confirmation.','No populated PCB or component models were added; nearby physical components remain outside this model scope.']}
    b.report('validation.json',data)
    print(json.dumps({'validation_passed':True,'components':actual,'solid_collisions':len(collisions),'pcb_sweep_clear':True,'all_8_screw_checks_passed':True,'timeline_messages':health(d)}))

def deliver():
    b=SimpleBuilder();d=b.d;vp=b.app.activeViewport
    if health(d):raise RuntimeError('Unresolved feature messages')
    for c in d.allComponents:
        c.isJointsFolderLightBulbOn=False;c.isOriginFolderLightBulbOn=False
        for s in c.sketches:s.isVisible=False
        for p in c.constructionPlanes:p.isLightBulbOn=False
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
    camera=vp.camera;camera.eye=adsk.core.Point3D.create(-23,36,35);camera.target=adsk.core.Point3D.create(11,9.25,3.75);camera.upVector=adsk.core.Vector3D.create(0,0,1);camera.isFitView=True;vp.camera=camera;vp.fit()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'simple-closed-isometric.png'),1600,1100):raise RuntimeError('Closed view failed')
    lid.isLightBulbOn=False
    pcb=next(o for o in b.root.occurrences if o.component.name.startswith('PCB_Reference_'));pcb.component.opacity=0.35
    camera=vp.camera;camera.viewOrientation=adsk.core.ViewOrientations.TopViewOrientation;camera.isFitView=True;vp.camera=camera;vp.fit()
    if not vp.saveAsImageFile(os.path.join(FOLDER,'simple-lid-hidden.png'),1600,1100):raise RuntimeError('Lid-hidden view failed')
    # Also show the standoffs with the board hidden as a supplemental review view.
    pcb=next(o for o in b.root.occurrences if o.component.name.startswith('PCB_Reference_'))
    pcb.isLightBulbOn=False
    if not vp.saveAsImageFile(os.path.join(FOLDER,'simple-four-standoffs.png'),1600,1100):raise RuntimeError('Standoff view failed')
    pcb.isLightBulbOn=True;pcb.component.opacity=1.0;lid.isLightBulbOn=True
    camera=vp.camera;camera.eye=adsk.core.Point3D.create(-23,36,35);camera.target=adsk.core.Point3D.create(11,9.25,3.75);camera.upVector=adsk.core.Vector3D.create(0,0,1);camera.isFitView=True;vp.camera=camera;vp.fit()
    for group in d.timeline.timelineGroups:group.isCollapsed=True
    if not b.doc.save('Simple mechanical rebuild: base, removable lid and centered provisional PCB only; fit and removal validated'):raise RuntimeError('Final document save failed')
    path=os.path.join(FOLDER,'ZeroTrustUSB_Simple_Enclosure_EDITABLE.f3d')
    if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Editable export failed')
    b.report('delivery.json',{'document':b.doc.name,'id':b.doc.dataFile.id,'save_succeeded':True,'editable_export':path,'export_bytes':os.path.getsize(path),'capture_history_enabled':d.designType==adsk.fusion.DesignTypes.ParametricDesignType,'components':[o.component.name for o in b.root.occurrences],'old_design_backup':'ZeroTrustUSB_Before_Simple_Reset_BACKUP.f3d','cloud_search_status':'Offline; no newer PCB geometry could be inspected. Native document.save returned True.'})
    print(json.dumps({'saved':True,'document':b.doc.name,'editable_f3d':path,'bytes':os.path.getsize(path)}))
