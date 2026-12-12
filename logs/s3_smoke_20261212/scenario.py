import importlib.util,json,time
from pathlib import Path
spec=importlib.util.spec_from_file_location('coop_peer',Path('../esp32-c6/Desk/tools/coop_peer.py').resolve())
p=importlib.util.module_from_spec(spec); spec.loader.exec_module(p)
d=p.Dev('/dev/cu.usbmodem21201','logs/s3_smoke_20261212'); d.s.exclusive=True
results=[]
def check(name,ok,detail=''):
 results.append(dict(name=name,ok=bool(ok),detail=detail)); print(('PASS' if ok else 'FAIL'),name,detail,flush=True)
 if not ok: raise RuntimeError(name)
try:
 d.send(':coop practice\n',.3)
 check('practice lobby',d.wait_line(r'phase \w+ -> lobby',5) is not None)
 n=len(d.lines); d.send(':coop autoplay on\n')
 check('playing',d.wait_line(r'phase countdown -> playing',10,n) is not None)
 d.send(':coop autoplay off\n'); d.send('b',.3)
 before=d.status(); check('injected B pauses',before.get('phase_name')=='paused',str(before))
 d.pump(1); after=d.status()
 check('pause retains charge',after.get('phase_name')=='paused' and before.get('charge')==after.get('charge'))
 n=len(d.lines); d.send('b',.3)
 check('both ready resume',d.wait_line(r'phase countdown -> playing',8,n) is not None)
 n=len(d.lines); d.send('B',1.4)
 check('injected B hold leaves',any('why="B hold: leave"' in l for l in d.lines[n:]))
 n=len(d.lines); d.send(':home\n'); d.send(':coop radio\n',.5)
 check('radio acquired channel 6',any('radio on for co-op: channel 6' in l for l in d.lines[n:]))
 d.pump(1); st=d.status()
 check('radio active',any('radio_lent=1' in l for l in d.lines[n:]))
 n=len(d.lines); d.send(':coop stop\n',.5)
 check('radio released',any('[NET] radio off' in l for l in d.lines[n:]))
finally:
 d.send(':coop stop\n'); d.send(':home\n'); d.send('m',.3)
 Path('logs/s3_smoke_20261212/results.json').write_text(json.dumps(results,indent=2)+'\n')
 d.s.close(); d.log.close()
