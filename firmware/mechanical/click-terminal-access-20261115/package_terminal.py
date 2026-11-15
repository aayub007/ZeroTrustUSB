from pathlib import Path
import sys,json,hashlib,shutil
HERE=Path(__file__).resolve().parent
OLD=HERE.parent/'print-review-20261115'
sys.path.insert(0,str(OLD))
import package_review as p

def main():
 p.HERE=HERE;cad=json.loads((HERE/'delivery.json').read_text());rows=[]
 for kind,part,fn in zip(['base','lid','retainer'],cad['parts'],['PRINT_Base_mm.stl','PRINT_Lid_mm.stl','PRINT_Click_Retainer_mm.stl']):
  r=p.mesh(part['file'],fn,kind,retainer_y_min=cad['parts'][2]['native_bounds_mm'][0][1]);r['CAD_volume_mm3']=part['volume_mm3'];r['CAD_connected_lumps']=part['CAD_connected_lumps'];r['CAD_boundary_shells']=part['CAD_boundary_shells'];r['volume_error_percent']=abs(r['signed_volume_mm3']-part['volume_mm3'])/part['volume_mm3']*100;rows.append(r)
 total=sum(r['CAD_volume_mm3'] for r in rows);passed=all(r['watertight'] and r['exterior_shells']==1 and r['CAD_connected_lumps']==1 and r['connected_boundary_shells']==r['CAD_boundary_shells'] and r['volume_error_percent']<.1 and r['fits_supplied_Seneca_envelope'] and abs(r['bed_contact_plane_min_z_mm'])<.001 for r in rows) and total<=98322.384
 old=json.loads((OLD/'delivery.json').read_text())
 if abs(cad['parts'][1]['volume_mm3']-old['parts'][1]['volume_mm3'])>1e-6:raise RuntimeError('Unexpected lid geometry change')
 report={'parts':rows,'total_CAD_solid_mm3':total,'checks_passed':passed,'slicer_run':False,'targeted_terminal_fix':True,'terminal_approach_mm':17}
 (HERE/'mesh-verification.json').write_text(json.dumps(report,indent=2))
 if not passed:raise RuntimeError(json.dumps(report))
 dest=HERE.parent.parent/'just 3d printing';backup=HERE/'previous-print-files';backup.mkdir(exist_ok=True)
 for q in dest.glob('*.stl'):
  if (backup/q.name).exists():raise RuntimeError('Backup exists; review before overwriting')
  shutil.copy2(q,backup/q.name)
 # The old lid stays in the print folder when the regenerated mesh matches.
 for r in rows:
  dst=dest/r['file']
  if not dst.exists() or hashlib.sha256(dst.read_bytes()).hexdigest()!=r['sha256']:shutil.copy2(HERE/r['file'],dst)
 shutil.copy2(HERE/'mesh-verification.json',dest/'mesh-verification.json')
 oldnotes=(dest/'READ_BEFORE_PRINT.txt').read_text()
 correction='''# CURRENT UPDATE: Current Limit terminal access corrected

Use the latest PRINT_Base_mm.stl and PRINT_Click_Retainer_mm.stl in this folder. The lid geometry is unchanged. Remove or reload the old base and retainer in PrusaSlicer before slicing. Three printable parts remain: base, lid, Click retainer.

The front Click support and its matching M2 retainer screw moved from Y21.8 to Y5 mm. The green terminal now has a nominal clear 17 mm approach in its wire-entry direction, plus clear access to the screw faces. The board and long header pins have NOT moved. The PCB edge stop now sits on the removable retainer, above the terminal. The same two M2 x 8 mm screws are used; rear screw is unchanged. No holes were added to the electronic board.

The terminal service envelope, new front screw tool corridor, holder/model intersections, PCB 25 mm headroom, display/header access and sampled removal paths were checked in Fusion. Native timeline has no reported errors; exported meshes passed watertightness, winding, scale and volume checks. Actual wire/plug body dimensions and screw-driver hardware remain unmeasured, so 17 mm is a CAD allowance, not a physical fit guarantee. Connect terminal wires with the board removed if the actual tool cannot fit beside the case wall; the retainer remains removable.

Revised retainer is longer; keep the supplied flat-face-down orientation. Use the actual printer/material profile and inspect localized supports beneath elevated base mounts. PrusaSlicer was not run here. Electronics and firmware unchanged.

Full verification and editable Fusion backup: mechanical/click-terminal-access-20261115.

--- Earlier print notes (terminal support position superseded above) ---

'''
 (dest/'READ_BEFORE_PRINT.txt').write_text(correction+oldnotes)
 summary={'version':cad['version'],'passes':passed,'total_solid_mm3':total,'parts':[{'file':r['file'],'size_mm':r['size_mm'],'nonmanifold_edges':r['nonmanifold_edges']} for r in rows]};print(json.dumps(summary,indent=2))

if __name__=='__main__':main()
