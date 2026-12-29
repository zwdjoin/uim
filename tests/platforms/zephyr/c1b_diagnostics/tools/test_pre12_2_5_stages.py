"""Synthetic parser tests, not radio evidence."""
import tempfile
import unittest
from pathlib import Path

from pre12_2_5_stages import summarize as stages
from pre12_2_5_multinode import summarize as multi


class StageTests(unittest.TestCase):
    def test_spans_and_loss(self):
        text = """C1B_STAGE_META cap=4 count=2 lost=0 hz=1000 timer_announcements=3
C1B_STAGE i=0 cycle=4294967290 kind=1 id=1 value=0
C1B_STAGE i=1 cycle=4 kind=2 id=1 value=-16
"""
        r = stages(text)
        self.assertTrue(r["complete"])
        self.assertEqual(r["stage_ms"]["channel_access"]["mean"], 10)
        self.assertEqual(r["timer_announcements"], 3)
        self.assertFalse(stages(text.replace("lost=0", "lost=1"))["complete"])

    def test_incomplete_input(self):
        self.assertFalse(stages("no metadata")["complete"])

    def test_passive_receiver(self):
        with tempfile.TemporaryDirectory() as tmp:
            f = Path(tmp) / "uart"
            f.write_text("C1B_MULTI_META role=2 nodes=2 bytes=56 period=20 hz=1000 "
                         "begin=0 end=100 bitmap=1\nC1B_MULTI_RECV seq=0 cycle=10\n")
            result = multi(f, one_way=True)
            self.assertTrue(result["complete_trace"])
            self.assertEqual(result["received"], [0])


if __name__ == "__main__":
    unittest.main()
