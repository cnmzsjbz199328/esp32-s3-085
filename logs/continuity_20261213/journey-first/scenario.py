from pathlib import Path
import importlib.util,json,struct,zlib
root=Path('logs/continuity_20261213/journey-first')
spec=importlib.util.spec_from_file_location('coop_peer',Path('../esp32-c6/Desk/tools/coop_peer.py').resolve());p=importlib.util.module_from_spec(spec);spec.loader.exec_module(p)
d=p.Dev('/dev/cu.usbmodem21201',str(root));d.s.exclusive=True
res=[]
def check(name,ok,detail=''):
 res.append(dict(name=name,ok=bool(ok),detail=str(detail)));print(('PASS' if ok else 'FAIL'),name,detail,flush=True)
 if not ok:raise RuntimeError(name)
def sample(name,x,y):
 b=(root/name).read_bytes();pos=8;data=b'';width=0
 while pos<len(b):
  n=struct.unpack_from('>I',b,pos)[0];tag=b[pos+4:pos+8];chunk=b[pos+8:pos+8+n];pos+=n+12
  if tag==b'IHDR':width=struct.unpack_from('>I',chunk)[0]
  if tag==b'IDAT':data+=chunk
 raw=zlib.decompress(data);row=y*3*(width*3+1);assert raw[row]==0
 off=row+1+x*9;return tuple(raw[off:off+3])
def rgb(c):
 r,g,b=(c>>11)&31,(c>>5)&63,c&31;return ((r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2))
cyan,amber=rgb(0x4E7F),rgb(0xFEA9)
try:
 n=len(d.lines);d.send(':coop journey\n',.3)
 check('initial automatic preparation',d.wait_line(r'phase countdown -> playing',10,n) is not None)
 check('practice device retains Echo slot',d.status().get('slot')==1)
 check('relay screenshot',d.screenshot('relay-echo-view.png'))
 check('Echo local, Nova partner in relay',sample('relay-echo-view.png',18,76)==amber and sample('relay-echo-view.png',102,76)==cyan)
 n=len(d.lines);d.send(':coop autoplay on\n',.1)
 check('relay clear',d.wait_line(r'result level=relay .*record=practice',100,n) is not None)
 d.send(':coop autoplay off\n',.1)
 check('arrival at continuation scene',d.wait_line(r'phase level_clear -> lobby',6,n) is not None)
 d.pump(.6);check('no automatic stage skip',d.status().get('phase_name')=='lobby')
 check('powered airlock scene screenshot',d.screenshot('powered-link-continue.png'))
 check('same Nova and Echo in transition',sample('powered-link-continue.png',62,78)==cyan and sample('powered-link-continue.png',84,78)==amber)
 n=len(d.lines);d.send('a',.1)
 check('bridge countdown reached',d.wait_line(r'phase preparing -> countdown',6,n) is not None)
 check('same airlock on arrival',d.screenshot('bridge-entry-countdown.png'))
 check('continue enters bridge',d.wait_line(r'phase countdown -> playing',8,n) is not None)
 st=d.status();bridge_epoch=st.get('epoch');check('bridge stage 1',st.get('level')==1 and st.get('seg')==0,st)
 check('bridge role screenshot',d.screenshot('bridge-nova-runs-echo-builds.png'))
 check('Nova runner, Echo portrait unchanged',sample('bridge-nova-runs-echo-builds.png',26,78)==cyan and sample('bridge-nova-runs-echo-builds.png',106,40)==amber)
 n=len(d.lines);d.send(':coop autoplay on\n',.1)
 check('automatic in-level task swap reached',d.wait_line(rf'phase countdown -> playing epoch={bridge_epoch+2}\b',80,n) is not None)
 check('role swap screenshot',d.screenshot('bridge-echo-runs-nova-builds.png'))
 check('task changes without changing identities',sample('bridge-echo-runs-nova-builds.png',26,78)==amber and sample('bridge-echo-runs-nova-builds.png',106,40)==cyan)
 check('bridge practice clear',d.wait_line(r'result level=bridge .*record=practice',50,n) is not None)
 d.send(':coop autoplay off\n',.1)
 check('completed scene reached',d.wait_line(r'phase level_clear -> lobby',6,n) is not None)
 check('both heroes complete screenshot',d.screenshot('together-fixed-cast.png'))
 n=len(d.lines);d.send('a',.1)
 check('replay remains relay with swapped task',d.wait_line(r'phase countdown -> playing',10,n) is not None and d.status().get('first')==1)
 check('same identities after replay',d.screenshot('replay-echo-view.png') and sample('replay-echo-view.png',18,76)==amber and sample('replay-echo-view.png',102,76)==cyan)
 check('no duo result claimed',not any(x.startswith('[COOP] result ') and 'record=duo' in x for x in d.lines))
finally:
 (root/'results.json').write_text(json.dumps(res,indent=2)+'\n')
 try:d.send(':coop autoplay off\n');d.send(':coop stop\n');d.send(':home\n')
 finally:d.s.close();d.log.close()
