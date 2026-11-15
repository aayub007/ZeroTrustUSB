from pathlib import Path
import json,zipfile,hashlib,html
from make_documents import pdf,HOLES
P=Path(__file__).resolve().parent

def drawing():
 u=72/25.4;c=['0.6 w']
 def txt(x,y,s,size=10):c.append(f'BT /F1 {size} Tf {x*u:.5f} {y*u:.5f} Td ({s}) Tj ET')
 def line(x,y,X,Y):c.append(f'{x*u:.5f} {y*u:.5f} m {X*u:.5f} {Y*u:.5f} l S')
 txt(15,278,'ZeroTrustUSB - dimensioned mounting drawing',14)
 txt(15,268,'All dimensions mm. TOP/component view; not mirrored.')
 txt(15,260,'User supplied PCB pattern; latest actual board comparison pending.')
 # This drawing is deliberately labelled scale1:1 and dimensioned.
 ox,oy=25,110;c.append(f'{ox*u} {oy*u} {150*u} {120*u} re S')
 c.append(f'{(ox+10)*u} {(oy+20)*u} {130*u} {80*u} re S')
 for n,x,y in HOLES:
  X,Y=ox+10+x,oy+20+y
  line(X-3,Y,X+3,Y);line(X,Y-3,X,Y+3);txt(X-3,Y+4,n,8)
 txt(90,oy-6,'150.000');txt(177,oy+60,'120.000',8)
 txt(15,94,'PCB local -> assembly: Xcase=10+Xpcb; Ycase=20+Ypcb.')
 txt(15,86,'Mount      PCB X / Y                 Case X / Y          Nominal error')
 for i,(n,x,y) in enumerate(HOLES):txt(15,78-i*6,f'{n}        {x:.4f} / {y:.4f}       {10+x:.4f} / {20+y:.4f}       0.000')
 txt(15,48,'PCB holes D5.080; M3x8 screws, 8OD/3.2ID/1mm washers nominal.')
 txt(15,41,'Base floor0.8; PCB bottom Z11.0; underside space10.2; PCB1.6 thick.')
 txt(15,34,'PCB pilot D2.5 x7 deep; support D8.0; screw engagement5.4.')
 txt(15,27,'Case150x120x76; base75 high; lid plate1.0; locating clearance0.3/side.')
 txt(15,20,'TPS: local holes2.54/6.35 and22.86/6.35003, D2.1844, M2x5 nominal.')
 pdf(P/'Dimensioned_Mounting_Drawing_A4.pdf',c)

def routing():
 s=['<svg xmlns="http://www.w3.org/2000/svg" width="1200" height="1050" viewBox="0 0 1200 1050"><rect width="1200" height="1050" fill="white"/><style>text{font:16px Arial;fill:#172033}.small{font-size:13px}.body{fill:#e2e8f0;stroke:#475569}.ref{fill:none;stroke:#2563eb;stroke-width:3;stroke-dasharray:8 5}</style><text x="30" y="35" font-size="24">ZeroTrustUSB physical routing allowances - TOP view</text><text x="30" y="62">+X right, +Y up. Cable corridors are assumptions; actual connector positions are unresolved.</text>']
 def rect(x,y,w,h,name):
  X,Y=90+x*6,820-(y+h)*6;s.append(f'<rect class="body" x="{X}" y="{Y}" width="{w*6}" height="{h*6}"/><text x="{X+3}" y="{Y+18}" class="small">{html.escape(name)}</text>')
 rect(0,0,150,120,'150 x 120 case footprint')
 rect(10,20,130,80,'130 x 80 PCB reference;25mm protected above bare board')
 rect(28.5,25,8,42.926,'Click5')
 rect(90,16,25.4,19,'INA frame')
 rect(114.5,5,25.4,5,'TPS3729')
 rect(45.05,1.8,59.9,5,'RFID')
 rect(141.5,21.2,7.7,50.8,'MAX')
 rect(0.8,73,49,33,'USB-A')
 rect(61.5,77.8,27.3,41.4,'TS5871')
 rect(20,101.3,24.13,15.24,'PAM8302')
 rect(70,112.7,15,3.5,'speaker')
 for name,lo,sz in json.loads((P/'wiring-envelopes.json').read_text())['assumptions']:
  x,y,z=lo;w,h,d=sz;s.append(f'<rect class="ref" x="{90+x*6}" y="{820-(y+h)*6}" width="{w*6}" height="{h*6}"/>')
 s+=['<text x="90" y="865">Dashed blue: switchable nominal bundle corridors, excluded from printed meshes.</text>','<text x="90" y="895">Lid display/ring need removable slack harnesses. Keep bundles away from screw axes and seam.</text>','<text x="90" y="925">Do not route near the unverified ESP32 antenna. Actual clone position and installed stack remain unresolved.</text>','<text x="90" y="955">Use connector labels/table, not wire colour, for USB D-/D+ polarity.</text></svg>'];(P/'Physical_Routing_View.svg').write_text(''.join(s))

def finish():
 d=json.loads((P/'final-delivery.json').read_text());m=json.loads((P/'mesh-verification.json').read_text())
 ready=all(x['watertight_edge_manifold'] and x['strict_machine_fit'] for x in m)
 rows='\n'.join(f"| {x['component']} | {' x '.join(str(round(v,3)) for v in a['dimensions_mm'])} | {x['volume_mm3']:.3f} |" for x,a in zip(d['parts'],m))
 text=f'''# ZeroTrustUSB print package — 2026-11-05

**CAD/export revision completed; physical-fit release remains conditional.** Existing Fusion mechanical document saved; electronics and firmware unchanged. Read the remaining checks below before committing a long print. No G-code is supplied because the actual printer/profile is unconfirmed.

## Files to use

- `PRINT_Base_mm.stl`: already floor-down,150mm direction along printer Y.
- `PRINT_Lid_mm.stl`: already outside-face-down,150mm direction along printer Y.
- `ZeroTrustUSB_Compact_EDITABLE.f3d`: genuine editable Fusion assembly, Capture Design History enabled; named sketches, extrusions, moves and parameters. Hidden sources/old features are retained for traceability and excluded from print meshes.
- `Enclosure_Base_INTERCHANGE.step`, `Removable_Lid_INTERCHANGE.step`: neutral geometry interchange; these do not preserve Fusion's parametric history and are not SolidWorks-native files.
- `PCB_Mounting_Template_1to1_A4.pdf`: print at100%/actual size, disable page fitting. Measure100mm scale line before comparing all four actual PCB holes.
- `Dimensioned_Mounting_Drawing_A4.pdf`: board-to-case transform, exact asymmetric mounting coordinates and nominal hardware.
- `WIRING_AND_ASSEMBLY.md`, `Electrical_Interconnection_Audit.svg`, `Connector_Wiring_Audit_NOT_RELEASED.csv` / `.html`: separate electrical audit and assembly sequence, with conflicts called out.
- `Physical_Routing_View.svg`, `Physical_Routing_Assumptions.png`: schematic corridors in actual final layout. No individual jumper-wire models were added.
- `Closed_Assembly.png`, `Open_Assembly.png`, `Closed_Rear.png`: exported Fusion viewport views.
- `BEFORE_Final_Revision_v118.f3d`: separate editable pre-change backup.

## Print dimensions and material

Closed enclosure: **150 x120 x76mm**, reduced from85mm while retaining the25mm PCB component/header/wiring budget. Main PCB reference remains130 x80 x1.6mm. PCB bottomZ11mm; the thinner floor increases underside clearance from8 to10.2mm without moving the bare board.

| Printed part | Oriented X xY xZ mm | CAD solid volume mm3 |
| --- | --- | --- |
{rows}

Combined CAD solid volume: **{d['combined_printed_solid_mm3']:.3f}mm3**, below **98,322.384mm3** by **{98322.384-d['combined_printed_solid_mm3']:.3f}mm3**. This is geometric part material, not a slicer estimate. Supports, purge, skirt and brim consume additional material; if the lab includes them in its allowance, obtain a slicer-based approval before printing.

Both oriented parts fit strictly within127 x215.9 x203.2mm. Print in separate jobs.120mm is along the127mm bed axis;150mm is along215.9mm. A brim up to3mm per side occupies126mm on the short axis; check all added supports/skirt remain within the actual usable bed.

Supplied process:grey PLA,0.4mm nozzle. Model uses **0.8mm walls/floor,1.0mm lid,1.2mm locating lip**, local mount bosses/frames and relieved support panels. These are deliberately thin for the unusually strict solid-volume limit: inspect two0.4mm perimeter paths, at least four0.2mm floor layers and five lid layers in the slicer. Use the machine's approved PLA preset; do not use an unverified temperature/G-code profile.

The base has horizontal screw bosses, a speaker flex clip, Click bypass beam and integrated overhangs. **Localized supports and their removal/access need slicer review**; this is not a demonstrated support-free design. Keep supports out of blind pilots and cable cavities where possible. Thin skins and the PLA speaker clip have not been physically strength-tested. Avoid overtightening screws. Lid outside-face down provides the intended bed contact. The native CAD-export STLs retain assembly coordinates; use only the `PRINT_` files for the supplied orientation.

## Changes made

- Saved pre-change checkpoint/archive before modifying the existing mechanical document.
- Kept all previously installed component models, mounts and openings; no schematic/net/firmware edits.
- Replaced provisional symmetric5mm-inset PCB mounts with four independently constrained user coordinates. Eight boss/pilot sketches report fully constrained.
- Four board holesD5.08; nominalM3x8,8mmOD/3.2mmID/1mm washers; pilotD2.5 x7mm, supportOD8, engagement5.4mm. Actual screw type, washers and copper/solder keepouts remain to confirm.
- Imported unscaled official Pololu3729 resources. Shared manufacturer STEP internally namesusb09a, but the official drawing/resources cover3728 and3729; installed electrical variant is explicitly3729usb09b. No power connection was changed.
- Added two integrated front-wall TPS bosses at the source hole pattern, nominalM2x5 screws and source-based pin/USB access. TPS moved up4mm to clear the MAX fastener approach. A small INA-frame edge relief clears its assumed installed headers.
- Reduced redundant panel volume, cored lower lid bosses, retained upper screw engagement and added a connected Click bypass around assumed display headers.
- Replaced six line-only support contacts with small positive-overlap native features to address STL topology. No mesh-only shape patch was used.
- Added a separate switchable non-print component containing three nominal cable-bundle corridors.

## Checks completed

- Active target verified by mechanical document ID before each modeling operation; editable history enabled; no active feature errors/warnings at export.
- Four main PCB mounting axes: **0.000mm nominal misalignment** measured from CAD cylindrical faces. Actual printed tolerance is not guaranteed.
- TPS official holes D2.1844 at(2.54,6.35) and(22.86,6.35003)mm. Drawn mount centres use(2.54,6.35)/(22.86,6.35): mismatch0 and0.00003mm, both0.000mm at three decimals. Source model volume preserved.
- Closed base/lid,25mm PCB reserve, installed TPS/nominal header+plug+driver access, display8mm-header allowance and revised cable corridors checked clear.
- Final base checked against326 applicable modeled interfaces/initial bare-board lift tests; no detected interference. The first12mm bare PCB lift clears the base. This does not establish an entire populated-board exit path.
- STL manifold/scale report: `{ready}`. See `mesh-verification.json` for edge counts, bounds, volume comparison and hashes. No physical print was performed.

## Remaining checks before printing / wiring

1. **Current PCB identity:** available exported board is114.28 x88.57mm, not the user-supplied130 x80mm board. Live Electronics inspection was rejected by automatic approval review under the earlier mechanical-only restriction. Check the full-size template against the actual current board; copper/solder clearance at washers/standoffs is not established.
2. **Actual installed stack:** clone ESP32/header/socket/solder geometry is not verified in this enclosure. The open checked-ESP document exposes an Electronics Library, not an accessible mechanical Design model. No official DevKit substitute was inserted. Keep the populated PCB and wires within25mm above its bare surface, or revise the case. Exact VEML7700/microswitch/terminal/USB-adapter/speaker dimensions remain unverified as described in their existing model names.
3. **Ring version:** retained CAD isAdafruit1643,12LEDs; current firmware says16LEDs. Confirm actual ring OD/ID/thickness and mounting before printing the lid.
4. **Cables/hardware:** check actual complete plugs fit three nominal18mm-wide rear openings, actual header/socket projections, wire bends and lid slack. No strain-relief/grommet/sealing dimensions were invented. Verify actual screw/washer availability and pilot fit; thread-forming/tapped-pilot choice is not established by a5.08mm PCB hole.
5. **Assembly path:** install PCB before elevated modules; remove overhanging modules for servicing. Fixed supports and future populated geometry prevent certifying a full PCB extraction maneuver from this source set. Dry-fit the actual components before energizing.
6. **Electrical release:** TPS pin numbering, GPIO baseline/firmware and actual ESP power source conflict or remain unresolved. The connector table is deliberately NOT RELEASED. Do not power from it as if those conflicts were resolved. ST is open-drain with intended10kohm pull-up to3V3;3729USB-C andVIN2 share one rail. Preserve separate MAX/front VBUS and speakerOUT-/GND distinction.
7. **Submission format:** confirm whether the lab acceptsF3D plusSTEP/STL or requires nativeSLDPRT/SLDASM. No file has been renamed to simulate SolidWorks format. Slicer/support approval, physical fit and manufacturing approval remain outstanding.

Manufacturer geometry source: https://www.pololu.com/product/3729/resources . The official STEP/drawing/DXF are retained in the project research folder. Firmware light-threshold conflict is separately recorded in the wiring guide.
'''
 (P/'READ_BEFORE_PRINT.md').write_text(text,encoding='utf8')
 files=['PRINT_Base_mm.stl','PRINT_Lid_mm.stl','ZeroTrustUSB_Compact_EDITABLE.f3d','Enclosure_Base_INTERCHANGE.step','Removable_Lid_INTERCHANGE.step','PCB_Mounting_Template_1to1_A4.pdf','PCB_Mounting_Template_1to1.svg','Dimensioned_Mounting_Drawing_A4.pdf','Electrical_Interconnection_Audit.svg','Connector_Wiring_Audit_NOT_RELEASED.csv','Connector_Wiring_Audit.html','WIRING_AND_ASSEMBLY.md','Physical_Routing_View.svg','Physical_Routing_Assumptions.png','Closed_Assembly.png','Open_Assembly.png','Closed_Rear.png','READ_BEFORE_PRINT.md','mesh-verification.json','mounting-alignment.json','validation-fit.json','validation-tps.json','validation-mounts.json','validation-wiring-and-headers.json','final-delivery.json','tps-source-mount-cylinders.json','tps-installation.json','BEFORE_Final_Revision_v118.f3d']
 manifest={n:hashlib.sha256((P/n).read_bytes()).hexdigest() for n in files};(P/'PACKAGE_SHA256.json').write_text(json.dumps(manifest,indent=2));files.append('PACKAGE_SHA256.json')
 with zipfile.ZipFile(P/'ZeroTrustUSB_Print_Package.zip','w',zipfile.ZIP_DEFLATED) as z:
  for n in files:z.write(P/n,n)
 print(json.dumps({'package':str(P/'ZeroTrustUSB_Print_Package.zip'),'bytes':(P/'ZeroTrustUSB_Print_Package.zip').stat().st_size,'mesh_verified':ready,'solid_volume_mm3':d['combined_printed_solid_mm3']}))

if __name__=='__main__':drawing();routing();finish()
