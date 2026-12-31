import unittest

from pre12_2_6_frame_correlation import correlate


def trace(events):
    lines = ["C1B_REQUEST_TRACE cap=1024 count=%d lost=0 hz=32768" % len(events)]
    lines.extend("C1B_REQUEST_EVENT i=%d kind=%d id=%d cycle=%d value=%d" % (i, k, n, i, v)
                 for i, (k, n, v) in enumerate(events))
    return "\n".join(lines)


class CorrelationTest(unittest.TestCase):
    def test_attempts_and_peer_observations(self):
        sender = trace([(10, 1, 0), (11, 1, -1), (9, 1, 5),
                        (11, 2, -1), (3, 2, 3), (11, 3, -1), (9, 3, 0)])
        receiver = trace([(12, 0, -1)])
        result = correlate(sender, receiver)
        self.assertTrue(result["sender_trace_complete"])
        group = result["groups"][0]
        self.assertEqual(group["hash"], 0xffffffff)
        self.assertEqual([a["result"] for a in group["attempts"]], ["5", "rejected", "0"])
        self.assertEqual(group["peer_hash_observations"], 1)

    def test_repeated_hash_is_ambiguous(self):
        sender = trace([(11, 1, 3), (11, 2, 4), (11, 3, 3)])
        result = correlate(sender, trace([(12, 0, 3)]))
        self.assertEqual([g["same_hash_groups"] for g in result["groups"]], [2, 1, 2])

    def test_missing_receiver_is_unknown(self):
        result = correlate(trace([(11, 1, 3)]), "missing")
        self.assertIsNone(result["groups"][0]["peer_hash_observations"])

    def test_reused_id_is_omitted(self):
        result = correlate(trace([(11, 1, 3), (11, 1, 4)]), trace([]))
        self.assertEqual(result["groups"], [])

    def test_incomplete_trace_is_explicit(self):
        self.assertFalse(correlate("missing", trace([]))["sender_trace_complete"])


if __name__ == "__main__":
    unittest.main()
