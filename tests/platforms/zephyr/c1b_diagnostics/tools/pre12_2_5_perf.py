#!/usr/bin/env python3
"""Summarize bounded local-clock application observations from PRE12.2.5 UART."""
import argparse
import json
import math
import re
from pathlib import Path


def distribution(values):
    values = sorted(values)
    if not values:
        return {"count": 0}
    def percentile(p):
        return values[max(0, math.ceil(p * len(values)) - 1)]
    return dict(count=len(values), min=values[0], mean=sum(values) / len(values),
                p50=percentile(.50), p90=percentile(.90), p95=percentile(.95),
                p99=percentile(.99), max=values[-1])


def delta(start, end):
    return (end - start) & 0xffffffff


def summarize(text, alternating, core_bytes):
    meta = re.search(r"C1B_PERF_META cap=(\d+) count=(\d+) lost=(\d+) hz=(\d+) "
                     r"begin=(\d+) end=(\d+) stats_rc=(-?\d+),(-?\d+) "
                     r"active_before=(\d+) active_after=(\d+) "
                     r"idle_before=(\d+) idle_after=(\d+)", text)
    if not meta:
        raise ValueError("missing performance metadata")
    cap, count, lost, hz, begin, end, rc1, rc2, active1, active2, idle1, idle2 = map(int, meta.groups())
    events = [(int(i), kind, int(seq), int(start), int(stop), int(rc))
              for i, kind, seq, start, stop, rc in re.findall(
                  r"C1B_PERF_EVENT i=(\d+) kind=(send|receive) seq=(\d+) "
                  r"start=(\d+) end=(\d+) rc=(-?\d+)", text)]
    complete = lost == 0 and count == len(events) and [e[0] for e in events] == list(range(count))
    sends = {seq: (start, stop) for _, kind, seq, start, stop, rc in events if kind == "send" and rc == 0}
    receives = {seq: start for _, kind, seq, start, _, _ in events if kind == "receive"}
    ms = lambda ticks: ticks * 1000 / hz
    # Alternating initiator matches same sequence. The responder and simultaneous
    # peers match their send to the next receive. This assumes the test's echo loop.
    role_a = "C1B_NODE role=A" in text
    shift = 0 if alternating and role_a else 1
    session_valid = bool(re.search(r"C1B_WIRELESS_RESULT done=1 failed=0 status=0 received=20", text))
    rtts = [ms(delta(start, receives[seq + shift])) for seq, (start, _) in sends.items()
            if session_valid and seq + shift in receives and delta(start, receives[seq + shift]) < hz * 180]
    processing = []
    for seq, (start, _) in sends.items():
        preceding = seq if alternating and not role_a else seq - 1
        if session_valid and preceding in receives:
            t = delta(receives[preceding], start)
            if t < hz * 180:
                processing.append(ms(t))
    duration = delta(begin, end) / hz
    active, idle = active2 - active1, idle2 - idle1
    return dict(session_valid=session_valid, complete=complete, capacity=cap, count=count, lost=lost, hz=hz,
                duration_s=duration, received=len(receives), sent=len(sends),
                failed_sends=sum(rc != 0 for _, kind, _, _, _, rc in events if kind == "send"),
                api_send_ms=distribution([ms(delta(a, b)) for a, b in sends.values()]),
                echo_round_trip_ms=distribution(rtts),
                receive_to_send_ms=distribution(processing),
                delivered_core_bytes_per_s=len(receives) * core_bytes / duration if duration else None,
                scheduler_active_s=active / hz if rc1 == rc2 == 0 else None,
                scheduler_idle_s=idle / hz if rc1 == rc2 == 0 else None,
                scheduler_active_fraction=active / (active + idle) if active + idle > 0 else None)


def jain(values):
    return sum(values) ** 2 / (len(values) * sum(v*v for v in values)) if any(values) else None


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("--core-bytes", type=int, required=True)
    p.add_argument("--alternating", action="store_true")
    a = p.parse_args()
    nodes = {r: summarize((a.directory / f"{r}.uart.log").read_text(errors="replace"),
                          a.alternating, a.core_bytes) for r in "AB"}
    rates = [nodes[r]["delivered_core_bytes_per_s"] for r in "AB"]
    print(json.dumps(dict(nodes=nodes, jain_throughput=jain(rates)), indent=2))
