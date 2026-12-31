#!/usr/bin/env python3
"""Summarize local stage observations. IDs are local to a single test firmware."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
from pre12_2_5_perf import delta, distribution


def summarize(text):
    m = re.search(r"C1B_STAGE_META cap=(\d+) count=(\d+) lost=(\d+) hz=(\d+) (?:timer_announcements|rtc_irq)=(\d+)", text)
    if not m:
        return {"complete": False, "reason": "missing stage metadata"}
    cap, count, lost, hz, irq = map(int, m.groups())
    events = [tuple(map(int, x)) for x in re.findall(
        r"C1B_STAGE i=(\d+) cycle=(\d+) kind=(\d+) id=(\d+) value=(-?\d+)", text)]
    complete = not lost and len(events) == count and [e[0] for e in events] == list(range(count))
    spans = {"channel_access": (1, 2), "sleep_backoff": (3, 4), "busy_backoff": (5, 6),
             "cca_request_return": (7, 8), "cca_execution": (7, (9, 10)), "tx_request_to_start": (11, 13),
             "tx_start_to_end": (13, 14), "tx_end_to_ack_or_timeout": (14, (15, 16)),
             "fragment_handler": (17, 18)}
    metrics, unmatched = {}, {}
    for name, (start, ends) in spans.items():
        ends = (ends,) if isinstance(ends, int) else ends
        pending, values, missing = {}, [], 0
        for _, cycle, kind, identity, value in events:
            if kind == start:
                pending[identity] = cycle
            elif kind in ends:
                if identity in pending:
                    values.append(delta(pending.pop(identity), cycle) * 1000 / hz)
                else:
                    missing += 1
        metrics[name] = distribution(values)
        unmatched[name] = missing + len(pending)
    # For fragmented datagrams, measure first observed fragment through the
    # NET_CONTINUE result. Tags are local to this single-peer test.
    first_fragment, fragment_times = {}, []
    for _, cycle, kind, identity, value in events:
        if identity > 65535:
            continue
        if kind == 17:
            first_fragment.setdefault(identity, cycle)
        elif kind == 18 and value == 1 and identity in first_fragment:
            fragment_times.append(delta(first_fragment.pop(identity), cycle) * 1000 / hz)
        elif kind == 18 and value == 2:
            first_fragment.pop(identity, None)
    metrics["fragment_completion"] = distribution(fragment_times)
    counts = Counter(str(e[2]) for e in events)
    return dict(complete=complete, capacity=cap, count=count, lost=lost, hz=hz,
                timer_announcements=irq, stage_ms=metrics, unmatched=unmatched, event_counts=counts)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("uart", type=Path)
    a = p.parse_args()
    print(json.dumps(summarize(a.uart.read_text(errors="replace")), indent=2))
