from pathlib import Path
import os,subprocess,json,sys
l=Path(os.environ["UIM_LAB"]).resolve()
u=l.parents[2]
o=u/'pre12-2-1-investigation/build/pre12-2-1'
f=u/'pre12-2-validation/build/pre12-2-validation/final-hal-v2'
size=int(sys.argv[1]) if len(sys.argv)>1 else 0
for i in range(1,9):
 label=f'trace-success-{size}-{i:02}'
 dest=l/label
 if dest.exists():continue
 env=os.environ.copy();env['UIM_TRACE_MODE']='FILTERED';env['UIM_WINDOW_TRACE']=str(l/(label+'.csv'))
 cmd=[sys.executable,str(o/'run-long.py'),'--runtime',str(l/'renode-final-trace'),'--config',str(o/'config.ini'),'--robot',str(o/'control.robot'),'--elf-a',str(f/f'fw-{size}-A-OFF/zephyr/zephyr.elf'),'--elf-b',str(f/f'fw-{size}-B-OFF/zephyr/zephyr.elf'),'--output',str(dest)]
 with (l/(label+'.runner.log')).open('wb') as log:p=subprocess.run(cmd,env=env,stdout=log,stderr=subprocess.STDOUT)
 d=json.loads((dest/'results.json').read_text());ok=d['runs'][0]['delivered']
 print(label,ok,flush=True)
 if not ok:break
