import os,sys,json,subprocess
from pathlib import Path
L=Path(os.environ["UIM_LAB"]).resolve()
U=L.parents[2]
O=U/'pre12-2-1-investigation/build/pre12-2-1'
F=U/'pre12-2-validation/build/pre12-2-validation/final-hal-v2'
phase=sys.argv[1]
out=L/('accept-'+phase+os.environ.get('UIM_RUN_SUFFIX',''));out.mkdir(exist_ok=False)
sizes=[0,456,1024,0,456,1024,0,456,1024,0]
skews=[0,63,125,1000,5000,10000,25000,50000,100000,250000]
for i,size in enumerate(sizes):
 robot=O/'control.robot'
 if phase=='skew':
  s=robot.read_text();needle='    Execute Command    mach create "b"'
  s=s.replace(needle,f'    Execute Command    emulation RunFor "{skews[i]/1e9:.9f}"\n'+needle)
  robot=out/f'skew-{i:02}.robot';robot.write_text(s)
 if phase=='continuous':
  size=0; a=F.parent/'continuous-A/zephyr/zephyr.elf';b=F.parent/'continuous-B/zephyr/zephyr.elf'
 else:
  a=F/f'fw-{size}-A-OFF/zephyr/zephyr.elf';b=F/f'fw-{size}-B-OFF/zephyr/zephyr.elf'
 dest=out/f'run-{i:02}'
 cmd=[sys.executable,str(O/'run-long.py'),'--runtime',str(L/os.environ.get('UIM_RUNTIME','renode-sync')),'--config',str(O/'config.ini'),'--robot',str(robot),'--elf-a',str(a),'--elf-b',str(b),'--output',str(dest)]
 with (out/f'run-{i:02}.log').open('wb') as log:
  p=subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT)
 d=json.loads((dest/'results.json').read_text()) if (dest/'results.json').exists() else {}
 ok=p.returncode==0 and bool(d.get('runs')) and d['runs'][0].get('delivered')
 if phase=='continuous' and ok:
  import gzip
  for role in ('A','B'):
   text=(dest/'run-01'/f'{role}.uart.log').read_text(errors='replace')
   ok=ok and 'C1B_EXCHANGES count=20 expected=20' in text
 print(phase,i,size,'PASS' if ok else 'FAIL',flush=True)
 if not ok: sys.exit(2)
