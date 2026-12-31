import unittest
from pre12_2_6_multi_summary import timings


class MultiSummaryTest(unittest.TestCase):
    def test_recovery_pause_excluded(self):
        text = ("C1B_MULTI_META role=1 nodes=2 bytes=56 period=100 hz=1000 begin=10 end=5000 bitmap=0\n"
                "C1B_MULTI_SEND seq=15 scheduled_ms=1500 start=2515 end=2520 rc=56\n")
        waits, calls = timings(text, 1000)
        self.assertEqual(waits, [5])
        self.assertEqual(calls, [5])

    def test_missing_meta(self):
        self.assertEqual(timings("", 0), ([], []))


if __name__ == "__main__":
    unittest.main()
