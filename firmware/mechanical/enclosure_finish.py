# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
import sys, os, json, importlib
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
import enclosure_common
importlib.reload(enclosure_common)
from enclosure_common import *

def occ(b,name):
    return next(o for o in b.root.allOccurrences if o.component.name==name)

def bbox(o):
    q=o.preciseBoundingBox
    return {'min_mm':[q.minPoint.x*10,q.minPoint.y*10,q.minPoint.z*10],'max_mm':[q.maxPoint.x*10,q.maxPoint.y*10,q.maxPoint.z*10]}

def health(d):
    rows=[]
    for c in d.allComponents:
        for f in c.features:
            if f.errorOrWarningMessage:rows.append({'component':c.name,'feature':f.name,'message':f.errorOrWarningMessage,'state':int(f.healthState)})
    for i in range(d.timeline.count):
        t=d.timeline.item(i)
        if t.errorOrWarningMessage:rows.append({'timeline_index':i,'feature':t.name,'message':t.errorOrWarningMessage,'state':int(t.healthState)})
    return rows

def organize():
    b=Builder();d=b.d;start=d.timeline.count
    if not d.attributes.itemByName('ZeroTrustUSB_enclosure','79'):raise RuntimeError('Model stages are not complete.')
    if d.attributes.itemByName('ZeroTrustUSB_enclosure','organized'):raise RuntimeError('Hierarchy already organized.')
    mfr=[o for o in b.root.occurrences if o.component.name.startswith('MFR_')]
    before={o.component.name:bbox(o) for o in mfr}
    groups=[('Custom_PCB_and_Actual_ESP32_PROVISIONAL',['PROVISIONAL_CustomPCB_Outline_Thickness_ASSUMED','PLACEHOLDER_Actual_ESP32_Clone_UNVERIFIED']),('Display_Assembly_SOURCE_BASED',['CAD_2050_Resistive_PCB_Simplified_Thickness_ASSUMED','DRAWING_2050_LCD_OuterEnvelope_REVISION_PENDING']),('RFID_Assembly_UNVERIFIED',['PLACEHOLDER_HiLetgo_RC522_B07VLDSYRW_UNVERIFIED','PROVISIONAL_RFID_Removable_End_Retainer']),('RGB_Assembly_UNVERIFIED',['PLACEHOLDER_RGB_Ring_ASSUMED_OD50_ID35','RGB_Diffuser_PROVISIONAL','PROVISIONAL_RGB_Removable_Retainer','PROVISIONAL_RGB_Foam_Gasket_ASSUMED']),('USB_Data_Assembly',['MFR_5858_MAX3421E_STEP','CAD_5871_TS3USB30_Simplified_PopulatedEnvelope','PLACEHOLDER_USB_Panel_Assembly_UNIDENTIFIED']),('Power_Assembly',['MFR_3729_TPS2116_STEP','MFR_4999_CurrentLimit5_v101_STEP','PLACEHOLDER_INA219_Breakout_UNIDENTIFIED']),('VEML_Light_Detection_UNVERIFIED',['PLACEHOLDER_VEML7700_Breakout_UNIDENTIFIED']),('Amplifier_and_Speaker_Assembly',['MFR_2130_PAM8302_STEP','PLACEHOLDER_Speaker_UNIDENTIFIED']),('Insertion_Microswitch_Assembly_PROVISIONAL',['PLACEHOLDER_Omron_D2F_SUFFIX_UNKNOWN','PROVISIONAL_Insertion_Microswitch_Adjustable_Clamp']),('Mounting_Hardware_PROVISIONAL',['Mounting_Hardware_ASSUMED','Lid_Module_Hardware_ASSUMED']),('Hidden_References_and_Cable_Clearances',['Wiring_And_ScrewAccess_PROVISIONAL','PROVISIONAL_EnclosureEnvelope_NO_FINAL_CUTOUTS'])]
    for name,children in groups:
        parent=b.newcomponent(name);parent_occ=occ(b,name)
        for child in children:
            moved=occ(b,child).moveToComponent(parent_occ)
            if not moved:raise RuntimeError('Could not organize '+child)
        if name.startswith('Hidden_'):parent_occ.isLightBulbOn=False
    # Maintain source socket fronts at the inner wall as wall thickness changes.
    b.p('host_x','wall_thickness+0.41374 mm','Source STEP min X is -0.41374 mm; socket front aligns with inner wall.')
    b.p('ts3_x','wall_thickness','Source-based simplified envelope at the inner wall; connector revision remains provisional.')
    for name,old in before.items():
        new=bbox(occ(b,name))
        if max(abs(new[k][i]-old[k][i]) for k in old for i in range(3))>0.02:raise RuntimeError('Reparent changed source position: '+name)
    for name in ['Mounting_Hardware_ASSUMED','Lid_Module_Hardware_ASSUMED']:
        c=b.component(name)
        for f in c.features.extrudeFeatures:
            if 'Shaft' in f.name and f.bodies.count:f.bodies.item(0).name=f.name
    import re
    labels={21:'MAX3421E source mounts',22:'TPS2116 source mounts',23:'PAM8302 source mounts',24:'TS3USB30 source mounts first pair',25:'TS3USB30 source mounts second pair',31:'Click carrier edge tray',32:'Unverified module cradles',33:'Speaker and insertion-switch supports',34:'Speaker grille, wire restraints and reserved service spaces',40:'Display aperture and fit parameters',41:'Display source mounts first pair',42:'Display source mounts second pair',43:'RGB diffuser and opaque separator',44:'RFID polymer cradle',45:'Light-sensor labyrinth and lid harness anchors',51:'External connector openings',52:'Provisional insertion switch clamp',53:'Cable plug and wiring clearance references',61:'Display stack and sensor wire access refinements',62:'Nominal fasteners and source clearance refinements',63:'Removable RGB retainer and gasket',64:'RGB retainer fasteners first pair',65:'RGB retainer fastener third',68:'Full-depth connector grip access',69:'Speaker and INA219 tie restraints',70:'Panel USB and Click tie restraints',76:'RFID removable polymer end retainer',77:'RFID nonmetallic retention left',78:'RFID nonmetallic retention right',79:'Populated PCB margin and source-header harness corridors',80:'Provisional USB insertion-axis switch study'}
    for group in d.timeline.timelineGroups:
        match=re.match(r'Enclosure stage (\d+) -',group.name)
        if match:group.name=match.group(1)+' - '+labels.get(int(match.group(1)),'Provisional assembly features')
    b.stage(start,'Organization - Separate named assembly components')
    d.attributes.add('ZeroTrustUSB_enclosure','organized','true')
    b.report('assembly-hierarchy.json',{'groups':[{'name':n,'children':ch} for n,ch in groups],'manufacturer_positions_preserved':True})
    b.doc.save('ZeroTrustUSB enclosure: organized assembly hierarchy and preserved manufacturer placement')
    print('Assembly hierarchy saved; manufacturer model bounds unchanged.')

def parameter_check():
    b=Builder();d=b.d
    original={n:d.userParameters.itemByName(n).expression for n in ['wall_thickness','lid_clearance','case_height']}
    before={'base':bbox(occ(b,'Enclosure_Base_PROVISIONAL')),'lid':bbox(occ(b,'Removable_Lid_PROVISIONAL')),'host':bbox(occ(b,'MFR_5858_MAX3421E_STEP')),'mux':bbox(occ(b,'MFR_3729_TPS2116_STEP'))}
    for n,e in [('wall_thickness','3.2 mm'),('lid_clearance','0.4 mm'),('case_height','86 mm')]:d.userParameters.itemByName(n).expression=e
    d.computeAll()
    altered={'base':bbox(occ(b,'Enclosure_Base_PROVISIONAL')),'lid':bbox(occ(b,'Removable_Lid_PROVISIONAL')),'host':bbox(occ(b,'MFR_5858_MAX3421E_STEP')),'mux':bbox(occ(b,'MFR_3729_TPS2116_STEP')),'health':health(d)}
    for n,e in original.items():d.userParameters.itemByName(n).expression=e
    d.computeAll()
    after={'base':bbox(occ(b,'Enclosure_Base_PROVISIONAL')),'lid':bbox(occ(b,'Removable_Lid_PROVISIONAL')),'host':bbox(occ(b,'MFR_5858_MAX3421E_STEP')),'mux':bbox(occ(b,'MFR_3729_TPS2116_STEP')),'health':health(d)}
    b.report('enclosure-parameter-check.json',{'test':'Combined wall 3->3.2, mating clearance .3->.4, height 85->86 mm, then restored','before':before,'changed':altered,'restored':after,'original_expressions':original})
    if altered['health'] or after['health']:raise RuntimeError('Parameter check produced timeline messages; values restored and report saved.')
    if abs(altered['lid']['max_mm'][2]-86)>0.02 or abs(after['lid']['max_mm'][2]-85)>0.02:raise RuntimeError('Lid height did not follow parameter.')
    if abs(altered['host']['min_mm'][0]-3.2)>0.02 or abs(after['host']['min_mm'][0]-3)>0.02:raise RuntimeError('Host socket did not follow wall parameter.')
    b.doc.save('ZeroTrustUSB enclosure: key parameter perturbation and restore verified')
    print('Key enclosure parameter changes and restore passed.')

def review():
    b=Builder();d=b.d
    physical=[o for o in b.root.allOccurrences if o.component.bRepBodies.count and not any(k in o.fullPathName for k in ['Hidden_References','Wiring_And_ScrewAccess','EnclosureEnvelope'])]
    entities=adsk.core.ObjectCollection.create()
    for o in physical:
        for body in o.bRepBodies:entities.add(body)
    inp=d.createInterferenceInput(entities);inp.areCoincidentFacesIncluded=False
    results=d.analyzeInterference(inp);rows=[]
    ownership=[]
    for o in physical:
        for body in o.bRepBodies:ownership.append((body.nativeObject or body,o.fullPathName))
    def paths(entity):
        if isinstance(entity,adsk.fusion.Occurrence):return [entity.fullPathName]
        native=entity.nativeObject or entity
        found=sorted(set(path for body,path in ownership if body==native))
        if not found:raise RuntimeError('Could not identify interference body ownership: '+entity.name)
        return found
    def source_groups(items):
        return set(segment for path in items for segment in path.split('+') if segment.startswith('MFR_'))
    def label(entity):return ' | '.join(paths(entity))+' / '+entity.name
    for r in results:
        a=label(r.entityOne);bb=label(r.entityTwo)
        category='REVIEW_REQUIRED'
        if 'Hardware' in a or 'Hardware' in bb:category='ASSUMED_FASTENER_ENGAGEMENT_REVIEW'
        if source_groups(paths(r.entityOne)) & source_groups(paths(r.entityTwo)):category='INTERNAL_MANUFACTURER_GEOMETRY'
        q=r.interferenceBody.boundingBox
        rows.append({'a':a,'b':bb,'volume_mm3':r.interferenceBody.volume*1000,'category':category,'min_mm':[q.minPoint.x*10,q.minPoint.y*10,q.minPoint.z*10],'max_mm':[q.maxPoint.x*10,q.maxPoint.y*10,q.maxPoint.z*10]})
    data={'document':b.doc.name,'id':b.doc.dataFile.id,'history_enabled':d.designType==adsk.fusion.DesignTypes.ParametricDesignType,'case_size_mm':[d.userParameters.itemByName(n).value*10 for n in ['case_length','case_width','case_height']],'parameters':d.userParameters.count,'physical_body_count':entities.count,'native_extrusions':sum(c.features.extrudeFeatures.count for c in d.allComponents),'timeline_messages':health(d),'bounds':[{'name':o.component.name,**bbox(o)} for o in b.root.allOccurrences if o.component.name.startswith(('MFR_','CAD_','PLACEHOLDER_','PROVISIONAL_','Enclosure_Base','Removable_Lid','RGB_Diffuser')) and (o.component.bRepBodies.count or o.component.name.startswith('MFR_'))],'exact_solid_interferences':rows,'unresolved_interferences':sum(r['category']=='REVIEW_REQUIRED' for r in rows),'limitations':['Unknown physical versions and populated PCB geometry remain unverified; source-model fit is not physical-fit certification.','Fastener pilot engagement is intentional; manufacturer internal overlaps are preserved.','Printer build volume, material, shrinkage, overhang strategy, cable assemblies and insertion-switch actuation require confirmation.']}
    b.report('assembly-validation.json',data)
    print(json.dumps({'physical_bodies':entities.count,'native_extrusions':data['native_extrusions'],'timeline_messages':data['timeline_messages'],'review_interferences':[r for r in rows if r['category']=='REVIEW_REQUIRED'],'other_interference_count':sum(r['category']!='REVIEW_REQUIRED' for r in rows)}))

def exports():
    b=Builder();d=b.d
    if health(d):raise RuntimeError('Resolve feature messages before export.')
    for n in ['lid_view_offset','pcb_view_offset','module_view_offset']:b.p(n,'0 mm')
    d.computeAll()
    for group in d.timeline.timelineGroups:group.isCollapsed=True
    exp=d.exportManager
    for name,file in [('Enclosure_Base_PROVISIONAL','ZeroTrustUSB_Base_PROVISIONAL_NOT_FOR_PRINT.stl'),('Removable_Lid_PROVISIONAL','ZeroTrustUSB_Lid_PROVISIONAL_NOT_FOR_PRINT.stl'),('RGB_Diffuser_PROVISIONAL','ZeroTrustUSB_Diffuser_PROVISIONAL_NOT_FOR_PRINT.stl'),('PROVISIONAL_RGB_Removable_Retainer','ZeroTrustUSB_RGB_Retainer_PROVISIONAL_NOT_FOR_PRINT.stl'),('PROVISIONAL_RFID_Removable_End_Retainer','ZeroTrustUSB_RFID_Retainer_PROVISIONAL_NOT_FOR_PRINT.stl'),('PROVISIONAL_Insertion_Microswitch_Adjustable_Clamp','ZeroTrustUSB_SwitchClamp_PROVISIONAL_NOT_FOR_PRINT.stl')]:
        options=exp.createSTLExportOptions(b.component(name),os.path.join(ROOT,file));options.isBinaryFormat=True;options.unitType=adsk.fusion.DistanceUnits.MillimeterDistanceUnits
        if not exp.execute(options):raise RuntimeError('Mesh export failed: '+file)
    path=os.path.join(ROOT,'ZeroTrustUSB_Enclosure_Assembly_PROVISIONAL.f3d')
    if not exp.execute(exp.createFusionArchiveExportOptions(path)):raise RuntimeError('Editable assembly export failed.')
    b.doc.save('ZeroTrustUSB provisional enclosure assembly: native features, source-model mounts and editable unverified interfaces')
    print('Editable F3D and separate provisional base/lid STL exports saved.')

def views(mode):
    b=Builder();d=b.d;vp=b.app.activeViewport
    # Turn off references, sketches, and construction planes for actual CAD images.
    for c in d.allComponents:
        c.isJointsFolderLightBulbOn=False
        for s in c.sketches:s.isVisible=False
        for p in c.constructionPlanes:p.isLightBulbOn=False
    for o in b.root.allOccurrences:
        if any(k in o.component.name for k in ['Hidden_References','Wiring_And_ScrewAccess','EnclosureEnvelope']):o.isLightBulbOn=False
    sec=next((a for a in d.analyses.sectionAnalyses if a.name=='ZeroTrustUSB_Section_through_Display_and_PCB'),None)
    if sec:sec.isLightBulbOn=False
    lid_names=['Removable_Lid_PROVISIONAL','Display_Assembly_SOURCE_BASED','RFID_Assembly_UNVERIFIED','RGB_Assembly_UNVERIFIED','Lid_Module_Hardware_ASSUMED']
    for name in lid_names:occ(b,name).isLightBulbOn=(mode!='open')
    for body in b.component('Mounting_Hardware_ASSUMED').bRepBodies:
        if 'Lid' in body.name:body.isLightBulbOn=(mode!='open')
    if mode=='closed':
        for n in ['lid_view_offset','pcb_view_offset','module_view_offset']:b.p(n,'0 mm')
    elif mode=='open':
        b.p('lid_view_offset','0 mm');b.p('pcb_view_offset','0 mm');b.p('module_view_offset','0 mm')
    elif mode=='exploded':
        b.p('lid_view_offset','150 mm');b.p('pcb_view_offset','85 mm');b.p('module_view_offset','110 mm')
    elif mode=='section':
        for n in ['lid_view_offset','pcb_view_offset','module_view_offset']:b.p(n,'0 mm')
        if not sec:
            inp=d.analyses.sectionAnalyses.createInput(b.root.xZConstructionPlane,5.3)
            sec=d.analyses.sectionAnalyses.add(inp);sec.name='ZeroTrustUSB_Section_through_Display_and_PCB'
        d.analyses.isLightBulbOn=True;sec.isLightBulbOn=True;sec.isHatchShown=True
    else:raise RuntimeError('Unknown view')
    d.computeAll()
    camera=vp.camera
    if mode=='open':camera.viewOrientation=adsk.core.ViewOrientations.TopViewOrientation
    else:
        camera.eye=adsk.core.Point3D.create(-23,40,45);camera.target=adsk.core.Point3D.create(12.5,10.5,4.25);camera.upVector=adsk.core.Vector3D.create(0,0,1)
    camera.isFitView=True;vp.camera=camera;vp.fit()
    if not vp.saveAsImageFile(os.path.join(ROOT,'enclosure-'+mode+'.png'),1800,1200):raise RuntimeError('View image export failed.')
    if mode=='section':sec.isLightBulbOn=False
    print('Actual Fusion CAD view saved: '+mode)


def collision_fixes():
    b=Builder();d=b.d
    b.p('ts3_y','174 mm','Clears the rear corner lid boss while remaining near the USB host.')
    base=b.component('Enclosure_Base_PROVISIONAL')
    for i in [1,2]:
        sk=base.sketches.itemByName('SOURCE_Click_Board_Edge_Support_'+str(i)+'_Sketch')
        sk.sketchDimensions.item(1).parameter.expression='8 mm'
        sk.sketchDimensions.item(3).parameter.expression='37 mm'
    ret=b.component('PROVISIONAL_RFID_Removable_End_Retainer')
    f=ret.features.extrudeFeatures.itemByName('RFID_Removable_Polymer_End_Bar')
    adsk.fusion.DistanceExtentDefinition.cast(f.extentOne).distance.expression='2 mm'
    d.computeAll()
    if health(d):raise RuntimeError('Feature messages after collision corrections.')
    b.doc.save('Corrected TS3 corner clearance, Click header clearance and RFID removable end bar')
    print('Three external collision classes corrected; source models unchanged.')


def access_corrections():
    b=Builder();base=b.component('Enclosure_Base_PROVISIONAL');ref=b.component('Wiring_And_ScrewAccess_PROVISIONAL')
    for name in ['PROVISIONAL_Device_USB_Grip_Access_SOURCE_Position','PROVISIONAL_Computer_USB_Grip_Access','PROVISIONAL_ESP32_Programming_Access']:
        sk=base.sketches.itemByName(name+'_Sketch')
        sk.sketchDimensions.item(2).parameter.expression='1 mm'
        if abs(sk.sketchCurves.sketchLines.item(0).startSketchPoint.geometry.x*10+1)>0.001:raise RuntimeError('Left-side cut did not move to -1 mm: '+name)
    for name in ['PROVISIONAL_Device_Plug_And_Insert_Travel','PROVISIONAL_Computer_Plug_Access']:
        sk=ref.sketches.itemByName(name+'_Sketch');sk.sketchDimensions.item(2).parameter.expression='cable_access_length'
        if abs(sk.sketchCurves.sketchLines.item(0).startSketchPoint.geometry.x*10+35)>0.001:raise RuntimeError('Plug reservation did not move outside case: '+name)
    b.d.computeAll()
    if health(b.d):raise RuntimeError('Feature messages after access correction')
    b.doc.save('Corrected left opening and plug-reference dimension directions; through-wall access verified')
    print('Left ports start at X=-1 mm; plug grip reservations start at X=-35 mm.')
