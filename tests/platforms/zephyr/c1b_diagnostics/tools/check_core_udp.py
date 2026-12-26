#!/usr/bin/env python3
"""Validate the test image's trace by identity and frame hash, never by time."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re

A, B = 0x55494d0000000001, 0x55494d0000000002
FIELDS = re.compile(r"(\w+)=(-?[0-9a-f]+)")

def validate(text, run_id, expected=5):
    errors, groups = [], defaultdict(list)
    begin = re.search(r"C1B_TRACE_BEGIN capacity=(\d+) peak=(\d+) dropped=(\d+) count=(\d+) rc=(-?\d+)", text)
    end = re.search(r"C1B_TRACE_END count=(\d+) dropped=(\d+)", text)
    if text.count("C1B_TRACE_BEGIN") != 1 or text.count("C1B_TRACE_END") != 1:
        return {"run_id": run_id, "errors": ["missing or duplicate trace boundary"]}
    if not begin or not end:
        return {"run_id": run_id, "errors": ["missing trace boundary"]}
    capacity, peak, dropped, count, rc = map(int, begin.groups())
    if dropped or int(end[2]) or rc or count != int(end[1]) or not count <= peak <= capacity:
        errors.append("invalid ring summary or unsuccessful application")
    events = []
    failures = []
    for line in text.splitlines():
        if not line.startswith("C1B_EVENT "):
            continue
        d = dict(FIELDS.findall(line))
        try:
            for k in ("i", "cycle", "stage", "src", "dst", "gen", "seq", "len",
                      "hash", "framehash", "rc", "errno", "localport", "peerport"):
                d[k] = int(d[k])
        except (KeyError, ValueError):
            errors.append("malformed event")
            continue
        events.append(d)
        if d["stage"] in (6, 7, 8):
            failures.append(d)
        if (d["src"], d["dst"]) not in ((A, B), (B, A)):
            continue
        key = tuple(d[k] for k in ("src", "dst", "gen", "seq", "hash"))
        groups[key].append(d)
    if len(events) != count or [e["i"] for e in events] != list(range(count)):
        errors.append("missing or duplicate ring entries")
    directions = defaultdict(int)
    records = []
    for key, items in groups.items():
        stages = defaultdict(list)
        for e in items:
            stages[e["stage"]].append(e)
        if set(stages) != {1, 2, 3, 4, 5} or any(len(v) != 1 for v in stages.values()):
            errors.append(f"missing or duplicate stages {key}: {sorted(stages)}")
            continue
        a, tx, rx, deliver, receive = (stages[i][0] for i in range(1, 6))
        if not (a["i"] < tx["i"] and rx["i"] < deliver["i"] < receive["i"]):
            errors.append(f"invalid local stage order {key}")
        if any(e["rc"] != 0 for e in (a, deliver, receive)):
            errors.append(f"Core status failed {key}")
        if tx["rc"] != tx["len"] or rx["rc"] != rx["len"] or tx["errno"] or rx["errno"]:
            errors.append(f"socket status failed {key}")
        if not (tx["len"] == rx["len"] == deliver["len"] == a["len"] + 56 == receive["len"] + 56):
            errors.append(f"length mismatch {key}")
        if not (tx["framehash"] == rx["framehash"] == deliver["framehash"] != 0):
            errors.append(f"frame hash mismatch {key}")
        if not all(re.fullmatch(r"[0-9a-f]{32}", e.get(k, ""))
                   for e in (tx, rx) for k in ("local", "peer")):
            errors.append(f"invalid IPv6 endpoint {key}")
        if not (tx["localport"] == rx["peerport"] != 0 and
                tx["peerport"] == rx["localport"] != 0 and
                tx.get("local") == rx.get("peer") and tx.get("peer") == rx.get("local")):
            errors.append(f"endpoint mismatch {key}")
        directions[key[0]] += 1
        records.append({"node_source": "A" if key[0] == A else "B",
                        "node_destination": "B" if key[0] == A else "A",
                        "datagram_id": f"{key[0]:016x}/{key[2]}/{key[3]}/{tx['framehash']:08x}",
                        "message_id": list(key[:4]), "payload_hash_fnv1a32": key[4],
                        "length": tx["len"], "sendto": tx["rc"], "recvfrom": rx["rc"],
                        "deliver_at": deliver["rc"], "stages": [stages[i][0]["i"] for i in range(1, 6)]})
    if directions[A] != expected or directions[B] != expected:
        errors.append(f"expected {expected} exchanges, got {dict(directions)}")
    # The test peer echoes payload unchanged. Reject ambiguous hash matches.
    for src in (A, B):
        hashes = [k[4] for k in groups if k[0] == src]
        if len(set(hashes)) != len(hashes):
            errors.append("ambiguous echo payload hash")
    if {k[4] for k in groups if k[0] == A} != {k[4] for k in groups if k[0] == B}:
        errors.append("reply payload hashes do not match requests")
    return {"run_id": run_id, "capacity": capacity, "peak": peak,
            "dropped": dropped, "count": count, "errors": errors,
            "failure_events": failures, "datagrams": records}

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("uart_log", type=Path)
    p.add_argument("--run-id", required=True)
    args = p.parse_args()
    result = validate(args.uart_log.read_text(errors="replace"), args.run_id)
    print(json.dumps(result, indent=2))
    raise SystemExit(bool(result["errors"]))
