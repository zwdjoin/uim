#!/usr/bin/env python3
"""Aggregate multi-node results with local-clock scheduling delays and explicit validity."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
from pre12_2_5_perf import delta, distribution, jain


def timings(text, recovery_ms):
    meta = re.search(r"C1B_MULTI_META .*?hz=(\d+) begin=(\d+)", text)
    if not meta or not int(meta[1]):
        return [], []
    hz, begin = map(int, meta.groups())
    sends = re.findall(r"C1B_MULTI_SEND seq=(\d+) scheduled_ms=(\d+) start=(\d+) end=(\d+) rc=(-?\d+)", text)
    waits, calls = [], []
    for seq, scheduled, start, end, _ in sends:
        seq, scheduled, start, end = map(int, (seq, scheduled, start, end))
        wait = delta(begin, start) * 1000 / hz - scheduled - (recovery_ms if seq >= 15 else 0)
        waits.append(wait)
        calls.append(delta(start, end) * 1000 / hz)
    return waits, calls


def summarize(build):
    groups = {}
    for root in sorted(build.glob("multi-results-*")):
        buckets = defaultdict(list)
        for file in sorted(root.glob("*/result.json")):
            row = json.loads(file.read_text())
            buckets[row["case"]["name"]].append((file, row))
        if not buckets:
            continue
        groups[root.name] = {}
        for case, entries in buckets.items():
            valid = [(file, row) for file, row in entries if row.get("returncode") == 0
                     and row.get("valid_run", True)
                     and all(n.get("complete_trace") for n in row["nodes"].values())]
            full = sum(all(n.get("delivered") == 20 for n in r["nodes"].values()) for _, r in valid)
            waits, calls, fairness, rates, node_stats = [], [], [], [], defaultdict(list)
            for file, row in valid:
                nodes = row["nodes"]
                sizes = row["case"]["sizes"]
                ratios = [n["delivered"] / 20 for n in nodes.values()]
                if any(ratios):
                    fairness.append(jain(ratios))
                for idx, node in nodes.items():
                    uart = file.parent / f"N{idx}.uart.log"
                    if uart.exists():
                        w, c = timings(uart.read_text(errors="replace"), row["case"].get("recovery_ms", 0))
                        waits.extend(w)
                        calls.extend(c)
                    duration = node.get("window_elapsed_ms", 0) / 1000 or node.get("duration_s", 0)
                    if duration:
                        rates.append(node["delivered"] * sizes[int(idx)-1] / duration)
                    node_stats[idx].append(dict(delivered=node["delivered"], missing=node["missing"],
                        max_consecutive_missing=node["max_consecutive_missing"],
                        send_errors=node.get("send_errors")))
            node_summary = {}
            for idx, values in node_stats.items():
                node_summary[idx] = dict(delivered=distribution([v["delivered"] for v in values]),
                    max_consecutive_missing=distribution([v["max_consecutive_missing"] for v in values]),
                    runs_with_at_least_5_consecutive_missing=sum(
                        v["max_consecutive_missing"] >= 5 for v in values),
                    send_errors=sum(v["send_errors"] or 0 for v in values))
            groups[root.name][case] = dict(total=len(entries), valid=len(valid), full=full,
                delivery_ratio_jain=distribution(fairness), node_bytes_per_s=distribution(rates),
                queue_wait_ms=distribution(waits), send_call_ms=distribution(calls),
                per_node=node_summary)
    return groups


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--build", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    a = p.parse_args()
    a.output.write_text(json.dumps(summarize(a.build), indent=2) + "\n")


if __name__ == "__main__":
    main()
