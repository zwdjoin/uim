import argparse, json, hashlib, graphlib
from pathlib import Path
import yaml, jsonschema
R=Path(__file__).resolve().parents[2]
def load(p): return yaml.safe_load(p.read_text(encoding='utf-8'))
def schema(n): return json.loads((R/'schemas'/f'{n}.schema.json').read_text())
def check(ok,msg):
    if not ok: raise ValueError(msg)
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--strict',action='store_true');args=ap.parse_args()
    for p in (R/'schemas').glob('*.json'): jsonschema.Draft202012Validator.check_schema(json.loads(p.read_text()))
    tasks=[load(p) for p in sorted((R/'engineering/tasks').rglob('*.yaml'))]
    for t in tasks: jsonschema.validate(t,schema('task'))
    ids={t['id'] for t in tasks};check(len(ids)==len(tasks),'duplicate task ID')
    graph={t['id']:set(t['dependencies']) for t in tasks}
    check(all(d in ids for ds in graph.values() for d in ds),'dangling dependency')
    list(graphlib.TopologicalSorter(graph).static_order())
    dag=json.loads((R/'engineering/task_dag.json').read_text());check(set(dag['nodes'])==ids,'DAG nodes mismatch');check({(x['from'],x['to']) for x in dag['edges']}=={(d,t) for t,ds in graph.items() for d in ds},'DAG edges mismatch')
    req=load(R/'registry/requirements.yaml')['requirements'];tc=load(R/'registry/test_cases.yaml')['test_cases'];bytask={t['id']:t for t in tasks};bytest={t['id']:t for t in tc};check(len(bytest)==len(tc),'duplicate tests');check(len({r['id'] for r in req})==len(req),'duplicate requirements')
    for r in req:
        for t in r['task_refs']: check(r['id'] in bytask[t]['requirement_refs'],'reverse task link missing')
        for t in r['test_refs']: check(r['id'] in bytest[t]['requirement_refs'],'reverse test link missing')
    for p in (R/'scenarios').rglob('*.yaml'): jsonschema.validate(load(p),schema('scenario'))
    for p in R.rglob('*.yaml'): load(p)
    docs=load(R/'engineering/source_manifest.yaml')['documents'];missing=[]
    for d in docs:
        p=R/d['path'];check(p.is_file(),'missing source placeholder')
        if d['status']!='FULL_ORIGINAL' or not d['approved'] or not d['sha256'] or hashlib.sha256(p.read_bytes()).hexdigest()!=d['sha256'] or 'MISSING_FULL_ORIGINAL' in p.read_text(): missing.append(d['id'])
    print(f'PASS structural checks: {len(tasks)} tasks, {sum(map(len,graph.values()))} edges, {len(req)} candidate requirements, {len(tc)} candidate test records')
    print(f'BLOCKED source freeze: {len(missing)}/{len(docs)} originals missing or unapproved')
    print('BLOCKED product acceptance: candidate tests not implemented, MAEF/Codex not verified')
    if args.strict: return 2  # strict remains blocked until M0 implements full acceptance policy
    return 0
if __name__=='__main__': raise SystemExit(main())
