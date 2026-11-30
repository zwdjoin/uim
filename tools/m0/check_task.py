"""Read-only candidate task evidence check, never formal acceptance."""
import json
import sys
import subprocess
from pathlib import Path
import yaml
from gates import evaluate, result, load, confined

def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    root = Path(__file__).resolve().parents[2]
    try:
        if len(argv) != 1: raise ValueError('one task ID required')
        records = load(root/'engineering/remediation/m0_task_acceptance.yaml')['tasks']
        matches = [t for t in records if t['task_id'] == argv[0]]
        if len(matches) != 1: raise ValueError('unknown or duplicate task')
        spec = matches[0]
        commit = subprocess.check_output(['git','-c','core.fsmonitor=false','rev-parse','HEAD'],cwd=root,text=True).strip()
        relative = 'engineering/reports/m0-remediation/' + argv[0][8:] + '.evidence.json'
        evidence = load(confined(root, relative))
        answer = evaluate({'required_gates':[spec['evidence_id'],'sources','baseline'],'release_gates':[]},evidence,root,commit)
        entries = evidence.get('gates', {}) if isinstance(evidence,dict) else {}
        entry = entries.get(spec['evidence_id'], {}) if isinstance(entries,dict) else {}
        artifacts = entry.get('artifacts', []) if isinstance(entry,dict) else []
        covered = {a.get('path') for a in artifacts if isinstance(a,dict) and isinstance(a.get('path'),str)} if isinstance(artifacts,list) else set()
        if not set(spec['required_artifacts']) <= covered: answer['blocked'].append('required_artifact_coverage')
        answer['decision'] = 'BLOCKED' if answer['blocked'] else 'READY_FOR_INDEPENDENT_REVIEW'
    except (OSError,ValueError,TypeError,KeyError,yaml.YAMLError,subprocess.SubprocessError):
        answer = result(['task_input_or_evidence_error'])
    print(json.dumps(answer,ensure_ascii=False,indent=2))
    return 2 if answer['blocked'] else 0

if __name__ == '__main__': raise SystemExit(main())
