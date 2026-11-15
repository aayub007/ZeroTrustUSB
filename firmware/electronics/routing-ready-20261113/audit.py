"""Audit Eagle XML without modifying CAD inputs; use after every route/export."""
import argparse,json,hashlib,xml.etree.ElementTree as E
from pathlib import Path

def board(path):
 r=E.parse(path).getroot();b=r.find('.//board')
 if b is None:raise ValueError('Not an Eagle board: '+str(path))
 return {'components':{e.get('name'):{k:v for k,v in e.attrib.items() if k not in ['x','y','rot','smashed','locked']} for e in b.findall('./elements/element')},'nets':{s.get('name'):sorted((c.get('element'),c.get('pad')) for c in s.findall('contactref')) for s in b.findall('./signals/signal')},'outline':[w.attrib for w in b.findall('./plain/wire') if w.get('layer')=='20'],'holes':[h.attrib for h in b.findall('./plain/hole')],'rules':E.tostring(b.find('designrules'),encoding='unicode'),'packages':{lib.get('name'):{p.get('name'):E.tostring(p,encoding='unicode') for p in lib.findall('./packages/package')} for lib in b.findall('./libraries/library')},'layers':dict(__import__('collections').Counter(w.get('layer') for w in b.findall('./signals/signal/wire')))}

def schematic(path):
 s=E.parse(path).getroot().find('.//schematic')
 if s is None:raise ValueError('Not an Eagle schematic: '+str(path))
 libs={l.get('name'):l for l in s.findall('./libraries/library')};parts={p.get('name'):p for p in s.findall('./parts/part')};nets={}
 for n in s.findall('./sheets/sheet/nets/net'):
  for p in n.findall('./segment/pinref'):
   part=parts[p.get('part')];lib=libs[part.get('library')];ds=next(d for d in lib.findall('./devicesets/deviceset') if d.get('name')==part.get('deviceset'));dev=next(d for d in ds.findall('./devices/device') if d.get('name','')==part.get('device',''))
   con=next(c for c in dev.findall('./connects/connect') if c.get('gate')==p.get('gate') and c.get('pin')==p.get('pin'))
   nets.setdefault(n.get('name'),set()).update((p.get('part'),pad) for pad in con.get('pad').split())
 return {n:sorted(cs) for n,cs in nets.items()}

def main():
 p=argparse.ArgumentParser();p.add_argument('before');p.add_argument('after');p.add_argument('--schematic');p.add_argument('--out',default='audit.json');a=p.parse_args();x,y=board(a.before),board(a.after)
 checks={k:x[k]==y[k] for k in ['components','nets','outline','holes','rules','packages']}
 out={'checks':checks,'before_counts':{'components':len(x['components']),'nets':len(x['nets']),'contacts':sum(map(len,x['nets'].values()))},'after_counts':{'components':len(y['components']),'nets':len(y['nets']),'contacts':sum(map(len,y['nets'].values()))},'route_segment_layers':y['layers'],'native_DRC_or_connectivity_NOT_performed_by_this_script':True,'net_differences':{n:{'before':x['nets'].get(n),'after':y['nets'].get(n)} for n in x['nets'].keys()|y['nets'].keys() if x['nets'].get(n)!=y['nets'].get(n)}}
 if a.schematic:out['schematic_pad_memberships_match']=schematic(a.schematic)==y['nets']
 Path(a.out).write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
 if not all(checks.values()) or out.get('schematic_pad_memberships_match') is False:raise SystemExit(1)
if __name__=='__main__':main()
