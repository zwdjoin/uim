#!/usr/bin/env python3
"""Inspect pinned short-address test frames. Unknown layouts are never inferred."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re

RADIO = re.compile(r"C1B_RADIO i=(\d+) cycle=(\d+) attempt=(\d+) channel=(\d+) state=(\d+) kind=(\d+)(?: event=([^ ]+))? result=(-?\d+) bytes=([0-9a-f]*)")
CORE = re.compile(r"C1B_EVENT i=(\d+) cycle=(\d+) stage=(\d+) src=(\d+) dst=(\d+) gen=(\d+) seq=(\d+) len=(\d+) hash=(\d+)")

def decode(raw):
    """Only unsecured, short/short, PAN-compressed IEEE 802.15.4 data frames."""
    if len(raw) < 9:
        return None
    fcf = int.from_bytes(raw[:2], "little")
    if fcf & 7 != 1 or fcf & 8 or not fcf & 0x40 or (fcf >> 10) & 3 != 2 or (fcf >> 14) & 3 != 2:
        return None
    d = dict(fcf=fcf, dsn=raw[2], pan=int.from_bytes(raw[3:5], "little"),
             destination=int.from_bytes(raw[5:7], "little"),
             source=int.from_bytes(raw[7:9], "little"), length=len(raw))
    payload = raw[9:]
    fragment_payload = payload
    if len(payload) >= 4 and payload[0] & 0xf8 == 0xc0:
        d.update(fragment="first", size=((payload[0] & 7) << 8) | payload[1],
                 tag=int.from_bytes(payload[2:4], "big"), offset=0)
        fragment_payload = payload[4:]
    elif len(payload) >= 5 and payload[0] & 0xf8 == 0xe0:
        d.update(fragment="next", size=((payload[0] & 7) << 8) | payload[1],
                 tag=int.from_bytes(payload[2:4], "big"), offset=payload[4] * 8)
        fragment_payload = payload[5:]
    # Core identity is carried in the application datagram. Search past
    # compressed IPv6/UDP headers in either a single-frame packet or FRAG1.
    positions = [m.start() for m in re.finditer(b"UIM1", fragment_payload)]
    if len(positions) == 1:
        h = fragment_payload[positions[0]:]
        if len(h) >= 56 and h[4:8] == b"\x00\x01\x00\x38":
            d["message_id"] = [int.from_bytes(h[i:i+8], "big") for i in (16, 24, 32, 40)]
            d["payload_length"] = int.from_bytes(h[48:52], "big")
    return d

def is_ack(raw, dsn):
    # This test profile uses the classic three-byte ACK, without FCS.
    try:
        frame = bytes.fromhex(raw)
    except ValueError:
        return False
    return len(frame) == 3 and frame[0] & 7 == 2 and frame[2] == dsn

def inspect(a, b, run_id):
    errors, nodes, frames, fragments, identity_errors = [], {}, [], [], []
    for node, text in (("A", a), ("B", b)):
        start = re.search(r"C1B_RADIO_BEGIN capacity=(\d+) count=(\d+) dropped=(\d+) rc=(-?\d+)", text)
        end = re.search(r"C1B_RADIO_END count=(\d+) dropped=(\d+)", text)
        core = [dict(zip(("i","cycle","stage","src","dst","gen","seq","len","hash"), map(int,m.groups())))
                for m in CORE.finditer(text)]
        # Preserve status and frame hashes for association checks.
        lines = [line for line in text.splitlines() if line.startswith("C1B_EVENT ")]
        for e, line in zip(core, lines):
            status = re.search(r"framehash=(\d+) rc=(-?\d+) errno=(\d+) localport=(\d+) peerport=(\d+) local=([0-9a-f]{32}) peer=([0-9a-f]{32})", line)
            if not status:
                identity_errors.append(f"{node}: malformed Core status")
            else:
                e.update(zip(("framehash","rc","errno","localport","peerport"), map(int,status.groups()[:5])))
                e.update(local=status[6], peer=status[7])
        if len(core) != len(lines) or [e["i"] for e in core] != list(range(len(core))):
            identity_errors.append(f"{node}: malformed or missing Core events")
        events = []
        for m in RADIO.finditer(text):
            i, cycle, attempt, channel, state, kind, event, result = (*map(int, m.groups()[:6]), m[7] or "", int(m[8]))
            try:
                raw = bytes.fromhex(m[9])
            except ValueError:
                identity_errors.append(f"{node}: malformed radio frame")
                continue
            events.append(dict(i=i, cycle=cycle, attempt=attempt, channel=channel, state=state,
                               kind=kind, event=event, result=result, raw=raw.hex()))
            if kind == 11:
                frame = decode(raw)
                if frame and "fragment" in frame:
                    fragments.append(dict(node=node, attempt=attempt, **frame))
                if frame and "message_id" in frame:
                    mid = frame["message_id"]
                    matches = [e for e in core if e["stage"] == 2 and
                               [e[k] for k in ("src","dst","gen","seq")] == mid]
                    size_matches = (
                        frame.get("size") == matches[0]["len"] + 48
                        if len(matches) == 1 and frame.get("fragment") == "first"
                        else len(matches) == 1 and frame.get("fragment") is None
                        and matches[0]["len"] == frame.get("payload_length", -56) + 56
                    )
                    if len(matches) == 1 and size_matches:
                        frames.append(dict(node=node, attempt=attempt, framehash=matches[0].get("framehash"), **frame))
                    else:
                        identity_errors.append(f"{node}: ambiguous or missing Core identity {mid}")
                        errors.append(f"{node}: ambiguous or missing Core identity {mid}")
        if text.count("C1B_TRACE_BEGIN") != 1 or text.count("C1B_TRACE_END") != 1:
            identity_errors.append(f"{node}: missing or duplicate Core boundaries")
        if (not start or not end or text.count("C1B_RADIO_BEGIN") != 1
                or text.count("C1B_RADIO_END") != 1):
            errors.append(f"{node}: missing or duplicate radio boundaries")
            identity_errors.append(f"{node}: missing or duplicate radio boundaries")
        else:
            capacity, count, dropped, rc = map(int, start.groups())
            if dropped or int(end[2]) or count != int(end[1]) or count > capacity or len(events) != count or [e["i"] for e in events] != list(range(count)):
                errors.append(f"{node}: incomplete radio ring")
                identity_errors.append(f"{node}: incomplete radio ring")
            nodes[node] = dict(capacity=capacity, peak=count, dropped=dropped, app_rc=rc,
                               kinds=dict(Counter(e["kind"] for e in events)), core=core,
                               radio_events=events)
    if len(nodes) != 2:
        return dict(run_id=run_id, complete=False, trace_complete=False,
                    errors=errors, integrity_errors=["missing node radio boundary"],
                    associations=[], fragments=fragments, nodes=nodes)
    if not frames:
        errors.append("no uniquely identified UIM first fragment")
    # An ACK has only a DSN. Require a unique matching TX frame in the run
    # and an opposite-node generated ACK. Retransmissions with the same DSN
    # remain ambiguous. No timestamp matching is used.
    associations = []
    for f in frames:
        other = "B" if f["node"] == "A" else "A"
        own = nodes.get(f["node"], {}).get("radio_events", [])
        peer = nodes.get(other, {}).get("radio_events", [])
        attempt_events = [e for e in own if e["attempt"] == f["attempt"]]
        kinds = [e["kind"] for e in attempt_events]
        ack = [e for e in peer if e["kind"] == 1 and is_ack(e["raw"], f["dsn"])]
        all_tx = [e for e in own if e["kind"] == 11 and len(e["raw"]) >= 6
                  and bytes.fromhex(e["raw"])[2] == f["dsn"]]
        association = dict(node=f["node"], message_id=f["message_id"], attempt=f["attempt"],
                           datagram_id=[run_id, *f["message_id"], f["framehash"]],
                           fragment_id=([f["source"], f["destination"], f["size"], f["tag"], f["offset"]]
                                        if "fragment" in f else None),
                           mac_frame_id=[f["source"], f["destination"], f["dsn"], f["fcf"]],
                           tx_attempt_id=[run_id, f["node"], f["attempt"]],
                           ack_id=[run_id, other, f["dsn"]] if len(all_tx) == len(ack) == 1 else None,
                           dsn=f["dsn"],
                           fcf=f["fcf"], length=f["length"], state_events=kinds,
                           peer_ack_generated_candidates=len(ack),
                           unique_dsn_candidate=len(all_tx) == 1 and len(ack) == 1)
        associations.append(association)
        if not association["unique_dsn_candidate"]:
            errors.append(f'{f["node"]}: ambiguous or missing peer ACK for attempt {f["attempt"]}')
        tx_raw = next((e["raw"] for e in attempt_events if e["kind"] == 11), "")
        tx_ok = any(e["kind"] == 13 and e["raw"] == tx_raw for e in attempt_events)
        rx_ack = any(e["kind"] == 14 and is_ack(e["raw"], f["dsn"]) for e in attempt_events)
        if not tx_ok or not rx_ack:
            errors.append(f'{f["node"]}: successful TX and matching ACK RX absent for attempt {f["attempt"]}')
        if ack:
            # ACK start/completion carry no frame bytes. Associate them only
            # within a single serialized ACK transaction following this
            # generation, stopping at the next generation.
            first = ack[0]["i"]
            following = [e for e in peer if e["i"] >= first]
            next_gen = next((e["i"] for e in following[1:] if e["kind"] == 1), 1 << 30)
            transaction = [e for e in following if e["i"] < next_gen]
            ack_kinds = [e["kind"] for e in transaction]
            arm = [e["result"] for e in transaction if e["kind"] == 3]
            same = all(e["raw"] == ack[0]["raw"] for e in transaction if e["kind"] in (2,3))
            association.update(peer_ack_events=ack_kinds, ack_arm_results=arm)
            if not same or not all(k in ack_kinds for k in (1, 2, 3, 4, 5)) or arm != [1]:
                errors.append(f'{other}: ACK submission/arm/start/completion incomplete for DSN {f["dsn"]}')
    # Match subsequent fragments to a unique first fragment by MAC endpoints,
    # datagram size and tag. A tag alone is not a datagram identifier.
    fragment_groups = {}
    for first in frames:
        if first.get("fragment") != "first":
            continue
        key = tuple(first[k] for k in ("node","source","destination","size","tag"))
        if key in fragment_groups:
            errors.append(f"ambiguous fragmented datagram {key}")
        fragment_groups[key] = first
    offsets = {}
    for frag in fragments:
        key = tuple(frag[k] for k in ("node","source","destination","size","tag"))
        if key not in fragment_groups:
            # Other IPv6 traffic may legitimately fragment. Do not assign it
            # to a UIM datagram without an identified first fragment.
            continue
        offsets.setdefault(key, []).append(frag["offset"])
        if not frag["fcf"] & 0x20:
            errors.append(f"ACK request missing for UIM fragment {key}")
        own = nodes[frag["node"]]["radio_events"]
        ev = [e for e in own if e["attempt"] == frag["attempt"]]
        tx = next((e["raw"] for e in ev if e["kind"] == 11), "")
        if not any(e["kind"] == 13 and e["raw"] == tx for e in ev):
            errors.append(f"fragment TX completion absent {key} offset {frag['offset']}")
        if not any(e["kind"] == 14 and is_ack(e["raw"], frag["dsn"]) for e in ev):
            errors.append(f"fragment ACK RX absent {key} offset {frag['offset']}")
    for key, values in offsets.items():
        if len(values) < 2 or len(set(values)) != len(values) or sorted(values)[0] != 0:
            errors.append(f"fragment sequence incomplete or ambiguous {key}: {values}")
    # Validate each datagram by Core identity and payload hash across nodes.
    groups = {}
    for node, data in nodes.items():
        for e in data["core"]:
            if e["stage"] in (7, 8):
                continue
            key = tuple(e[k] for k in ("src","dst","gen","seq","hash"))
            groups.setdefault(key, []).append((node, e))
    if not groups:
        errors.append("no Core datagrams")
    for key, entries in groups.items():
        stages = Counter(e["stage"] for _, e in entries)
        if stages != Counter({1:1, 2:1, 3:1, 4:1, 5:1}):
            errors.append(f"Core/UDP chain incomplete for {key}: {dict(stages)}")
            continue
        source = [n for n,e in entries if e["stage"] in (1,2)]
        destination = [n for n,e in entries if e["stage"] in (3,4,5)]
        if len(set(source)) != 1 or len(set(destination)) != 1 or source[0] == destination[0]:
            errors.append(f"Core/UDP node mismatch for {key}")
    if any(d["app_rc"] for d in nodes.values()):
        errors.append("wireless application did not complete")
    # A failed transmission can still have a complete observed trace.
    # This verdict covers only the identified path and its terminal outcome.
    integrity_errors = list(identity_errors)
    # Validate every send and every observed receive against its Core identity.
    # A missing receive is legitimate only when the identified TX terminates
    # in failure. It remains a delivery failure in the separate verdict.
    addresses = {"A": 0x55494d0000000001, "B": 0x55494d0000000002}
    failure_events = []
    for node, data in nodes.items():
        by_id = {}
        for e in data["core"]:
            if e["stage"] in (6, 7, 8):
                failure_events.append(dict(node=node, **e))
            if e["stage"] in (7, 8):
                # No valid message ID exists on failed receive or Core send.
                if not e.get("rc") or (e["stage"] == 7 and not e.get("errno")):
                    integrity_errors.append(f"{node}: invalid failure status")
                integrity_errors.append(f"{node}: unattributed failure stage {e['stage']}")
                continue
            key = tuple(e[k] for k in ("src","dst","gen","seq","hash"))
            by_id.setdefault(key, []).append(e)
        for key, entries in by_id.items():
            stages = Counter(e["stage"] for e in entries)
            if stages[1] or stages[2] or stages[6]:
                if stages not in (Counter({1:1,2:1}), Counter({1:1,6:1})) or key[0] != addresses[node] or key[1] != addresses["B" if node == "A" else "A"]:
                    integrity_errors.append(f"{node}: invalid local send stages {key}")
                    continue
                by_stage = {e["stage"]:e for e in entries}
                one, two = by_stage[1], by_stage[2] if 2 in by_stage else by_stage[6]
                if one["i"] >= two["i"]:
                    integrity_errors.append(f"{node}: invalid local send order {key}")
                if 6 in by_stage:
                    if one["len"] + 56 != two["len"] or one.get("rc") != 0 or two.get("rc", 0) >= 0 or not two.get("errno"):
                        integrity_errors.append(f"{node}: invalid failed send {key}")
                    continue
                if one["len"] + 56 != two["len"] or two.get("rc") != two["len"] or one.get("rc") != 0 or two.get("errno") != 0 or not two.get("framehash"):
                    integrity_errors.append(f"{node}: invalid send status or length {key}")
                matching = [f for f in frames if f["node"] == node and f["message_id"] == list(key[:4])]
                if len(matching) != 1:
                    integrity_errors.append(f"{node}: send lacks unique FRAG1 {key}")
                else:
                    f = matching[0]
                    tx = [e for e in data["radio_events"] if e["kind"] == 11 and e["attempt"] == f["attempt"]]
                    terminal = any(e["kind"] in (13,15) for e in data["radio_events"] if e["attempt"] == f["attempt"])
                    if len(tx) != 1 or not terminal:
                        integrity_errors.append(f"{node}: send lacks terminal TX {key}")
            else:
                if stages != Counter({3:1,4:1,5:1}) or key[1] != addresses[node]:
                    integrity_errors.append(f"{node}: incomplete receive stages {key}")
                    continue
                by_stage = {e["stage"]:e for e in entries}
                if not by_stage[3]["i"] < by_stage[4]["i"] < by_stage[5]["i"]:
                    integrity_errors.append(f"{node}: invalid local receive order {key}")
                if by_stage[3].get("framehash") != by_stage[4].get("framehash") or by_stage[3]["len"] != by_stage[4]["len"] or by_stage[5]["len"] + 56 != by_stage[4]["len"] or any(by_stage[k].get("rc") != 0 for k in (4,5)) or by_stage[3].get("rc") != by_stage[3]["len"] or by_stage[3].get("errno") != 0:
                    integrity_errors.append(f"{node}: invalid receive status or length {key}")
                other = nodes["B" if node == "A" else "A"]["core"]
                sends = [e for e in other if e["stage"] == 2 and tuple(e[k] for k in ("src","dst","gen","seq","hash")) == key]
                if len(sends) != 1 or sends[0].get("framehash") != by_stage[3].get("framehash") or sends[0]["len"] != by_stage[3]["len"]:
                    integrity_errors.append(f"{node}: receive lacks unique matching send {key}")
    if len(nodes) != 2 or not any(e["stage"] == 1 for d in nodes.values() for e in d["core"]):
        integrity_errors.append("missing node or Core send")
    for node, data in nodes.items():
        raw = a if node == "A" else b
        m = re.search(r"C1B_TRACE_BEGIN capacity=(\d+) peak=(\d+) dropped=(\d+) count=(\d+) rc=(-?\d+)", raw)
        end = re.search(r"C1B_TRACE_END count=(\d+) dropped=(\d+)", raw)
        if not m or not end:
            integrity_errors.append(f"{node}: missing Core ring boundary")
        else:
            cap, peak, dropped, count, rc = map(int, m.groups())
            if dropped or int(end[2]) or count != int(end[1]) or not count <= peak <= cap or len(data["core"]) != count:
                integrity_errors.append(f"{node}: incomplete Core ring")
        if data["dropped"] or len(data["radio_events"]) != data["peak"]:
            integrity_errors.append(f"{node}: incomplete radio ring")
    for f in frames:
        node = f["node"]
        peer = "B" if node == "A" else "A"
        ev = nodes[node]["radio_events"]
        matching = [e for e in ev if e["kind"] == 11 and e["attempt"] == f["attempt"]]
        if len(matching) != 1:
            integrity_errors.append(f"{node}: ambiguous TX attempt")
            continue
        tx = matching[0]
        same = [e for e in ev if e["attempt"] == f["attempt"] and e["raw"] == tx["raw"]]
        outcome = [e for e in ev if e["attempt"] == f["attempt"] and e["kind"] in (11,12,13,14,15)]
        order = [e["kind"] for e in outcome]
        if order not in ([11,12,15], [11,13,14]) or any(
                e["raw"] != tx["raw"] for e in outcome if e["kind"] in (11,12,13,15)
        ) or any(not is_ack(e["raw"], f["dsn"]) for e in outcome if e["kind"] == 14):
            integrity_errors.append(f"{node}: invalid TX/ACK outcome order or identity")
        success = any(e["kind"] == 13 for e in same)
        failure = any(e["kind"] == 15 for e in same)
        if success == failure or failure and not any(e["kind"] == 12 for e in same):
            integrity_errors.append(f"{node}: missing or ambiguous terminal TX outcome")
        cca = [e for e in ev if e["channel"] == tx["channel"]]
        if not any(e["kind"] == 17 for e in cca) or not any(e["kind"] == 18 for e in cca) or not any(e["kind"] == 16 for e in cca):
            integrity_errors.append(f"{node}: missing CCA/CSMA observations")
        ack = [e for e in nodes[peer]["radio_events"] if e["kind"] == 1 and is_ack(e["raw"], f["dsn"])]
        tx_candidates = [e for e in ev if e["kind"] == 11 and len(e["raw"]) >= 6 and
                         bytes.fromhex(e["raw"])[2] == f["dsn"]]
        if len(ack) != 1 or len(tx_candidates) != 1:
            integrity_errors.append(f"{node}: ambiguous ACK generation association")
            continue
        pe = nodes[peer]["radio_events"]
        if success and any(e["raw"] != ack[0]["raw"] for e in outcome if e["kind"] == 14):
            integrity_errors.append(f"{node}: ACK RX differs from peer generated ACK")
        start = ack[0]["i"]
        following = [e for e in pe if e["i"] >= start]
        stop = next((e["i"] for e in following[1:] if e["kind"] == 1), 1 << 30)
        transaction = [e for e in following if e["i"] < stop]
        arm = [e for e in transaction if e["kind"] == 3 and e["raw"] == ack[0]["raw"]]
        submit = [e for e in transaction if e["kind"] == 2 and e["raw"] == ack[0]["raw"]]
        ack_events = [e for e in transaction if e["kind"] in (1,2,3,4,5)]
        if (len(arm) != 1 or len(submit) != 1 or
                any(e["raw"] != ack[0]["raw"] for e in ack_events if e["kind"] in (1,2,3)) or
                any(e["result"] != (1 if e["kind"] == 1 else 0)
                    for e in ack_events if e["kind"] in (1,2,4,5)) or
                any(e["result"] not in (0,1) for e in arm)):
            integrity_errors.append(f"{peer}: missing ACK submission or arm result")
        else:
            expected = [1,2,3,4,5] if arm[0]["result"] else [1,2,3]
            if [e["kind"] for e in ack_events] != expected:
                integrity_errors.append(f"{peer}: inconsistent ACK transaction order or arm outcome")
        if success and not any(e["kind"] == 14 and is_ack(e["raw"], f["dsn"]) for e in same + [e for e in ev if e["attempt"] == f["attempt"]]):
            integrity_errors.append(f"{node}: successful TX lacks ACK RX match")
    return dict(run_id=run_id, complete=not errors and not integrity_errors, trace_complete=not integrity_errors,
                integrity_errors=integrity_errors, failure_events=failure_events, errors=errors,
                associations=associations, fragments=fragments, nodes=nodes)

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("a", type=Path)
    p.add_argument("b", type=Path)
    p.add_argument("--run-id", required=True)
    args = p.parse_args()
    r = inspect(args.a.read_text(errors="replace"), args.b.read_text(errors="replace"), args.run_id)
    print(json.dumps(r, indent=2))
    raise SystemExit(not r["complete"])
