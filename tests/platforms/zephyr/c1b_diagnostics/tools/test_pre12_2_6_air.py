import unittest
from pre12_2_6_air import tx_trace, parse_air


class AirTraceTest(unittest.TestCase):
    def test_tx_completeness(self):
        text = ("C1B_TX_FRAME_META cap=2 count=1 lost=1\n"
                "C1B_TX_FRAME i=0 src=1 dst=2 dsn=9 len=118 dispatch=224 size=200 "
                "tag=4 offset=14 start=1 end=2 rc=-12\n")
        valid, groups = tx_trace(text)
        self.assertFalse(valid)
        self.assertEqual(groups[(1, 2, 200, 4)][0]["offset_bytes"], 112)

    def test_no_air(self):
        self.assertEqual(dict(parse_air("unrelated")), {})


if __name__ == "__main__":
    unittest.main()
