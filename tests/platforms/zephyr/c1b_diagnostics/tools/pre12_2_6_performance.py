#!/usr/bin/env python3
"""Aggregate local-clock measurements without treating failed exchanges as RTTs."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re

from pre12_2_5_perf import delta, distribution


def samples(text, passed):
    meta = re.search(r"C1B_PERF_META cap=(\d+) count=(\d+) lost=(\d+) hz=(\d+)", text)
    if not meta:
        return None
    cap, count, lost, hz = map(int, meta.groups())
    events = [(int(i), kind, int(seq), int(start), int(end), int(rc))
              for i, kind, seq, start, end, rc in re.findall(
                  r"C1B_PERF_EVENT i=(\d+) kind=(send|receive) seq=(\d+) "
                  r"start=(\d+) end=(\d+) rc=(-?\d+)", text)]
    complete = lost == 0 and len(events) == count and [x[0] for x in events] == list(range(count))
    if not complete or not hz:
        return dict(complete=False, capacity=cap, lost=lost)
    ms = lambda a, b: delta(a, b) * 1000 / hz
    sends = {seq: (start, end) for _, kind, seq, start, end, rc in events if kind == "send" and rc == 0}
    receives = {seq: start for _, kind, seq, start, _, _ in events if kind == "receive"}
    rtt = [ms(start, receives[seq + 1]) for seq, (start, _) in sends.items()
           if passed and seq + 1 in receives and ms(start, receives[seq + 1]) < 180000]
    return dict(complete=True, send_ms=[ms(a, b) for a, b in sends.values()], rtt_ms=rtt)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--build", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    args = p.parse_args()
    groups = {}
    roots = list(args.build.glob("*-screen")) + list(args.build.glob("repeat-*"))
    for root in sorted(roots):
        if not root.is_dir():
            continue
        files = [root / "results.json"] if (root / "results.json").exists() else sorted(root.glob("*/results.json"))
        buckets = defaultdict(lambda: dict(total=0, passed=0, missing_trace=0, send_ms=[], rtt_ms=[]))
        for f in files:
            for row in json.loads(f.read_text()):
                if "core_bytes" not in row:
                    continue
                size, seed, fault = row["core_bytes"] - 56, row["seed"], row["drop_ack"]
                bucket = buckets[f"{size + 56}B-fault{int(fault)}"]
                bucket["total"] += 1
                bucket["passed"] += int(row["passed"])
                for role in "AB":
                    log = f.parent / f"seed-{seed}-{size}" / f"{role}.uart.log"
                    result = samples(log.read_text(errors="replace"), row["passed"]) if log.exists() else None
                    if not result or not result["complete"]:
                        bucket["missing_trace"] += 1
                        continue
                    bucket["send_ms"].extend(result["send_ms"])
                    bucket["rtt_ms"].extend(result["rtt_ms"])
        if not buckets:
            continue
        groups[root.name] = {name: dict(total=b["total"], passed=b["passed"], missing_trace=b["missing_trace"],
                                         send_call_ms=distribution(b["send_ms"]), rtt_ms=distribution(b["rtt_ms"]))
                             for name, b in buckets.items()}
    args.output.write_text(json.dumps(groups, indent=2) + "\n")


if __name__ == "__main__":
    main()
