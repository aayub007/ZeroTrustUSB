# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
import adsk.core, adsk.fusion, json, os
ROOT=r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical'

def run(_context: str):
    app=adsk.core.Application.get()
    doc=app.activeDocument
    if doc.dataFile.id!='urn:adsk.wipprod:dm.lineage:HuNoXnpKRzaUNEx4vQy8gQ': raise RuntimeError('Unexpected mechanical document.')
    d=adsk.fusion.Design.cast(app.activeProduct)
    d.userParameters.itemByName('switch_x').expression='134 mm'
    # Verify an actual dependency, then restore the parameter.
    clone=next(o for o in d.rootComponent.occurrences if o.component.name.startswith('PLACEHOLDER_Actual_ESP32'))
    parameter=d.userParameters.itemByName('esp32_length')
    saved=parameter.expression
    before=clone.preciseBoundingBox.maxPoint.x-clone.preciseBoundingBox.minPoint.x
    parameter.expression='72 mm'
    d.computeAll()
    changed=clone.preciseBoundingBox.maxPoint.x-clone.preciseBoundingBox.minPoint.x
    parameter.expression=saved
    d.computeAll()
    if abs(before-7.0)>1e-5 or abs(changed-7.2)>1e-5: raise RuntimeError('Envelope parameter dependency did not update geometry.')
    for c in d.allComponents:
        for s in c.sketches:
            if '_SOURCE_REFERENCE_ONLY' in s.name:s.isVisible=False
    bounds=[]
    for o in d.rootComponent.occurrences:
        if o.component.name=='Wiring_And_ScrewAccess_PROVISIONAL':continue
        if not o.component.bRepBodies.count and not o.childOccurrences.count:continue
        b=o.preciseBoundingBox
        if b: bounds.append({'name':o.component.name,'min_mm':[round(b.minPoint.x*10,5),round(b.minPoint.y*10,5),round(b.minPoint.z*10,5)],'max_mm':[round(b.maxPoint.x*10,5),round(b.maxPoint.y*10,5),round(b.maxPoint.z*10,5)]})
    overlaps=[]
    for i,a in enumerate(bounds):
        for b in bounds[i+1:]:
            penetration=[min(a['max_mm'][k],b['max_mm'][k])-max(a['min_mm'][k],b['min_mm'][k]) for k in range(3)]
            if all(v>0.02 for v in penetration):overlaps.append({'a':a['name'],'b':b['name'],'bbox_penetration_mm':penetration})
    errors=[{'index':i,'name':d.timeline.item(i).name,'message':d.timeline.item(i).errorOrWarningMessage} for i in range(d.timeline.count) if d.timeline.item(i).errorOrWarningMessage]
    if errors:raise RuntimeError('Timeline reports feature errors: '+json.dumps(errors))
    if overlaps:raise RuntimeError('Cross-component envelope overlaps: '+json.dumps(overlaps))
    output={'target_document':doc.name,'target_id':doc.dataFile.id,'capture_history':d.designType==adsk.fusion.DesignTypes.ParametricDesignType,'case_size_mm':[220,185,75],'top_level_components':d.rootComponent.occurrences.count,'timeline_entries':d.timeline.count,'user_parameters':d.userParameters.count,'placement_joints':d.rootComponent.joints.count,'rigid_manufacturer_groups':d.rootComponent.rigidGroups.count,'parameter_dependency_verified':True,'parameter_test':'ESP32 placeholder length 70 -> 72 -> 70 mm; bbox followed.','bounds':bounds,'cross_component_bbox_overlaps':overlaps,'timeline_messages':errors,'limitation':'Bounding-box separation is a packaging check, not exact solid interference or a verified fit of unidentified physical hardware.'}
    with open(os.path.join(ROOT,'layout-verification.json'),'w',encoding='utf8') as f:json.dump(output,f,indent=2)
    # Refresh positions in the recorded placeholder list after layout refinement.
    p=os.path.join(ROOT,'layout-components.json')
    with open(p,encoding='utf8') as f:rows=json.load(f)
    for r in rows:
        for suffix,field in [('x',0),('y',1),('z',2)]:r['position_mm'][field]=d.userParameters.itemByName(r['key']+'_'+suffix).value*10
    with open(p,'w',encoding='utf8') as f:json.dump(rows,f,indent=2)
    app.activeViewport.fit()
    app.activeViewport.saveAsImageFile(os.path.join(ROOT,'layout-preview.png'),1600,1000)
    manager=d.exportManager
    if not manager.execute(manager.createFusionArchiveExportOptions(os.path.join(ROOT,'ZeroTrustUSB_Provisional_Layout.f3d'))):raise RuntimeError('Layout archive export failed.')
    if not doc.save('Provisional enclosure arrangement: manufacturer STEP models, sourced PCB geometry, parameterized placeholders and access references. Physical identification gaps remain.'):raise RuntimeError('Could not save layout checkpoint.')
    print(json.dumps({k:v for k,v in output.items() if k!='bounds'}))
