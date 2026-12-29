import unittest
from pre12_2_6_reassembly import summarize


class ReassemblyTraceTest(unittest.TestCase):
    def test_fragments_and_overflow(self):
        text = ("C1B_REASS_META cap=2 count=2 lost=1 ok=0 continue=1 drop=2\n"
                "C1B_REASS i=0 dispatch=192 size=200 tag=3 offset=0 hdr=5 verdict=0\n"
                "C1B_REASS i=1 dispatch=224 size=200 tag=3 offset=10 hdr=5 verdict=1\n")
        result = summarize(text)
        self.assertFalse(result["complete_trace"])
        self.assertTrue(result["fragment_groups"][0]["completed"])

    def test_missing_trace(self):
        self.assertIsNone(summarize(""))


if __name__ == "__main__":
    unittest.main()
