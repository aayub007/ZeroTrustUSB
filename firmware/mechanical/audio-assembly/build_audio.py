"""Manufacturer PAM8302 plus listing-based mini-speaker and removable mounts."""
import sys,os,json,math
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\wide-150x120x60')
sys.path.insert(0,r'C:\Users\aayus\Desktop\Fall2026\TPJ\ZeroTrustUSB-push\firmware\mechanical\rfid-community-model')
from build_wide import B,activate,adsk,check_health,PCB,LCD,PARENT
from add_display import appearance,NEW,JOIN,CUT
from rebuild_simple import profiles_extrude
FOLDER=os.path.dirname(__file__)
AMP='MFR_Adafruit_2130_PAM8302_STEP_ConnectorHeightsUnverified'
SPEAKER='SPEAKER_DWEII_B0D7SC3ZFG_15x10x3p5_LISTING_ENVELOPE'
BAR='Speaker_Removable_Retainer_PROVISIONAL'

class AudioBuilder(B):
    def report(self,n,v):
        with open(os.path.join(FOLDER,n),'w') as f:json.dump(v,f,indent=2)

def pair(b,c,name,points,z,diam,h,op):
    s=b.sketch(c,name,z);a,zp=points
    line=s.sketchCurves.sketchLines.addByTwoPoints(adsk.core.Point3D.create(b.ev(a[0]),b.ev(a[1]),0),adsk.core.Point3D.create(b.ev(zp[0]),b.ev(zp[1]),0))
    vertical=abs(b.ev(a[0])-b.ev(zp[0]))<1e-7
    if vertical:s.geometricConstraints.addVertical(line)
    else:s.geometricConstraints.addHorizontal(line)
    line.isConstruction=True
    expr='('+zp[1]+')-('+a[1]+')' if vertical else '('+zp[0]+')-('+a[0]+')'
    orient=adsk.fusion.DimensionOrientations.VerticalDimensionOrientation if vertical else adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation
    s.sketchDimensions.addDistanceDimension(line.startSketchPoint,line.endSketchPoint,orient,adsk.core.Point3D.create(b.ev(a[0])+.5,b.ev(a[1])+.5,0)).parameter.expression=expr
    b.anchor(s,line.startSketchPoint,*a)
    for pt in [line.startSketchPoint,line.endSketchPoint]:
        q=s.sketchCurves.sketchCircles.addByCenterRadius(pt,b.ev(diam)/2)
        s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(pt.geometry.x+.3,pt.geometry.y+.3,0)).parameter.expression=diam
    return profiles_extrude(b,c,name,s,h,op)

def amp_points():return [('amp_x+21.59 mm','amp_y+2.286 mm'),('amp_x+21.59 mm','amp_y+12.954 mm')]
def speaker_points():return [('speaker_x-3.5 mm','speaker_y+1.6 mm'),('speaker_x+speaker_length+speaker_right_boss_offset','speaker_y+1.6 mm')]

def mate(b,c,exprs,name):
    occ=next(o for o in b.root.occurrences if o.component==c);occ.isGroundToParent=False
    base=b.component('Enclosure_Base');base_occ=next(o for o in b.root.occurrences if o.component==base)
    ji=base.jointOrigins.createInput(adsk.fusion.JointGeometry.createByPoint(base.originConstructionPoint))
    ji.offsetX=b.v(exprs[0]);ji.offsetY=b.v(exprs[1]);ji.offsetZ=b.v(exprs[2])
    origin=base.jointOrigins.add(ji);origin.name=name+'_Parametric_Origin';origin.isLightBulbOn=False
    source=adsk.fusion.JointGeometry.createByPoint(c.originConstructionPoint.createForAssemblyContext(occ))
    inp=b.root.joints.createInput(source,origin.createForAssemblyContext(base_occ));inp.setAsRigidJointMotion();inp.isFlipped=False
    b.root.joints.add(inp).name=name+'_Rigid_Mate'
    return occ

def screw(b,name,x,y,bearing):
    c=b.newcomponent(name)
    def disk(label,z,diam,height,op):
        s=b.sketch(c,label,z);q=s.sketchCurves.sketchCircles.addByCenterRadius(s.originPoint,b.ev(diam)/2)
        s.sketchDimensions.addDiameterDimension(q,adsk.core.Point3D.create(.3,.3,0)).parameter.expression=diam
        return profiles_extrude(b,c,label,s,height,op)
    disk('M2_Unthreaded_Nominal_Shank','0 mm','audio_screw_diameter','audio_screw_length',NEW)
    disk('M2_Assumed_Head','audio_screw_length','audio_screw_head_diameter','audio_screw_head_height',JOIN)
    b.box(c,'Assumed_Slotted_Drive','-1.1 mm','-0.25 mm','audio_screw_length+audio_screw_head_height-0.5 mm','2.2 mm','0.5 mm','0.5 mm',CUT)
    mate(b,c,[x,y,'('+bearing+')-audio_screw_length'],name)

def build_amp():
    activate();b=AudioBuilder();d=b.d
    if d.attributes.itemByName('AudioAssembly','amp'):raise RuntimeError('Amp already built')
    backup=os.path.join(FOLDER,'Before_Audio_Addition_BACKUP.f3d')
    if not os.path.exists(backup) and not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
    if not b.doc.save('Checkpoint before PAM8302 and selected mini speaker addition'):raise RuntimeError('Save failed')
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
    b.report('pre-audio-state.json',{'lid_pose':lid.transform2.asArray(),'document':b.doc.name})
    for n,e in [('audio_screw_diameter','2 mm'),('audio_screw_length','6 mm'),('audio_screw_head_diameter','3.8 mm'),('audio_screw_head_height','1.6 mm'),('audio_pilot_diameter','1.6 mm'),('audio_mount_boss_diameter','4.5 mm'),('amp_x','20 mm'),('amp_y','outside_width-18.7 mm'),('amp_z','7 mm'),('amp_board_thickness','1.6 mm'),('amp_pilot_depth','4.9 mm')]:b.p(n,e,'PAM8302 source XY; mechanical mounts and nominal M2 hardware are PROVISIONAL. Verify fastener purchase, printed/tapped pilot fit and installed connector heights.')
    base=b.component('Enclosure_Base')
    # Three low walls plus the case rear wall form the surrounding holder.
    b.box(base,'PAM8302_Holder_Left_Wall','amp_x-1.8 mm','amp_y-1.5 mm','floor_thickness','1.5 mm','outside_width-wall_thickness-amp_y+1.5 mm','5 mm',JOIN)
    b.box(base,'PAM8302_Holder_Right_Wall','amp_x+24.43 mm','amp_y-1.5 mm','floor_thickness','1.5 mm','outside_width-wall_thickness-amp_y+1.5 mm','5 mm',JOIN)
    b.box(base,'PAM8302_Holder_Front_Wall','amp_x-1.8 mm','amp_y-1.5 mm','floor_thickness','27.73 mm','1.2 mm','5 mm',JOIN)
    pair(b,base,'PAM8302_Two_Source_Mount_Bosses',amp_points(),'floor_thickness','audio_mount_boss_diameter','amp_z-floor_thickness',JOIN)
    pair(b,base,'PAM8302_Two_M2_Blind_Pilots',amp_points(),'amp_z-amp_pilot_depth','audio_pilot_diameter','amp_pilot_depth',CUT)
    c=b.newcomponent(AMP)
    path=os.path.join(os.path.dirname(FOLDER),'research','2130 PAM8302.step')
    if not b.app.importManager.importToTarget(b.app.importManager.createSTEPImportOptions(path),c):raise RuntimeError('Amp STEP import failed')
    for child in c.occurrences:child.isGroundToParent=True
    mate(b,c,['amp_x','amp_y','amp_z'],'PAM8302_Manufacturer_Model')
    for i,(x,y) in enumerate(amp_points(),1):screw(b,'PAM8302_M2x6_Screw_'+str(i)+'_NOMINAL_NO_THREADS',x,y,'amp_z+amp_board_thickness')
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    d.attributes.add('AudioAssembly','amp','Adafruit 2130 STEP and two nominal M2x6 mounts')
    print('Manufacturer amplifier STEP, surrounding holder and two M2x6 screws built.')

def build_speaker():
    b=AudioBuilder();d=b.d
    if d.attributes.itemByName('AudioAssembly','speaker'):raise RuntimeError('Speaker already built')
    for n,e in [('speaker_length','15 mm'),('speaker_height','10 mm'),('speaker_depth','3.5 mm'),('speaker_x','70 mm'),('speaker_y','outside_width-7.3 mm'),('speaker_z','15 mm'),('speaker_retainer_thickness','1.5 mm'),('speaker_mount_clearance','0.3 mm'),('speaker_right_boss_offset','3.5 mm')]:b.p(n,e,'DWEII B0D7SC3ZFG listing envelope 15x10x3.5 mm. No manufacturer STEP/detailed mounting drawing found. Holder, cable exit, acoustic opening and clamp contact are provisional; do not press diaphragm.')
    c=b.newcomponent(SPEAKER)
    b.box(c,'LISTING_Envelope_NOT_Exact_Speaker_Geometry','speaker_x','speaker_y','speaker_z','speaker_length','speaker_depth','speaker_height')
    c.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
    next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
    base=b.component('Enclosure_Base')
    b.box(base,'MiniSpeaker_Provisional_Bottom_Ledge','speaker_x-1.8 mm','speaker_y-0.5 mm','speaker_z-1.8 mm','speaker_length+3.6 mm','outside_width-wall_thickness-speaker_y+0.5 mm','1.8 mm',JOIN)
    for label,x in [('Left','speaker_x-1.8 mm'),('Right','speaker_x+speaker_length+0.3 mm')]:
        b.box(base,'MiniSpeaker_'+label+'_Side_Cradle',x,'speaker_y-0.5 mm','speaker_z-1.8 mm','1.5 mm','outside_width-wall_thickness-speaker_y+0.5 mm','speaker_height+1.8 mm',JOIN)
    pair(b,base,'MiniSpeaker_Two_Retainer_Bosses',speaker_points(),'speaker_z-1.8 mm','audio_mount_boss_diameter','speaker_height+2.1 mm',JOIN)
    pair(b,base,'MiniSpeaker_Two_M2_Retainer_Pilots',speaker_points(),'speaker_z+speaker_height+0.3 mm-5 mm','audio_pilot_diameter','5 mm',CUT)
    # Open the right channel for the photographed cable end. Actual cable
    # termination and connector pitch are not mechanically verified.
    b.box(base,'MiniSpeaker_Provisional_Right_Wire_Notch','speaker_x+speaker_length+0.3 mm','speaker_y-0.5 mm','speaker_z+2 mm','1.5 mm','outside_width-wall_thickness-speaker_y+0.5 mm','6 mm',CUT)
    c=b.newcomponent(BAR)
    b.box(c,'Speaker_LiftOff_Retainer','speaker_x-5.75 mm','speaker_y-0.65 mm','speaker_z+speaker_height+0.3 mm','speaker_length+11.5 mm','4.5 mm','speaker_retainer_thickness')
    pair(b,c,'Two_M2_Retainer_Clearance_Holes',speaker_points(),'speaker_z+speaker_height+0.3 mm','2.2 mm','speaker_retainer_thickness',CUT)
    next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
    for i,(x,y) in enumerate(speaker_points(),1):screw(b,'MiniSpeaker_Retainer_M2x6_Screw_'+str(i)+'_NOMINAL_NO_THREADS',x,y,'speaker_z+speaker_height+0.3 mm+speaker_retainer_thickness')
    for i in range(5):
        b.box(base,'MiniSpeaker_PROVISIONAL_Sound_Slot_'+str(i+1),'speaker_x+'+str(2+i*2.5)+' mm','outside_width-wall_thickness','speaker_z+2 mm','1.2 mm','wall_thickness','6 mm',CUT)
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    d.attributes.add('AudioAssembly','speaker','DWEII listing envelope; detachable two-screw retainer and provisional sound slots')
    print('Selected mini-speaker listing envelope, removable cradle and sound slots built.')
