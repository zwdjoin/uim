"""Offline tests for diagnostic validation. No hardware or network required."""
import unittest
from check_wireless import decode, inspect
from verify_capture import verify
from check_core_udp import validate, A, B

def core_trace():
    lines = ["C1B_TRACE_BEGIN capacity=256 peak=10 dropped=0 count=10 rc=0"]
    for src, dst, h, sport, dport in ((A,B,10,1,2),(B,A,10,2,1)):
        for stage in range(1,6):
            i = len(lines)-1
            length = 2 if stage in (1,5) else 58
            rc = length if stage in (2,3) else 0
            lp, pp = (sport,dport) if stage == 2 else (dport,sport)
            local, peer = ("a"*32,"b"*32) if src == A else ("b"*32,"a"*32)
            if stage == 3: local,peer = peer,local
            lines.append(f"C1B_EVENT i={i} cycle=1 stage={stage} src={src} dst={dst} gen=1 seq=1 len={length} hash={h} framehash=123 rc={rc} errno=0 localport={lp} peerport={pp} local={local} peer={peer}")
    lines.append("C1B_TRACE_END count=10 dropped=0")
    return "\n".join(lines)

def wireless_trace():
    a, b = 0x55494d0000000001, 0x55494d0000000002
    header = bytearray(56)
    header[:8] = b"UIM1\x00\x01\x00\x38"
    for pos, val in zip((16,24,32,40),(a,b,1,1)):
        header[pos:pos+8] = val.to_bytes(8,"big")
    header[48:52] = (128).to_bytes(4,"big")
    frame = (bytes.fromhex("6198ebfeca02000100c0e800017e00") + header).hex()
    def core(i, stage, size, rc, src=a, dst=b, seq=1):
        return (f"C1B_EVENT i={i} cycle=1 stage={stage} src={src} dst={dst} gen=1 seq={seq} len={size} "
                f"hash=123 framehash=456 rc={rc} errno=0 localport=42422 peerport=42422 "
                "local=" + "a"*32 + " peer=" + "b"*32)
    def radio(rows):
        lines = [f"C1B_RADIO_BEGIN capacity=256 count={len(rows)} dropped=0 rc=0"]
        for i,(kind,result,raw) in enumerate(rows):
            lines.append(f"C1B_RADIO i={i} cycle=1 attempt=5 channel=5 state=0 kind={kind} result={result} bytes={raw}")
        lines.append(f"C1B_RADIO_END count={len(rows)} dropped=0")
        return lines
    left = ["C1B_TRACE_BEGIN capacity=256 peak=2 dropped=0 count=2 rc=8",
            core(0,1,128,0), core(1,2,184,184), "C1B_TRACE_END count=2 dropped=0"]
    left += radio([(17,0,""),(16,1,""),(18,0,""),(11,0,frame),(12,0,frame),(15,5,frame)])
    right = ["C1B_TRACE_BEGIN capacity=256 peak=0 dropped=0 count=0 rc=8",
             "C1B_TRACE_END count=0 dropped=0"]
    right += radio([(1,1,"0200eb"),(2,0,"0200eb"),(3,0,"0200eb")])
    return "\n".join(left), "\n".join(right)

class TraceTests(unittest.TestCase):
    def test_valid_identity_chain(self):
        self.assertEqual(validate(core_trace(), "test", expected=1)["errors"], [])
    def test_dropped_and_missing(self):
        t = core_trace().replace("dropped=0", "dropped=1", 1)
        self.assertTrue(validate(t, "test", 1)["errors"])
        t = "\n".join(l for l in core_trace().splitlines() if "i=3 " not in l)
        self.assertTrue(validate(t, "test", 1)["errors"])
    def test_endpoint_and_hash_mismatch(self):
        t = "\n".join(l.replace("framehash=123", "framehash=124") if "stage=2 " in l else l for l in core_trace().splitlines())
        self.assertTrue(validate(t, "test", 1)["errors"])
        t = "\n".join(l.replace("local="+"a"*32+" peer=", "local=x peer=") if "stage=2 " in l else l for l in core_trace().splitlines())
        # Remove the endpoint value entirely, as a corrupt hex endpoint would be.
        self.assertTrue(validate(t, "test", 1)["errors"])
    def test_fragment_fields(self):
        header = bytes.fromhex("6198ebfeca02000100")
        uim = bytearray(56)
        uim[:8] = b"UIM1\x00\x01\x00\x38"
        uim[16:24] = (1).to_bytes(8,"big")
        uim[24:32] = (2).to_bytes(8,"big")
        uim[32:40] = (3).to_bytes(8,"big")
        uim[40:48] = (4).to_bytes(8,"big")
        d = decode(header + bytes.fromhex("c0e800017e00") + uim)
        self.assertEqual((d["size"],d["tag"],d["offset"],d["message_id"]), (232,1,0,[1,2,3,4]))
        d = decode(header + bytes.fromhex("e0e8000105"))
        self.assertEqual((d["fragment"],d["offset"]), ("next",40))
    def test_unfragmented_uim_frame_has_no_fragment_identity(self):
        a,b = wireless_trace()
        a = a.replace("c0e800017e00", "7e00")
        result = inspect(a,b,"unfragmented")
        self.assertTrue(result["trace_complete"], result["integrity_errors"])
        self.assertEqual(len(result["associations"]), 1)
        self.assertIsNone(result["associations"][0]["fragment_id"])
    def test_failed_path_and_corruption(self):
        a,b = wireless_trace()
        result = inspect(a,b,"test")
        self.assertTrue(result["trace_complete"], result["integrity_errors"])
        self.assertFalse(result["complete"])
        self.assertFalse(inspect(a.replace("stage=1 ", "stage=5 ", 1),b,"bad")["trace_complete"])
        self.assertFalse(inspect(a.replace("seq=1", "seq=777", 1),b,"bad")["trace_complete"])
        self.assertFalse(inspect(a,b.replace("kind=2 ", "kind=4 ", 1),"bad")["trace_complete"])
        self.assertFalse(inspect(a,b.replace("kind=3 result=0", "kind=3 result=1"),"bad")["trace_complete"])
        self.assertFalse(inspect(a,b.replace("0200eb", "ffffeb"),"bad")["trace_complete"])
    def test_local_core_order(self):
        import re
        def swap(text, first, second):
            lines = text.splitlines()
            positions = [i for i,l in enumerate(lines) if l.startswith("C1B_EVENT ")]
            x, y = positions[first], positions[second]
            lines[x], lines[y] = lines[y], lines[x]
            for n, pos in enumerate(positions):
                lines[pos] = re.sub(r" i=\d+", f" i={n}", lines[pos], count=1)
            return "\n".join(lines)
        a,b = wireless_trace()
        self.assertFalse(inspect(swap(a, 0, 1), b, "bad")["trace_complete"])
        self.assertTrue(validate(swap(core_trace(), 0, 1), "bad", 1)["errors"])
        self.assertTrue(validate(swap(core_trace(), 2, 3), "bad", 1)["errors"])
    def test_wireless_receive_order(self):
        a,b = wireless_trace()
        event = next(l for l in a.splitlines() if "stage=2 " in l)
        rows = [event.replace("i=1 ", f"i={i} ").replace("stage=2 ", f"stage={stage} ")
                .replace("len=184 ", f"len={128 if stage == 5 else 184} ").replace("rc=184 ", f"rc={184 if stage == 3 else 0} ")
                for i,stage in enumerate((3,4,5))]
        b = b.replace("peak=0 dropped=0 count=0","peak=3 dropped=0 count=3")
        b = b.replace("C1B_TRACE_END count=0", "\n".join(rows)+"\nC1B_TRACE_END count=3")
        self.assertTrue(inspect(a,b,"synthetic")["trace_complete"])
        swapped = [rows[2].replace("i=2 ","i=0 "), rows[1], rows[0].replace("i=0 ","i=2 ")]
        self.assertFalse(inspect(a,b.replace("\n".join(rows),"\n".join(swapped)),"bad")["trace_complete"])
    def test_socket_failures(self):
        a,b = wireless_trace()
        # A sendto failure has the frame identity, but no radio attempt.
        a = a.replace("stage=2 ", "stage=6 ").replace("rc=184 errno=0", "rc=-1 errno=11")
        a = a[:a.index("C1B_RADIO_BEGIN")] + (
            "C1B_RADIO_BEGIN capacity=256 count=0 dropped=0 rc=0\n"
            "C1B_RADIO_END count=0 dropped=0")
        self.assertTrue(inspect(a,b,"send-failed")["trace_complete"])
        # An unassigned receive failure cannot establish a packet identity.
        a,b = wireless_trace()
        line = next(l for l in a.splitlines() if "stage=2 " in l)
        extra = (line.replace("i=1 ", "i=2 ").replace("stage=2 ", "stage=7 ")
                 .replace("rc=184 errno=0", "rc=-1 errno=11"))
        a = a.replace("peak=2 dropped=0 count=2", "peak=3 dropped=0 count=3")
        a = a.replace("C1B_TRACE_END count=2", extra + "\nC1B_TRACE_END count=3")
        self.assertFalse(inspect(a,b,"receive-failed")["trace_complete"])
    def test_success_ack_order_and_identity(self):
        import re
        a,b = wireless_trace()
        def rewrite_radio(text, change):
            lines = text.splitlines()
            rows = [l for l in lines if l.startswith("C1B_RADIO ")]
            rows = change(rows)
            prefix = [l for l in lines if not l.startswith(("C1B_RADIO ", "C1B_RADIO_BEGIN", "C1B_RADIO_END"))]
            rows = [re.sub(r" i=\d+", f" i={i}", l, count=1) for i,l in enumerate(rows)]
            return "\n".join(prefix + [f"C1B_RADIO_BEGIN capacity=256 count={len(rows)} dropped=0 rc=0"] + rows +
                             [f"C1B_RADIO_END count={len(rows)} dropped=0"])
        def success(rows):
            return rows[:4] + [rows[4].replace("kind=12","kind=13"),
                               rows[5].replace("kind=15 result=5","kind=14 result=0").split("bytes=")[0]+"bytes=0200eb"]
        def peer(rows):
            rows[2] = rows[2].replace("kind=3 result=0","kind=3 result=1")
            return rows + [rows[0].replace("kind=1 result=1","kind=4 result=0"),
                           rows[0].replace("kind=1 result=1","kind=5 result=0")]
        a,b = rewrite_radio(a,success),rewrite_radio(b,peer)
        self.assertTrue(inspect(a,b,"synthetic")["trace_complete"])
        def reversed_outcome(rows):
            return rows[:3] + [rows[5]] + rows[3:5]
        self.assertFalse(inspect(rewrite_radio(a,reversed_outcome),b,"bad")["trace_complete"])
        self.assertFalse(inspect(a.replace("kind=14 result=0 bytes=0200eb","kind=14 result=0 bytes=0201eb"),b,"bad")["trace_complete"])
        self.assertFalse(inspect(a,b.replace("kind=4 result=0","kind=5 result=0"),"bad")["trace_complete"])
    def test_ack_order(self):
        a,b = wireless_trace()
        b = b.replace("kind=2 result=0", "kind=3 result=0", 1)
        self.assertFalse(inspect(a,b,"bad")["trace_complete"])
    def test_receive_fragment_and_context_integrity(self):
        # Synthetic parser fixture only. It is never hardware evidence.
        import re
        a,b = wireless_trace()
        def metadata(t):
            t = re.sub(r"(?m)^(C1B_RADIO i=.*)$", r"\1 irq=0 radio_events=0 isr=1", t)
            return t + "\nC1B_STACK_BEGIN capacity=24 count=1 dropped=0\nC1B_STACK id=1 name=main size=100 unused=20 rc=0\nC1B_STACK_END count=1 dropped=0"
        a,b = metadata(a),metadata(b)
        a += "\nC1B_FRAG_BEGIN capacity=128 peak=0 count=0 dropped=0\nC1B_FRAG_END count=0 dropped=0"
        b += "\nC1B_FRAG_BEGIN capacity=128 peak=1 count=1 dropped=0\nC1B_FRAG i=0 cycle=1 dispatch=192 size=232 tag=1 offset=0 len=62 verdict=0 src=0001 dst=0002\nC1B_FRAG_END count=1 dropped=0"
        self.assertTrue(verify(a,b,"synthetic")["observed_trace_complete"])
        for ring in ("TRACE", "RADIO", "FRAG", "STACK"):
            for edge in ("BEGIN", "END"):
                with self.subTest(ring=ring, edge=edge):
                    marker = f"C1B_{ring}_{edge}"
                    self.assertFalse(verify(a,b + f"\n{marker} count=0 dropped=9","bad")["observed_trace_complete"])
                    import re
                    missing = re.sub(rf"(?m)^{marker}.*$", "", b)
                    self.assertFalse(verify(a,missing,"bad")["observed_trace_complete"])
        self.assertFalse(verify(a,b.replace("tag=1 offset=0", "tag=2 offset=0"),"bad")["observed_trace_complete"])
        self.assertFalse(verify(a,b.replace("irq=0 radio_events=0 isr=1", "",1),"bad")["observed_trace_complete"])
        self.assertFalse(verify(a,b.replace("dropped=0", "dropped=1",1),"bad")["observed_trace_complete"])
        for change in ("dropped=9", "count=999"):
            with self.subTest(change=change):
                import re
                def corrupt(m):
                    return re.sub(r"(dropped|count)=\d+", change, m.group(), count=1) if change.startswith("count") else m.group().replace("dropped=0", change)
                bad = re.sub(r"C1B_RADIO_END count=\d+ dropped=\d+", corrupt, b, count=1)
                self.assertFalse(verify(a,bad,"bad")["observed_trace_complete"])
        self.assertFalse(verify(a,b + "\nC1B_RADIO_END count=0 dropped=0","bad")["observed_trace_complete"])
        self.assertFalse(verify(a,b.replace("C1B_RADIO i=0 ", "C1B_RADIO i=99 ",1),"bad")["observed_trace_complete"])
    def test_unknown_and_truncated(self):
        self.assertIsNone(decode(b""))
        self.assertIsNone(decode(bytes.fromhex("6998ebfeca02000100")))
        self.assertFalse(inspect("", "", "test")["complete"])

if __name__ == "__main__":
    unittest.main()
