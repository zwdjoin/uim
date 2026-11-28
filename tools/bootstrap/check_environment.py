import shutil, subprocess, json
result={}
for name,args in [('git',['--version']),('cmake',['--version']),('codex',['--version']),('maef',['--version'])]:
    path=shutil.which(name)
    if not path: result[name]={'status':'NOT_FOUND'};continue
    try:
        p=subprocess.run([path,*args],capture_output=True,text=True,timeout=15)
        result[name]={'status':'PRESENT' if p.returncode==0 else 'ERROR','returncode':p.returncode,'output':p.stdout[:1000]}
    except subprocess.TimeoutExpired: result[name]={'status':'TIMEOUT'}
print(json.dumps(result,ensure_ascii=False,indent=2))
