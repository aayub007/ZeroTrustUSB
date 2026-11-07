"""Remove stale USB-to-lid constraints and verify actual assembly movement."""
import os,json,datetime
from rebuild_floor import B,activate,adsk,check_health,MODEL,FOLDER
from build_audio import PARENT
def run_fix():
 activate();b=B();d=b.d
 if d.snapshots.hasPendingSnapshot:d.snapshots.add().name='Preserve_Current_Position_Before_Lid_Constraint_Fix'
 stamp=datetime.datetime.now().strftime('%Y%m%d_%H%M%S')
 backup=os.path.join(FOLDER,'Before_Lid_Constraint_Fix_'+stamp+'.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
 if not b.doc.save('Checkpoint before removing obsolete USB-to-lid constraints'):raise RuntimeError('Checkpoint failed')
 root=b.root
 def occ(n):return next(o for o in root.occurrences if o.component.name==n)
 lid=occ('Removable_Lid');display=occ(PARENT)
 fixed_names=['Enclosure_Base',MODEL]+['USB5858_Board_M2x5_Screw_'+str(i)+'_NOMINAL_NO_THREADS' for i in range(1,5)]
 before={n:occ(n).transform2.asArray() for n in fixed_names}
 geom_names=fixed_names+['Removable_Lid']
 def geometry():return {n:[list(q.boundingBox.minPoint.asArray())+list(q.boundingBox.maxPoint.asArray()) for q in occ(n).component.bRepBodies] for n in geom_names}
 native_before=geometry()
 stale=[j for j in root.joints if j.name.startswith('USB5858_') and j.name.endswith('_Rigid_To_Removable_Lid')]
 removed=[]
 for j in reversed(stale):
  name=j.name
  if not j.deleteMe():raise RuntimeError('Cannot delete '+name)
  removed.append(name)
 d.computeAll()
 if any(j.name.startswith('USB5858_') and j.name.endswith('_Rigid_To_Removable_Lid') for j in root.joints):raise RuntimeError('Obsolete lid constraints remain')
 lid.isGroundToParent=False
 if lid.isGrounded:lid.isGrounded=False
 display_before=display.transform2.asArray();lid_before=lid.transform2.asArray()
 moved=lid.transform2;t=moved.translation;t.z+=8;moved.translation=t;lid.transform2=moved
 if not d.snapshots.hasPendingSnapshot:raise RuntimeError('Lid did not accept independent motion')
 d.snapshots.add().name='Lid_Open_80mm_USB_Host_Stays_In_Base'
 d.computeAll()
 desired=list(lid_before);desired[11]+=8
 if max(abs(x-y) for x,y in zip(desired,lid.transform2.asArray()))>1e-6:raise RuntimeError('Lid motion did not survive recompute')
 wanted=list(display_before);wanted[11]+=8
 if max(abs(x-y) for x,y in zip(wanted,display.transform2.asArray()))>1e-6:raise RuntimeError('Display did not follow lid')
 for name,pose in before.items():
  if max(abs(x-y) for x,y in zip(pose,occ(name).transform2.asArray()))>1e-6:raise RuntimeError('Fixed part moved: '+name)
 after=geometry()
 for name,bb in native_before.items():
  if len(bb)!=len(after[name]) or any(abs(x-y)>1e-6 for aa,zz in zip(bb,after[name]) for x,y in zip(aa,zz)):raise RuntimeError('Native geometry changed: '+name)
 if check_health(d):raise RuntimeError(str(check_health(d)))
 lid.isLightBulbOn=True;display.isLightBulbOn=True
 vp=b.app.activeViewport;cam=vp.camera;cam.isSmoothTransition=False;cam.viewOrientation=adsk.core.ViewOrientations.IsoTopRightViewOrientation;cam.isFitView=True;vp.camera=cam;vp.fit();vp.refresh();adsk.doEvents()
 vp.saveAsImageFile(os.path.join(FOLDER,'lid-movement-fixed-open80mm.png'),1600,1200)
 if not b.doc.save('Fix lid movement: remove eight obsolete USB-to-lid joints; verify lid/display lift 80 mm while floor-mounted USB and base stay fixed'):raise RuntimeError('Save failed')
 archive=os.path.join(FOLDER,'ZeroTrustUSB_USB5858_FloorHolder_EDITABLE.f3d')
 if not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(archive)):raise RuntimeError('Export failed')
 result={'checkpoint':backup,'obsolete_joints_removed':removed,'lid_lift_mm':80,'motion_survives_recompute':True,'display_follows_lid':True,'base_USB_and_four_screws_stayed_fixed':True,'native_geometry_unchanged':True,'lid_grounded':lid.isGrounded,'lid_ground_to_parent':lid.isGroundToParent,'timeline_messages':check_health(d),'archive':archive,'document':b.doc.name}
 b.report('lid-movement-fix.json',result);print(json.dumps(result))
