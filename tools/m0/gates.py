"""Offline candidate integrity checks; no authenticated approval or acceptance."""
import json
from pathlib import Path
import yaml

# Policy, loading and CLI stay project-owned; generic integrity is maintained by MAEF.
try:
    from maef.candidate_evidence import evaluate, result, confined, text
except ImportError:
    def result(blocked):
        return {'decision':'BLOCKED','blocked':blocked,'formal_acceptance':False,
                'limitation':'MAEF candidate evidence capability unavailable; install the pinned reviewed MAEF build.'}
    def unavailable(*args, **kwargs):
        raise ValueError('MAEF candidate evidence capability unavailable')
    def evaluate(*args, **kwargs):
        return result(['maef_capability_unavailable'])
    confined = unavailable

class UniqueLoader(yaml.SafeLoader):
    pass

def unique_mapping(loader, node):
    pairs = loader.construct_pairs(node, deep=True)
    obj = {}
    for key, value in pairs:
        if key in obj: raise ValueError('duplicate key')
        obj[key] = value
    return obj
UniqueLoader.add_constructor(yaml.resolver.BaseResolver.DEFAULT_MAPPING_TAG, unique_mapping)

def unique_json(pairs):
    obj = {}
    for key, value in pairs:
        if key in obj: raise ValueError('duplicate key')
        obj[key] = value
    return obj

def invalid_constant(value):
    raise ValueError('non-JSON constant: ' + value)

def load(path):
    path = Path(path)
    content = path.read_text(encoding='utf-8')
    if path.suffix.lower() == '.json':
        return json.loads(content, object_pairs_hook=unique_json, parse_constant=invalid_constant)
    return yaml.load(content, Loader=UniqueLoader)

def main():
    import argparse
    import subprocess
    class Parser(argparse.ArgumentParser):
        def error(self, message):
            raise ValueError(message)
    p = Parser()
    p.add_argument('--policy', default='engineering/remediation/gate_policy.yaml')
    p.add_argument('--evidence', default='engineering/remediation/gate_evidence.yaml')
    root = Path(__file__).resolve().parents[2]
    try:
        args = p.parse_args()
        commit = subprocess.check_output(['git', '-c', 'core.fsmonitor=false', 'rev-parse', 'HEAD'], cwd=root, text=True).strip()
        answer = evaluate(load(confined(root,args.policy)), load(confined(root,args.evidence)), root, commit)
    except (OSError, ValueError, TypeError, yaml.YAMLError, subprocess.SubprocessError):
        answer = result(['input_read_error'])
    print(json.dumps(answer, ensure_ascii=False, indent=2))
    return 2 if answer['blocked'] else 0

if __name__ == '__main__':
    raise SystemExit(main())
