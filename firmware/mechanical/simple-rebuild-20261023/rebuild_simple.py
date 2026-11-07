"""Three-component mechanical rebuild. Run stages only in the verified existing document."""
import sys, os, json, math, importlib
sys.path.insert(0, r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical')
import enclosure_common
importlib.reload(enclosure_common)
from enclosure_common import Builder, NEW, JOIN, CUT, adsk
FOLDER = r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\simple-rebuild-20261023'

class SimpleBuilder(Builder):
    def __init__(self):
        super().__init__()
        self.planes = {}
    def report(self, name, data):
        with open(os.path.join(FOLDER, name), 'w', encoding='utf8') as f: json.dump(data, f, indent=2)
    def sketch(self, c, name, z='0 mm', base=None):
        key=(c.name,str(z))
        if key not in self.planes:
            self.planes[key]=c.xYConstructionPlane if str(z)=='0 mm' else self.plane(c,name,z)
        s=c.sketches.add(self.planes[key]);s.name=name+'_Sketch';s.isComputeDeferred=True
        return s
    def circles(self,s,x,y,diameters):
        s.isComputeDeferred=False
        xx,yy=self.ev(x),self.ev(y)
        center=s.sketchPoints.add(adsk.core.Point3D.create(xx,yy,0))
        for i,diam in enumerate(diameters):
            q=s.sketchCurves.sketchCircles.addByCenterRadius(center,self.ev(diam)/2)
            s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(xx+.3+i*.2,yy+.3,0)).parameter.expression=diam
        self.anchor(s,center,x,y)

def lid_points():
    return [('lid_boss_offset','lid_boss_offset'),('outside_length-lid_boss_offset','lid_boss_offset'),('lid_boss_offset','outside_width-lid_boss_offset'),('outside_length-lid_boss_offset','outside_width-lid_boss_offset')]

def pcb_points():
    return [('pcb_origin_x+pcb_hole_inset_x','pcb_origin_y+pcb_hole_inset_y'),('pcb_origin_x+pcb_length-pcb_hole_inset_x','pcb_origin_y+pcb_hole_inset_y'),('pcb_origin_x+pcb_hole_inset_x','pcb_origin_y+pcb_width-pcb_hole_inset_y'),('pcb_origin_x+pcb_length-pcb_hole_inset_x','pcb_origin_y+pcb_width-pcb_hole_inset_y')]

def profiles_extrude(b,c,name,s,h,op):
    s.isComputeDeferred=False
    profiles=adsk.core.ObjectCollection.create()
    for p in s.profiles:profiles.add(p)
    inp=c.features.extrudeFeatures.createInput(profiles,op)
    inp.setDistanceExtent(False,b.v(h))
    if op==CUT:inp.participantBodies=list(c.bRepBodies)
    f=c.features.extrudeFeatures.add(inp);f.name=name;s.isVisible=False
    return f

def circles_feature(b,c,name,points,z,diameter,height,op):
    s=b.sketch(c,name,z)
    # A constrained construction rectangle defines the four hole centers.
    lines=b.rect(s,points[0][0],points[0][1],'('+points[1][0]+')-('+points[0][0]+')','('+points[2][1]+')-('+points[0][1]+')')
    for line in lines:line.isConstruction=True
    for line in lines:
        q=s.sketchCurves.sketchCircles.addByCenterRadius(line.startSketchPoint,b.ev(diameter)/2)
        s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(q.centerSketchPoint.geometry.x+.3,q.centerSketchPoint.geometry.y+.3,0)).parameter.expression=diameter
    return profiles_extrude(b,c,name,s,height,op)

def fillet_outside(b,c,name):
    edges=adsk.core.ObjectCollection.create()
    for e in c.bRepBodies.item(0).edges:
        q=e.boundingBox
        if q.maxPoint.x-q.minPoint.x<1e-7 and q.maxPoint.y-q.minPoint.y<1e-7 and q.maxPoint.z-q.minPoint.z>0.2:
            if (abs(q.minPoint.x)<1e-7 or abs(q.minPoint.x-b.ev('outside_length'))<1e-7) and (abs(q.minPoint.y)<1e-7 or abs(q.minPoint.y-b.ev('outside_width'))<1e-7):edges.add(e)
    if edges.count!=4:raise RuntimeError('Expected four outer vertical corner edges for '+name)
    inp=c.features.filletFeatures.createInput();inp.edgeSetInputs.addConstantRadiusEdgeSet(edges,b.v('outside_corner_radius'),False)
    c.features.filletFeatures.add(inp).name=name

def stage(index):
    b=SimpleBuilder();d=b.d;start=d.timeline.count
    if d.attributes.itemByName('Simple_Rebuild',str(index)):raise RuntimeError('Stage already completed')
    if index==1:
        if b.root.occurrences.count or d.timeline.count or d.userParameters.count:raise RuntimeError('Mechanical reset is not empty')
        params=[('outside_length','220 mm'),('outside_width','185 mm'),('closed_height','75 mm'),('wall_thickness','3 mm'),('floor_thickness','3 mm'),('lid_thickness','3 mm'),('lip_depth','3 mm'),('lid_fit_clearance','0.3 mm'),('lip_thickness','2 mm'),('outside_corner_radius','2 mm'),('lid_boss_offset','7 mm'),('lid_boss_diameter','10 mm'),('lip_corner_relief','14 mm'),('m3_clearance_diameter','3.4 mm'),('m3_pilot_diameter','2.5 mm'),('lid_pilot_depth','12 mm'),('lid_screw_length','12 mm'),('button_head_diameter','5.7 mm'),('button_head_height','1.65 mm'),('lid_counterbore_diameter','6.4 mm'),('lid_counterbore_depth','1.8 mm'),('pcb_length','160 mm'),('pcb_width','100 mm'),('pcb_thickness','1.6 mm'),('pcb_underside_clearance','8 mm'),('pcb_hole_inset_x','5 mm'),('pcb_hole_inset_y','5 mm'),('pcb_standoff_diameter','8 mm'),('pcb_pilot_depth','7 mm'),('pcb_screw_length','8 mm'),('tool_clearance_diameter','8 mm'),('lid_driver_diameter','4 mm'),('pcb_origin_x','(outside_length-pcb_length)/2'),('pcb_origin_y','(outside_width-pcb_width)/2')]
        for name,expression in params:
            comment='PROVISIONAL mechanical design dimension; verify printing and hardware fit.'
            if name.startswith('pcb_'):comment='PROVISIONAL PCB reference: 160 x 100 x 1.6 mm; four 5 mm inset holes are NOT verified board mounting positions.'
            b.p(name,expression,comment)
        c=b.newcomponent('Enclosure_Base')
        b.box(c,'Base_Solid_Floor','0 mm','0 mm','0 mm','outside_length','outside_width','floor_thickness')
        s=b.sketch(c,'Base_Perimeter_Walls','floor_thickness')
        b.rect(s,'0 mm','0 mm','outside_length','outside_width')
        b.rect(s,'wall_thickness','wall_thickness','outside_length-2*wall_thickness','outside_width-2*wall_thickness')
        b.extrude(c,'Base_Perimeter_Walls',s,'closed_height-lid_thickness-floor_thickness',JOIN,2)
        circles_feature(b,c,'Four_Lid_Screw_Bosses',lid_points(),'floor_thickness','lid_boss_diameter','closed_height-lid_thickness-floor_thickness',JOIN)
        circles_feature(b,c,'Four_Lid_M3_Tap_Pilots',lid_points(),'closed_height-lid_thickness-lid_pilot_depth','m3_pilot_diameter','lid_pilot_depth',CUT)
        circles_feature(b,c,'Four_Central_PCB_Standoffs_PROVISIONAL',pcb_points(),'floor_thickness','pcb_standoff_diameter','pcb_underside_clearance',JOIN)
        circles_feature(b,c,'Four_PCB_M3_Tap_Pilots_PROVISIONAL',pcb_points(),'floor_thickness+pcb_underside_clearance-pcb_pilot_depth','m3_pilot_diameter','pcb_pilot_depth',CUT)
        fillet_outside(b,c,'Base_Outside_Corner_R2')
        label='01 - Base, four lid bosses and four provisional PCB standoffs'
    elif index==2:
        c=b.newcomponent('Removable_Lid')
        b.box(c,'Lid_Plate','0 mm','0 mm','closed_height-lid_thickness','outside_length','outside_width','lid_thickness')
        s=b.sketch(c,'Lid_Inside_Locating_Lip','closed_height-lid_thickness-lip_depth')
        b.rect(s,'wall_thickness+lid_fit_clearance','wall_thickness+lid_fit_clearance','outside_length-2*(wall_thickness+lid_fit_clearance)','outside_width-2*(wall_thickness+lid_fit_clearance)')
        b.rect(s,'wall_thickness+lid_fit_clearance+lip_thickness','wall_thickness+lid_fit_clearance+lip_thickness','outside_length-2*(wall_thickness+lid_fit_clearance+lip_thickness)','outside_width-2*(wall_thickness+lid_fit_clearance+lip_thickness)')
        b.extrude(c,'Lid_Inside_Locating_Lip',s,'lip_depth',JOIN,2)
        circles_feature(b,c,'Lid_Lip_Clearance_Around_Four_Bosses',lid_points(),'closed_height-lid_thickness-lip_depth','lip_corner_relief','lip_depth',CUT)
        circles_feature(b,c,'Four_Lid_M3_Clearance_Holes',lid_points(),'closed_height-lid_thickness','m3_clearance_diameter','lid_thickness',CUT)
        circles_feature(b,c,'Four_Lid_Button_Head_Counterbores',lid_points(),'closed_height-lid_counterbore_depth','lid_counterbore_diameter','lid_counterbore_depth',CUT)
        fillet_outside(b,c,'Lid_Outside_Corner_R2')
        label='02 - Removable lid, locating lip and accessible M3 fasteners'
    elif index==3:
        c=b.newcomponent('PCB_Reference_PROVISIONAL_160x100_Mounts_Unverified')
        b.box(c,'Centered_PCB_Reference_Plate_PROVISIONAL','pcb_origin_x','pcb_origin_y','floor_thickness+pcb_underside_clearance','pcb_length','pcb_width','pcb_thickness')
        circles_feature(b,c,'Four_PCB_Clearance_Holes_PROVISIONAL',pcb_points(),'floor_thickness+pcb_underside_clearance','m3_clearance_diameter','pcb_thickness',CUT)
        label='03 - Separate centered PCB reference with provisional mounting holes'
    else:raise RuntimeError('Unknown stage')
    c.bRepBodies.item(0).name=c.name
    b.stage(start,label);d.attributes.add('Simple_Rebuild',str(index),'complete')
    if c.bRepBodies.count!=1:raise RuntimeError('Expected one solid in '+c.name)
    b.doc.save('Simple enclosure rebuild - '+label)
    print(json.dumps({'completed_stage':index,'component':c.name,'bodies':c.bRepBodies.count,'parameters':d.userParameters.count}))
