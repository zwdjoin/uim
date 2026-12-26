#!/usr/bin/env python3
"""Check PRE6 UART results. Robot exit status only indicates capture completion."""
import argparse
import re
from pathlib import Path

ORIGINAL = {"disabled", "enabled_exact", "no_control", "one_byte_control",
            "short_header", "header_only", "short_payload", "extra_control",
            "empty_datagram", "short_data", "zero_data", "peek_then_receive"}
EXTRA = {"exact_length", "prefilled_pktinfo", "oversized_header", "undersized_header", "occupied_short_control"}

def main():
    p = argparse.ArgumentParser()
    p.add_argument("uart", type=Path)
    p.add_argument("--before", action="store_true")
    args = p.parse_args()
    text = args.uart.read_text()
    rows = re.findall(r"C1B_ANCILLARY case=(\w+) enabled=(\d+) sent=(\d+) recv=(\d+) input_control=(\d+) output_control=(\d+) flags=(\d+) ctrunc=(\d+) guard_changed=(\d+) errno=(\d+)", text)
    parses = re.findall(r"C1B_ANCILLARY_PARSE case=(\w+) result=(-?\d+)", text)
    assert len(rows) == len(ORIGINAL | EXTRA) and {r[0] for r in rows} == ORIGINAL | EXTRA
    assert len(parses) == len(rows) and len(dict(parses)) == len(rows)
    for name, enabled, sent, recv, size, out, flags, ctrunc, guard, err in rows:
        assert int(err) == 0
        if args.before and name == "short_payload":
            assert (int(flags), int(ctrunc), int(guard), int(size)) == (0, 0, 1, 35)
        elif args.before and name == "occupied_short_control":
            assert (int(ctrunc), int(guard)) == (0, 1)
        else:
            assert int(guard) == 0, name
        expected = 0 if name in {"enabled_exact", "exact_length", "extra_control",
                                  "empty_datagram", "short_data", "zero_data",
                                  "peek_then_receive"} else -1
        assert int(dict(parses)[name]) == expected, name
        if name in {"short_payload", "short_header", "header_only", "one_byte_control",
                    "oversized_header", "undersized_header", "occupied_short_control"} and not (
                        args.before and name in {"short_payload", "occupied_short_control"}):
            assert int(ctrunc) == 1, name
    assert "C1B_ANCILLARY_IPV4 recv=14 flags=0 control=32 short=0 guard=0" in text
    if not args.before:
        assert "C1B_ANCILLARY_IPV4 recv=14 flags=8 control=27 short=1 guard=0" in text
    assert "C1B_ANCILLARY_PARSER synthetic=PASS cases=8" in text
    assert ("SUITE FAIL" in text and "pass = 17, fail = 3" in text) if args.before else (
        "SUITE PASS" in text and "pass = 20, fail = 0" in text)
    print("PRE6 UART verified", "before" if args.before else "after")

if __name__ == "__main__":
    main()
