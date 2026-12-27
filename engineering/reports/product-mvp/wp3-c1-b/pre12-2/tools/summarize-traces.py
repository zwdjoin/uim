#!/usr/bin/env python3
"""Summarize archived UART traces without treating missing traces as zero."""
import argparse
from collections import Counter
import gzip
import json
from pathlib import Path
import re

def read(path):
    with gzip.open(path, "rt", errors="replace") as f:
        return f.read()

def summarize(text):
    radio = re.findall(r"C1B_RADIO [^\n]*?event=(\w+) result=(-?\d+) bytes=([0-9a-f]*)", text)
    frag = re.findall(r"C1B_FRAG [^\n]*?dispatch=(\d+)[^\n]*?verdict=(-?\d+) outlen=(\d+)", text)
    core = re.findall(r"C1B_EVENT [^\n]*?stage=(\d+)[^\n]*? rc=(-?\d+)", text)
    events = Counter(name for name, _, _ in radio)
    arms = Counter(rc for name, rc, _ in radio if name == "ACK_ARM_RETURN")
    generated = [data[4:6] for name, _, data in radio
                 if name == "ACK_GENERATED" and len(data) >= 6]
    received = [data[4:6] for name, _, data in radio
                if name == "ACK_RX_COMPLETE" and len(data) >= 6]
    return {
        "result": re.findall(r"C1B_WIRELESS_RESULT[^\n]*", text),
        "radio": dict(events) if "C1B_RADIO_BEGIN" in text else None,
        "ack_arm_return": dict(arms) if "C1B_RADIO_BEGIN" in text else None,
        "ack_generated_dsn": generated, "ack_received_dsn": received,
        "radio_bounds": re.findall(r"C1B_RADIO_(?:BEGIN|END)[^\n]*", text),
        "fragments": {
            "frag1": sum(d == "192" for d, _, _ in frag),
            "fragn": sum(d == "224" for d, _, _ in frag),
            "completed": sum(v == "1" and int(n) > 0 for _, v, n in frag),
        } if "C1B_FRAG_BEGIN" in text else None,
        "fragment_bounds": re.findall(r"C1B_FRAG_(?:BEGIN|END)[^\n]*", text),
        "core_stages": dict(Counter(f"{s}:rc={r}" for s, r in core))
        if "C1B_TRACE_BEGIN" in text else None,
        "core_bounds": re.findall(r"C1B_TRACE_(?:BEGIN|END)[^\n]*", text),
    }

def main():
    p = argparse.ArgumentParser()
    p.add_argument("evidence", type=Path)
    p.add_argument("output", type=Path)
    args = p.parse_args()
    result = {}
    for folder in sorted(args.evidence.glob("runs-*")):
        runs = {}
        for run in sorted(folder.glob("run-*")):
            nodes = {}
            for role in "AB":
                path = run / (role + ".uart.log.gz")
                nodes[role] = summarize(read(path)) if path.exists() else None
            # Matching DSNs alone is ambiguous after wrap or retransmission.
            matches = {}
            for sender, receiver in (("A", "B"), ("B", "A")):
                if nodes[sender] and nodes[receiver]:
                    matches[sender + "_to_" + receiver] = dict(
                        Counter(nodes[sender]["ack_received_dsn"])
                        & Counter(nodes[receiver]["ack_generated_dsn"]))
            runs[run.name] = {"nodes": nodes, "candidate_dsn_matches": matches}
        result[folder.name] = runs
    args.output.write_text(json.dumps(result, indent=2) + "\n")

if __name__ == "__main__":
    main()
