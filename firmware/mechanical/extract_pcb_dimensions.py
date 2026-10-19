# ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable.
"""Extract mechanical evidence from EAGLE XML, in mm; never infer from photos."""
import json, math, pathlib, xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parent
records = []
for path in sorted((ROOT / 'research').glob('*.brd')):
    if 'Capacitive' in path.name:
        continue
    board = ET.parse(path).getroot().find('./drawing/board')
    outline = [dict(w.attrib) for w in board.findall('./plain/wire') if w.get('layer') == '20']
    holes = [dict(h.attrib, source='board/plain/hole') for h in board.findall('./plain/hole')]
    packages = {(lib.get('name'), p.get('name')): p for lib in board.findall('./libraries/library') for p in lib.findall('./packages/package')}
    elements = []
    for el in board.findall('./elements/element'):
        pkg = packages.get((el.get('library'), el.get('package')))
        if pkg is None:
            continue
        rotation = el.get('rot', 'R0')
        angle = math.radians(float(rotation.split('R')[-1]))
        def transform(x, y):
            if 'M' in rotation:
                x = -x
            return (float(el.get('x')) + x*math.cos(angle)-y*math.sin(angle), float(el.get('y')) + x*math.sin(angle)+y*math.cos(angle))
        for h in pkg.findall('hole'):
            x, y = transform(float(h.get('x')), float(h.get('y')))
            holes.append({'x': round(x, 6), 'y': round(y, 6), 'drill': h.get('drill'), 'source': el.get('name')+'/'+el.get('package')+'/hole'})
        pads = []
        for pad in list(pkg.findall('pad')) + list(pkg.findall('smd')):
            x,y = transform(float(pad.get('x')),float(pad.get('y')))
            pads.append(dict(pad.attrib, board_x=round(x,6), board_y=round(y,6)))
            if 'MOUNTINGHOLE' in el.get('package', '').upper() or (el.get('package') == 'FEATHERWING_NODIM' and pad.get('name','').startswith('P$')):
                holes.append({'x':round(x,6),'y':round(y,6),'drill':pad.get('drill'),'source':el.get('name')+'/'+el.get('package')+'/'+pad.get('name'), 'purpose':'mechanical_mounting'})
        elements.append(dict(el.attrib, pads=pads))
    points = [(float(w[kx]), float(w[ky])) for w in outline for kx,ky in [('x1','y1'),('x2','y2')]]
    record = {'file':path.name, 'units':'mm', 'outline_wires':outline, 'mounting_holes':holes, 'elements':elements,
              'outline_bbox_endpoint_mm': [min(p[0] for p in points), min(p[1] for p in points), max(p[0] for p in points), max(p[1] for p in points)] if points else None,
              'caution':'Bounding box uses outline endpoints; curved edges must be checked. Pad drills are electrical unless separately identified as mounting.'}
    records.append(record)
(ROOT/'pcb-dimensions.json').write_text(json.dumps(records,indent=2),encoding='utf-8')
for r in records:
    print(json.dumps({'file':r['file'],'outline_bbox_mm':r['outline_bbox_endpoint_mm'],'mounting_holes':r['mounting_holes'],
                      'connector_candidates':[{'name':e.get('name'),'package':e.get('package'),'x':e.get('x'),'y':e.get('y'),'rot':e.get('rot')} for e in r['elements'] if any(s in e.get('package','').upper() for s in ['USB','HEADER','TERMINAL','SCREW','1X','2X','STEMMA'])]}))
