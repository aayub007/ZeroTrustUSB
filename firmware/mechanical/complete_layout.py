# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
import adsk.core, adsk.fusion, json, os
ROOT=r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical'

def run(_context: str):
    app=adsk.core.Application.get()
    if app.activeDocument.dataFile.id!='urn:adsk.wipprod:dm.lineage:HuNoXnpKRzaUNEx4vQy8gQ': raise RuntimeError('Unexpected mechanical document.')
    d=adsk.fusion.Design.cast(app.activeProduct)
    root=d.rootComponent
    def val(s): return adsk.core.ValueInput.createByString(s)
    def param(n,e,c):
        if not d.userParameters.itemByName(n): d.userParameters.add(n,val(e),'mm',c)
    for n,e in [('case_width','185 mm'),('ina_y','128 mm'),('switch_x','137 mm'),('switch_y','154 mm'),('usbpanel_y','160 mm')]: d.userParameters.itemByName(n).expression=e
    d.computeAll()
    access=next(o for o in root.occurrences if o.component.name=='Wiring_And_ScrewAccess_PROVISIONAL')
    if access.component.sketches.count: raise RuntimeError('Access references already exist.')
    def offset_plane(c,key,z):
        pi=c.constructionPlanes.createInput()
        pi.setByOffset(c.xYConstructionPlane,val(z))
        p=c.constructionPlanes.add(pi)
        p.name=key+'_ReferenceLevel'
        p.isLightBulbOn=False
        return p
    def rectangle(c,key,x,y,z,l,w,h):
        values={}
        for suffix,exp in [('x',x),('y',y),('z',z),('length',l),('width',w),('height',h)]:
            n=key+'_'+suffix
            param(n,exp,'ASSUMED cable/service space; actual installed plug, bend radius and tool must be verified.')
            values[suffix]=d.userParameters.itemByName(n).value
        s=c.sketches.add(offset_plane(c,key,key+'_z'))
        s.name=key+'_EditableAccessSketch'
        a=values
        ls=s.sketchCurves.sketchLines.addTwoPointRectangle(adsk.core.Point3D.create(a['x'],a['y'],0),adsk.core.Point3D.create(a['x']+a['length'],a['y']+a['width'],0))
        for i in [0,2]:s.geometricConstraints.addHorizontal(ls.item(i))
        for i in [1,3]:s.geometricConstraints.addVertical(ls.item(i))
        for p1,p2,orient,text,exp in [(ls.item(0).startSketchPoint,ls.item(0).endSketchPoint,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,adsk.core.Point3D.create(a['x'],a['y']-.2,0),key+'_length'),(ls.item(1).startSketchPoint,ls.item(1).endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,adsk.core.Point3D.create(a['x']+a['length']+.2,a['y'],0),key+'_width'),(s.originPoint,ls.item(0).startSketchPoint,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,adsk.core.Point3D.create(a['x']/2,a['y']-.4,0),key+'_x'),(s.originPoint,ls.item(0).startSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,adsk.core.Point3D.create(a['x']-.4,a['y']/2,0),key+'_y')]:
            s.sketchDimensions.addDistanceDimension(p1,p2,orient,text).parameter.expression=exp
        f=c.features.extrudeFeatures.addSimple(s.profiles.item(0),val(key+'_height'),adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
        f.name=key+'_ServiceVolume_NOT_A_PART'
        f.bodies.item(0).name='ASSUMED_'+key+'_KEEP_OUT'
        s.isVisible=False
    rectangle(access.component,'host_usb_plug','host_x - 0.41374 mm - cable_access_length','host_y + 2.43 mm','host_z','cable_access_length','18 mm','12 mm')
    rectangle(access.component,'mux_usb_plug','mux_x + 4.7 mm','mux_y + 13.695 mm','mux_z','16 mm','cable_access_length','12 mm')
    rectangle(access.component,'ts3_usb_plug','ts3_x + 2.16 mm','ts3_y + ts3_width','ts3_z','16 mm','cable_access_length','12 mm')
    def circles(c,key,z,locations,diameter,comment):
        param(key+'_diameter',diameter,comment)
        for i,(xexp,yexp) in enumerate(locations):
            s=c.sketches.add(offset_plane(c,key+'_'+str(i+1),z))
            s.name=key+'_'+str(i+1)+'_SOURCE_REFERENCE_ONLY'
            xkey=key+'_'+str(i+1)+'_x'; ykey=key+'_'+str(i+1)+'_y'
            param(xkey,xexp,comment);param(ykey,yexp,comment)
            x=d.userParameters.itemByName(xkey).value;y=d.userParameters.itemByName(ykey).value
            circle=s.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(x,y,0),d.userParameters.itemByName(key+'_diameter').value/2)
            s.sketchDimensions.addDiameterDimension(circle,adsk.core.Point3D.create(x+.3,y+.3,0)).parameter.expression=key+'_diameter'
            s.sketchDimensions.addDistanceDimension(s.originPoint,circle.centerSketchPoint,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,adsk.core.Point3D.create(x/2,y-.3,0)).parameter.expression=xkey
            s.sketchDimensions.addDistanceDimension(s.originPoint,circle.centerSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,adsk.core.Point3D.create(x-.3,y/2,0)).parameter.expression=ykey
        return s
    display=next(c for c in d.allComponents if c.name.startswith('CAD_2050_'))
    circles(display,'display_mounts','display_pcb_z',[('display_pcb_x + '+str(x)+' mm','display_pcb_y + '+str(y)+' mm') for x,y in [(2.54,2.54),(2.54,63.5),(93.98,2.54),(93.98,63.5)]],'3 mm','Manufacturer PCB CAD mounting holes, rotated 90 degrees. Reference only; no enclosure bosses or cuts.')
    ts3=next(c for c in d.allComponents if c.name.startswith('CAD_5871_'))
    circles(ts3,'ts3_mounts','ts3_z',[('ts3_x + '+str(x)+' mm','ts3_y + '+str(y)+' mm') for x,y in [(2.54,2.54),(17.78,2.54),(2.54,20.32),(17.78,20.32)]],'2.5 mm','Manufacturer PCB CAD hole pattern. Reference only; no enclosure bosses or cuts.')
    circles(access.component,'limiter_screwdriver_access','limiter_z + 8.5 mm',[('limiter_x + '+str(x)+' mm','limiter_y + 35.95373 mm') for x in [7.366,9.906,12.95401,15.49401]],'screwdriver_access_diameter','Screw centers from manufacturer STEP screw-body axes; 8mm access diameter ASSUMED. Not mounting holes.')
    access.isLightBulbOn=False
    d.computeAll()
    app.activeViewport.fit()
    app.activeViewport.saveAsImageFile(os.path.join(ROOT,'layout-preview.png'),1600,1000)
    print(json.dumps({'timeline_count':d.timeline.count,'parameters':d.userParameters.count,'joints':root.joints.count,'named_components':root.occurrences.count,'case_size_mm':[220,185,75],'access_volumes':access.component.bRepBodies.count}))
