"""Offline candidate integrity checks; no authenticated approval or acceptance."""
import hashlib
import json
import re
import stat
from pathlib import Path
import yaml

VALID_COMMIT = re.compile(r'[0-9a-f]{40}')

def result(blocked):
    return {'decision': 'BLOCKED' if blocked else 'READY_FOR_INDEPENDENT_REVIEW',
            'blocked': blocked, 'formal_acceptance': False,
            'limitation': 'Artifact integrity and reviewer metadata only; no authentication or formal acceptance authority.'}

def text(v):
    return isinstance(v, str) and bool(v.strip())

def confined(root, relative):
    if not text(relative) or '\\' in relative or Path(relative).is_absolute() or any(p in ('', '.', '..') for p in relative.split('/')):
        raise ValueError('unsafe path')
    p = root
    for part in relative.split('/'):
        p = p / part
        if p.is_symlink(): raise ValueError('linked path')
    if not stat.S_ISREG(p.stat().st_mode): raise ValueError('not regular')
    return p

def evaluate(policy, evidence, root, commit):
    try:
        root = Path(root).resolve(strict=True)
        if not isinstance(policy, dict) or not isinstance(evidence, dict): return result(['input_structure'])
        required = []
        for group, key in [('gates', 'required_gates'), ('release_gates', 'release_gates')]:
            names = policy.get(key)
            if not isinstance(names, list) or (key == 'required_gates' and not names) or not all(text(n) for n in names) or len(names) != len(set(names)):
                return result(['policy_structure'])
            required.extend((group, n) for n in names)
        blocked = []
        if not isinstance(commit, str) or not VALID_COMMIT.fullmatch(commit) or evidence.get('candidate_commit') != commit:
            blocked.append('candidate_commit')
        for group, name in required:
            entries = evidence.get(group, {})
            entry = entries.get(name, {}) if isinstance(entries, dict) else {}
            ok = isinstance(entry, dict)
            if ok:
                artifacts = entry.get('artifacts')
                ok = (entry.get('status') == 'PASS' and entry.get('commit') == commit
                      and text(evidence.get('implementer')) and text(entry.get('reviewer'))
                      and entry['reviewer'] != evidence['implementer']
                      and isinstance(artifacts, list) and bool(artifacts))
                seen = set()
                for artifact in artifacts if isinstance(artifacts, list) else []:
                    try:
                        if not isinstance(artifact, dict): raise ValueError('artifact')
                        rel = artifact.get('path'); path = confined(root, rel)
                        if rel in seen: raise ValueError('duplicate artifact')
                        seen.add(rel)
                        ok = ok and hashlib.sha256(path.read_bytes()).hexdigest() == artifact.get('sha256')
                    except (OSError, ValueError, TypeError): ok = False
            if not ok: blocked.append(group + ':' + name)
        return result(blocked)
    except (OSError, TypeError, ValueError, RuntimeError):
        return result(['input_structure'])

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
