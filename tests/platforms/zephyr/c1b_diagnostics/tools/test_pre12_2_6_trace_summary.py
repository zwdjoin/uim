import unittest
from pre12_2_6_trace_summary import fields, fragment_verdicts


class TraceSummaryTest(unittest.TestCase):
    def test_absent_and_signed_fields(self):
        self.assertIsNone(fields("other", "C1B_POOL_META"))
        self.assertEqual(fields("C1B_POOL_META count=2 rc=-12\r\n", "C1B_POOL_META"),
                         {"count": 2, "rc": -12})

    def test_fragment_verdicts_ignore_non_fragments(self):
        text = ("C1B_REASS_META cap=512 count=3 lost=0 ok=0 continue=1 drop=2\n"
                "C1B_REASS i=0 dispatch=192 size=4 verdict=2\n"
                "C1B_REASS i=1 dispatch=224 size=4 verdict=0\n"
                "C1B_REASS i=2 dispatch=120 size=4 verdict=1\n")
        self.assertEqual(fragment_verdicts(text), {"dispatch_192_verdict_2": 1,
                                                   "dispatch_224_verdict_0": 1})
