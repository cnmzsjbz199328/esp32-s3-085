from pathlib import Path
import importlib.util,json,time
spec=importlib.util.spec_from_file_location('coop_peer',Path('../esp32-c6/Desk/tools/coop_peer.py').resolve());p=importlib.util.module_from_spec(spec);spec.loader.exec_module(p)
d=p.Dev('/dev/cu.usbmodem21201','logs/ux_v2/s3-desktop-first');d.s.exclusive=True
res=[]
def check(name,ok,detail=''):
 res.append(dict(name=name,ok=bool(ok),detail=str(detail)));print(('PASS' if ok else 'FAIL'),name,detail,flush=True)
 if not ok:raise RuntimeError(name)
def cmd(s,wait=.25):
 n=len(d.lines);d.send(s+'\n',wait);return '\n'.join(d.lines[n:])
try:
 out=cmd(':info');check('new S3 identity', 'config v3/9ed99135' in out and 'psram 8388608 B' in out,out)
 cmd(':home');d.screenshot('home.png')
 check('root is home','screen=home' in cmd(':power-status'))
 check('brightness saved','saved' in cmd(':settings brightness 60'))
 check('range rejection','refused' in cmd(':settings brightness 0'))
 out=cmd(':settings');check('range rejection preserves value','brightness=60' in out,out)
 n=len(d.lines);d.send(':reboot\n',.5)
 check('reboot completes',d.wait_line(r'\[BOOT\] ready',8,n) is not None)
 out=cmd(':settings');check('NVS survives reboot','brightness=60' in out,out)
 d.send('b',.25);d.screenshot('home-settings.png');d.send('a',.25);d.screenshot('settings.png')
 check('settings entry','screen=settings' in cmd(':power-status'))
 d.send('b',.2);d.send('a',.2);d.screenshot('display.png')
 check('display entry','screen=display_settings' in cmd(':power-status'))
 d.send('b',.2);d.send('b',.2);d.send('a',.3)
 out=cmd(':power-status');check('screen off actually sets backlight 0','off=1 backlight=0' in out,out)
 d.send('a',.3);out=cmd(':power-status')
 check('first A only wakes','off=0 backlight=60' in out and 'screen=display_settings' in out,out)
 cmd(':settings brightness 80');cmd(':settings off_s 600');cmd(':home')
 out=cmd(':wifi setup',.5);check('explicit setup AP active','ap=1' in out,out)
 cmd(':coop open',.5);out=cmd(':coop status')
 check('game immediately borrows radio','mode=radio' in out and 'radio_lent=1' in out,out)
 d.screenshot('search.png')
 out=cmd(':wifi');check('AP stopped while radio is lent','ap=0 lent=1' in out,out)
 cmd(':coop stop',.5);out=cmd(':wifi');check('previous AP policy restored','ap=1 lent=0' in out,out)
 cmd(':wifi close');out=cmd(':wifi');check('setup closes without forced AP fallback','ap=0 lent=0 online=0' in out,out)
 cmd(':home');d.screenshot('home-final.png')
 check('no panic',not any('Guru Meditation' in x for x in d.lines))
finally:
 cmd(':coop stop');cmd(':wifi close');cmd(':home');cmd(':settings brightness 80');cmd(':settings off_s 600')
 Path('logs/ux_v2/s3-desktop-first/results.json').write_text(json.dumps(res,indent=2)+'\n')
 d.s.close();d.log.close()
