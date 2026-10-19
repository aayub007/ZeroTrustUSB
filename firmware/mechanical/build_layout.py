# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"""Fusion MCP entry point. Real parametric packaging study; no electronics edits."""
import adsk.core, adsk.fusion, json, os

TARGET = 'urn:adsk.wipprod:dm.lineage:HuNoXnpKRzaUNEx4vQy8gQ'
ROOT = r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical'

def run(_context: str):
    app = adsk.core.Application.get()
    if app.activeDocument.dataFile.id != TARGET:
        raise RuntimeError('Exact requested mechanical document is not active.')
    d = adsk.fusion.Design.cast(app.activeProduct)
    if d.designType != adsk.fusion.DesignTypes.ParametricDesignType:
        raise RuntimeError('Capture Design History is disabled.')
    root = d.rootComponent
    if d.userParameters.itemByName('layout_revision'):
        raise RuntimeError('Layout already exists; use a targeted update instead of duplicating it.')
    def param(name, expression, comment, units='mm'):
        return d.userParameters.add(name, adsk.core.ValueInput.createByString(expression), units, comment)
    def value(s):
        return adsk.core.ValueInput.createByString(s)
    param('layout_revision','1','Provisional arrangement, not a manufacturing release.','')
    for n,v in [('case_length',220),('case_width',185),('case_height',75),('wall_thickness',2.5),('assembly_clearance',1),('cable_access_length',35),('screwdriver_access_diameter',8)]:
        param(n,str(v)+' mm','ASSUMED packaging/design allowance; printer, cables and hardware not confirmed.')
    records = []
    def box_component(key, name, x,y,z,l,w,h,status):
        occ = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
        c=occ.component
        c.name=name
        for suffix,v in [('x',x),('y',y),('z',z),('length',l),('width',w),('height',h)]:
            param(key+'_'+suffix,str(v)+' mm',status)
        plane_input=c.constructionPlanes.createInput()
        plane_input.setByOffset(c.xYConstructionPlane,value(key+'_z'))
        plane=c.constructionPlanes.add(plane_input)
        plane.name=key+'_MountingLevel'
        s=c.sketches.add(plane)
        s.name=key+'_EditableFootprint'
        lines=s.sketchCurves.sketchLines.addTwoPointRectangle(adsk.core.Point3D.create(x/10,y/10,0),adsk.core.Point3D.create((x+l)/10,(y+w)/10,0))
        for i in [0,2]:
            s.geometricConstraints.addHorizontal(lines.item(i))
        for i in [1,3]:
            s.geometricConstraints.addVertical(lines.item(i))
        dims=s.sketchDimensions
        dims.addDistanceDimension(lines.item(0).startSketchPoint,lines.item(0).endSketchPoint,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,adsk.core.Point3D.create((x+l/2)/10,(y-3)/10,0)).parameter.expression=key+'_length'
        dims.addDistanceDimension(lines.item(1).startSketchPoint,lines.item(1).endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,adsk.core.Point3D.create((x+l+3)/10,(y+w/2)/10,0)).parameter.expression=key+'_width'
        p=lines.item(0).startSketchPoint
        dims.addDistanceDimension(s.originPoint,p,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,adsk.core.Point3D.create(x/20,(y-6)/10,0)).parameter.expression=key+'_x'
        dims.addDistanceDimension(s.originPoint,p,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,adsk.core.Point3D.create((x-6)/10,y/20,0)).parameter.expression=key+'_y'
        feature=c.features.extrudeFeatures.addSimple(s.profiles.item(0),value(key+'_height'),adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
        feature.name=key+'_ParametricEnvelope'
        feature.bodies.item(0).name=name
        s.isVisible=False
        plane.isLightBulbOn=False
        records.append({'key':key,'component':name,'position_mm':[x,y,z],'size_mm':[l,w,h],'status':status,'fully_constrained':s.isFullyConstrained})
        return c
    box_component('custom_pcb','PROVISIONAL_CustomPCB_Outline_Thickness_ASSUMED',12,12,8,160,100,1.6,'Outline 160x100 from existing PCB; outline provisional; 1.6mm thickness ASSUMED. No invented mounting holes.')
    box_component('esp32','PLACEHOLDER_Actual_ESP32_Clone_UNVERIFIED',25,25,11.6,70,30,18,'ALL envelope dimensions ASSUMED. Not the official DevKitC model. No mounting holes or connector cutouts.')
    box_component('display_pcb','CAD_2050_Resistive_PCB_Simplified_Thickness_ASSUMED',20,20,63,96.52,66.04,1.6,'XY from manufacturer PCB CAD rotated 90deg; 1.6mm thickness ASSUMED. PCB revision match pending.')
    box_component('display_glass','DRAWING_2050_LCD_OuterEnvelope_REVISION_PENDING',26.225,25.85,64.6,84.07,54.34,3.3,'Outer LCD from manufacturer raw-display drawing; positioning centered as ASSUMPTION. Touch overlay and final aperture not verified.')
    box_component('rfid','PLACEHOLDER_HiLetgo_RC522_B07VLDSYRW_UNVERIFIED',130,25,59,60,40,10,'Identity suggested by ASIN reseller evidence; 60x40x10 envelope ASSUMED, no manufacturer mechanical CAD found. No mounting holes.')
    box_component('veml','PLACEHOLDER_VEML7700_Breakout_UNIDENTIFIED',150,120,8,30,20,12,'ALL dimensions ASSUMED; exact breakout unknown. Internal lid-facing sensor; optical isolation unresolved.')
    box_component('ina','PLACEHOLDER_INA219_Breakout_UNIDENTIFIED',180,128,8,30,25,15,'ALL dimensions ASSUMED; exact breakout unknown. Leave terminal and screwdriver access provisional.')
    box_component('speaker','PLACEHOLDER_Speaker_UNIDENTIFIED',110,65,13,50,50,25,'ALL dimensions ASSUMED; no product identifier, holes or acoustic cutout defined.')
    box_component('ring','PLACEHOLDER_RGB_Ring_BoundingEnvelope_UNIDENTIFIED',140,90,59,50,50,8,'ALL dimensions ASSUMED; rectangular keepout, not a verified ring model. No cutout.')
    box_component('switch','PLACEHOLDER_Omron_D2F_SUFFIX_UNKNOWN',137,154,8,12.8,5.8,10,'Body XY from D2F drawing; 10mm total actuator/terminal height ASSUMED. Suffix and travel unknown; no bracket holes.')
    box_component('usbpanel','PLACEHOLDER_USB_Panel_Assembly_UNIDENTIFIED',180,160,8,25,20,15,'ALL dimensions ASSUMED. No panel opening or fastener coordinates committed.')
    box_component('ts3','CAD_5871_TS3USB30_Simplified_PopulatedEnvelope',110,120,8,20.32,22.86,4.9,'XY from manufacturer PCB CAD. 4.9mm height is product specification, not STEP; source version match unverified.')
    # Manufacturer STEP geometry is retained. Its placement will use parameter-driven rigid joints.
    placements=[('MFR_5858_MAX3421E_STEP','host',45.41374,125,8),('MFR_2130_PAM8302_STEP','amp',150,145,8),('MFR_3729_TPS2116_STEP','mux',182,70,8),('MFR_4999_CurrentLimit5_v101_STEP','limiter',184.39699,15.81,18.1102)]
    for name,key,x,y,z in placements:
        occ=next(o for o in root.occurrences if o.component.name==name)
        for axis,v in [('x',x),('y',y),('z',z)]:
            param(key+'_'+axis,str(v)+' mm','ASSUMED arrangement position; manufacturer STEP geometry unchanged.')
        occ.isGroundToParent=False
        if key in ['host','limiter']:
            members=adsk.core.ObjectCollection.create()
            members.add(occ)
            root.rigidGroups.add(members,True).name=key+'_ManufacturerAssembly_RigidGroup'
        ji=root.jointOrigins.createInput(adsk.fusion.JointGeometry.createByPoint(root.originConstructionPoint))
        ji.offsetX=value(key+'_x')
        ji.offsetY=value(key+'_y')
        ji.offsetZ=value(key+'_z')
        target=root.jointOrigins.add(ji)
        target.name=key+'_ParametricPlacementOrigin'
        source=adsk.fusion.JointGeometry.createByPoint(occ.component.originConstructionPoint.createForAssemblyContext(occ))
        inp=root.joints.createInput(source,target)
        inp.setAsRigidJointMotion()
        inp.isFlipped=False
        joint=root.joints.add(inp)
        joint.name=key+'_EditableLayout_RigidJoint'
        target.isLightBulbOn=False
    # Reference enclosure dimensions, with no unverified cutouts or mounts.
    ref=root.occurrences.addNewComponent(adsk.core.Matrix3D.create()).component
    ref.name='PROVISIONAL_EnclosureEnvelope_NO_FINAL_CUTOUTS'
    s=ref.sketches.add(ref.xYConstructionPlane)
    s.name='CaseFootprint_220x185_PROVISIONAL'
    ls=s.sketchCurves.sketchLines.addTwoPointRectangle(s.originPoint,adsk.core.Point3D.create(22,18.5,0))
    for i in [0,2]: s.geometricConstraints.addHorizontal(ls.item(i))
    for i in [1,3]: s.geometricConstraints.addVertical(ls.item(i))
    s.sketchDimensions.addDistanceDimension(ls.item(0).startSketchPoint,ls.item(0).endSketchPoint,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,adsk.core.Point3D.create(11,-1,0)).parameter.expression='case_length'
    s.sketchDimensions.addDistanceDimension(ls.item(1).startSketchPoint,ls.item(1).endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,adsk.core.Point3D.create(23,8.5,0)).parameter.expression='case_width'
    pi=ref.constructionPlanes.createInput()
    pi.setByOffset(ref.xYConstructionPlane,value('case_height'))
    top=ref.constructionPlanes.add(pi)
    top.name='RemovableLid_UndersideLevel_PROVISIONAL'
    top.isLightBulbOn=False
    for name in ['Enclosure_Base_GEOMETRY_PENDING','Removable_Lid_GEOMETRY_PENDING','Wiring_And_ScrewAccess_PROVISIONAL']:
        root.occurrences.addNewComponent(adsk.core.Matrix3D.create()).component.name=name
    with open(os.path.join(ROOT,'layout-components.json'),'w',encoding='utf8') as f:
        json.dump(records,f,indent=2)
    print(json.dumps({'document':app.activeDocument.name,'named_top_level_components':root.occurrences.count,'real_timeline_entries':d.timeline.count,'rigid_joints':root.joints.count,'fully_constrained_placeholder_sketches':sum(r['fully_constrained'] for r in records),'placeholder_count':len(records),'capture_history':True}))
