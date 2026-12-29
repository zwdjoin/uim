#!/usr/bin/env python3
"""Compare candidate frame hashes across two bounded request traces."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re

from pre12_2_6_request_trace import analyze


def frames(text):
    events = [tuple(map(int, x)) for x in re.findall(
        r"C1B_REQUEST_EVENT i=(\d+) kind=(\d+) id=(\d+) cycle=(\d+) value=(-?\d+)", text)]
    requests = {}
    received = Counter()
    duplicate_ids = set()
    for _, kind, ident, _, value in events:
        if kind == 11:
            if ident in requests and "hash" in requests[ident]:
                duplicate_ids.add(ident)
            requests.setdefault(ident, {"id": ident, "result": "unobserved"})["hash"] = value & 0xffffffff
        elif kind == 10:
            requests.setdefault(ident, {"id": ident, "result": "unobserved"}).update(
                length=value >> 8, dsn=value & 255)
        elif kind == 3 and ident in requests:
            requests[ident]["result"] = "rejected"
        elif kind == 9 and ident in requests:
            requests[ident]["result"] = str(value)
        elif kind == 12:
            received[value & 0xffffffff] += 1
    # Group adjacent attempts only. A repeated hash may be a different frame.
    groups = []
    for req in requests.values():
        if "hash" not in req or req["id"] in duplicate_ids:
            continue
        if not groups or groups[-1]["hash"] != req["hash"]:
            groups.append({"hash": req["hash"], "attempts": []})
        groups[-1]["attempts"].append(req)
    return groups, received


def correlate(sender, receiver):
    tx, _ = frames(sender)
    _, rx = frames(receiver)
    sender_complete = bool((analyze(sender) or {}).get("complete"))
    receiver_complete = bool((analyze(receiver) or {}).get("complete"))
    group_counts = Counter(g["hash"] for g in tx)
    for group in tx:
        group["same_hash_groups"] = group_counts[group["hash"]]
        group["peer_hash_observations"] = rx[group["hash"]] if receiver_complete else None
    return {"sender_trace_complete": sender_complete,
            "receiver_trace_complete": receiver_complete,
            "groups": tx,
            "note": "Hash observations are not uniquely attributable to an attempt; "
                    "node clocks and trace stop times may differ."}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path, help="directory containing A.uart.log and B.uart.log")
    args = p.parse_args()
    a, b = ((args.directory / (role + ".uart.log")).read_text(errors="replace") for role in "AB")
    print(json.dumps({"A_to_B": correlate(a, b), "B_to_A": correlate(b, a)}, indent=2))


if __name__ == "__main__":
    main()
