import unittest
from pre12_2_5_perf import delta, distribution, jain, summarize


class PerformanceTests(unittest.TestCase):
    def test_wrap_and_percentile(self):
        self.assertEqual(delta(0xfffffffe, 2), 4)
        self.assertEqual(distribution([4, 1, 2, 3])["p95"], 4)
        self.assertEqual(jain([3, 3]), 1)
        self.assertIsNone(jain([0, 0]))

    def test_echo_and_loss(self):
        text = """C1B_NODE role=A
C1B_PERF_META cap=96 count=3 lost=0 hz=1000 begin=0 end=100 stats_rc=0,0 active_before=0 active_after=20 idle_before=0 idle_after=80
C1B_PERF_EVENT i=0 kind=send seq=1 start=10 end=12 rc=0
C1B_PERF_EVENT i=1 kind=receive seq=1 start=40 end=40 rc=0
C1B_PERF_EVENT i=2 kind=receive seq=2 start=70 end=70 rc=0
C1B_WIRELESS_RESULT done=1 failed=0 status=0 received=20
"""
        self.assertEqual(summarize(text, True, 56)["echo_round_trip_ms"]["mean"], 30)
        self.assertEqual(summarize(text, False, 56)["echo_round_trip_ms"]["mean"], 60)
        self.assertFalse(summarize(text.replace("lost=0", "lost=1"), True, 56)["complete"])


if __name__ == "__main__":
    unittest.main()
