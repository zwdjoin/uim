import unittest

from normalize_trace import normalize
from trace_schema import validate


def _psdu(node_src=1, node_dst=2, dsn=0x2a, tag=0x1234, dispatch=0xc0):
    fcf = (0x9861).to_bytes(2, "little")
    header = fcf + bytes([dsn]) + bytes.fromhex("feca") + node_dst.to_bytes(2, "little") + node_src.to_bytes(2, "little")
    core = bytearray(56)
    core[:4] = b"UIM1"
    core[4:8] = b"\x00\x01\x00\x38"
    for offset, value in zip((16, 24, 32, 40), (1, 2, 3, 4)):
        core[offset:offset + 8] = value.to_bytes(8, "big")
    if dispatch == 0xc0:
        fragment = bytes([dispatch, 56]) + tag.to_bytes(2, "big") + core
    else:
        fragment = bytes([dispatch, 56]) + tag.to_bytes(2, "big") + bytes([1]) + bytes(20)
    return (header + fragment).hex()


def _node(role, radio_lines="", frag_lines="", core_lines=""):
    core_count = core_lines.count("C1B_EVENT i=")
    return "\n".join([
        core_lines,
        f"C1B_TRACE_BEGIN capacity=8 peak={core_count} dropped=0 count={core_count} rc=0",
        f"C1B_TRACE_END count={core_count} dropped=0",
        radio_lines,
        f"C1B_RADIO_BEGIN capacity=8 count={radio_lines.count('C1B_RADIO i=')} dropped=0 rc=0",
        f"C1B_RADIO_END count={radio_lines.count('C1B_RADIO i=')} dropped=0",
        frag_lines,
        f"C1B_FRAG_BEGIN capacity=8 peak={frag_lines.count('C1B_FRAG i=')} count={frag_lines.count('C1B_FRAG i=')} dropped=0",
        f"C1B_FRAG_END count={frag_lines.count('C1B_FRAG i=')} dropped=0",
    ])


class NormalizeTraceTests(unittest.TestCase):
    def test_fragment_is_linked_to_core_datagram_and_received_mac_frame(self):
        raw = _psdu()
        core = (
            "C1B_EVENT i=0 cycle=10 stage=2 src=1 dst=2 gen=3 seq=4 len=56 hash=9 "
            "framehash=101 rc=56 errno=0 localport=42422 peerport=42422 "
            "local=00000000000000000000000000000001 peer=00000000000000000000000000000002"
        )
        tx = f"C1B_RADIO i=0 cycle=11 attempt=1 channel=1 state=0 kind=11 event=TX_REQUEST result=0 bytes={raw} irq=0 radio_events=0 isr=0"
        rx = f"C1B_RADIO i=0 cycle=12 attempt=0 channel=1 state=0 kind=22 event=MAC_RX_FRAME result=0 bytes={raw} irq=0 radio_events=0 isr=1"
        frag = "C1B_FRAG i=0 cycle=13 dispatch=192 size=56 tag=4660 offset=0 len=60 verdict=0 outlen=0 src=0001 dst=0002"
        rows = normalize("run-1", {"A": _node("A", radio_lines=tx, core_lines=core),
                                    "B": _node("B", radio_lines=rx, frag_lines=frag)})
        request = next(x for x in rows if x["event"] == "MAC_TX_REQUEST")
        received = next(x for x in rows if x["event"] == "MAC_RX_FRAME")
        rx_fragment = next(x for x in rows if x["event"] == "FRAG1_RX")
        tx_fragment = next(x for x in rows if x["event"] == "FRAG1_TX")
        self.assertEqual(request["message_id"], "0000000000000001:3:4")
        self.assertEqual(request["parent_event_id"], "A:core:0")
        self.assertEqual(rx_fragment["message_id"], request["message_id"])
        self.assertEqual(rx_fragment["datagram_id"], request["datagram_id"])
        self.assertEqual(rx_fragment["mac_frame_id"], received["frame_id"])
        self.assertEqual(received["parent_event_id"], request["event_id"])
        self.assertEqual(tx_fragment["mac_frame_id"], request["frame_id"])
        self.assertEqual(rx_fragment["fragment_tag"], tx_fragment["fragment_tag"])
        self.assertTrue(all(x["valid"] for x in rows if x["event"] == "RING_STATUS"))

    def test_fragn_joins_to_first_fragment_identity_without_timestamp_matching(self):
        first, next_fragment = _psdu(), _psdu(dsn=0x2b, dispatch=0xe0)
        core = (
            "C1B_EVENT i=0 cycle=10 stage=2 src=1 dst=2 gen=3 seq=4 len=56 hash=9 "
            "framehash=101 rc=56 errno=0 localport=42422 peerport=42422 "
            "local=00000000000000000000000000000001 peer=00000000000000000000000000000002"
        )
        tx = "\n".join([
            f"C1B_RADIO i=0 cycle=11 attempt=1 channel=1 state=0 kind=11 event=TX_REQUEST result=0 bytes={first} irq=0 radio_events=0 isr=0",
            f"C1B_RADIO i=1 cycle=12 attempt=2 channel=1 state=0 kind=11 event=TX_REQUEST result=0 bytes={next_fragment} irq=0 radio_events=0 isr=0",
        ])
        rx = "\n".join([
            f"C1B_RADIO i=0 cycle=15 attempt=0 channel=1 state=0 kind=22 event=MAC_RX_FRAME result=0 bytes={first} irq=0 radio_events=0 isr=1",
            f"C1B_RADIO i=1 cycle=16 attempt=0 channel=1 state=0 kind=22 event=MAC_RX_FRAME result=0 bytes={next_fragment} irq=0 radio_events=0 isr=1",
        ])
        frags = "\n".join([
            "C1B_FRAG i=0 cycle=13 dispatch=192 size=56 tag=4660 offset=0 len=60 verdict=0 outlen=0 src=0001 dst=0002",
            "C1B_FRAG i=1 cycle=14 dispatch=224 size=56 tag=4660 offset=8 len=25 verdict=0 outlen=0 src=0001 dst=0002",
        ])
        rows = normalize("run-2", {"A": _node("A", radio_lines=tx, core_lines=core),
                                    "B": _node("B", radio_lines=rx, frag_lines=frags)})
        rx_frags = [x for x in rows if x["event"] in {"FRAG1_RX", "FRAGN_RX"}]
        tx_frags = [x for x in rows if x["event"] in {"FRAG1_TX", "FRAGN_TX"}]
        self.assertEqual(len(rx_frags), 2)
        self.assertEqual(len(tx_frags), 2)
        self.assertEqual({x["event"] for x in rx_frags}, {"FRAG1_RX", "FRAGN_RX"})
        self.assertEqual(len({x["datagram_id"] for x in rx_frags}), 1)
        self.assertTrue(all(x.get("mac_frame_id") for x in rx_frags))
        self.assertTrue(all(x.get("datagram_id") == tx_frags[0].get("datagram_id") for x in rx_frags))

    def test_retried_identical_frame_keeps_fragment_attempt_ambiguous(self):
        raw = _psdu()
        tx = "\n".join([
            f"C1B_RADIO i=0 cycle=11 attempt=1 channel=1 state=0 kind=11 event=TX_REQUEST result=0 bytes={raw} irq=0 radio_events=0 isr=0",
            f"C1B_RADIO i=1 cycle=12 attempt=2 channel=1 state=0 kind=11 event=TX_REQUEST result=0 bytes={raw} irq=0 radio_events=0 isr=0",
        ])
        rx = f"C1B_RADIO i=0 cycle=13 attempt=0 channel=1 state=0 kind=22 event=MAC_RX_FRAME result=0 bytes={raw} irq=0 radio_events=0 isr=1"
        frag = "C1B_FRAG i=0 cycle=14 dispatch=192 size=56 tag=4660 offset=0 len=60 verdict=0 outlen=0 src=0001 dst=0002"
        core = (
            "C1B_EVENT i=0 cycle=10 stage=2 src=1 dst=2 gen=3 seq=4 len=56 hash=9 "
            "framehash=101 rc=56 errno=0 localport=42422 peerport=42422 "
            "local=00000000000000000000000000000001 peer=00000000000000000000000000000002"
        )
        rows = normalize("retry", {"A": _node("A", radio_lines=tx, core_lines=core),
                                    "B": _node("B", radio_lines=rx, frag_lines=frag)})
        received = next(x for x in rows if x["event"] == "FRAG1_RX")
        self.assertEqual(received["association_status"], "ambiguous_tx_attempt")
        self.assertEqual(received["tx_attempt_candidates"], ["retry:A:1", "retry:A:2"])
        self.assertNotIn("parent_event_id", received)
        self.assertEqual(received["datagram_id"], "retry:0000000000000001:3:4:101")

    def test_duplicate_or_missing_ring_boundaries_are_invalid_records(self):
        clean = _node("A")
        duplicate = clean.replace("C1B_TRACE_BEGIN", "C1B_TRACE_BEGIN", 1)
        begin = next(line for line in clean.splitlines() if line.startswith("C1B_TRACE_BEGIN"))
        duplicate = clean.replace(begin, begin + "\n" + begin)
        missing = "\n".join(line for line in clean.splitlines()
                             if not line.startswith("C1B_TRACE_END"))
        for malformed in (duplicate, missing):
            with self.subTest(malformed=malformed):
                rows = normalize("ring", {"A": malformed})
                ring = next(x for x in rows if x["event"] == "RING_STATUS" and x["ring"] == "core")
                self.assertFalse(ring["valid"])
                self.assertTrue(ring["issues"])

    def test_normalized_ack_rx_complete_and_dsn_result_are_both_present(self):
        raw = _psdu()
        ack = "02002a"
        sender_rows = [
            f"C1B_RADIO i=0 cycle=1 attempt=1 channel=1 state=0 kind=11 event=TX_REQUEST result=0 bytes={raw}",
            f"C1B_RADIO i=1 cycle=2 attempt=1 channel=1 state=0 kind=23 event=TX_ARM_CALL result=0 bytes={raw}",
            f"C1B_RADIO i=2 cycle=3 attempt=1 channel=1 state=0 kind=24 event=TX_ARM_RETURN result=0 bytes={raw}",
            f"C1B_RADIO i=3 cycle=4 attempt=1 channel=1 state=0 kind=20 event=TX_START result=0 bytes={raw}",
            f"C1B_RADIO i=4 cycle=5 attempt=1 channel=1 state=0 kind=13 event=TX_COMPLETE result=0 bytes={raw}",
            f"C1B_RADIO i=5 cycle=6 attempt=1 channel=1 state=0 kind=14 event=ACK_RX_COMPLETE result=0 bytes={ack}",
        ]
        peer_rows = [
            f"C1B_RADIO i={i} cycle={i+1} attempt=0 channel=1 state=0 kind={kind} event={event} result={result} bytes={ack}"
            for i, (kind, event, result) in enumerate((
                (1,"ACK_GENERATED",1),(2,"ACK_SUBMITTED",0),(3,"ACK_ARM_RETURN",1),
                (4,"ACK_TX_START",0),(5,"ACK_TX_COMPLETE",0)))
        ]
        rows = normalize("ack-ok", {"A": _node("A", radio_lines="\n".join(sender_rows)),
                                     "B": _node("B", radio_lines="\n".join(peer_rows))})
        names = [x["event"] for x in rows]
        self.assertIn("ACK_RX_COMPLETE", names)
        self.assertIn("ACK_DSN_MATCH", names)
        result = validate(rows)
        self.assertEqual(result["ack_success_rate"], 1.0, result)


if __name__ == "__main__":
    unittest.main()
