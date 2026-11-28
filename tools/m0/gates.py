"""Offline candidate evidence checks. Never grants execution or acceptance."""
import hashlib
import json
import re
from pathlib import Path
import yaml

VALID_COMMIT = re.compile(r"^[0-9a-f]{40}$")

def evaluate(policy, evidence, root, commit):
    root = Path(root).resolve()
    blocked = []
    if not VALID_COMMIT.fullmatch(commit or "") or evidence.get("candidate_commit") != commit:
        blocked.append("candidate_commit")
    required = [("gates", name) for name in policy["required_gates"]]
    required += [("release_gates", name) for name in policy["release_gates"]]
    for group, name in required:
        entry = evidence.get(group, {}).get(name, {})
        if not isinstance(entry, dict):
            blocked.append(group + ":" + name)
            continue
        artifacts = entry.get("artifacts", [])
        ok = (entry.get("status") == "PASS"
              and entry.get("commit") == commit
              and bool(evidence.get("implementer"))
              and bool(entry.get("reviewer"))
              and entry.get("reviewer") != evidence.get("implementer")
              and isinstance(entry.get("artifacts"), list)
              and bool(entry["artifacts"]))
        for artifact in artifacts if isinstance(artifacts, list) else []:
            try:
                path = (root / artifact["path"]).resolve()
                ok = ok and path.is_relative_to(root) and path.is_file()
                ok = ok and hashlib.sha256(path.read_bytes()).hexdigest() == artifact["sha256"]
            except (KeyError, OSError, TypeError):
                ok = False
        if not ok:
            blocked.append(group + ":" + name)
    return {"decision": "BLOCKED" if blocked else "READY_FOR_INDEPENDENT_REVIEW",
            "blocked": blocked, "formal_acceptance": False,
            "limitation": "Artifact integrity and reviewer metadata only; no authentication or formal acceptance authority."}

def main():
    import argparse
    import subprocess
    p = argparse.ArgumentParser()
    p.add_argument("--policy", default="engineering/remediation/gate_policy.yaml")
    p.add_argument("--evidence", default="engineering/remediation/gate_evidence.yaml")
    args = p.parse_args()
    root = Path(__file__).resolve().parents[2]
    commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, text=True).strip()
    result = evaluate(yaml.safe_load((root/args.policy).read_text()),
                      yaml.safe_load((root/args.evidence).read_text()), root, commit)
    print(json.dumps(result, ensure_ascii=False, indent=2))
    return 2 if result["blocked"] else 0

if __name__ == "__main__":
    raise SystemExit(main())
