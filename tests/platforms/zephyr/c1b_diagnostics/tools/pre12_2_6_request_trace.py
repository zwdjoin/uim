#!/usr/bin/env python3
"""Summarize bounded request traces. RX events have no request identity."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re

from pre12_2_5_perf import delta, distribution

NAMES = {1: "request", 2: "accepted", 3: "rejected", 4: "wait_begin", 5: "wait_end",
         6: "rx_done", 7: "rx_failed", 8: "ack_start", 9: "tx_result",
         10: "length_dsn", 11: "tx_hash", 12: "rx_hash"}


def analyze(text):
    meta = re.search(r"C1B_REQUEST_TRACE cap=(\d+) count=(\d+) lost=(\d+) hz=(\d+)", text)
    if not meta:
        return None
    cap, count, lost, hz = map(int, meta.groups())
    events = [tuple(map(int, x)) for x in re.findall(
        r"C1B_REQUEST_EVENT i=(\d+) kind=(\d+) id=(\d+) cycle=(\d+) value=(-?\d+)", text)]
    complete = lost == 0 and len(events) == count and [e[0] for e in events] == list(range(count))
    requests, kinds, states, waits, rejected = {}, Counter(), Counter(), [], []
    results, tx_hash, rx_hash = Counter(), Counter(), Counter()
    for i, kind, ident, cycle, value in events:
        kinds[NAMES.get(kind, str(kind))] += 1
        if kind == 1:
            requests[ident] = {"start": cycle}
        elif kind in (2, 3):
            states[f"{NAMES[kind]}:{value}"] += 1
            if kind == 3:
                rejected.append({"id": ident, "event_index": i, "sampled_state": value})
        elif kind == 9:
            results[str(value)] += 1
        elif kind == 11:
            tx_hash[str(value & 0xffffffff)] += 1
        elif kind == 12:
            rx_hash[str(value & 0xffffffff)] += 1
        elif kind == 4 and ident in requests:
            requests[ident]["wait"] = cycle
        elif kind == 5 and ident in requests and "wait" in requests[ident] and hz:
            waits.append({"id": ident, "ms": delta(requests[ident]["wait"], cycle)*1000/hz,
                          "result": value})
    for item in rejected:
        i = item["event_index"]
        item["neighbor_events"] = [dict(index=j, kind=NAMES.get(k, str(k)), id=n, cycle=c, value=v)
                                   for j, k, n, c, v in events[max(0, i-3):min(len(events), i+5)]]
    return dict(capacity=cap, count=count, lost=lost, complete=complete, event_counts=dict(kinds),
                sampled_states=dict(states), tx_results=dict(results), tx_hashes=dict(tx_hash),
                rx_hashes=dict(rx_hash), wait_ms=distribution([x["ms"] for x in waits]),
                wait_results=dict(Counter(str(x["result"]) for x in waits)),
                rejected_examples=rejected[:12])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--input", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    args = p.parse_args()
    data = {str(f.relative_to(args.input)): analyze(f.read_text(errors="replace"))
            for f in sorted(args.input.rglob("*.uart.log"))}
    args.output.write_text(json.dumps(data, indent=2) + "\n")


if __name__ == "__main__":
    main()
