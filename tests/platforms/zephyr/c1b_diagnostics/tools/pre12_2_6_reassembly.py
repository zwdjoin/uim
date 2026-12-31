#!/usr/bin/env python3
"""Summarize bounded test-only reassembly traces without inferring RF causality."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re


def summarize(text):
    meta = re.search(r"C1B_REASS_META cap=(\d+) count=(\d+) lost=(\d+) ok=(\d+) continue=(\d+) drop=(\d+)", text)
    if not meta:
        return None
    cap, count, lost, ok, complete, drop = map(int, meta.groups())
    rows = [tuple(map(int, row)) for row in re.findall(
        r"C1B_REASS i=(\d+) dispatch=(\d+) size=(\d+) tag=(\d+) offset=(\d+) hdr=(\d+) verdict=(-?\d+)", text)]
    valid = len(rows) == count and [r[0] for r in rows] == list(range(count)) and lost == 0
    groups = defaultdict(list)
    for _, dispatch, size, tag, offset, hdr, verdict in rows:
        if dispatch in (0xc0, 0xe0) and hdr >= (5 if dispatch == 0xe0 else 4):
            groups[(size, tag)].append(dict(dispatch=dispatch, offset=offset, verdict=verdict))
    return dict(capacity=cap, recorded=count, lost=lost, complete_trace=valid,
                verdict_counts=dict(Counter(str(r[-1]) for r in rows)),
                verdict_values=dict(ok=ok, complete=complete, drop=drop),
                fragment_groups=[dict(size=size, tag=tag, events=events,
                    completed=any(e["verdict"] == complete for e in events))
                    for (size, tag), events in sorted(groups.items())])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    results = {}
    for path in sorted(args.build.glob("multi-results-*reass-cache*/mixed-*/N*.uart.log")):
        results[str(path.relative_to(args.build))] = summarize(path.read_text(errors="replace"))
    args.output.write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
