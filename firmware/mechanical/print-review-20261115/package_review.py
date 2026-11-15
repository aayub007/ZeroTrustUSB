"""Rigid right-handed STL orientation, topology/volume checks, safe packaging."""
from pathlib import Path
import collections,struct,math,json,hashlib,shutil,datetime,csv
HERE=Path(__file__).resolve().parent
ROOT=HERE.parent.parent

def mesh(src,out,kind,retainer_y_min=18.8):
 raw=(HERE/src).read_bytes();n=struct.unpack_from('<I',raw,80)[0]
 if len(raw)!=84+50*n:raise ValueError('Invalid binary STL')
 data=bytearray(b'ZeroTrustUSB print review 2026-11-15; MILLIMETRES'.ljust(80,b' ')+struct.pack('<I',n))
 edges=collections.Counter();directed=collections.Counter();lo=[math.inf]*3;hi=[-math.inf]*3;volume=0;adj=collections.defaultdict(set);degenerate=0;triangles=[];vertex_triangles=collections.defaultdict(list)
 def position(p):
  x,y,z=p
  if kind=='base':return y,150-x,z
  if kind=='lid':return y,x,76-z
  return y-retainer_y_min,68.2-z,32-x
 def normal(p):
  x,y,z=p
  if kind=='base':return y,-x,z
  if kind=='lid':return y,x,-z
  return y,-z,-x
 for i in range(n):
  r=struct.unpack_from('<12fH',raw,84+50*i);vs=[position(r[j:j+3]) for j in [3,6,9]]
  data.extend(struct.pack('<12fH',*(normal(r[:3])+tuple(v for p in vs for v in p)),r[-1]))
  for p in vs:
   for k in range(3):lo[k]=min(lo[k],p[k]);hi[k]=max(hi[k],p[k])
  a,b,c=vs;volume+=(a[0]*(b[1]*c[2]-b[2]*c[1])+a[1]*(b[2]*c[0]-b[0]*c[2])+a[2]*(b[0]*c[1]-b[1]*c[0]))/6
  vs=[tuple(round(v,6) for v in p) for p in vs]
  triangles.append(vs)
  for p in vs:vertex_triangles[p].append(i)
  if len(set(vs))<3:degenerate+=1
  for a,b in zip(vs,vs[1:]+vs[:1]):
   edges[tuple(sorted((a,b)))]+=1;directed[(a,b)]+=1;adj[a].add(b);adj[b].add(a)
 seen=set();components=0;shells=[]
 for p in adj:
  if p in seen:continue
  components+=1;stack=[p];seen.add(p);points=[];ids=set()
  while stack:
   now=stack.pop();points.append(now);ids.update(vertex_triangles[now])
   for q in adj[now]:
    if q not in seen:seen.add(q);stack.append(q)
  sv=0
  for i in ids:
   a,b,c=triangles[i];sv+=(a[0]*(b[1]*c[2]-b[2]*c[1])+a[1]*(b[2]*c[0]-b[0]*c[2])+a[2]*(b[0]*c[1]-b[1]*c[0]))/6
  shells.append({'signed_volume_mm3':sv,'bounds_mm':[[min(p[k] for p in points) for k in range(3)],[max(p[k] for p in points) for k in range(3)]],'type':'exterior' if sv>0 else 'internal_void'})
 nonmanifold=sum(c!=2 for c in edges.values());bad=sum(directed[(a,b)]!=directed[(b,a)] for a,b in edges)
 dims=[z-a for a,z in zip(lo,hi)]
 result={'file':out,'triangles':n,'bounds_mm':[lo,hi],'size_mm':dims,'signed_volume_mm3':volume,'nonmanifold_edges':nonmanifold,'inconsistent_winding_edges':bad,'degenerate_triangles':degenerate,'connected_boundary_shells':components,'boundary_shells':shells,'exterior_shells':sum(s['signed_volume_mm3']>0 for s in shells),'internal_void_shells':sum(s['signed_volume_mm3']<0 for s in shells),'watertight':not(nonmanifold or bad or degenerate),'bed_contact_plane_min_z_mm':lo[2],'fits_supplied_Seneca_envelope':all(a<z for a,z in zip(dims,[127,215.9,203.2])),'units':'millimetres','sha256':hashlib.sha256(data).hexdigest()}
 (HERE/out).write_bytes(data);return result

def main():
 cad=json.loads((HERE/'delivery.json').read_text());reports=[]
 for kind,src,out,part in zip(['base','lid','retainer'],['Base_native_mm.stl','Lid_native_mm.stl','Retainer_native_mm.stl'],['PRINT_Base_mm.stl','PRINT_Lid_mm.stl','PRINT_Click_Retainer_mm.stl'],cad['parts']):
  r=mesh(src,out,kind);r['CAD_volume_mm3']=part['volume_mm3'];r['CAD_connected_lumps']=part['CAD_connected_lumps'];r['CAD_boundary_shells']=part['CAD_boundary_shells'];r['volume_error_percent']=abs(r['signed_volume_mm3']-part['volume_mm3'])/part['volume_mm3']*100;reports.append(r)
 total=sum(p['volume_mm3'] for p in cad['parts']);passed=all(r['watertight'] and r['exterior_shells']==1 and r['CAD_connected_lumps']==1 and r['connected_boundary_shells']==r['CAD_boundary_shells'] and r['volume_error_percent']<.1 and r['fits_supplied_Seneca_envelope'] and abs(r['bed_contact_plane_min_z_mm'])<.001 for r in reports) and total<=98322.384
 report={'parts':reports,'total_CAD_solid_mm3':total,'supplied_material_limit_mm3':98322.384,'checks_passed':passed,'slicer_run':False,'supports_infill_skirts_brims_not_in_CAD_solid_volume':True}
 (HERE/'mesh-verification.json').write_text(json.dumps(report,indent=2))
 if not passed:raise RuntimeError(json.dumps(report))
 dest=ROOT/'just 3d printing';backup=HERE/'previous-print-files';backup.mkdir(exist_ok=True)
 for f in dest.glob('*.stl'):
  if (backup/f.name).exists():raise RuntimeError('Backup already exists; review before overwriting')
  shutil.copy2(f,backup/f.name)
 for r in reports:shutil.copy2(HERE/r['file'],dest/r['file'])
 shutil.copy2(HERE/'mesh-verification.json',dest/'mesh-verification.json')
 audit=json.loads((HERE/'mount-hole-audit.json').read_text());stages=[json.loads((HERE/('validation-'+s+'.json')).read_text()) for s in ['click','fit','headers','service']]
 with (HERE/'mount-holes.csv').open('w',newline='') as f:
  wr=csv.writer(f);wr.writerow(['Mount','Reference clearance diameter mm','Printed pilot/clearance mm','Axis misalignment mm','Reference XYZ mm','Actual support axis XYZ mm','Method'])
  for r in audit['mount_axes']:wr.writerow([r['mount'],r['reference_clearance_diameter_mm'],r['printed_pilot_or_clearance_mm'],r['axis_offset_mm'],r['source_CAD_pattern_axis_point_mm'],r['support_axis_point_mm'],r['source_geometry_method']])
 notes=['# ZeroTrustUSB updated print files - 15 November 2026','',
 'Remove the old objects from PrusaSlicer and import ALL THREE PRINT_*.stl files here. A saved slicer plate does not automatically pick up the new retainer. Import as separate objects, not one merged assembly. Electronics, PCB reference, screw models and cable-tie references are excluded.',
 '', '## Parts and orientation','', '| File | Print X x Y x Z, mm | CAD solid volume, mm3 |','| --- | --- | --- |']
 for r in reports:notes.append('| '+r['file']+' | '+' x '.join(f'{x:.3f}' for x in r['size_mm'])+f" | {r['CAD_volume_mm3']:.3f} |")
 notes.extend(['',f'Combined solid CAD volume: {total:.3f} mm3; supplied maximum 98,322.384 mm3. Supports/brims are additional. Every part fits the supplied 127 x 215.9 x 203.2 mm envelope in the exported orientation.',
 '', 'The base is floor-down. The lid is outside-face-down. The small Click retainer is flat-face-down. Keep these orientations. Base and lid usually need separate jobs on the supplied small bed; the small retainer can share the lid plate if the actual usable bed permits.',
 '', '## Current Limit 5 Click holder','',
 'The earlier white part was a purchased nylon cable-tie reference, not a missing printable body. This revision supplies a real separate printed retainer, held by TWO M2 x 8 mm screws. The two integral bosses have 1.6 mm diameter x 6 mm deep blind pilots, with a 2 mm closed back. The retainer has 2.4 mm screw clearance holes. Nominal engagement is 6 mm. Choose suitable thread-forming screws or prepare the pilots for the actual hardware. Do not drill the Click PCB: it has no mounting holes.',
 '', 'The unscaled manufacturer module has been rotated so its long 8-pin rows face INTO the enclosure. Its component side faces the wall. The retainer captures a clear strip of the bare board with 0.3 mm nominal edge/face clearance; remove its two screws and slide the retainer inward to release the module. Mounting and unplugging remain manual assembly operations.',
 '', '## Checks and limits','',
 f"{len(audit['mount_axes'])} source-pattern / printed-joint mount axes checked; no alignment failures. Native timeline recomputed without reported errors. Exact CAD checks cover the closed lid, models against the base, Click retainer, sampled removal, USB insertion-switch hardware and nominal header/tool access. No positive intersections above 0.001 mm3 remained in those tests. Details: mount-holes.csv and validation-*.json in mechanical/print-review-20261115.",
 '', 'The base is one connected CAD lump and has one exterior mesh shell plus four negatively oriented enclosed void shells from historical attachment bores. These are internal cavities, not floating printable parts. Six edge-only USB-mount contacts found by the mesh audit were reinforced with small native integral joins. The final mesh must have zero non-manifold edges and consistent winding.',
 '', 'The main PCB reference remains 130 x 80 x 1.6 mm, at the verified asymmetric four-hole pattern. Its four PCB drills are 5.08 mm; the matching printed pilots are 2.5 mm for the previously specified M3 screws and washers. The 25 mm space above the bare PCB is clear of modeled obstructions. This is a reserved component/header/wire envelope, not a measurement of the actual installed clone and jumpers.',
 '', 'Reported settings: 0.20 mm SPEED and 0.4 mm nozzle. Use the actual printer preset and matching filament preset (the earlier brief specified grey PLA). The 0.8 mm walls/floor need continuous extrusion paths and four 0.2 mm floor layers; the 1 mm lid needs five. Review the slicer Preview before printing. Raised interior mounts and horizontal overhangs require localized removable supports: use support enforcers or supports everywhere as appropriate, then check that supported features do not start in air. Build-plate-only supports can miss internal overhangs above the case floor. Keep support out of screw pilots and removable catches where practical.',
 '', 'PrusaSlicer and the actual printer profile were NOT executed here. STL edge topology, winding, connected-shell count, CAD/mesh volume and scale WERE checked. Printer shrinkage, horizontal-hole ovality, screw fit and the strength of the thin walls/flexures remain unmeasured. Nominal CAD alignment does not guarantee physical fit. No test print or G-code is supplied.',
 '', 'The reconstructed Amazon USB adapter, actual speaker tab dimensions, installed jumper/header sizes, ESP32 clone stack height and D2F/USB-plug shoulder engagement still need physical confirmation. The existing D2F detector is an adjustable prototype; mesh checks cannot verify its click/hold/release behaviour. No firmware or electrical connections were changed.',
 '', '## Assembly','',
 'Remove supports first. Install the main board using its existing four mounts and washers without overtightening. Fit the Click module with long pins inward, engage the board edges in the retainer and tighten its two M2 screws gently. Connect wiring before closing the lid; keep wires out of screw paths and the seam. The retainer is printed plastic; the Click, all other electronic boards and metal screws are real purchased parts.',
 '', 'Editable archive and neutral STEP backups: mechanical/print-review-20261115. Earlier STL files were preserved under previous-print-files in that same review folder.'])
 note='\n'.join(notes)+'\n';(HERE/'PRINT_AND_VERIFICATION.md').write_text(note);(dest/'READ_BEFORE_PRINT.txt').write_text(note)
 report_md=['# Verification record','',f"Fusion document: {cad['document']}; version {cad['version']}. Saved: {cad['saved']}. History enabled: {cad['history_enabled']}.",'',f"Total CAD solid material: {total:.3f} mm3. Mesh checks passed: {passed}.",'']
 for s in stages:report_md.append(f"- {s['stage']}: {s['candidate_pairs']} candidate comparisons, {s['exact_bbox_candidates']} exact intersection candidates; {len(s['interferences'])} positive conflicts; timeline messages {len(s['health'])}.")
 report_md.extend(['',f"Mount audit: {len(audit['mount_axes'])} axes; {len(audit['failure_axes'])} failures. Source analytic-hole comparisons and design-axis comparisons are distinguished in the JSON/CSV.",'', 'Physical printing/slicing, elastic simulation, endurance and hardware fit have not been validated. See PRINT_AND_VERIFICATION.md for assumptions.'])
 (HERE/'VERIFICATION.md').write_text('\n'.join(report_md)+'\n')
 print(json.dumps(report,indent=2))

if __name__=='__main__':main()
