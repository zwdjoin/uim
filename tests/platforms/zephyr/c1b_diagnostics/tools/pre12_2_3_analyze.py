#!/usr/bin/env python3
"""Summarize filtered Renode traces. Correlations are candidates, not RF proof."""
import argparse
import collections
import csv
import json
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument("series", type=Path)
p.add_argument("output", type=Path)
a = p.parse_args()
results = json.loads((a.series / "results.json").read_text())
output = []
for run in results:
    path = a.series / run["label"] / "trace.csv"
    counts = collections.Counter()
    frames, pending, requested, last = {}, {}, {}, {}
    seen = collections.Counter()
    if path.exists():
        for row in csv.DictReader(path.open()):
            kind, machine = int(row["kind"]), row["machine"]
            x, y, z, w = (int(row[k]) for k in ("a", "b", "c", "d"))
            if kind == 404:
                typ = y & 7
                frames[w] = (typ, z)
                last[machine] = (typ, z)
                counts[f"tx_type_{typ}"] += 1
                if typ == 1 and y & 32:
                    requested[machine] = z
                    counts["ack_request_tx"] += 1
                    seen[(machine, z, w)] += 1
            elif kind == 400:
                counts[f"rx_notice_state_{x}"] += 1
                if x == 3 and w == 0:
                    pending[machine] = frames.get(z)
            elif kind == 407:
                if x == 12:
                    counts["crc_ok"] += 1
                    frame = pending.pop(machine, None)
                    if frame and frame[0] == 2:
                        counts["ack_rx_crc_ok_candidate"] += 1
                        if requested.get(machine) == frame[1]:
                            counts["ack_dsn_match_candidate"] += 1
                elif x == 13:
                    counts["crc_error"] += 1
                elif x == 17:
                    counts["cca_idle"] += 1
                elif x == 18:
                    counts["cca_busy"] += 1
                elif x == 3 and z == 10:
                    counts["tx_end"] += 1
                    if last.get(machine, (None,))[0] == 2:
                        counts["ack_tx_end_candidate"] += 1
            elif kind == 509:
                counts["injected_ack_drop"] += 1
    counts["repeated_data_tx_candidates"] = sum(n - 1 for n in seen.values() if n > 1)
    output.append({"label": run["label"], "passed": run["passed"], "counts": dict(counts)})
a.output.write_text(json.dumps(output, indent=2, sort_keys=True) + "\n")
