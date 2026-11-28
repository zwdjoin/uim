"""Synthetic unit fixtures test candidate tools, never count as project acceptance."""
import copy
import hashlib
import importlib.util
import json
import random
import tempfile
import unittest
from pathlib import Path
import jsonschema
import yaml

ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location("gates",ROOT/"tools/m0/gates.py")
gates=importlib.util.module_from_spec(spec);spec.loader.exec_module(gates)

class TimeBounds(unittest.TestCase):
    def test_boundaries_and_format(self):
        schema=json.loads((ROOT/"engineering/candidates/time.uint64.schema.json").read_text())
        validator=jsonschema.Draft202012Validator(schema)
        sample=dict(clock_id="fixture",clock_domain="simulation",epoch_id="fixture",time_ns="0",uncertainty_ns="0")
        for field in ("time_ns","uncertainty_ns"):
            for value in ["0","1",str(2**64-1)]:
                with self.subTest(field=field,value=value):
                    self.assertFalse(list(validator.iter_errors(dict(sample,**{field:value}))))
            for value in ["-1","01","",str(2**64),"99999999999999999999","1.0",1,None,"1\n"]:
                with self.subTest(field=field,value=value):
                    self.assertTrue(list(validator.iter_errors(dict(sample,**{field:value}))))
        rng=random.Random(401)
        for value in [10**i+x for i in range(21) for x in [-1,0,1]]+[rng.randrange(10**21) for _ in range(500)]:
            doc=dict(sample,time_ns=str(value))
            self.assertEqual(not list(validator.iter_errors(doc)),0<=value<=2**64-1)

class GateChecks(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.root=Path(self.tmp.name);(self.root/"proof").write_text("SYNTHETIC UNIT FIXTURE")
        self.commit="a"*40
        self.policy={"required_gates":["sources","baseline"],"release_gates":["G0"]}
        entry={"status":"PASS","commit":self.commit,"reviewer":"fixture-reviewer","artifacts":[{"path":"proof","sha256":hashlib.sha256((self.root/"proof").read_bytes()).hexdigest()}]}
        self.evidence={"candidate_commit":self.commit,"implementer":"fixture-author","gates":{"sources":copy.deepcopy(entry),"baseline":copy.deepcopy(entry)},"release_gates":{"G0":copy.deepcopy(entry)}}
    def evaluate(self):
        return gates.evaluate(self.policy,self.evidence,self.root,self.commit)
    def test_complete_synthetic_evidence_is_not_accepted(self):
        self.assertEqual(self.evaluate()["decision"],"READY_FOR_INDEPENDENT_REVIEW")
        self.assertFalse(self.evaluate()["formal_acceptance"])
    def test_missing_each_mandatory_gate(self):
        for group in ("gates","release_gates"):
            for name in list(self.evidence[group]):
                removed=self.evidence[group].pop(name)
                self.assertEqual(self.evaluate()["decision"],"BLOCKED")
                self.evidence[group][name]=removed
    def test_bad_status_and_commit(self):
        for value in ["SKIPPED","BLOCKED","TIMEOUT","ERROR","NOT_RUN",None]:
            self.evidence["gates"]["sources"]["status"]=value
            self.assertEqual(self.evaluate()["decision"],"BLOCKED")
        self.setUp()
        self.evidence["gates"]["sources"]["commit"]="b"*40
        self.assertEqual(self.evaluate()["decision"],"BLOCKED")
    def test_same_author_or_no_artifact(self):
        entry=self.evidence["gates"]["sources"]
        entry["reviewer"]="fixture-author"
        self.assertEqual(self.evaluate()["decision"],"BLOCKED")
        entry["reviewer"]="fixture-reviewer";entry["artifacts"]=[]
        self.assertEqual(self.evaluate()["decision"],"BLOCKED")
    def test_tamper_and_path_escape(self):
        entry=self.evidence["gates"]["sources"]
        entry["artifacts"][0]["sha256"]="0"*64
        self.assertEqual(self.evaluate()["decision"],"BLOCKED")
        entry["artifacts"][0]["path"]="../proof"
        self.assertEqual(self.evaluate()["decision"],"BLOCKED")
    def test_real_repo_evidence_remains_blocked(self):
        policy=yaml.safe_load((ROOT/"engineering/remediation/gate_policy.yaml").read_text())
        evidence=yaml.safe_load((ROOT/"engineering/remediation/gate_evidence.yaml").read_text())
        self.assertEqual(gates.evaluate(policy,evidence,ROOT,self.commit)["decision"],"BLOCKED")

class TaskDefinitions(unittest.TestCase):
    def test_existing_24_ids_and_effective_permissions_preserved(self):
        records=yaml.safe_load((ROOT/"engineering/remediation/m0_task_acceptance.yaml").read_text())["tasks"]
        paths=list((ROOT/"engineering/tasks/M0").glob("*.yaml"))
        self.assertEqual(len(records),24);self.assertEqual(len(paths),24)
        byid={t["task_id"]:t for t in records}
        for p in paths:
            t=yaml.safe_load(p.read_text());s=byid[t["id"]]
            self.assertEqual(s["effective_allowed_write_paths"],t["allowed_write_paths"])
            self.assertEqual(s["prerequisites"],t["dependencies"])
            self.assertTrue(s["required_artifacts"]);self.assertTrue(s["acceptance_requirements"])
            self.assertFalse(any("待细化" in v for v in t["deliverables"]))

if __name__=="__main__":
    unittest.main()
