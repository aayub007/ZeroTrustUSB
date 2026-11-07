"""Reviewable speaker harness; unmeasured physical interfaces remain provisional."""
import os,json,math
from build_audio import AudioBuilder,activate,adsk,FOLDER,AMP,SPEAKER,BAR,NEW,JOIN,CUT,check_health
from add_display import appearance
from rebuild_simple import profiles_extrude

TERMINAL='PAM8302_Output_Terminal_CAD_Footprint_ASSUMED_HeightAndPorts'
RED='Speaker_Red_Lead_VO_PLUS_InsulationOD_UNMEASURED'
BLACK='Speaker_Black_Lead_VO_MINUS_NOT_GND_InsulationOD_UNMEASURED'
TIE='Speaker_Lead_CableTie_VISUAL_2p5mm_ActualSizeUnverified'

def prepare():
    activate();b=AudioBuilder();d=b.d
    if d.attributes.itemByName('SpeakerHarness','prepared'):raise RuntimeError('Already prepared')
    backup=os.path.join(FOLDER,'Before_Realistic_Speaker_Wiring_BACKUP.f3d')
    if not os.path.exists(backup) and not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
    if not b.doc.save('Checkpoint before speaker lead, output-terminal and wire-access refinements'):raise RuntimeError('Save failed')
    if d.snapshots.hasPendingSnapshot:d.snapshots.add()
    lid=next(o for o in b.root.occurrences if o.component.name=='Removable_Lid')
    b.report('pre-harness-state.json',{'document':b.doc.name,'lid_pose':lid.transform2.asArray(),'lid_visible':lid.isLightBulbOn})
    for name,e in [('speaker_right_boss_offset','8 mm'),('audio_driver_diameter','3 mm'),('speaker_wire_insulation_od','1 mm'),('speaker_wire_copper_visual_od','0.4 mm'),('speaker_wire_available_length','80 mm'),('speaker_wire_min_design_radius','2 mm'),('audio_terminal_height','7 mm'),('audio_terminal_port_diameter','1.8 mm'),('audio_terminal_port_z','amp_z+4.8 mm')]:b.p(name,e,'PROVISIONAL unmeasured speaker/terminal/wire interface. User delegated bare leads to PAM8302 screw terminal. Actual speaker tabs, wire gauge, terminal height, screw heads and port geometry require physical confirmation; not fabrication approved.')
    # Shift only the right retainer boss/fastener, opening space for a smooth
    # wire turn. Native sketches, dimensions and joint offsets remain editable.
    b.d.userParameters.itemByName('audio_screw_head_diameter').expression='3.5 mm'
    b.d.userParameters.itemByName('audio_screw_head_diameter').comment='PROVISIONAL small M2 head OD3.5 mm chosen to clear the source-footprint terminal. Verify purchased head size; previous OD3.8 collides with assumed terminal envelope.'
    base=b.component('Enclosure_Base')
    count=0
    for c in [base,b.component(BAR)]:
        for s in c.sketches:
            if any(k in s.name for k in ['MiniSpeaker_Two_Retainer_Bosses','MiniSpeaker_Two_M2_Retainer_Pilots','Two_M2_Retainer_Clearance_Holes']):
                for dim in s.sketchDimensions:
                    if 'speaker_length' in dim.parameter.expression:
                        dim.parameter.expression='speaker_length+speaker_right_boss_offset+3.5 mm';count+=1
            if s.name=='Speaker_LiftOff_Retainer_Sketch':
                for dim in s.sketchDimensions:
                    if 'speaker_length' in dim.parameter.expression:dim.parameter.expression='speaker_length+speaker_right_boss_offset+8 mm'
    if count!=3:raise RuntimeError('Expected three right-boss construction dimensions')
    for origin in base.jointOrigins:
        if origin.name=='MiniSpeaker_Retainer_M2x6_Screw_2_NOMINAL_NO_THREADS_Parametric_Origin':origin.offsetX.expression='speaker_x+speaker_length+speaker_right_boss_offset'
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    d.attributes.add('SpeakerHarness','prepared','Right boss shifted, source-reference terminal planned, bare lead termination chosen')
    print('Right speaker boss moved outward; conservative wire and terminal parameters added.')

def terminal_and_guide():
    b=AudioBuilder();d=b.d
    if d.attributes.itemByName('SpeakerHarness','terminal'):raise RuntimeError('Already built')
    c=b.newcomponent(TERMINAL)
    b.box(c,'Terminal_Source_Footprint_ASSUMED_Height','amp_x+17.047 mm','amp_y+4.093 mm','amp_z+amp_board_thickness','7 mm','7 mm','audio_terminal_height')
    housing=c.bRepBodies.item(0);housing.name='Source_7x7mm_Footprint_Assumed_Terminal_Height'
    housing.appearance=appearance(b,'Plastic - Matte (Green)')
    inp=c.constructionPlanes.createInput();inp.setByOffset(c.yZConstructionPlane,b.v('amp_x+22.047 mm'))
    plane=c.constructionPlanes.add(inp);plane.name='Output_Wire_Entry_Plane_ASSUMED';plane.isLightBulbOn=False
    s=c.sketches.add(plane);s.name='Two_Output_Lead_Ports_ASSUMED_Diameter_And_Height'
    for suffix in ['9.293 mm','5.793 mm']:
        p=s.modelToSketchSpace(adsk.core.Point3D.create(b.ev('amp_x+22.047 mm'),b.ev('amp_y+'+suffix),b.ev('audio_terminal_port_z')))
        q=s.sketchCurves.sketchCircles.addByCenterRadius(p,b.ev('audio_terminal_port_diameter')/2);q.isFixed=True
    profiles_extrude(b,c,'Two_Illustrative_Wire_Entry_Ports',s,'2 mm',CUT)
    # Visible clamp screws illustrate the supplied terminal's function. They
    # are not asserted to be an exact terminal manufacturer's screw model.
    for name,y in [('PLUS','9.293 mm'),('MINUS','5.793 mm')]:
        s=b.sketch(c,'Terminal_'+name+'_Clamp_Screw','amp_z+amp_board_thickness+audio_terminal_height')
        q=s.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(b.ev('amp_x+20.447 mm'),b.ev('amp_y+'+y),0),.13);q.isFixed=True
        profiles_extrude(b,c,'Illustrative_'+name+'_Clamp_Screw',s,'0.5 mm',NEW)
        b.box(c,'Illustrative_'+name+'_Screw_Drive','amp_x+19.447 mm','amp_y+'+y+'-0.2 mm','amp_z+amp_board_thickness+audio_terminal_height+0.2 mm','2 mm','0.4 mm','0.3 mm',CUT)
    next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
    base=b.component('Enclosure_Base')
    # The two leads pass through this open guide. A small cable tie can be
    # threaded through the anchor to provide actual strain relief at assembly.
    b.box(base,'Speaker_Lead_Guide_Wall_Arm','59 mm','104.5 mm','17.3 mm','6 mm','outside_width-wall_thickness-104.5 mm','1.2 mm',JOIN)
    for label,y in [('Front','104.5 mm'),('Rear','107.3 mm')]:
            b.box(base,'Speaker_Lead_Guide_'+label,'59 mm',y,'18.5 mm','6 mm','1.2 mm','2.8 mm',JOIN)
    b.box(base,'Speaker_Lead_CableTie_Anchor_Slot','60.5 mm','109.2 mm','17.3 mm','3 mm','1.2 mm','1.2 mm',CUT)
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    d.attributes.add('SpeakerHarness','terminal','Footprint-derived terminal, illustrative ports/screws, open guide and tie anchor')
    print('Illustrative output terminal and wire guide/tie anchor built.')

def make_lead(name,z,terminal_y,color):
    b=AudioBuilder();c=b.newcomponent(name)
    s=c.sketches.add(c.xYConstructionPlane);s.name=name+'_Editable_3D_Wire_Path'
    def point(x,y,zz):return adsk.core.Point3D.create(x/10,y/10,zz/10)
    departure=[(85,114,z),(86.5,114,z),(90,114,z),(90,110.5,z),(87,106.5,z),(82,106.5,z),(78,106.5,z)]
    fanout=[(58,106.5,z),(54,106.5,z),(51.5,terminal_y,11.8),(49,terminal_y,11.8),(44.3,terminal_y,11.8)]
    first=s.sketchCurves.sketchControlPointSplines.add([point(*p) for p in departure],adsk.fusion.SplineDegrees.SplineDegreeThree)
    line=s.sketchCurves.sketchLines.addByTwoPoints(first.endSketchPoint,point(58,106.5,z))
    second=s.sketchCurves.sketchControlPointSplines.add([line.endSketchPoint]+[point(*p) for p in fanout[1:]],adsk.fusion.SplineDegrees.SplineDegreeThree)
    curves=adsk.core.ObjectCollection.create()
    for q in [first,line,second]:curves.add(q)
    path=c.features.createPath(curves,False)
    pipe=c.features.pipeFeatures.createInput(path,NEW);pipe.sectionType=adsk.fusion.PipeSectionTypes.CircularPipeSectionType;pipe.sectionSize=b.v('speaker_wire_insulation_od');pipe.isHollow=False
    f=c.features.pipeFeatures.add(pipe);f.name=name+'_Real_Pipe_Insulation_Envelope'
    f.bodies.item(0).appearance=appearance(b,'Plastic - Matte ('+color+')');f.bodies.item(0).name=name+'_Insulation'
    tail=c.sketches.add(c.xYConstructionPlane);tail.name=name+'_Illustrative_Stripped_End_Path'
    q=tail.sketchCurves.sketchLines.addByTwoPoints(point(44.3,terminal_y,11.8),point(42.5,terminal_y,11.8))
    pipe=c.features.pipeFeatures.createInput(c.features.createPath(q,False),NEW);pipe.sectionSize=b.v('speaker_wire_copper_visual_od');pipe.isHollow=False
    f=c.features.pipeFeatures.add(pipe);f.name=name+'_Illustrative_Bare_End_NOT_Strip_Length_Specification'
    lib=next(q for q in b.app.materialLibraries if q.name=='Fusion Appearance Library');copper=next((a.name for a in lib.appearances if 'Copper' in a.name),None)
    if copper:f.bodies.item(0).appearance=appearance(b,copper)
    s.isVisible=False;tail.isVisible=False
    next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
    # Sample native curve curvature; dimensions are design allowances until
    # the actual cable gauge, bend specification and frame are measured.
    length=0;radius=1e10
    for q in [first,line,second]:
        ev=q.geometry.evaluator;ok,lo,hi=ev.getParameterExtents();ok,v=ev.getLengthAtParameter(lo,hi);length+=v*10
        if q!=line:
            for i in range(201):
                ok,vec,k=ev.getCurvature(lo+(hi-lo)*i/200)
                if k>1e-8:radius=min(radius,10/k)
    return {'component':name,'insulated_path_length_mm':length,'illustrative_bare_end_mm':1.8,'minimum_sampled_centerline_radius_mm':radius,'control_points_departure_mm':departure,'control_points_terminal_fanout_mm':fanout,'termination':'VO+' if color=='Red' else 'VO- (not GND)','path_editing':'Native 3D control-point spline and pipe features; reroute if module positions change.'}

def leads():
    b=AudioBuilder();d=b.d
    if d.attributes.itemByName('SpeakerHarness','leads'):raise RuntimeError('Already built')
    results=[make_lead(RED,20.5,b.ev('amp_y+9.293 mm')*10,'Red'),make_lead(BLACK,19.3,b.ev('amp_y+5.793 mm')*10,'Black')]
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    for r in results:
        if r['insulated_path_length_mm']+r['illustrative_bare_end_mm']>b.ev('speaker_wire_available_length')*10:raise RuntimeError('Route exceeds nominal supplied wire length')
    b.report('harness-paths.json',{'leads':results,'wire_OD_mm':1,'wire_OD_measured':False,'nominal_listing_lead_length_mm':80,'termination_choice':'User delegated; bare leads in amplifier screw terminal, original plug removed during physical assembly only. No electrical CAD or firmware edits.'})
    d.attributes.add('SpeakerHarness','leads','Red and black native spline/pipe models, separately represented bare ends')
    print(json.dumps(results))

def refine_paths_and_supports():
    b=AudioBuilder();d=b.d
    if d.attributes.itemByName('SpeakerHarness','refined'):raise RuntimeError('Already refined')
    b.p('speaker_wire_loop_radius','3 mm','Provisional bend radius for 1 mm assumed insulation OD. Verify actual cable minimum bend radius.')
    records=[]
    for name,z,color,ty in [(RED,20.5,'Red',b.ev('amp_y+9.293 mm')*10),(BLACK,19.3,'Black',b.ev('amp_y+5.793 mm')*10)]:
        c=b.component(name);c.features.pipeFeatures.item(0).isSuppressed=True
        s=b.sketch(c,name+'_Smooth_Arc_Loop_And_3D_Fanout',str(z)+' mm')
        def p(x,y,zz=z):return s.modelToSketchSpace(adsk.core.Point3D.create(x/10,y/10,zz/10))
        line1=s.sketchCurves.sketchLines.addByTwoPoints(p(85,114),p(86.5,114))
        arc1=s.sketchCurves.sketchArcs.addByCenterStartSweep(p(86.5,111),p(86.5,114),-math.pi/2)
        line2=s.sketchCurves.sketchLines.addByTwoPoints(p(89.5,111),p(89.5,109.5))
        arc2=s.sketchCurves.sketchArcs.addByCenterStartSweep(p(86.5,109.5),p(89.5,109.5),-math.pi/2)
        straight=s.sketchCurves.sketchLines.addByTwoPoints(p(86.5,106.5),p(58,106.5))
        fan=[p(58,106.5),p(54,106.5),p(51.5,ty,11.8),p(49,ty,11.8),p(44.3,ty,11.8)]
        spline=s.sketchCurves.sketchControlPointSplines.add(fan,adsk.fusion.SplineDegrees.SplineDegreeThree)
        curves=[line1,arc1,line2,arc2,straight,spline];objects=adsk.core.ObjectCollection.create()
        for q in curves:objects.add(q)
        pipe=c.features.pipeFeatures.createInput(c.features.createPath(objects,False),NEW);pipe.sectionSize=b.v('speaker_wire_insulation_od');pipe.isHollow=False
        f=c.features.pipeFeatures.add(pipe);f.name=name+'_Smooth_Real_Pipe_3mm_Service_Loop';f.bodies.item(0).appearance=appearance(b,'Plastic - Matte ('+color+')')
        s.isVisible=False
        length=0;radius=1e10
        for q in curves:
            ev=q.geometry.evaluator;ok,lo,hi=ev.getParameterExtents();ok,val=ev.getLengthAtParameter(lo,hi);length+=val*10
            if q.objectType!='adsk::fusion::SketchLine':
                for i in range(201):
                    ok,vec,k=ev.getCurvature(lo+(hi-lo)*i/200)
                    if k>1e-8:radius=min(radius,10/k)
        if radius<b.ev('speaker_wire_min_design_radius')*10 or length+1.8>b.ev('speaker_wire_available_length')*10:raise RuntimeError('Wire route length/radius does not meet provisional design allowance')
        records.append({'component':name,'insulated_path_length_mm':length,'illustrative_bare_end_mm':1.8,'minimum_sampled_centerline_radius_mm':radius,'exact_service_loop_arc_radius_mm':3,'termination':'VO+' if color=='Red' else 'VO-; not GND','source_and_termination_locations_unverified':True})
    base=b.component('Enclosure_Base')
    # Floor-connected ribs prevent a floating wire-guide cantilever. The
    # centre gap remains open below the tie slot so a tie can be threaded.
    for label,x in [('Left','59 mm'),('Right','63.5 mm')]:
        b.box(base,'Speaker_Wire_Guide_'+label+'_Floor_Rib',x,'104.5 mm','floor_thickness','1.5 mm','outside_width-wall_thickness-104.5 mm','17.3 mm-floor_thickness',JOIN)
    from build_audio import pair,speaker_points
    pair(b,base,'Speaker_Retainer_Boss_Floor_Supports',speaker_points(),'floor_thickness','audio_mount_boss_diameter','speaker_z-1.8 mm-floor_thickness',JOIN)
    b.box(base,'Speaker_Ledge_Centre_Floor_Rib','speaker_x+6.5 mm','speaker_y-0.5 mm','floor_thickness','2 mm','outside_width-wall_thickness-speaker_y+0.5 mm','speaker_z-1.8 mm-floor_thickness',JOIN)
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    b.report('harness-paths.json',{'leads':records,'assumed_wire_OD_mm':1,'nominal_listing_lead_length_mm':80,'termination':'Bare leads into source-polarity amplifier output screw terminal; user delegated choice. Actual plug removal is an assembly step only.','native_path_and_pipe_features':True,'physical_interfaces_unmeasured':True})
    d.attributes.add('SpeakerHarness','refined','Smooth 3 mm arcs; open tie anchor and floor-supported mounts')
    print(json.dumps(records))

def add_tie():
    b=AudioBuilder();d=b.d
    if d.attributes.itemByName('SpeakerHarness','tie'):raise RuntimeError('Tie already built')
    c=b.newcomponent(TIE)
    inp=c.constructionPlanes.createInput();inp.setByOffset(c.yZConstructionPlane,b.v('60.75 mm'))
    plane=c.constructionPlanes.add(inp);plane.name='Illustrative_CableTie_CrossSection_Plane';plane.isLightBulbOn=False
    s=c.sketches.add(plane);s.name='Illustrative_Tie_Around_Guide_And_Leads'
    b.rect(s,'103.7 mm','16.7 mm','6.4 mm','5.2 mm')
    b.rect(s,'104.3 mm','17.3 mm','5.2 mm','4 mm')
    b.extrude(c,'Illustrative_2p5mm_CableTie_Band',s,'2.5 mm',NEW,2)
    b.box(c,'Illustrative_CableTie_Lock','60.75 mm','103 mm','20.9 mm','2.5 mm','0.7 mm','1.6 mm',JOIN)
    c.bRepBodies.item(0).appearance=appearance(b,'Plastic - Matte (Black)')
    next(o for o in b.root.occurrences if o.component==c).isGroundToParent=True
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    d.attributes.add('SpeakerHarness','tie','Illustrative purchased tie, not a printable cable part or verified clamp-force model')
    print('Visible cable restraint added through the anchor slot; actual tie/clamping remains unverified.')

def clear_terminal_pad_geometry():
    b=AudioBuilder();d=b.d
    b.p('audio_terminal_base_z','amp_z+3.1 mm','Illustrative housing starts above the highest imported STEP pad/component representation. Actual supplied terminal underside and lead-in height remain unmeasured; not manufacturer terminal geometry.')
    c=b.component(TERMINAL)
    for plane in c.constructionPlanes:
        definition=plane.definition
        if hasattr(definition,'offset'):
            expr=definition.offset.expression
            compact=expr.replace(' ','')
            if 'amp_z+amp_board_thickness' in compact:definition.offset.expression=compact.replace('amp_z+amp_board_thickness','audio_terminal_base_z')
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    print('Illustrative terminal housing cleared from imported pad geometry; exact terminal profile remains unmeasured.')

def refresh_moved_pilots():
    b=AudioBuilder()
    from build_audio import pair,speaker_points
    pair(b,b.component('Enclosure_Base'),'Speaker_M2_Pilots_Recomputed_At_Current_Moved_Pattern',speaker_points(),'speaker_z+speaker_height+0.3 mm-5 mm','audio_pilot_diameter','5 mm',CUT)
    b.d.computeAll()
