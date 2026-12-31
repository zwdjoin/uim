#!/usr/bin/env python3
"""Summarize recorded PRE12.2.4 UART events without inferring missing events."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re

from pre12_2_4_causal_analyze import parse, correlate


def indices_complete(text, prefix, count):
    """Require every recorded event index exactly once, in dump order."""
    indices = [int(i) for i in re.findall(r"^" + re.escape(prefix) + r" i=(\d+)", text, re.M)]
    return indices == list(range(count))


def summarize_pair(directory):
    raw = {r: (directory / f"{r}.uart.log").read_text(errors="replace") for r in "AB"}
    parsed = {r: parse(raw[r]) for r in "AB"}
    out = {}
    for role, peer in (("A", "B"), ("B", "A")):
        radio, mac, radio_complete = parsed[role]
        text = raw[role]
        frag = [tuple(map(int, m)) for m in re.findall(
            r"C1B_FRAG i=\d+ cycle=\d+ dispatch=(\d+) size=(\d+) tag=(\d+) offset=(\d+) len=(\d+) verdict=(-?\d+) outlen=(\d+)", text)]
        mb = re.search(r"C1B_MAC_BEGIN capacity=(\d+) peak=(\d+) count=(\d+) lost=(\d+)", text)
        fb = re.search(r"C1B_FRAG_BEGIN capacity=(\d+) peak=(\d+) count=(\d+) dropped=(\d+)", text)
        rb = re.search(r"C1B_RADIO_BEGIN capacity=(\d+) count=(\d+) dropped=(\d+)", text)
        me = re.search(r"C1B_MAC_END count=(\d+) lost=(\d+)", text)
        fe = re.search(r"C1B_FRAG_END count=(\d+) dropped=(\d+)", text)
        frag_lines = len(frag)
        mac_ok = bool(mb and me and int(mb[2]) == int(mb[3]) == int(me[1]) == len(mac)
                      and int(mb[4]) == int(me[2]) == 0)
        frag_ok = bool(fb and fe and int(fb[2]) == int(fb[3]) == int(fe[1]) == frag_lines
                       and int(fb[4]) == int(fe[2]) == 0)
        radio_complete = (radio_complete and bool(rb) and int(rb[2]) == len(radio)
                          and int(rb[3]) == 0 and indices_complete(text, "C1B_RADIO", len(radio)))
        mac_ok = mac_ok and indices_complete(text, "C1B_MAC", len(mac))
        frag_ok = frag_ok and indices_complete(text, "C1B_FRAG", frag_lines)
        out[role] = {
            "radio_complete": radio_complete, "mac_complete": mac_ok, "frag_complete": frag_ok,
            "radio_capacity_count_dropped": list(map(int, rb.groups())) if rb else None,
            "mac_capacity_peak_count_lost": list(map(int, mb.groups())) if mb else None,
            "frag_capacity_peak_count_dropped": list(map(int, fb.groups())) if fb else None,
            "radio_events": dict(Counter(e["name"] for e in radio)),
            "cca_results": dict(Counter(str(c) for k, a, b, c, d in mac if k == 3)),
            "nb_be": dict(Counter(f"{a}/{b}" for k, a, b, c, d in mac if k == 3)),
            "backoff_requested_us": sum(c for k, a, b, c, d in mac if k == 6),
            "backoff_elapsed_cycles": sum(d for k, a, b, c, d in mac if k == 6),
            "fragment_dispatch": dict(Counter(str(x[0]) for x in frag)),
            "reassembly_completed": sum(x[6] > 0 for x in frag),
            "fragment_records": frag,
            "frame_groups": correlate(radio, parsed[peer][0]),
        }
    return out


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    print(json.dumps(summarize_pair(p.parse_args().directory), indent=2))
