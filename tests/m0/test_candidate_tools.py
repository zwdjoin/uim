"""Negative candidate integrity fixtures, not project acceptance."""
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[2]
s=importlib.util.spec_from_file_location('candidate_gates',ROOT/'tools/m0/gates.py')
g=importlib.util.module_from_spec(s);s.loader.exec_module(g)

class CandidateBoundary(unittest.TestCase):
    def test_malformed_shapes_fail_closed(self):
        with tempfile.TemporaryDirectory() as p:
            for policy in [None,[],{}, {'required_gates':[],'release_gates':[]}, {'required_gates':['x','x'],'release_gates':[]}, {'required_gates':[{}],'release_gates':[]}]:
                self.assertEqual(g.evaluate(policy,{},p,'a'*40)['decision'],'BLOCKED')
            policy={'required_gates':['x'],'release_gates':[]}
            for evidence in [None,[], {'gates':[]}, {'gates':{'x':{'artifacts':[None,[]]}}}]:
                self.assertEqual(g.evaluate(policy,evidence,p,'a'*40)['decision'],'BLOCKED')
    def test_links_and_special_files_rejected(self):
        with tempfile.TemporaryDirectory() as p:
            root=Path(p);(root/'proof').write_text('proof');(root/'link').symlink_to('proof');(root/'dir').mkdir()
            for name in ['link','dir','../proof','/proof','a/../proof']:
                with self.assertRaises((ValueError,OSError)):g.confined(root,name)
            self.assertEqual(g.confined(root,'proof'),root/'proof')
    def test_duplicate_json_and_yaml_keys_rejected(self):
        with tempfile.TemporaryDirectory() as p:
            path=Path(p)/'proof'
            for text in ['{"status":"PASS","status":"FAIL"}','status: PASS\nstatus: FAIL\n']:
                path.write_text(text)
                with self.assertRaises(ValueError):g.load(path)
    def test_json_format_strict_and_yaml_preserved(self):
        with tempfile.TemporaryDirectory() as td:
            path=Path(td)/'evidence.json'
            for value in ['{status: PASS}', '{"status":"PASS",}', '{"x":NaN}', '{"x":Infinity}', '{"x":-Infinity}', '{"x":1,"x":2}', '{} trailing']:
                with self.subTest(value=value):
                    path.write_text(value)
                    with self.assertRaises(ValueError): g.load(path)
            path.write_text('{"status":"PASS"}')
            self.assertEqual(g.load(path), {'status':'PASS'})
            yaml_path=Path(td)/'policy.yaml'
            yaml_path.write_text('required_gates:\n- sources\nrelease_gates: []\n')
            self.assertEqual(g.load(yaml_path)['required_gates'], ['sources'])
    def test_task_cli_unknown_and_missing_argument(self):
        for args in [[],['UNKNOWN'],['../escape']]:
            r=subprocess.run([__import__('sys').executable,str(ROOT/'tools/m0/check_task.py'),*args],capture_output=True,text=True)
            self.assertEqual(r.returncode,2);self.assertEqual(json.loads(r.stdout)['decision'],'BLOCKED');self.assertNotIn('Traceback',r.stderr)
    def test_gates_cli_missing_input_readonly(self):
        before=subprocess.check_output(['git','status','--porcelain'],cwd=ROOT)
        r=subprocess.run([__import__('sys').executable,str(ROOT/'tools/m0/gates.py'),'--evidence','missing-file'],capture_output=True,text=True)
        self.assertEqual(r.returncode,2);self.assertFalse(json.loads(r.stdout)['formal_acceptance'])
        self.assertEqual(before,subprocess.check_output(['git','status','--porcelain'],cwd=ROOT))
