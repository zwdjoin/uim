"""Independent contract expectations; never derive golden bytes from CLI output."""
import copy,json,pathlib,subprocess,sys,tempfile
exe,mode=sys.argv[1:3]
fixtures=pathlib.Path(__file__).resolve().parents[1]/'fixtures'/'cli'
base=json.loads((fixtures/'basic.json').read_text())
manifest=b'{"kind":"manifest","device_id":"1","revision":"1","capability_count":1,"capabilities":[{"capability_id":"11","type":1}]}\n'
def invoke(data,args=None):
    with tempfile.TemporaryDirectory(prefix='s1-cli-case-') as d:
        p=pathlib.Path(d)/'scenario.json';p.write_bytes(data if isinstance(data,bytes) else json.dumps(data).encode())
        return subprocess.run([exe]+(['--scenario',str(p)] if args is None else args),capture_output=True,timeout=10)
def good(data,expected):
    p=invoke(data);assert (p.returncode,p.stdout,p.stderr)==(0,expected,b''),(p.returncode,p.stdout,p.stderr)
def sample(t,v):
    return ('{"kind":"sample","device_id":"1","capability_id":"11","time_ns":"%s","temperature_mdegc":%s}\n'%(t,v)).encode()
if mode=='golden':
    for _ in range(3):good((fixtures/'basic.json').read_bytes(),(fixtures/'basic.jsonl').read_bytes())
elif mode=='edges':
    s=copy.deepcopy(base);s['samples_ns']=[];good(s,manifest)
    s['temperature_points']=[{'time_ns':'0','temperature_mdegc':-2147483648},{'time_ns':'18446744073709551615','temperature_mdegc':2147483647}]
    s['samples_ns']=['0','0','18446744073709551615'];good(s,manifest+sample('0',-2147483648)*2+sample('18446744073709551615',2147483647))
    s=copy.deepcopy(base);s['samples_ns']=['0']*1024;good(s,manifest+sample('0',25000)*1024)
    s=copy.deepcopy(base);s['temperature_points']=[{'time_ns':str(i),'temperature_mdegc':-5000} for i in range(1024)];s['samples_ns']=['1023'];good(s,manifest+sample('1023',-5000))
elif mode=='invalid':
    cases=[]
    def changed(key,value):
        s=copy.deepcopy(base);s[key]=value;cases.append(s)
    for key in base:
        s=copy.deepcopy(base);del s[key];cases.append(s)
        changed(key,None)
    for v in [True,1.0,2,'1',[],{}]:changed('scenario_version',v)
    for v in ['0','01','+1','-1',' 1','1 ','١','18446744073709551616',1,True]:changed('device_id',v)
    for v in [[],[{'capability_id':'12','type':1}],[{'capability_id':'11','type':True}],[{'capability_id':'11','type':1.0}],[{'capability_id':'11','type':1,'extra':0}],base['capabilities']*2]:changed('capabilities',v)
    for v in [[],[{'time_ns':'1','temperature_mdegc':0}],[{'time_ns':'0','temperature_mdegc':2147483648}],[{'time_ns':'0','temperature_mdegc':-2147483649}],[{'time_ns':'0','temperature_mdegc':True}],[{'time_ns':'0','temperature_mdegc':1.0}],[{'time_ns':'0','temperature_mdegc':0,'extra':1}],base['temperature_points']*513]:changed('temperature_points',v)
    for v in [['1','0'],['-1'],['01'],['18446744073709551616'],[0],[True],['0']*1025]:changed('samples_ns',v)
    # Every container and nested object boundary is independently malformed.
    for key in ['capabilities','temperature_points','samples_ns']:
        for value in [{},'array',0,False]:changed(key,value)
    for key in ['capabilities','temperature_points']:
        for value in [None,[],1,'object',True]:changed(key,[value])
        for missing in base[key][0]:
            item=copy.deepcopy(base[key][0]);del item[missing];changed(key,[item])
    for value in ['', '00','+0','-0',' 0','0 ','٠','18446744073709551616',0,True,None,{},[]]:
        item=copy.deepcopy(base['temperature_points'][0]);item['time_ns']=value;changed('temperature_points',[item])
        changed('samples_ns',[value])
    for value in ['', '011','+11','-11',' 11','11 ','١١','18446744073709551616',11,True,None,{},[]]:
        changed('capabilities',[{'capability_id':value,'type':1}])
    for value in [-1,0,2,4294967296,None,'1',{},[]]:changed('capabilities',[{'capability_id':'11','type':value}])
    for value in [None,'0',{},[]]:changed('temperature_points',[{'time_ns':'0','temperature_mdegc':value}])
    for times in [('0','0'),('0','2','1')]:
        changed('temperature_points',[{'time_ns':t,'temperature_mdegc':0} for t in times])
    s=copy.deepcopy(base);s['extra']=1;cases.append(s)
    raw=(fixtures/'basic.json').read_bytes()
    cases += [b'',b'[]',b'null',b'\xef\xbb\xbf'+raw,raw+b'{}',raw+b' true',b'\xff',raw.replace(b'"device_id":"1"',b'"device_id":"1","device_id":"2"'),raw.replace(b'"device_id":"1"',b'"device_id":"1","device_\\u0069d":"2"'),raw.replace(b'"type":1',b'"type":1,"type":1'),raw.replace(b'"time_ns":"0"',b'"time_ns":"0","time_ns":"0"'),raw.replace(b'"scenario_version":1',b'"scenario_version":1e0'),b'['*9+b'0'+b']'*9,b' '*1048577,raw[:-2]+b',}',raw.replace(b'"device_id":"1"',b'"device_id":"\xff"')]
    for n,c in enumerate(cases):
        p=invoke(c);assert p.returncode==3 and not p.stdout and p.stderr,(n,c,p.returncode,p.stdout,p.stderr)
    for args in [[],['--bad'],['--scenario'],['--scenario','/nonexistent/s1.json'],['--scenario','x','--scenario','y']]:
        p=invoke(base,args);assert p.returncode==3 and not p.stdout and p.stderr,(args,p)
    print('invalid cases:',len(cases)+5)
else:raise AssertionError(mode)
