#!/usr/bin/env python3
"""Count model trace events. ACK DSN matching is an offline candidate correlation."""
import collections
import csv
import json
import sys
from pathlib import Path


def summarize(path):
    hashes, pending, last_tx, requests = {}, {}, {}, {}
    counts = collections.Counter()
    with path.open() as stream:
        for row in csv.DictReader(stream):
            kind, machine = int(row['kind']), row['machine']
            a, b, c, d = (int(row[key]) for key in ('a', 'b', 'c', 'd'))
            if kind == 404:
                frame_type = b & 7
                hashes[d] = (frame_type, c)
                last_tx[machine] = (frame_type, c)
                counts[f'tx_type_{frame_type}'] += 1
                if frame_type == 1 and b & 32:
                    requests[machine] = c
                    counts['ack_requested_tx'] += 1
            elif kind == 400:
                counts[f'rx_state_{a}'] += 1
                if a == 3 and d == 0:
                    pending[machine] = hashes.get(c)
            elif kind == 407 and a == 12:
                counts['crc_ok'] += 1
                frame = pending.pop(machine, None)
                if frame and frame[0] == 2:
                    counts['ack_rx_crc_ok'] += 1
                    if requests.get(machine) == frame[1]:
                        counts['ack_dsn_match_candidate'] += 1
            elif kind == 407 and a == 13:
                counts['crc_error'] += 1
            elif kind == 407 and a == 3 and c == 10:
                counts['tx_end'] += 1
                if last_tx.get(machine, (None,))[0] == 2:
                    counts['ack_tx_end'] += 1
            elif kind == 509:
                counts['injected_ack_drop'] += 1
    return dict(counts)


if __name__ == '__main__':
    paths = [Path(arg) for arg in sys.argv[1:]]
    if not paths:
        sys.exit('Pass one or more extracted trace CSV files')
    print(json.dumps({p.name: summarize(p) for p in paths}, indent=2, sort_keys=True))
