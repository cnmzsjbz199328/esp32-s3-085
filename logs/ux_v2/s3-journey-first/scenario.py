from pathlib import Path
import importlib.util,json
spec=importlib.util.spec_from_file_location('coop_peer',Path('../esp32-c6/Desk/tools/coop_peer.py').resolve());p=importlib.util.module_from_spec(spec);spec.loader.exec_module(p)
d=p.Dev('/dev/cu.usbmodem21201','logs/ux_v2/s3-journey-first');d.s.exclusive=True
res=[]
def check(name,ok,detail=''):
 res.append(dict(name=name,ok=bool(ok),detail=str(detail)));print(('PASS' if ok else 'FAIL'),name,detail,flush=True)
 if not ok:raise RuntimeError(name)
try:
 n=len(d.lines);d.send(':coop journey\n',.3)
 check('pair confirmation auto-readies first round',d.wait_line(r'phase countdown -> playing',10,n) is not None)
 check('initial level relay',d.status().get('level')==0)
 d.screenshot('relay-playing.png');n=len(d.lines);d.send(':coop autoplay on\n',.1)
 check('relay practice clear',d.wait_line(r'result level=relay .*record=practice',100,n) is not None)
 d.send(':coop autoplay off\n',.1)
 check('result returns to continue lobby',d.wait_line(r'phase level_clear -> lobby',6,n) is not None)
 d.pump(1);check('waits for continue',d.status().get('phase_name')=='lobby')
 d.screenshot('relay-clear-continue.png')
 n=len(d.lines);d.send('a',.1)
 check('A continue starts bridge',d.wait_line(r'phase countdown -> playing',10,n) is not None and d.status().get('level')==1)
 d.screenshot('bridge-playing.png');n=len(d.lines);d.send(':coop autoplay on\n',.1)
 check('bridge practice clear',d.wait_line(r'result level=bridge .*record=practice',100,n) is not None)
 d.send(':coop autoplay off\n',.1)
 check('journey complete returns to lobby',d.wait_line(r'phase level_clear -> lobby',6,n) is not None)
 d.screenshot('journey-complete.png')
 n=len(d.lines);d.send('a',.1)
 check('A replay starts relay',d.wait_line(r'phase countdown -> playing',10,n) is not None and d.status().get('level')==0)
 st=d.status();check('replay swaps initial role',st.get('first')==1,str(st))
 n=len(d.lines);d.send('B',1.4)
 check('single B hold leaves to home',any('why="B hold: leave"' in x for x in d.lines[n:]))
 d.send(':power-status\n',.2);check('home after leave',any('screen=home' in x for x in d.lines[n:]))
 check('practice never duo',not any('record=duo' in x for x in d.lines))
finally:
 d.send(':coop autoplay off\n');d.send(':coop stop\n');d.send(':home\n')
 Path('logs/ux_v2/s3-journey-first/results.json').write_text(json.dumps(res,indent=2)+'\n')
 d.s.close();d.log.close()
