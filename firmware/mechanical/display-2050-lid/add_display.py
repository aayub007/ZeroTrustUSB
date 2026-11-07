"""Source-based Adafruit #2050 display; explicitly not a complete manufacturer STEP."""
import sys,os,json,math,importlib
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\simple-rebuild-20261023')
from rebuild_simple import SimpleBuilder,profiles_extrude,adsk,NEW,JOIN,CUT
FOLDER=r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\display-2050-lid'
TARGET='urn:adsk.wipprod:dm.lineage:HuNoXnpKRzaUNEx4vQy8gQ'
PARENT='Adafruit2050_Display_SOURCE_BASED_NoCompleteSTEP'
PCB='Adafruit2050_PCB_ExactOutline_NominalThickness'
LCD='Adafruit2050_LCD_DatasheetModel_StackUnverified'

def activate():
    a=adsk.core.Application.get();doc=next(q for q in a.documents if q.isSaved and q.dataFile.id==TARGET);doc.activate()
    if not adsk.fusion.Design.cast(a.activeProduct):raise RuntimeError('Mechanical Design workspace required')

class B(SimpleBuilder):
    def report(self,n,data):
        with open(os.path.join(FOLDER,n),'w',encoding='utf8') as f:json.dump(data,f,indent=2)

def mapped(x,y):return adsk.core.Point3D.create((y+43.18)/10,(-x+33.02)/10,0)

def appearance(b,name):
    found=next((p for p in b.d.appearances if p.name==name),None)
    if found:return found
    lib=next(q for q in b.app.materialLibraries if q.name=='Fusion Appearance Library')
    return b.d.appearances.addByCopy(next(p for p in lib.appearances if p.name==name),name)

def check_health(d):return [{'component':c.name,'feature':f.name,'message':f.errorOrWarningMessage} for c in d.allComponents for f in c.features if f.errorOrWarningMessage]

def mounts():
    return [('display_board_origin_x+2.54 mm','display_board_origin_y+2.54 mm'),('display_board_origin_x+93.98 mm','display_board_origin_y+2.54 mm'),('display_board_origin_x+2.54 mm','display_board_origin_y+63.5 mm'),('display_board_origin_x+93.98 mm','display_board_origin_y+63.5 mm')]

def circles(b,c,name,points,z,diam,h,op):
    from rebuild_simple import circles_feature
    return circles_feature(b,c,name,points,z,diam,h,op)

def stage(index):
    activate();b=B();d=b.d;start=d.timeline.count
    if d.attributes.itemByName('Display2050',str(index)):raise RuntimeError('Display stage already complete')
    data=json.load(open(os.path.join(FOLDER,'source_geometry.json')))
    lid=b.component('Removable_Lid');lid_occ=next(o for o in b.root.occurrences if o.component==lid)
    if index==1:
        backup=os.path.join(FOLDER,'Before_Display_Lid_Addition_CURRENT_POSE.f3d')
        if not os.path.exists(backup) and not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
        if not b.doc.save('Checkpoint: preserve current user lid pose before adding Adafruit 2050 display'):raise RuntimeError('Checkpoint save failed')
        lid_pose=lid_occ.transform2.asArray()
        if d.snapshots.hasPendingSnapshot:d.snapshots.add()
        was_grounded=lid_occ.isGroundToParent
        lid_occ.isGroundToParent=True
        b.report('pre-display-state.json',{'document':b.doc.name,'lid_transform':lid_pose,'lid_grounded':was_grounded,'base_features':b.component('Enclosure_Base').features.count,'main_pcb_features':b.component('PCB_Reference_PROVISIONAL_160x100_Mounts_Unverified').features.count})
        values=[('display_source_board_length','96.52 mm'),('display_source_board_width','66.04 mm'),('display_pcb_thickness','2 mm'),('display_panel_length','84.07 mm'),('display_panel_width','54.34 mm'),('display_panel_thickness','3.3 mm'),('display_panel_pcb_gap','0.3 mm'),('display_front_recess','1.4 mm'),('display_bezel_thickness','1.2 mm'),('display_pocket_clearance','0.3 mm'),('display_view_length','75.09 mm'),('display_view_width','50.66 mm'),('display_view_clearance','0.5 mm'),('display_active_length','73.44 mm'),('display_active_width','48.96 mm'),('display_boss_diameter','5.4 mm'),('display_pilot_diameter','2.1 mm'),('display_pilot_depth','4.2 mm'),('display_screw_length','6 mm'),('display_driver_diameter','3 mm'),('display_board_origin_x','(outside_length-display_source_board_length)/2'),('display_board_origin_y','(outside_width-display_source_board_width)/2'),('display_board_origin_z','closed_height-display_front_recess-display_pcb_thickness-display_panel_pcb_gap-display_panel_thickness')]
        for name,expr in values:
            comment='SOURCE BASED #2050 reconstruction; not a complete manufacturer STEP. Source CAD XY / LCD drawing dimensions retained.'
            if any(k in name for k in ['gap','recess','bezel','clearance','boss','pilot','screw','driver']):comment='PROVISIONAL mechanical mounting choice; verify physical display revision, touch clearance, stack height and fasteners.'
            if name=='display_pcb_thickness':comment='Nominal 2 mm retail PCB specification; physical thickness remains unverified.'
            b.p(name,expr,comment)
        # Create the assembly in its intended pose before mating it, preserving the user's moved lid.
        matrix=adsk.core.Matrix3D.create();matrix.setWithArray(lid_pose);p=adsk.core.Point3D.create(b.ev('display_board_origin_x'),b.ev('display_board_origin_y'),b.ev('display_board_origin_z'));p.transformBy(matrix);matrix.translation=adsk.core.Vector3D.create(p.x,p.y,p.z)
        parent=b.root.occurrences.addNewComponent(matrix);parent.component.name=PARENT;parent.isGroundToParent=False
        child=parent.component.occurrences.addNewComponent(adsk.core.Matrix3D.create());c=child.component;c.name=PCB;child.isGroundToParent=True
        s=b.sketch(c,'MANUFACTURER_2050_Outline_And_FPC_Slot','0 mm')
        for w in data['outline_wires']:
            x1,y1,x2,y2=[float(w[k]) for k in ['x1','y1','x2','y2']];p1=mapped(x1,y1);p2=mapped(x2,y2)
            if w.get('curve'):
                angle=math.radians(float(w['curve']));cx=(x1+x2)/2-(y2-y1)/(2*math.tan(angle/2));cy=(y1+y2)/2+(x2-x1)/(2*math.tan(angle/2))
                q=s.sketchCurves.sketchArcs.addByCenterStartSweep(mapped(cx,cy),p1,angle)
            else:q=s.sketchCurves.sketchLines.addByTwoPoints(p1,p2)
            if not q.isFixed:q.isFixed=True
        b.extrude(c,'MANUFACTURER_Outline_NOMINAL_2mm_PCB',s,'display_pcb_thickness',NEW,2)
        s=b.sketch(c,'MANUFACTURER_4_Mounts_And_40_Header_Drills','0 mm')
        for pt in data['mounting_holes']+data['header_drills']:
            q=s.sketchCurves.sketchCircles.addByCenterRadius(mapped(pt['x'],pt['y']),pt['diameter']/20);q.isFixed=True
        profiles_extrude(b,c,'MANUFACTURER_4xD3_Mounts_And_40xD1_Header_Drills',s,'display_pcb_thickness',CUT)
        c.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
        child=parent.component.occurrences.addNewComponent(adsk.core.Matrix3D.create());c=child.component;c.name=LCD;child.isGroundToParent=True
        b.box(c,'DATASHEET_LCD_Outer_Envelope','90.58 mm-display_panel_length','(display_source_board_width-display_panel_width)/2','display_pcb_thickness+display_panel_pcb_gap','display_panel_length','display_panel_width','display_panel_thickness')
        body=c.bRepBodies.item(0);body.appearance=appearance(b,'Plastic - Glossy (Black)')
        s=b.sketch(c,'DATASHEET_Visible_Active_Area','display_pcb_thickness+display_panel_pcb_gap+display_panel_thickness')
        curves=b.rect(s,'87.62 mm-display_active_length','(display_source_board_width-display_active_width)/2','display_active_length','display_active_width');s.isComputeDeferred=False
        faces=adsk.core.ObjectCollection.create()
        for f in body.faces:
            q=f.boundingBox
            if abs(q.minPoint.z-b.ev('display_pcb_thickness+display_panel_pcb_gap+display_panel_thickness'))<1e-7 and abs(q.maxPoint.z-q.minPoint.z)<1e-7:faces.add(f)
        tools=adsk.core.ObjectCollection.create()
        for line in curves:tools.add(line)
        inp=c.features.splitFaceFeatures.createInput(faces,tools,False);inp.setClosestPointSplitType();c.features.splitFaceFeatures.add(inp).name='DATASHEET_LCD_Active_Area_Face'
        for f in body.faces:
            if abs(f.area-b.ev('display_active_length')*b.ev('display_active_width'))<1e-5:f.appearance=appearance(b,'Plastic - Glossy (Blue)')
        s.isVisible=False
        ji=lid.jointOrigins.createInput(adsk.fusion.JointGeometry.createByPoint(lid.originConstructionPoint))
        ji.offsetX=b.v('display_board_origin_x');ji.offsetY=b.v('display_board_origin_y');ji.offsetZ=b.v('display_board_origin_z')
        origin=lid.jointOrigins.add(ji);origin.name='Display2050_Parametric_Lid_Mount_Origin';origin.isLightBulbOn=False
        source=adsk.fusion.JointGeometry.createByPoint(parent.component.originConstructionPoint.createForAssemblyContext(parent))
        inp=b.root.joints.createInput(source,origin.createForAssemblyContext(lid_occ));inp.setAsRigidJointMotion();inp.isFlipped=False
        b.root.joints.add(inp).name='Display2050_Rigid_Mate_To_Removable_Lid'
        d.computeAll()
        lid_occ.isGroundToParent=was_grounded
        if max(abs(a-z) for a,z in zip(lid_pose,lid_occ.transform2.asArray()))>1e-6:raise RuntimeError('Joint moved the existing lid pose: '+str(lid_occ.transform2.asArray()))
        if adsk.core.Point3D.create(parent.transform2.translation.x,parent.transform2.translation.y,parent.transform2.translation.z).distanceTo(p)>1e-5:raise RuntimeError('Unexpected display placement: '+str(parent.transform2.asArray())+' expected '+str([p.x,p.y,p.z]))
        label='04 - Source-based Adafruit 2050 display and lid mate'
    elif index==2:
        # Cuts explicitly target only the lid, protecting the display model and enclosure base.
        b.box(lid,'Display2050_Provisional_Underside_Panel_Pocket','display_board_origin_x+90.58 mm-display_panel_length-display_pocket_clearance','display_board_origin_y+(display_source_board_width-display_panel_width)/2-display_pocket_clearance','closed_height-lid_thickness','display_panel_length+2*display_pocket_clearance','display_panel_width+2*display_pocket_clearance','lid_thickness-display_bezel_thickness',CUT)
        b.box(lid,'Display2050_Touch_View_Opening','display_board_origin_x+88.73 mm-display_view_length-display_view_clearance','display_board_origin_y+(display_source_board_width-display_view_width)/2-display_view_clearance','closed_height-lid_thickness','display_view_length+2*display_view_clearance','display_view_width+2*display_view_clearance','lid_thickness',CUT)
        circles(b,lid,'Display2050_Four_Retaining_Bosses',mounts(),'display_board_origin_z+display_pcb_thickness','display_boss_diameter','closed_height-lid_thickness-display_board_origin_z-display_pcb_thickness',JOIN)
        circles(b,lid,'Display2050_Four_Blind_M2_5_Pilots',mounts(),'display_board_origin_z+display_pcb_thickness','display_pilot_diameter','display_pilot_depth',CUT)
        label='05 - Display opening, recessed bezel and four removable display mounts'
    else:raise RuntimeError('Unknown stage')
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    b.stage(start,label);d.attributes.add('Display2050',str(index),'complete');b.doc.save(label+'; preserve base, central PCB and user lid pose')
    print(json.dumps({'completed':index,'document':b.doc.name,'health':check_health(d)}))


