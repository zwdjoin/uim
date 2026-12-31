#!/usr/bin/env python3
"""Summarize recorded MAC events without treating absence of events as success."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re

EVENT = re.compile(r"C1B_MAC i=(\d+) cycle=(\d+) thread=(\d+) kind=(\d+) a=(-?\d+) b=(-?\d+) c=(-?\d+) d=(-?\d+)")
HEADER = re.compile(r"C1B_MAC_BEGIN capacity=(\d+) peak=(\d+) count=(\d+) lost=(\d+)")
END = re.compile(r"C1B_MAC_END count=(\d+) lost=(\d+)")

def summarize(path):
    text = path.read_text(errors="replace")
    header, end = HEADER.search(text), END.search(text)
    events = [tuple(map(int, m.groups())) for m in EVENT.finditer(text)]
    kinds = Counter(e[3] for e in events)
    counts = {
        "frame_results": Counter(str(e[5]) for e in events if e[3] == 5),
        "radio_tx_results": Counter(str(e[6]) for e in events if e[3] == 4),
        "cca_results": Counter(str(e[6]) for e in events if e[3] == 3),
        "cca_tx_results": Counter(str(e[6]) for e in events if e[3] == 13),
        "schedule_samples": Counter(f"scheduled={e[4]},state={e[5]},receiving={e[6]}" for e in events if e[3] == 14),
    }
    return {"file": str(path), "header": list(map(int, header.groups())) if header else None,
            "end": list(map(int, end.groups())) if end else None,
            "events": len(events), "kinds": dict(kinds),
            **{k: dict(v) for k, v in counts.items()}}

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("root", type=Path)
    args = p.parse_args()
    print(json.dumps([summarize(f) for f in sorted(args.root.rglob("*.uart.log"))],
                     indent=2, ensure_ascii=False))
