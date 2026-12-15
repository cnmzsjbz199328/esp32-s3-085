from pathlib import Path
import importlib.util,json,struct,zlib,time
root=Path('logs/power_ux_20261213/radio-power-first')
spec=importlib.util.spec_from_file_location('coop_peer',Path('../esp32-c6/Desk/tools/coop_peer.py').resolve());p=importlib.util.module_from_spec(spec);spec.loader.exec_module(p)
dev={};res=[]
def pump(seconds):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  for d in dev.values():d.pump(.02)
def check(name,ok,detail=''):
 res.append(dict(name=name,ok=bool(ok),detail=str(detail)));print(('PASS' if ok else 'FAIL'),name,detail,flush=True)
def sample(name,x,y):
 b=(root/name/'identity-relay.png').read_bytes();pos=8;data=b'';width=0
 while pos<len(b):
  n=struct.unpack_from('>I',b,pos)[0];tag=b[pos+4:pos+8];chunk=b[pos+8:pos+8+n];pos+=n+12
  if tag==b'IHDR':width=struct.unpack_from('>I',chunk)[0]
  if tag==b'IDAT':data+=chunk
 raw=zlib.decompress(data);row=y*3*(width*3+1);assert raw[row]==0
 off=row+1+x*9;return tuple(raw[off:off+3])
def rgb(c):
 r,g,b=(c>>11)&31,(c>>5)&63,c&31;return ((r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2))
try:
 for name,port in [('s3','/dev/cu.usbmodem21201'),('c6','/dev/cu.usbmodem211301')]:
  d=p.Dev(port,str(root/name));d.s.exclusive=True;dev[name]=d
  d.send(':home\n',.1);d.send(':coop open\n',.1);pump(.1)
 end=time.monotonic()+12;st={}
 while time.monotonic()<end:
  pump(.1);st={k:d.status() for k,d in dev.items()}
  if all(v.get('phase_name')=='playing' for v in st.values()):break
 check('remembered real-radio pair starts',all(v.get('phase_name')=='playing' for v in st.values()),st)
 check('same session and epoch',st['s3'].get('session',0)!=0 and st['s3'].get('session')==st['c6'].get('session') and st['s3'].get('epoch')==st['c6'].get('epoch'),st)
 check('stable slot S3 Nova / C6 Echo',st['s3'].get('slot')==0 and st['c6'].get('slot')==1)
 for name,d in dev.items():check(name+' actual screenshot',d.screenshot('identity-relay.png'))
 check('S3 Nova local / Echo partner',sample('s3',18,76)==rgb(0x4E7F) and sample('s3',102,76)==rgb(0xFEA9))
 check('C6 Echo local / Nova partner',sample('c6',18,76)==rgb(0xFEA9) and sample('c6',102,76)==rgb(0x4E7F))
 check('same physical hero on opposite viewpoints',sample('s3',18,76)==sample('c6',102,76) and sample('s3',102,76)==sample('c6',18,76))
 check('both actually receive radio packets',all(v.get('rx_queued',0)>0 for v in st.values()),st)
 dev['s3'].send('b',.1);pump(.6);st={k:d.status() for k,d in dev.items()}
 check('pause stays synchronized',all(v.get('phase_name')=='paused' for v in st.values()),st)
 # Power during a real-radio session: S3 PWR hold (serial hook, not a physical press).
 n6=len(dev['c6'].lines);n3=len(dev['s3'].lines)
 dev['s3'].send(':pwr down\n',.05);pump(2.4)
 check('S3 power-off stops co-op once',sum('PWR held 2 s' in x for x in dev['s3'].lines[n3:])==1 and any('power off' in x for x in dev['s3'].lines[n3:]))
 pump(2.0);st={k:d.status() for k,d in dev.items()}
 check('C6 leaves the session after S3 power-off',st['c6'].get('phase_name') not in ('playing','paused'),st['c6'].get('phase_name'))
 dev['s3'].send(':pwr up\n',.05);pump(1.5)
 check('S3 on USB: latch held again',any('external (USB) power' in x for x in dev['s3'].lines[n3:]))
 dev['s3'].send(':pwr real\n',.2)
 check('no autoplay or duo clear',all(not any(x.startswith('[COOP] autoplay on ') or (x.startswith('[COOP] result ') and 'record=duo' in x) for x in d.lines) for d in dev.values()))
finally:
 (root/'results.json').write_text(json.dumps(res,indent=2)+'\n')
 try:
  for d in dev.values():d.send(':coop stop\n',.2);d.send(':home\n',.1)
  pump(4)
  dev['s3'].send(':wifi\n',.3);dev['c6'].send(':net\n',.3)
  pump(8)
  n3=len(dev['s3'].lines);n6=len(dev['c6'].lines)
  dev['s3'].send(':wifi\n',.5);dev['c6'].send(':net\n',.5);dev['s3'].send(':power-status\n',.5)
  res.append(dict(name='after: S3 Wi-Fi online, radio returned',ok=any('online=1' in x and 'lent=0' in x for x in dev['s3'].lines[n3:]),detail=str(dev['s3'].lines[n3:])[:400]))
  res.append(dict(name='after: C6 Wi-Fi connected',ok=any('state connected' in x for x in dev['c6'].lines[n6:]),detail=str(dev['c6'].lines[n6:])[:300]))
  res.append(dict(name='after: S3 PWR idle, latch on, real key',ok=any('pwr=idle' in x and 'latch=1' in x and 'injected=0' in x for x in dev['s3'].lines[n3:])))
  (root/'results.json').write_text(json.dumps(res,indent=2)+'\n')
 finally:
  for d in dev.values():d.s.close();d.log.close()
