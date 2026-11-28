"""Check a candidate M0 task's formal evidence; does not change task state."""
import json
import sys
import subprocess
from pathlib import Path
import yaml
from gates import evaluate

root = Path(__file__).resolve().parents[2]
task_id = sys.argv[1]
spec = next(t for t in yaml.safe_load((root/"engineering/remediation/m0_task_acceptance.yaml").read_text())["tasks"] if t["task_id"] == task_id)
commit = subprocess.check_output(["git","rev-parse","HEAD"],cwd=root,text=True).strip()
path = root/"engineering/reports/m0-remediation"/(task_id[8:]+".evidence.json")
evidence = json.loads(path.read_text()) if path.is_file() else {}
policy = {"required_gates":[spec["evidence_id"],"sources","baseline"],"release_gates":[]}
result = evaluate(policy,evidence,root,commit)
entry = evidence.get("gates",{}).get(spec["evidence_id"],{})
covered = {a.get("path") for a in entry.get("artifacts",[])}
if not set(spec["required_artifacts"]) <= covered:
    result["blocked"].append("required_artifact_coverage")
result["decision"] = "BLOCKED" if result["blocked"] else "READY_FOR_INDEPENDENT_REVIEW"
print(json.dumps(result,ensure_ascii=False,indent=2))
raise SystemExit(2 if result["blocked"] else 0)
