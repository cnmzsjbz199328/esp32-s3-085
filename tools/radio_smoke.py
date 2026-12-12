# True ESP-NOW transport, USB-driven UI actions; no bot, autoplay or crx injection.
from pathlib import Path
import importlib.util,json,time,argparse,re
spec=importlib.util.spec_from_file_location('coop_peer',(Path(__file__).resolve().parents[1]/'c6-coop-reference/../tools/coop_peer.py').resolve());p=importlib.util.module_from_spec(spec);spec.loader.exec_module(p)
ap=argparse.ArgumentParser(description="Bounded real ESP-NOW workflow check; USB actions, no autoplay/crx; not human two-level acceptance.")
ap.add_argument('--s3',required=True);ap.add_argument('--c6',required=True);ap.add_argument('outdir',type=Path)
args=ap.parse_args()
if args.s3==args.c6:ap.error('ports must differ')
root=args.outdir;root.mkdir(parents=True,exist_ok=False)
for k in ('s3','c6'):(root/k).mkdir()
dev={};res=[]
def pump(sec):
 end=time.monotonic()+sec
 while time.monotonic()<end:
  for d in dev.values():d.pump(.015)
def send(name,text):
 d=dev[name];d.send(text+'\n',.05);pump(.10)
def check(name,ok,detail=''):
 res.append(dict(name=name,ok=bool(ok),detail=str(detail)));print(('PASS' if ok else 'FAIL'),name,detail,flush=True)
 if not ok:raise RuntimeError(name)
def states():return {k:d.status() for k,d in dev.items()}
def wait_phase(phase,timeout=8):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
  st=states()
  if all(s.get('phase_name')==phase for s in st.values()):return st
  pump(.1)
 return None
try:
 for name,port in [('s3',args.s3),('c6',args.c6)]:
  d=p.Dev(port,str(root/name));d.s.exclusive=True;dev[name]=d
  send(name,':home');send(name,':coop open')
 pump(1.5);st=states()
 check('both real radio, no USB peer',all(s.get('mode_name','radio')=='radio' for s in st.values()) and all(any('mode=radio' in x for x in d.lines) for d in dev.values()))
 check('both discover the actual board',all(s.get('peers',0)>=1 for s in st.values()),st)
 if st['s3'].get('phase_name')=='discover':
  send('s3',':coop invite b0a6048acedc');pump(.4);st=states()
  if st['c6'].get('phase_name')=='invited':
   send('c6','b');pump(.4);st=states()
   check('decline returns both to discovery',all(s.get('phase_name')=='discover' for s in st.values()),st)
   send('s3',':coop invite b0a6048acedc');pump(.3)
   send('c6','a')
  # A remembered invite can be accepted immediately by the receiving UI.
 st=wait_phase('playing',10)
 check('pair confirmation starts without lobby ready clicks',st is not None,st)
 check('MAC ordering: S3 hosts',st['s3'].get('host')==1 and st['c6'].get('host')==0,st)
 check('same nonzero session and epoch',st['s3'].get('session',0)!=0 and st['s3'].get('session')==st['c6'].get('session') and st['s3'].get('epoch')==st['c6'].get('epoch'),st)
 check('actual radio receive on both',all(s.get('rx_queued',0)>0 for s in st.values()),st)
 send('c6','b');st=wait_phase('paused')
 check('C6 B pauses both',st is not None,st)
 for d in dev.values():d.screenshot('paused.png')
 charge={k:s.get('charge') for k,s in st.items()};pump(.7);st=states()
 check('paused progress retained',all(s.get('phase_name')=='paused' and s.get('charge')==charge[k] for k,s in st.items()),st)
 send('c6','a');pump(.7);st=states()
 check('one player cannot resume alone',all(s.get('phase_name')=='paused' for s in st.values()),st)
 send('s3','a');st=wait_phase('playing')
 check('both players resume',st is not None,st)
 send('c6','B');pump(1.5);st=states()
 check('single C6 B hold leaves',any('stop mode=radio why="B hold: leave"' in x for x in dev['c6'].lines))
 check('real BYE reaches S3',st['s3'].get('phase_name')=='ended' and any('partner_left' in x for x in dev['s3'].lines),st)
 for name in dev:send(name,':coop stop');send(name,':home')
 pump(2)
 for name in dev:send(name,':coop open')
 st=wait_phase('playing',12)
 check('remembered partners reconnect automatically',st is not None,st)
 check('reconnect session matches',st['s3'].get('session')==st['c6'].get('session'),st)
 for name in dev:send(name,':coop stop');send(name,':home')
 pump(4);send('c6',':net')
 check('C6 original Wi-Fi restored',any("[NET] state connected" in x and 'ap off' in x for x in dev['c6'].lines[-15:]),dev['c6'].lines[-10:])
 check('no autoplay and no duo clear claimed',all(not any(re.match(r'^\[COOP\] autoplay on\b',x) or re.match(r'^\[COOP\] result .*record=duo\b',x) for x in d.lines) for d in dev.values()))
finally:
 # Save evidence before cleanup; keep every reader open while pump() services all.
 (root/'results.json').write_text(json.dumps(res,indent=2)+'\n')
 try:
  for name in dev:
   send(name,':coop stop');send(name,':home');send(name,'m')
 finally:
  for d in dev.values():
   d.s.close();d.log.close()
