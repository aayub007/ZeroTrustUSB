"""Package only the updated print parts and clearly sourced review material."""
from pathlib import Path
import sys,json,shutil,zipfile,hashlib
P=Path(__file__).resolve().parent;PREV=P.parent/'final-print-20261105';sys.path.insert(0,str(PREV))
import package_print
package_print.P=P

def package():
 cad=json.loads((P/'final-delivery.json').read_text())
 meshes=[package_print.process('Base_native_mm.stl','PRINT_Base_mm.stl','base'),package_print.process('Lid_native_mm.stl','PRINT_Lid_mm.stl','lid')]
 for m,c in zip(meshes,cad['parts']):m['CAD_volume_mm3']=c['volume_mm3'];m['mesh_volume_error_percent']=abs(m['signed_mesh_volume_mm3']-c['volume_mm3'])/c['volume_mm3']*100
 (P/'mesh-verification.json').write_text(json.dumps(meshes,indent=2))
 for name in ['PCB_Mounting_Template_1to1_A4.pdf','Dimensioned_Mounting_Drawing_A4.pdf','Electrical_Interconnection_Audit.svg','Connector_Wiring_Audit_NOT_RELEASED.csv','WIRING_AND_ASSEMBLY.md']:shutil.copy2(PREV/name,P/name)
 rows='\n'.join(f"| {m['file']} | {' x '.join(str(round(x,3)) for x in m['dimensions_mm'])} | {c['volume_mm3']:.3f} |" for m,c in zip(meshes,cad['parts']))
 notes=f'''# Updated speaker and lower/side cable access

This revision supersedes the previous print ZIP. **Print only PRINT_Base_mm.stl and PRINT_Lid_mm.stl.** All replacement-speaker guides, shoes and retaining fingers are part of the base's single connected body. The removable lid is still its own part. No separate speaker bracket or printed stand is required.

## Changes requested and completed

- Replaced the old15 x10 x3.5mm mini-speaker reference with **uxcell ASIN B0D9QXMKWG, SKU a24060400ux0326**. Listing dimensions:31 x31mm square body,44mm total tab span,15mm depth,100mm supplied lead;3W/4ohm.
- The replacement model is **source-based simplified geometry**, not an exact manufacturer STEP. Cosmetic diaphragm dimensions and tab silhouette/thickness are labelled nominal. Published tab-hole diameters and centres were not available; no holes were invented or used to attach it.
- Integral low frame guides and two floor-rooted back retaining fingers grip the body away from the front diaphragm. The central lower wire exit remains open. Nominal body fit is0.3mm, with0.8mm between the speaker front and the inner rear wall. Actual frame/tab shape and PLA clip flex must be checked physically.
- Replaced the five old small sound slots with seven slots sized for the larger speaker. Old speaker/wire visuals and obsolete supports are hidden/suppressed in editable history.
- Moved the ESP32 USB-C **cable pass-through** to the MAX3421E side, under its mounting panel. This does not assert alignment with the unverified clone's on-board connector.
- Moved both remaining rear cable openings down near the speaker. Removed the former rear ESP32 opening by suppressing its cut and corner-fillets.
- Preserved enclosure dimensions, PCB mount coordinates, lid/display/ring, amplifier, TPS/INA/Click/MAX/USB switch and their logical electrical connections. Electronics and firmware were not edited.

## Cable openings

All are rounded rectangular, nominalR3, for complete plugs to pass through. Actual plug bodies and strain relief remain unmeasured.

| Purpose | Wall | Centre mm | Opening mm |
| --- | --- | --- | --- |
| ESP32 USB-C | MAX side, X150 | Y47 / Z23 | 18 x12 |
| PC USB | Rear, Y120 | X46 / Z23 | 18 x10 |
| External power | Rear, Y120 | X111 / Z23 | 18 x12 |

The side opening is below the MAX3421E board; the two rear openings are beside the speaker. They are cable passages, not printed or modelled electrical sockets.

## Important for your PCB, which is not built yet

The base still uses the130 x80mm PCB reference and the four asymmetric mounting coordinates you supplied. The mounting template is for designing/checking the future PCB, not evidence that an actual board was tested.

The lower plugs use part of the existing25mm header/wiring budget. Reserve these zones in the **future PCB layout**, measured TOP/component view from its bottom-left origin(+X right,+Y up):

| Cable access | PCB-local rectangle mm | Simple maximum component height underneath |
| --- | --- | --- |
| PC USB | X29..43 / Y75..80 | 6mm |
| External power | X94..108 / Y75..80 | 6mm |
| ESP32 USB-C | X115..130 / Y20..34 | 6mm |

These derive from nominal14 x8mm plug grips and25mm inward approaches. Actual components, solder and wires may require larger zones. Do not place tall headers/components or permanent wire loops through these plug approaches or over the PCB mounting screws. Disconnect the cables before servicing the PCB. Switchable non-print CAD clearance references show the reserved volumes; they are excluded from STLs.

## Printing

Case remains **150 x120 x76mm**. Both files are already oriented in millimetres for the supplied127 x215.9 x203.2mm printer envelope, with150mm along the longer bed axis.

| File | Oriented X xY xZ mm | CAD solid volume mm3 |
| --- | --- | --- |
{rows}

Combined solid part volume: **{cad['combined_printed_solid_mm3']:.3f}mm3**; limit98,322.384mm3. Support/brim/purge material is additional. Grey PLA,0.4mm nozzle. The previous thin skins remain:0.8mm walls/floor and1mm lid. Review thin-wall paths, local supports, horizontal pilots and flexible catches in the slicer. This is not a physically strength-tested or demonstrated support-free design. Print the base floor-down and the lid outside-face-down, in separate jobs. No electronics, wire references or hardware belongs in the print files.

## Validation and remaining gaps

See final-delivery.json, cable-and-speaker-access.json, validation-fit.json, validation-mounts.json and mesh-verification.json. Geometry was checked against the available component models, not an actual populated PCB. Exact speaker tabs/holes, supplied connector dimensions, actual USB plugs, clone ESP32 stack/antenna position and print tolerances remain unverified. No physical print was performed. Pre-existing GPIO/pin-order and ring-version conflicts in the separate wiring audit remain unresolved; the wiring table is not an electrical release. Speaker connects only across PAM8302 OUT+ and OUT-; neither is ground. The suppliedJST-PH2.0 connector does not directly mate with the amplifier screw terminal.

Use the new editable Fusion archive and these updated STLs, not the older ZIP. F3D is editable Fusion; STEP is neutral geometry; neither is a native SolidWorks document. A pre-change editable backup is retained as BEFORE_Speaker_Port_Changes_v122.f3d.

Speaker source: https://www.harfington.com/en-au/products/p-1535048 . The exact SKU's published dimension/detail images are included. No dimension was measured from an unscaled photograph and claimed accurate.
'''
 (P/'READ_BEFORE_PRINT.md').write_text(notes,encoding='utf8')
 svg=['<svg xmlns="http://www.w3.org/2000/svg" width="180mm" height="130mm" viewBox="0 0 180 130"><rect width="180" height="130" fill="white"/><style>text{font:3px Arial;fill:#172033}</style><text x="15" y="8">Future130 x80mm PCB: cable-access keepouts, TOP view, +X right/+Y up</text><rect x="25" y="20" width="130" height="80" fill="#eef2f7" stroke="black" stroke-width="0.2"/>']
 for x,y,w,h in [(29,75,14,5),(94,75,14,5),(115,20,15,14)]:svg.append(f'<rect x="{25+x}" y="{100-y-h}" width="{w}" height="{h}" fill="#ffc266" stroke="#9a4f00" stroke-width="0.15"/>')
 for x,y in [(9.13,8.415),(120.89,8.415),(10.0726,71.915),(120.89,71.915)]:svg.append(f'<circle cx="{25+x}" cy="{100-y}" r="2.54" fill="white" stroke="black" stroke-width="0.15"/>')
 svg+=['<text x="25" y="108">Orange: keep components below6mm in the listed zones; nominal plugs only.</text>','<text x="25" y="114">No actual PCB or plugs were measured. See READ_BEFORE_PRINT.md coordinates.</text>','<path d="M25 120H125 M25 118v4 M125 118v4" stroke="black" stroke-width="0.2"/><text x="55" y="126">100mm scale check; print at100%</text></svg>'];(P/'PCB_Cable_Access_Keepouts.svg').write_text(''.join(svg))
 files=['PRINT_Base_mm.stl','PRINT_Lid_mm.stl','ZeroTrustUSB_Compact_EDITABLE.f3d','Enclosure_Base_INTERCHANGE.step','Removable_Lid_INTERCHANGE.step','READ_BEFORE_PRINT.md','PCB_Mounting_Template_1to1_A4.pdf','Dimensioned_Mounting_Drawing_A4.pdf','Electrical_Interconnection_Audit.svg','Connector_Wiring_Audit_NOT_RELEASED.csv','WIRING_AND_ASSEMBLY.md','Closed_Assembly.png','Open_Assembly.png','Closed_Rear.png','ESP32_Side_Opening.png','Speaker_Listing_Based_Model.png','Speaker_Integral_Holder.png','speaker-dimensions-listing.jpg','speaker-details-listing.jpg','final-delivery.json','mesh-verification.json','speaker-revision.json','port-revision.json','cable-and-speaker-access.json','validation-fit.json','validation-mounts.json','validation-tps.json','mounting-alignment.json','BEFORE_Speaker_Port_Changes_v122.f3d']
 files+=['PCB_Cable_Access_Keepouts.svg','rear-corner-verification.json','updated-bundle-clearance.json']
 hashes={n:hashlib.sha256((P/n).read_bytes()).hexdigest() for n in files};(P/'PACKAGE_SHA256.json').write_text(json.dumps(hashes,indent=2));files.append('PACKAGE_SHA256.json')
 if not all(m['watertight_edge_manifold'] and m['strict_machine_fit'] for m in meshes):raise RuntimeError('Do not release: STL verification failed')
 if cad['combined_printed_solid_mm3']>98322.384:raise RuntimeError('Do not release: part material exceeds limit')
 with zipfile.ZipFile(P/'ZeroTrustUSB_Updated_Speaker_Print_Package.zip','w',zipfile.ZIP_DEFLATED) as z:
  for name in files:z.write(P/name,name)
 with zipfile.ZipFile(P/'ZeroTrustUSB_Updated_Speaker_Print_Package.zip') as z:
  if z.testzip():raise RuntimeError('Archive integrity failed')
 print(json.dumps({'package':str(P/'ZeroTrustUSB_Updated_Speaker_Print_Package.zip'),'solid_volume_mm3':cad['combined_printed_solid_mm3'],'meshes':meshes}))

if __name__=='__main__':package()
