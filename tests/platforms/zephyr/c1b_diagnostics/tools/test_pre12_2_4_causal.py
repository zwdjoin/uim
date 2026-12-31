import unittest
from pre12_2_4_causal_analyze import correlate, parse
from pre12_2_4_trace_stats import indices_complete


class CausalTests(unittest.TestCase):
    def test_repeated_frame_is_ambiguous(self):
        def event(kind, attempt):
            return dict(kind=kind, attempt=attempt, length=10, digest=123, data="01002a")
        groups = correlate([event(25, 1), event(25, 2)], [event(22, 0)])
        self.assertEqual(groups[0]["attempts"], [1, 2])
        self.assertFalse(groups[0]["unique_attempt"])

    def test_missing_end_is_incomplete(self):
        self.assertFalse(parse("C1B_RADIO_BEGIN capacity=1024 count=0 dropped=0")[2])

    def test_missing_or_duplicate_index(self):
        self.assertFalse(indices_complete("C1B_MAC i=0\nC1B_MAC i=0\n", "C1B_MAC", 2))
        self.assertFalse(indices_complete("C1B_MAC i=1\n", "C1B_MAC", 2))
        self.assertTrue(indices_complete("C1B_MAC i=0\nC1B_MAC i=1\n", "C1B_MAC", 2))

    def test_empty_complete_trace(self):
        self.assertTrue(parse("C1B_RADIO_END count=0 dropped=0")[2])


if __name__ == "__main__":
    unittest.main()
