#!/usr/bin/env python3
"""Summarize bounded multi-node request trace prefixes."""
import argparse
import json
from pathlib import Path

from pre12_2_6_frame_correlation import frames
from pre12_2_6_request_trace import analyze


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--sender", type=int, default=3)
    parser.add_argument("--receiver", type=int, default=4)
    args = parser.parse_args()
    runs = {}
    for result in sorted(args.input.glob("mixed-*/result.json")):
        directory = result.parent
        texts = {int(p.name.split(".")[0][1:]): p.read_text(errors="replace")
                 for p in directory.glob("N*.uart.log")}
        nodes = {}
        for i, text in texts.items():
            trace = analyze(text)
            nodes[str(i)] = ({k: trace[k] for k in (
                "capacity", "count", "lost", "complete", "event_counts", "tx_results",
                "wait_results")} if trace else None)
        groups, _ = frames(texts[args.sender])
        _, received = frames(texts[args.receiver])
        examples = []
        for group in groups:
            results = [attempt["result"] for attempt in group["attempts"]]
            if any(result not in ("0", "unobserved") for result in results):
                examples.append(dict(hash=group["hash"], attempt_results=results,
                                     peer_prefix_hash_count=received[group["hash"]]))
        runs[directory.name] = dict(nodes=nodes, failed_group_examples=examples[:12])
    output = dict(sender=args.sender, receiver=args.receiver, runs=runs,
                  note="Traces may overflow. Hashes and attempt groups are candidates only. "
                       "Absence in a peer prefix does not prove non-reception.")
    args.output.write_text(json.dumps(output, indent=2) + "\n")


if __name__ == "__main__":
    main()
