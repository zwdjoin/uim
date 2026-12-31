#!/usr/bin/env python3
"""Summarize bounded, instrumented multi-node samples without inferring missing events."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
from pre12_2_6_collect import mac_summary


def fields(text, prefix):
    line = re.search(r"^" + re.escape(prefix) + r" ([^\r\n]+)", text, re.M)
    return {k: int(v) for k, v in re.findall(r"(\w+)=(-?\d+)", line[1])} if line else None


def fragment_verdicts(text):
    meta = fields(text, "C1B_REASS_META")
    if not meta:
        return None
    counts = Counter()
    for dispatch, verdict in re.findall(r"C1B_REASS i=\d+ dispatch=(\d+) .*?verdict=(-?\d+)", text):
        if int(dispatch) in (0xc0, 0xe0):
            counts[f"dispatch_{dispatch}_verdict_{verdict}"] += 1
    return dict(counts)


def summarize(build):
    result = {}
    for root in sorted(build.glob("multi-results-event-direct-*-pool-rxthread-window-observe")):
        rows = []
        for f in sorted(root.glob("*/result.json")):
            run = json.loads(f.read_text())
            for node, values in run["nodes"].items():
                uart = f.parent / f"N{node}.uart.log"
                if not uart.exists():
                    continue
                text = uart.read_text(errors="replace")
                rows.append(dict(case=run["case"]["name"], seed=run["seed"], node=node,
                    valid=run.get("valid_run", True) and run.get("returncode") == 0,
                    delivered=values.get("delivered"), mac=mac_summary(text),
                    pool=fields(text, "C1B_POOL_META"), reass=fields(text, "C1B_REASS_META"),
                    fragment_verdicts=fragment_verdicts(text),
                    network=fields(text, "C1B_NET_STATS")))
        result[root.name] = rows
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--build", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    a = p.parse_args()
    a.output.write_text(json.dumps(summarize(a.build), indent=2) + "\n")


if __name__ == "__main__":
    main()
