"""Synthetic adapter contract checks, not product acceptance."""
import unittest
import importlib.util
import tempfile
from pathlib import Path
from maef import candidate_evidence

ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('candidate_adapter',ROOT/'tools/m0/gates.py')
adapter=importlib.util.module_from_spec(spec);spec.loader.exec_module(adapter)

class AdapterContract(unittest.TestCase):
    def test_delegates_without_second_engine(self):
        self.assertIs(adapter.evaluate,candidate_evidence.evaluate)
        self.assertIs(adapter.confined,candidate_evidence.confined)
    def test_bad_and_self_report_inputs_cannot_accept(self):
        with tempfile.TemporaryDirectory() as root:
            for value in [None, [], {'approved':True,'actor':'human'}]:
                answer=adapter.evaluate({'required_gates':['fixture'],'release_gates':[]},value,Path(root),'a'*40)
                self.assertEqual(answer['decision'],'BLOCKED')
                self.assertFalse(answer['formal_acceptance'])
