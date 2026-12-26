import unittest
from trace_schema import validate

def success():
    rows = []
    def e(node, ident, seq, kind, **fields):
        rows.append(dict(run_id="r1", node_id=node, event_id=ident, seq=seq,
                         event=kind, **fields))
    e("A","m1",1,"CORE_MESSAGE",message_id="m1",datagram_id="d1")
    e("A","u1",2,"UDP_TX",datagram_id="d1",message_id="m1",parent_event_id="m1")
    e("A","d1",3,"DATAGRAM",datagram_id="d1",message_id="m1",parent_event_id="u1")
    e("A","f1",4,"FRAG1_TX",datagram_id="d1",fragment_tag=10,datagram_size=100,
      mac_frame_id="frame1",byte_offset=0,payload_length=100)
    e("A","tx1",5,"MAC_TX_REQUEST",datagram_id="d1",frame_id="frame1",attempt_id="a1",
      dsn=42,ack_requested=True,parent_event_id="f1")
    e("A","arm1",6,"TX_ARM_CALL",datagram_id="d1",frame_id="frame1",attempt_id="a1",dsn=42)
    e("A","arm2",7,"TX_ARM_RETURN",datagram_id="d1",frame_id="frame1",attempt_id="a1",dsn=42)
    e("A","tx2",8,"MAC_TX_START",datagram_id="d1",frame_id="frame1",attempt_id="a1",dsn=42)
    e("A","tx3",9,"MAC_TX_COMPLETE",datagram_id="d1",frame_id="frame1",attempt_id="a1",dsn=42)
    e("B","ag1",10,"ACK_GENERATED",ack_for_frame_id="frame1",dsn=42,ack_id="ack1")
    e("B","ag2",11,"ACK_SUBMITTED",ack_for_frame_id="frame1",dsn=42,ack_id="ack1")
    e("B","ag3",12,"ACK_ARM_RETURN",ack_for_frame_id="frame1",dsn=42,ack_id="ack1",accepted=True)
    e("B","ag4",13,"ACK_TX_START",ack_for_frame_id="frame1",dsn=42,ack_id="ack1")
    e("B","ag5",14,"ACK_TX_COMPLETE",ack_for_frame_id="frame1",dsn=42,ack_id="ack1")
    e("A","ack1",15,"ACK_RX_COMPLETE",datagram_id="d1",frame_id="frame1",attempt_id="a1",dsn=42)
    e("A","ack2",16,"ACK_DSN_MATCH",datagram_id="d1",frame_id="frame1",attempt_id="a1",dsn=42)
    e("A","tx4",17,"MAC_TX_REQUEST",datagram_id="d1",frame_id="frame2",attempt_id="a2",dsn=43,ack_requested=False)
    e("A","arm3",18,"TX_ARM_CALL",datagram_id="d1",frame_id="frame2",attempt_id="a2",dsn=43)
    e("A","arm4",19,"TX_ARM_RETURN",datagram_id="d1",frame_id="frame2",attempt_id="a2",dsn=43)
    e("A","tx5",20,"MAC_TX_START",datagram_id="d1",frame_id="frame2",attempt_id="a2",dsn=43)
    e("A","tx6",21,"MAC_TX_COMPLETE",datagram_id="d1",frame_id="frame2",attempt_id="a2",dsn=43)
    e("B","f2",22,"FRAG1_RX",datagram_id="d1",fragment_tag=10,datagram_size=100,
      mac_frame_id="frame1",byte_offset=0,payload_length=64,direction="rx")
    e("B","f3",23,"FRAGN_RX",datagram_id="d1",fragment_tag=10,datagram_size=100,
      mac_frame_id="frame2",byte_offset=64,payload_length=36,direction="rx")
    e("B","re1",24,"REASSEMBLY_COMPLETE",datagram_id="d1",fragment_tag=10,datagram_size=100,reassembled_length=100)
    e("B","u2",25,"UDP_RX",datagram_id="d1",parent_event_id="re1")
    e("B","c2",26,"CORE_DELIVER",datagram_id="d1",message_id="m1",parent_event_id="u2")
    return rows

class TraceSchemaTests(unittest.TestCase):
    def test_complete_cross_layer_ack_and_delivery(self):
        r = validate(success())
        self.assertEqual(r["status"], "PASS", r)
        self.assertEqual(r["ack_success_rate"], 1.0)
        self.assertEqual(r["datagram_reassembly_success_rate"], 1.0)
        self.assertEqual(r["core_udp_delivery_success_rate"], 1.0)

    def test_ack_status_is_independent_of_fragment_incompleteness(self):
        rows = success()
        rows = [x for x in rows if x["event"] != "REASSEMBLY_COMPLETE"]
        next(x for x in rows if x["event"] == "FRAGN_RX")["payload_length"] = 20
        result = validate(rows)
        self.assertEqual(result["ack_status"], "PASS", result)
        self.assertEqual(result["ack_success_rate"], 1.0)
        self.assertEqual(result["reassembly_status"], "INCOMPLETE")

    def test_ack_status_fails_on_wrong_frame_identity(self):
        rows = success()
        next(x for x in rows if x["event"] == "ACK_DSN_MATCH")["frame_id"] = "wrong-frame"
        result = validate(rows)
        self.assertEqual(result["ack_status"], "FAIL", result)
        self.assertEqual(result["ack_success_rate"], 0.0)

    def test_duplicate_peer_ack_phase_fails(self):
        rows = success()
        duplicate = dict(next(x for x in rows if x["event"] == "ACK_GENERATED"))
        duplicate.update(event_id="ack-generated-duplicate", seq=999)
        rows.append(duplicate)
        result = validate(rows)
        self.assertEqual(result["status"], "FAIL", result)
        self.assertEqual(result["ack_status"], "FAIL", result)
        self.assertIn("duplicates", " ".join(result["errors"]))

    def test_ack_arm_rejected(self):
        rows = success()
        next(x for x in rows if x["event"] == "ACK_ARM_RETURN")["accepted"] = False
        r = validate(rows)
        self.assertEqual(r["status"], "FAIL")
        self.assertIn("peer ACK submit rejected", " ".join(r["outcome_failures"]))
        self.assertEqual(r["trace_integrity_status"], "PASS")

    def test_ack_timeout_is_failure(self):
        rows = [x for x in success() if x["event"] not in {
            "ACK_RX_COMPLETE","ACK_DSN_MATCH","ACK_GENERATED","ACK_SUBMITTED",
            "ACK_ARM_RETURN","ACK_TX_START","ACK_TX_COMPLETE"}]
        rows.append(dict(run_id="r1",node_id="A",event_id="timeout",seq=13,
                         event="ACK_TIMEOUT",attempt_id="a1",frame_id="frame1",dsn=42,
                         datagram_id="d1"))
        r = validate(rows)
        self.assertEqual(r["status"], "FAIL")

    def test_dsn_mismatch(self):
        rows = success()
        next(x for x in rows if x["event"] == "ACK_DSN_MATCH")["event"] = "ACK_DSN_MISMATCH"
        r = validate(rows)
        self.assertEqual(r["status"], "FAIL")

    def test_missing_ack_is_incomplete(self):
        rows = [x for x in success() if not x["event"].startswith("ACK_")]
        self.assertEqual(validate(rows)["status"], "INCOMPLETE")

    def test_fragment_gap_duplicate_overlap_and_tag(self):
        rows = success()
        f = next(x for x in rows if x["event"] == "FRAG1_RX")
        f = next(x for x in rows if x["event"] == "FRAGN_RX")
        f["payload_length"] = 20
        rows = [x for x in rows if x["event"] not in {"REASSEMBLY_COMPLETE", "UDP_RX", "CORE_DELIVER"}]
        r = validate(rows)
        self.assertEqual(r["status"], "INCOMPLETE")
        rows = success()
        f = next(x for x in rows if x["event"] == "FRAGN_RX")
        f["byte_offset"] = 50
        self.assertEqual(validate(rows)["status"], "FAIL")
        rows = success()
        next(x for x in rows if x["event"] == "FRAG1_RX")["fragment_tag"] = 11
        self.assertEqual(validate(rows)["status"], "FAIL")
        rows = success()
        rows = [x for x in rows if x["event"] != "FRAGN_RX"]
        rows.append(dict(run_id="r1",node_id="B",event_id="timeout",seq=22,
                         event="REASSEMBLY_TIMEOUT",datagram_id="d1",fragment_tag=10,
                         datagram_size=100))
        self.assertEqual(validate(rows)["status"], "FAIL")
        rows = success()
        rows = [x for x in rows if x["event"] not in {
            "FRAGN_RX", "REASSEMBLY_COMPLETE", "UDP_RX", "CORE_DELIVER"}]
        self.assertEqual(validate(rows)["status"], "INCOMPLETE")
        rows = success()
        dup = dict(next(x for x in rows if x["event"]=="FRAGN_RX"))
        dup["event_id"]="f4";dup["seq"]=23
        rows.append(dup)
        self.assertEqual(validate(rows)["status"], "FAIL")

    def test_missing_parent_and_duplicate_ids(self):
        rows = success()
        rows[1]["parent_event_id"] = "absent"
        self.assertEqual(validate(rows)["status"], "FAIL")
        rows = success()
        rows.append(dict(rows[0]))
        self.assertEqual(validate(rows)["status"], "FAIL")

    def test_ring_overflow_is_trace_failure(self):
        rows = success()
        rows.append(dict(run_id="r1", node_id="A", event_id="ring-a-core",
                         event="RING_STATUS", ring="core", capacity=64,
                         peak=64, count=64, dropped=1, valid=False,
                         issues=["core ring dropped records"]))
        result = validate(rows)
        self.assertEqual(result["trace_integrity_status"], "FAIL")
        self.assertEqual(result["trace_integrity_rate"], 0.0)

    def test_unknown_and_failed_trace_are_distinct(self):
        self.assertEqual(validate([])["status"], "UNKNOWN")
        rows = [dict(run_id="r",node_id="A",event_id="x",seq=1,
                     event="MAC_TX_REQUEST",frame_id="f",attempt_id="a",
                     ack_requested=False),
                dict(run_id="r",node_id="A",event_id="arm1",seq=2,
                     event="TX_ARM_CALL",frame_id="f",attempt_id="a"),
                dict(run_id="r",node_id="A",event_id="arm2",seq=3,
                     event="TX_ARM_RETURN",frame_id="f",attempt_id="a"),
                dict(run_id="r",node_id="A",event_id="y",seq=4,
                     event="MAC_TX_ERROR",frame_id="f",attempt_id="a")]
        self.assertEqual(validate(rows)["status"], "PASS")

if __name__ == "__main__":
    unittest.main()
