"""Source-labelled wiring records and real-size vector mounting template."""
from pathlib import Path
import xml.etree.ElementTree as ET
import csv,json,html,math
P=Path(__file__).resolve().parent; ROOT=P.parent.parent
HOLES=[('BL',9.13,8.415),('BR',120.89,8.415),('TL',10.0726,71.915),('TR',120.89,71.915)]

def pdf(path,commands):
 data=('\n'.join(commands)).encode('ascii');objs=[b'<< /Type /Catalog /Pages 2 0 R >>',b'<< /Type /Pages /Kids [3 0 R] /Count 1 >>',b'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595.2756 841.8898] /Resources << /Font << /F1 4 0 R >> >> /Contents 5 0 R >>',b'<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>',b'<< /Length '+str(len(data)).encode()+b' >>\nstream\n'+data+b'\nendstream']
 out=bytearray(b'%PDF-1.4\n');offsets=[0]
 for i,o in enumerate(objs,1):offsets.append(len(out));out.extend(f'{i} 0 obj\n'.encode()+o+b'\nendobj\n')
 xref=len(out);out.extend(f'xref\n0 {len(objs)+1}\n0000000000 65535 f \n'.encode())
 for x in offsets[1:]:out.extend(f'{x:010d} 00000 n \n'.encode())
 out.extend(f'trailer\n<< /Size {len(objs)+1} /Root 1 0 R >>\nstartxref\n{xref}\n%%EOF\n'.encode());path.write_bytes(out)

def template():
 u=72/25.4;c=['0.5 w'];ox,oy=30,120
 def text(x,y,s,size=10):c.append(f'BT /F1 {size} Tf {x*u:.5f} {y*u:.5f} Td ({s}) Tj ET')
 def line(x,y,X,Y):c.append(f'{x*u:.6f} {y*u:.6f} m {X*u:.6f} {Y*u:.6f} l S')
 def circle(x,y,r):
  k=.5522847498*r;x*=u;y*=u;r*=u;k*=u
  c.append(f'{x+r} {y} m {x+r} {y+k} {x+k} {y+r} {x} {y+r} c {x-k} {y+r} {x-r} {y+k} {x-r} {y} c {x-r} {y-k} {x-k} {y-r} {x} {y-r} c {x+k} {y-r} {x+r} {y-k} {x+r} {y} c S')
 text(20,274,'ZeroTrustUSB - PCB mounting template',15)
 text(20,265,'PRINT AT 100% / ACTUAL SIZE. Disable fit-to-page.')
 text(20,257,'TOP / COMPONENT view. Origin: bottom-left. +X right, +Y up.')
 text(20,249,'130 x 80 mm outline; four holes diameter 5.080 mm.')
 text(20,241,'Source: user coordinates; current live PCB not verified. Do not mirror.')
 c.append(f'{ox*u} {oy*u} {130*u} {80*u} re S')
 for n,x,y in HOLES:
  circle(ox+x,oy+y,2.54);line(ox+x-4,oy+y,ox+x+4,oy+y);line(ox+x,oy+y-4,ox+x,oy+y+4)
  text(ox+x-7,oy+y+5,n,8)
 text(ox,oy-8,'(0,0)');text(ox+55,oy-8,'130.000 mm');text(ox+132,oy+38,'80.000',8)
 line(30,100,130,100);line(30,98,30,102);line(130,98,130,102);text(53,94,'SCALE CHECK: exactly 100.000 mm')
 text(20,78,'Hole         X mm         Y mm          Diameter mm')
 for i,(n,x,y) in enumerate(HOLES):text(20,70-i*6,f'{n}             {x:.4f}       {y:.4f}          5.080')
 text(20,36,'Left holes differ in X by 0.9426 mm. Do not square the pattern.')
 text(20,29,'Nominal hardware: M3x8, washer 8 OD / 3.2 ID / 1 mm thick.')
 text(20,22,'Verify actual board, copper/solder keepouts and purchased hardware first.')
 pdf(P/'PCB_Mounting_Template_1to1_A4.pdf',c)
 svg=['<svg xmlns="http://www.w3.org/2000/svg" width="170mm" height="115mm" viewBox="0 0 170 115">','<rect width="170" height="115" fill="white"/><g fill="none" stroke="black" stroke-width="0.15">','<rect x="20" y="10" width="130" height="80"/>']
 for n,x,y in HOLES:svg.append(f'<circle cx="{20+x}" cy="{90-y}" r="2.54"/>')
 svg+=['<path d="M20 103H120 M20 101v4 M120 101v4"/></g>','<text x="35" y="110" font-size="3">100.000 mm scale check; TOP view; print at 100%</text></svg>'];(P/'PCB_Mounting_Template_1to1.svg').write_text(''.join(svg))

GPIO={'I2C_SDA':4,'I2C_SCL':5,'LIMIT_EN':6,'LIMIT_FAULT':7,'RFID_CS':8,'RFID_RST':9,'TFT_CS':10,'TFT_DC':11,'USB_CS':12,'USB_IRQ':13,'USB_RST':14,'AUDIO_PWM':15,'SPI_MOSI':16,'SPI_SCK':17,'SPI_MISO':18,'USB_POWER_SELECT':21,'USB_POWER_STATUS':47,'TS_OE':41,'TS_SELECT':40,'RING_DATA':3}
DEST={
 'J_RFID':{'1':'SDA / SS','2':'SCK','3':'MOSI','4':'MISO','5':'IRQ (verify unused)','6':'GND','7':'RST','8':'3.3V'},
 'J_INA219':{'1':'VIN logic','2':'GND','3':'SDA','4':'SCL'},
 'J_INA219_POWER':{'1':'VIN+','2':'VIN-'},
 'J_VEML7700':{'1':'VIN (breakout revision unknown)','2':'GND','3':'SDA','4':'SCL'},
 'J_TPS2116_POWER':{'1':'GND [OLD FILE; conflicts with supplied baseline]','2':'VIN2 [OLD FILE; conflicts with supplied baseline]','3':'VIN1 [OLD FILE; conflicts with supplied baseline]','4':'VOUT'},
 'J_TPS2116_CTRL':{'1':'GND [OLD FILE; supplied baseline says MODE]','2':'MODE [OLD FILE; supplied baseline says GND]','3':'PR1','4':'ST'},
 'J_LIMIT_CTRL':{'1':'3V3','2':'GND','3':'SDA','4':'SCL','5':'EN','6':'FLT'},
 'J_LIMIT_IN':{'1':'VIN terminal +','2':'VIN terminal GND'},'J_LIMIT_OUT':{'1':'VOUT terminal +','2':'VOUT terminal GND'},
 'J_USB_HOST_CTRL':{'1':'3V','2':'GND','3':'MOSI','4':'MISO','5':'SCK','6':'CS','7':'IRQ','8':'RST'},
 'J_USB_HOST_POWER':{'1':'USB host power input: verify breakout jumper configuration','2':'GND'},
 'J_USB_SWITCH_CTRL':{'1':'GND','2':'S','3':'OE'},
 'J_TS_POWER':{'1':'VIN / 5V input','2':'GND'},
 'J_PAM8302':{'1':'VIN','2':'GND','3':'SD','4':'A+ through existing PCB audio filter','5':'A- / input reference'},
 'J_PAM8302_OUT':{'1':'OUT+','2':'OUT-'},'J_SPEAKER':{'1':'speaker +','2':'speaker -; NOT ground'},
 'J_TFT':{'1':'VIN logic [check actual breakout power pin]','2':'GND','3':'CLK','4':'MOSI','5':'MISO','6':'CS','7':'D/C'},
 'J_RING':{'1':'5V external supply','2':'DIN via existing 330ohm and 0ohm PCB path','3':'GND'},
 'J_FRONT_USB':{'1':'female USB-A VBUS','2':'D-','3':'D+','4':'GND'},
 'J_PC_USB':{'1':'PC VBUS -> TPS VIN2','2':'PC D-','3':'PC D+','4':'GND'},
 'J_TS_COMMON':{'1':'common D-','2':'common D+','3':'GND'},'J_TS_HOST':{'1':'MAX-side D- (confirm switched-port label)','2':'MAX-side D+ (confirm switched-port label)','3':'GND'},'J_TS_PC':{'1':'PC-side D- (confirm switched-port label)','2':'PC-side D+ (confirm switched-port label)','3':'GND'},'J_MAX_USB_DATA':{'1':'MAX USB D-','2':'MAX USB D+','3':'GND'},
 'J_POWER_IN':{'1':'external regulated 5V','2':'GND'},'J_INSERT_SWITCH':{'1':'microswitch signal, COM/NO orientation unverified','2':'microswitch GND'} }

def wiring():
 source=ROOT/'electronics/routing-audit-20261024-111033/BEFORE_ROUTING_LINKED_SCHEMATIC.sch'
 tree=ET.parse(source);rows=[]
 for net in tree.findall('.//schematic/sheets/sheet/nets/net'):
  for ref in net.findall('./segment/pinref'):
   part,pin=ref.get('part'),ref.get('pin');sig=net.get('name')
   if not part.startswith('J_'):continue
   colour='black' if sig=='GND' else 'red' if '5V' in sig else 'orange' if sig=='+3V3' else 'white labelled D-' if sig.endswith('_DM') else 'green labelled D+' if sig.endswith('_DP') else 'labelled neutral colour'
   rail='GND' if sig=='GND' else '3.3V' if sig=='+3V3' else '5V power (verify source/path)' if '5V' in sig else '3.3V logic / signal; confirm destination'
   rows.append({'wire_id':f'W{len(rows)+1:03}','pcb_reference_in_OLD_FILE':part,'pin':pin,'signal_in_OLD_FILE':sig,'destination_pin_label':DEST.get(part,{}).get(pin,'UNRESOLVED'),'voltage':rail,'GPIO_SUPPLIED_BASELINE_ONLY':GPIO.get(sig,''),'suggested_colour_NOT_polarity_evidence':colour,'rough_cut_allowance_mm_NOT_measured_route':220 if part=='J_TFT' or part=='J_RING' else 160,'status':'OLD schematic snapshot; confirm against current PCB before wiring'})
 rows.sort(key=lambda x:(x['pcb_reference_in_OLD_FILE'],int(x['pin'])))
 with (P/'Connector_Wiring_Audit_NOT_RELEASED.csv').open('w',newline='',encoding='utf8') as f:w=csv.DictWriter(f,rows[0]);w.writeheader();w.writerows(rows)
 body='''# Wiring and assembly guide — verification gaps remain

This is a source audit, **not an electrically released wiring harness**. No schematic, net, GPIO or firmware was changed. The only available exported schematic is dated 2026-10-24. Live Electronics activation was rejected by automatic review under the prior mechanical-only restriction. The current board/schematic must therefore be compared before wiring or powering.

## Identified conflicts

- Old schematic `J_TPS2116_POWER` is 1=GND, 2=PC_USB_5V, 3=EXT_5V, 4=VOUT. Your requested current `J_TPS_POWER` is 1=VIN1, 2=GND, 3=VIN2, 4=VOUT. **Pins 1–3 conflict.**
- Old `J_TPS2116_CTRL` is 1=GND, 2=3V3, 3=PR1, 4=ST. Your requested `J_TPS_CTRL` is 1=MODE/3V3, 2=GND, 3=PR1, 4=ST. **Pins 1–2 conflict.**
- Current `src/main.cpp` uses I2C GPIO17/18, RFID SS8/RST7 and SPI12/11/13; ring GPIO42 with 16 LEDs. `src/speaker_feedback.cpp` uses audio GPIO16; `include/usb_switch_pins.h` uses OE14/select15. These differ from your supplied final-PCB GPIO baseline and the modeled #1643 12-LED ring. Firmware is preserved; do not wire the supplied baseline as if compatible with this build.
- ESP32 clone power source and physical header numbering are unresolved. Do not connect an assumed 5V or 3.3V pin. No official DevKit clone model is substituted.
- VEML7700 exact breakout, installed ESP32/header stack, microswitch configuration and final connector positions remain unverified. Existing mechanical models remain; missing models cannot be certified installed.
- The light-sensor firmware currently treats below 3 lux as tamper, which conflicts with the usual case-opening light-rise intent. No firmware edit was made. Rear cable holes and the open LED aperture also need an opaque sealing strategy if optical opening detection is required.

## Intended power and data diagram

`Electrical_Interconnection_Audit.svg` shows the user-specified intended architecture. The connector table labels every row from the available schematic and explicitly marks the conflicting TPS pin numbering. The generic cable cut allowances are provisional stock allowances, not measured routed lengths: current connector coordinates and installed plugs are missing.

External regulated5V -> TPS VIN1; PC USB VBUS -> TPS VIN2. On Pololu3729 usb09b, the USB-C VBUS is internally VIN2: do not add another independent supply there. TPS MODE=3V3, PR1=GPIO21 under the supplied baseline: HIGH selects VIN1 and LOW selects VIN2. ST is open-drain: existing 10kohm pull-up to3V3, HIGH/high-impedance=VIN1; LOW=VIN2 or shutdown. Verify that pull-up against the latest schematic.

TPS VOUT -> J_LIMIT_IN -> limiter -> J_LIMIT_OUT -> INA VIN+ -> INA VIN- -> monitored front USB VBUS and TS power. Common ground connects all logic/power modules. MAX host power remains separate from the switched front-port VBUS: do not tie the MAX socket VBUS to it.

Front D-/D+ -> TS common; TS HOST D-/D+ -> MAX data D-/D+; TS PC D-/D+ -> PC D-/D+. Preserve matched polarity, short paired routing and shielding/ground reference. Verify actual TS common/port1/port2 silkscreen and select truth table. Wire colour alone never establishes USB polarity.

RFID:3V3/GND/SS/RST/SCK/MOSI/MISO; TFT:documented supply/GND/CLK/MOSI/MISO/CS/DC; MAX:3V3/GND/MOSI/MISO/SCK/CS/IRQ/RST plus verified host-power input; VEML and INA logic:3V3/GND/SDA/SCL. Limiter:VIN/GND,VOUT/GND,3V3/GND/SDA/SCL/EN/FLT. PAM8302:VIN/GND/SD and filtered AUDIO->A+, A- input reference. Preserve the existing resistor/capacitor audio filter; do not bypass it. Speaker is OUT+ to OUT-; neither lead is ground. Ring:external5V/GND/DIN through existing330ohm resistor and0ohm jumper. Microswitch:existing signal/GND; verify COM/NO terminal choice.

## Pin-1 orientation

View PCB from component side with bottom-left origin, +X right,+Y up. Pin numbers in the table are schematic connector pin numbers, **not ESP32 physical header positions**. Locate pad1 using current board silk/square pad and an unpowered continuity check. The available old placement cannot establish current connector handedness; do not assign left/right wire order from this document. Module connections use silkscreen labels, not mirrored photo positions.

## Practical assembly sequence

1. Print/check the 1:1 template at actual size; confirm100mm scale line and all four actual PCB holes. Confirm8mm washers avoid copper, solder joints and nearby components.
2. Slice base floor-down, lid outer face-down; inspect every layer of thin skins, horizontal pilots and overhang supports. Remove supports before electronics. Try screws in spare material; do not force a pilot or split a boss.
3. Fit RFID, amplifier/speaker and the central PCB before elevated overhanging modules. PCB uses four nominalM3x8 screws with1mm-thick8mmOD washers; computed engagement5.4mm. Tighten evenly, just seated. No component should carry mounting force.
4. Install TPS on its two official-pattern M2 mounts, then elevated INA/Click/MAX/USB supports. Keep removable access. Remove these overhanging modules first when servicing the central PCB; a direct fully populated PCB lift is not established.
5. Assemble display and RGB into lid with existing retainers/hardware. Actual RGB ring revision must be resolved. Lid remains removable with four corner screws.
6. Before power, reconcile the wiring conflicts above against the current schematic/board. Label each cable at both ends with connector/pin and signal. Fit wiring with generous loose stock, then trim only after a physical dry fit.
7. Keep bundles out of screw cylinders, lid seam and antenna region; provide slack for lifting/disconnecting the lid. Do not force plugs into nominal passages. Add suitable strain relief and opaque seals after actual plug sizes are confirmed.
8. Check lid closes freely with all real headers, connectors and wires installed. Never use screws to compress an obstructed lid. Power tests and electrical validation are separate from CAD checks.

Sources: [Pololu3729](https://www.pololu.com/product/3729), [official mechanical resources](https://www.pololu.com/product/3729/resources), project schematic backup and unchanged firmware. Missing measurements and electrical conflicts prevent an unconditional ready-to-power claim.
'''
 (P/'WIRING_AND_ASSEMBLY.md').write_text(body,encoding='utf8')
 h='<html><meta charset="utf-8"><title>ZeroTrustUSB wiring source audit</title><style>body{font:13px Arial}table{border-collapse:collapse}td,th{border:1px solid #aaa;padding:4px}h1{font-size:22px}@media print{thead{display:table-header-group}}</style><h1>Connector wiring source audit — NOT RELEASED</h1><p>Old exported schematic:2026-10-24. TPS numbering and firmware GPIO conflicts remain. Do not energize from this table without current-board verification.</p><table><thead><tr>'+''.join('<th>'+html.escape(k)+'</th>' for k in rows[0])+'</tr></thead><tbody>'
 for r in rows:h+='<tr>'+''.join('<td>'+html.escape(str(v))+'</td>' for v in r.values())+'</tr>'
 (P/'Connector_Wiring_Audit.html').write_text(h+'</tbody></table></html>',encoding='utf8')

def diagram():
 s=['<svg xmlns="http://www.w3.org/2000/svg" width="1400" height="1050" viewBox="0 0 1400 1050"><rect width="1400" height="1050" fill="white"/><style>text{font:17px Arial;fill:#172033}.title{font-size:26px;font-weight:bold}.small{font-size:14px}.box{fill:#eff6ff;stroke:#334155;stroke-width:2}</style><defs><marker id="a" markerWidth="8" markerHeight="8" refX="7" refY="4" orient="auto"><path d="M0 0L8 4L0 8" fill="none" stroke="#334155"/></marker></defs>']
 def text(x,y,t,cls=''):s.append(f'<text x="{x}" y="{y}" class="{cls}">{html.escape(t)}</text>')
 def box(x,y,w,h,lines):
  s.append(f'<rect class="box" x="{x}" y="{y}" width="{w}" height="{h}" rx="5"/>')
  for i,t in enumerate(lines):text(x+12,y+25+i*22,t)
 def wire(x,y,X,Y):s.append(f'<path d="M{x} {y}L{X} {Y}" stroke="#334155" stroke-width="2" fill="none" marker-end="url(#a)"/>')
 text(35,40,'ZeroTrustUSB intended interconnection — reconcile current PCB before wiring','title')
 text(35,70,'User-specified architecture; old schematic TPS pin numbering and current firmware GPIOs conflict.','small')
 box(30,110,230,70,['External regulated 5V','Common GND']);box(30,210,230,70,['PC USB VBUS','USB D-, D+, GND']);box(320,110,270,170,['Pololu3729 TPS2116','VIN1 = external5V','VIN2 = PC VBUS / USB-C','MODE=3V3; PR1=GPIO21','ST -> GPIO47 +10k to3V3','ST LOW:VIN2 or shutdown']);wire(260,145,320,145);wire(260,245,320,220)
 box(650,110,260,120,['Current Limit5 Click','TPS VOUT -> VIN','VOUT -> INA VIN+','EN / FLT; SDA / SCL']);wire(590,170,650,170)
 box(970,110,360,120,['INA219 #904 STEMMA QT','VIN+ -> shunt -> VIN-','VIN- = monitored USB VBUS','Logic VIN3V3; SDA/SCL/GND']);wire(910,170,970,170)
 box(970,280,360,85,['Front female USB-A','VBUS=monitored supply','D- / D+ -> TS common']);wire(1150,230,1150,280)
 box(650,310,260,125,['TS3USB30 #5871','Common D- / D+','HOST pair -> MAX data','PC pair -> PC D- / D+','OE / S controls']);wire(970,330,910,350)
 box(320,330,270,100,['MAX3421E #5858','USB data D- / D+','Separate verified host VBUS','SPI / CS / IRQ / RST']);wire(650,355,590,370);wire(650,405,260,260)
 box(30,510,370,170,['ESP32-S3 ACTUAL CLONE','Supplied final baseline only:','SDA4/SCL5; MOSI16/SCK17/MISO18','RFID8/9; TFT10/11; MAX12/13/14','Audio15; ring3; limit6/7','TS OE41/S40; TPS21/47','Power/header numbering UNRESOLVED']);
 box(470,510,270,90,['RFID + TFT','Shared SPI, distinct CS','Verify power / header direction']);box(800,510,250,90,['VEML7700','3V3/GND/SDA/SCL','Exact breakout unknown']);box(1090,510,260,90,['Microswitch','Signal / common GND','COM/NO unverified'])
 box(470,650,400,110,['PAM8302 #2130 + speaker','Existing filtered AUDIO -> A+','A- input reference, VIN, GND, SD','Speaker ONLY between OUT+ and OUT-']);box(940,650,410,110,['LED ring','External5V + commonGND','GPIO3 -> existing330ohm -> 0ohm -> DIN','Actual firmware:GPIO42 /16LED conflict'])
 text(35,825,'All module grounds share the documented common ground. Speaker OUT- is NOT ground.','small')
 text(35,855,'USB D- and D+ must retain polarity; never identify them only from wire colours.','small')
 text(35,885,'MAX host VBUS must not be directly tied to switched front-port VBUS.','small')
 text(35,915,'TPS USB-C and VIN2 are one rail: no second independent source on that rail.','small')
 text(35,960,'See Connector_Wiring_Audit_NOT_RELEASED.csv and WIRING_AND_ASSEMBLY.md for source conflicts.','small')
 s.append('</svg>');(P/'Electrical_Interconnection_Audit.svg').write_text(''.join(s),encoding='utf8')

if __name__=='__main__':template();wiring();diagram();print('Created dimensioned A4 PDF/template, wiring table, source audit and electrical diagram.')
