# Independent reference calculations; NOT product implementation tests.
import json
from pathlib import Path
r=Path(__file__).resolve().parents[2]/'test_vectors'
v=json.loads((r/'pcg32.json').read_text());mask=(1<<64)-1;state=0;inc=(v['initseq']<<1)|1
def next32():
    global state
    old=state;state=(old*6364136223846793005+inc)&mask
    x=(((old>>18)^old)>>27)&0xffffffff;rot=old>>59
    return ((x>>rot)|(x<<((-rot)&31)))&0xffffffff
next32();state=(state+v['initstate'])&mask;next32()
assert [f'{next32():08x}' for _ in v['expected']]==v['expected']
e=json.loads((r/'energy.json').read_text());assert sum(p*t for p,t in zip(e['power_uw'],e['duration_ns']))==e['expected_uj']*10**9
print('PASS 2 reference vector calculations (not product tests)')
