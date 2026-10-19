# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"""Native Fusion helpers. Millimetre expressions drive real timeline geometry."""
import adsk.core, adsk.fusion, os, json
ROOT=r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical'
TARGET='urn:adsk.wipprod:dm.lineage:HuNoXnpKRzaUNEx4vQy8gQ'
NEW=adsk.fusion.FeatureOperations.NewBodyFeatureOperation
JOIN=adsk.fusion.FeatureOperations.JoinFeatureOperation
CUT=adsk.fusion.FeatureOperations.CutFeatureOperation

class Builder:
    def __init__(self):
        self.app=adsk.core.Application.get();self.doc=self.app.activeDocument
        if self.doc.dataFile.id!=TARGET:raise RuntimeError('Wrong document; no enclosure edits authorized here.')
        self.d=adsk.fusion.Design.cast(self.app.activeProduct);self.root=self.d.rootComponent
        if self.d.designType!=adsk.fusion.DesignTypes.ParametricDesignType:raise RuntimeError('History is disabled.')
    def v(self,e):return adsk.core.ValueInput.createByString(str(e))
    def ev(self,e):return self.d.unitsManager.evaluateExpression(str(e),'mm')
    def p(self,n,e,comment='PROVISIONAL FDM design choice; verify actual physical fit.'):
        p=self.d.userParameters.itemByName(n)
        if p:p.expression=str(e)
        else:p=self.d.userParameters.add(n,self.v(e),'mm',comment)
        return p
    def component(self,name,prefix=None):
        for c in self.d.allComponents:
            if c.name==name or (prefix and c.name.startswith(prefix)):return c
        raise RuntimeError('Required existing component not found: '+name)
    def newcomponent(self,name):
        if any(c.name==name for c in self.d.allComponents):raise RuntimeError('Duplicate component '+name)
        o=self.root.occurrences.addNewComponent(adsk.core.Matrix3D.create());o.component.name=name
        return o.component
    def plane(self,c,name,z,base=None):
        inp=c.constructionPlanes.createInput();inp.setByOffset(base or c.xYConstructionPlane,self.v(z))
        p=c.constructionPlanes.add(inp);p.name=name+'_Plane';p.isLightBulbOn=False
        return p
    def sketch(self,c,name,z='0 mm',base=None):
        s=c.sketches.add(self.plane(c,name,z,base));s.name=name+'_Sketch';s.isComputeDeferred=True
        return s
    def anchor(self,s,p,x,y):
        xx=self.ev(x);yy=self.ev(y)
        params=[]
        if abs(xx)+abs(yy)<1e-8:
            if p!=s.originPoint:s.geometricConstraints.addCoincident(p,s.originPoint)
            return
        if abs(xx)<1e-7:s.geometricConstraints.addVerticalPoints(s.originPoint,p)
        else:params.append((s.sketchDimensions.addDistanceDimension(s.originPoint,p,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,adsk.core.Point3D.create(xx/2,yy-.25,0)).parameter,str(x)))
        if abs(yy)<1e-7:s.geometricConstraints.addHorizontalPoints(s.originPoint,p)
        else:params.append((s.sketchDimensions.addDistanceDimension(s.originPoint,p,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,adsk.core.Point3D.create(xx-.25,yy/2,0)).parameter,str(y)))
        for param,expr in params:param.expression=('-('+expr+')') if self.ev(expr)<0 else expr
    def rect(self,s,x,y,l,w):
        xx,yy,ll,ww=[self.ev(e) for e in [x,y,l,w]]
        start=s.originPoint if abs(xx)+abs(yy)<1e-8 else adsk.core.Point3D.create(xx,yy,0)
        ls=s.sketchCurves.sketchLines.addTwoPointRectangle(start,adsk.core.Point3D.create(xx+ll,yy+ww,0))
        for i in [0,2]:s.geometricConstraints.addHorizontal(ls.item(i))
        for i in [1,3]:s.geometricConstraints.addVertical(ls.item(i))
        s.sketchDimensions.addDistanceDimension(ls.item(0).startSketchPoint,ls.item(0).endSketchPoint,adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation,adsk.core.Point3D.create(xx+ll/2,yy-.15,0)).parameter.expression=str(l)
        s.sketchDimensions.addDistanceDimension(ls.item(1).startSketchPoint,ls.item(1).endSketchPoint,adsk.fusion.DimensionOrientations.VerticalDimensionOrientation,adsk.core.Point3D.create(xx+ll+.15,yy+ww/2,0)).parameter.expression=str(w)
        if start!=s.originPoint:self.anchor(s,ls.item(0).startSketchPoint,x,y)
        return ls
    def circles(self,s,x,y,diameters):
        xx,yy=self.ev(x),self.ev(y)
        center=s.sketchPoints.add(adsk.core.Point3D.create(xx,yy,0))
        for i,diam in enumerate(diameters):
            circle=s.sketchCurves.sketchCircles.addByCenterRadius(center,self.ev(diam)/2)
            s.sketchDimensions.addDiameterDimension(circle,adsk.core.Point3D.create(xx+.3+i*.2,yy+.3,0)).parameter.expression=str(diam)
        self.report('constraint-debug.json',{'x':str(x),'y':str(y),'dimensions':[q.parameter.expression for q in s.sketchDimensions],'constraints':s.geometricConstraints.count,'center':[center.geometry.x,center.geometry.y]})
        self.anchor(s,center,x,y)
    def extrude(self,c,name,s,height,op=NEW,loops=None):
        self.report('enclosure-progress.json',{'operation':name,'state':'computing native extrusion'})
        s.isComputeDeferred=False
        if loops is None:p=s.profiles.item(0)
        else:p=next(p for p in s.profiles if p.profileLoops.count==loops)
        if op==CUT:
            inp=c.features.extrudeFeatures.createInput(p,op)
            inp.setDistanceExtent(False,self.v(height))
            inp.participantBodies=list(c.bRepBodies)
            f=c.features.extrudeFeatures.add(inp)
        else:f=c.features.extrudeFeatures.addSimple(p,self.v(height),op)
        f.name=name;s.isVisible=False
        if f.bodies.count:f.bodies.item(0).name=c.name if op==NEW else f.bodies.item(0).name
        return f
    def box(self,c,name,x,y,z,l,w,h,op=NEW,base=None):
        s=self.sketch(c,name,z,base);self.rect(s,x,y,l,w)
        return self.extrude(c,name,s,h,op)
    def disk(self,c,name,x,y,z,d,h,op=NEW,inner=None):
        s=self.sketch(c,name,z);self.circles(s,x,y,[d]+([inner] if inner else []))
        return self.extrude(c,name,s,h,op,2 if inner else 1)
    def stage(self,start,name):
        end=self.d.timeline.count-1
        if end>start:self.d.timeline.timelineGroups.add(start,end).name=name
        self.d.computeAll()
    def report(self,path,value):
        with open(os.path.join(ROOT,path),'w',encoding='utf8') as f:json.dump(value,f,indent=2)

