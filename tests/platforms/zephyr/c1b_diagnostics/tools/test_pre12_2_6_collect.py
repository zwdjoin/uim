import unittest
from pre12_2_6_collect import mac_summary


class MacSummaryTest(unittest.TestCase):
    def test_absent_counts_are_unknown(self):
        self.assertIsNone(mac_summary("no measurements"))

    def test_histogram_is_reported_as_ranges(self):
        result = mac_summary(
            "C1B_MAC_COUNTS requests=4 rejected=1 busy=1\n"
            "C1B_MAC_UNTRACKED count=0 unpaired=2\n"
            "C1B_MAC_HIST kind=4 bin=2 count=3\n"
            "C1B_MAC_HIST kind=4 bin=5 count=1\n"
        )
        self.assertEqual(result["counts"]["rejected"], 1)
        self.assertEqual(result["tracking"]["unpaired"], 2)
        self.assertEqual(result["histograms"]["4"]["p50_us_range"], [4, 7])
        self.assertEqual(result["histograms"]["4"]["p95_us_range"], [32, 63])


if __name__ == "__main__":
    unittest.main()
