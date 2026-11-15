from finish_review import *

def bosses():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.component('Enclosure_Base')
 # Removed old supports had dependent features with no resulting faces.
 # Build the two screw supports against the current final base body.
 for f in c.features.extrudeFeatures:
  if f.name in ['Click4999_Front_CONNECTED_45deg_Brace','Click4999_Rear_CONNECTED_45deg_Brace']:f.extentOne.distance.expression='1.2 mm'
 for label,yy in [('Front','click_y-3.2 mm'),('Rear','click_y+click_board_length+3.2 mm')]:
  b.box(c,'FINAL_Click_'+label+'_Load_Spread_Plate','click_x-6.5 mm',yy+'-2.5 mm','click_retainer_mid_z-2.7 mm','8 mm','5 mm','1.2 mm',JOIN)
  yz_disk(b,c,'FINAL_Click_'+label+'_M2_Boss','click_x-6.5 mm',yy,'click_retainer_mid_z','5 mm','8 mm',JOIN)
  yz_disk(b,c,'FINAL_Click_'+label+'_M2_Blind_Pilot','click_x-4.5 mm',yy,'click_retainer_mid_z','click_retainer_pilot','6 mm',CUT)
 d.computeAll();print(json.dumps({'base_solids':c.bRepBodies.count,'axes':axes(c.bRepBodies.item(0),.8),'health':health(d)}))

def preserve_d2f():
 b=B();d=b.d;d.timeline.moveToEnd();c=b.component('Enclosure_Base');rows=[]
 source=[f for f in c.features.extrudeFeatures if f.name.startswith('D2F_')]
 for f in source:
  name=f.name;profile=f.profile;length=f.extentOne.distance.expression;op=f.operation
  inp=c.features.extrudeFeatures.createInput(profile,op);inp.setDistanceExtent(False,b.v(length))
  if op==CUT:inp.participantBodies=list(c.bRepBodies)
  b.report('enclosure-progress.json',{'operation':'PRESERVED_'+name,'state':'rebuilding previously inactive dependency against final base'})
  out=c.features.extrudeFeatures.add(inp);out.name='PRESERVED_'+name;rows.append({'source':name,'new_faces':out.faces.count,'op':op,'length':length})
 d.computeAll();b.report('preserved-d2f-features.json',rows);print(json.dumps({'features':rows,'solids':c.bRepBodies.count,'bounds':[[getattr(p,k)*10 for k in 'xyz'] for p in [c.bRepBodies.item(0).boundingBox.minPoint,c.bRepBodies.item(0).boundingBox.maxPoint]],'health':health(d)}))
