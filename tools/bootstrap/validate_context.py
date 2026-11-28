import csv, hashlib, yaml
from pathlib import Path
r=Path(__file__).resolve().parents[2]
def load(p):return yaml.safe_load((r/p).read_text())
a=load('engineering/context_sources.yaml')['records'];b=load('engineering/source_manifest.yaml')['documents']
assert len(a)==15 and {x['id'] for x in a}=={x['id'] for x in b}
for x in a:
 for y in x['assets']:
  assert hashlib.sha256((r/y['path']).read_bytes()).hexdigest()==y['sha256']
assert not any(x['complete'] or x['approved'] for x in a)
with (r/'engineering/traceability/source_traceability.csv').open() as f: rows=list(csv.DictReader(f))
req={x['id'] for x in load('registry/requirements.yaml')['requirements']}
assert {x['requirement_id'] for x in rows}==req
assert all(set(x['candidate_source_documents'].split(';')) <= {y['id'] for y in a} for x in rows)
assert all(x['original_clause']=='UNVERIFIED' for x in rows)
print(f'PASS context source index: {len(a)} records, {sum(len(x["assets"]) for x in a)} excerpt assets; {len(rows)} candidate trace rows')
print('BLOCKED: originals not complete; no source approval or product acceptance')
