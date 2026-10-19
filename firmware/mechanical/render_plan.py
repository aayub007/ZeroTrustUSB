"""Draw a labeled plan from verified Fusion assembly bounding boxes."""
import json, pathlib, html
root=pathlib.Path(__file__).resolve().parent
data=json.loads((root/'assembly-validation.json').read_text()); length,width,height=data['case_size_mm']
labels={'MFR_5858':'MAX3421E #5858','MFR_2130':'PAM8302 #2130','MFR_3729':'TPS2116 #3729','MFR_4999':'Current Limit 5','PROVISIONAL_Custom':'Custom PCB (provisional)','PLACEHOLDER_Actual':'ESP32 CLONE ?','CAD_2050':'Display PCB #2050','DRAWING_2050':'LCD raw envelope','PLACEHOLDER_HiLetgo':'RC522 ?','PLACEHOLDER_VEML':'VEML7700 ?','PLACEHOLDER_INA':'INA219 ?','PLACEHOLDER_Speaker':'Speaker ?','PLACEHOLDER_RGB':'RGB ring ?','PLACEHOLDER_Omron':'D2F ?','PLACEHOLDER_USB':'Panel USB ?','CAD_5871':'TS3USB30 #5871'}
svg=['<svg xmlns="http://www.w3.org/2000/svg" width="1500" height="800" viewBox="0 0 1500 800">','<rect width="1500" height="800" fill="#f8fafc"/>','<style>text{font-family:Arial,sans-serif;fill:#172033}.small{font-size:13px}.label{font-size:13px;font-weight:600}</style>','<text x="40" y="45" font-size="27" font-weight="700">ZeroTrustUSB provisional packaging study</text>','<text x="40" y="75" font-size="16">250 × 210 × 85 mm provisional enclosure · dimensions and placements remain editable in Fusion</text>']
scale=2.35
for panel,title,lid in [(0,'LOWER DECK AND SERVICE BAND',False),(1,'LID-LEVEL COMPONENT ENVELOPES',True)]:
    ox=55+panel*735;oy=150
    svg.append(f'<text x="{ox}" y="125" font-size="18" font-weight="700">{title}</text>')
    svg.append(f'<rect x="{ox}" y="{oy}" width="587.5" height="493.5" rx="5" fill="white" stroke="#172033" stroke-width="2"/>')
    for b in sorted(data['bounds'],key=lambda r:r['min_mm'][2]):
        if (b['min_mm'][2]>50)!=lid:continue
        n=b['name']
        if not any(n.startswith(k) for k in labels):continue
        label=next((v for k,v in labels.items() if n.startswith(k)),n)
        color='#ffd9a3' if n.startswith('PLACEHOLDER') else '#bbdefb' if n.startswith('MFR') else '#d9e3df'
        x=ox+b['min_mm'][0]*scale;y=oy+(width-b['max_mm'][1])*scale
        w=(b['max_mm'][0]-b['min_mm'][0])*scale;h=(b['max_mm'][1]-b['min_mm'][1])*scale
        dash=' stroke-dasharray="5 3"' if '?' in label else ''
        svg.append(f'<rect x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" fill="{color}" fill-opacity="0.82" stroke="#344256"{dash}/>')
        if h>=25 and w>=65:
            svg.append(f'<text x="{x+5:.2f}" y="{y+16:.2f}" class="label">{html.escape(label)}</text>')
            if h>=48:svg.append(f'<text x="{x+5:.2f}" y="{y+33:.2f}" class="small">Z {b["min_mm"][2]:g}–{b["max_mm"][2]:g} mm</text>')
        else:
            svg.append(f'<text x="{x+2:.2f}" y="{y+h+13:.2f}" class="small">{html.escape(label)}</text>')
    svg.append(f'<text x="{ox}" y="680" class="small">Projection of actual Fusion bounding boxes; not a fabrication drawing.</text>')
svg+=['<text x="55" y="720" font-size="16">Blue: imported manufacturer STEP · Gray: source-based simplified geometry · Orange / ?: unverified placeholder</text>','<text x="55" y="748" font-size="15">Unverified mounts and openings are editable PROVISIONAL features. Hidden references reserve plugs, wiring and tool access.</text>','<text x="55" y="776" font-size="14">PCB, firmware and GPIO assignments preserved. Light-sensor threshold conflict is documented separately.</text>','</svg>']
svg.insert(1, '<!-- ZeroTrustUSB: developed with ChatGPT assistance. Existing source credits and licenses remain applicable. -->')
(root/'layout-plan.svg').write_text('\n'.join(svg),encoding='utf8')
