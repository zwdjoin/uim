#!/usr/bin/env python3
"""Summarize paired PRE12.2.4 traces without assuming ACKs have frame hashes."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re

RADIO = re.compile(r"C1B_RADIO i=(\d+) cycle=(\d+) attempt=(\d+).*?"
                   r"kind=(\d+) event=(\S+) result=(-?\d+) bytes=(\w*) len=(\d+) hash=(\d+)")
MAC = re.compile(r"C1B_MAC .*?kind=(\d+) a=(-?\d+) b=(-?\d+) c=(-?\d+) d=(-?\d+)")
END = re.compile(r"C1B_RADIO_END count=(\d+) dropped=(\d+)")


def parse(text):
    radio = []
    for m in RADIO.finditer(text):
        i, cycle, attempt, kind, name, result, data, length, digest = m.groups()
        radio.append(dict(i=int(i), cycle=int(cycle), attempt=int(attempt), kind=int(kind),
                          name=name, result=int(result), data=data, length=int(length),
                          digest=int(digest)))
    mac = [tuple(map(int, m.groups())) for m in MAC.finditer(text)]
    end = END.search(text)
    return radio, mac, bool(end and int(end[1]) == len(radio) and int(end[2]) == 0)


def frame_key(event):
    return event["length"], event["digest"], event["data"]


def correlate(sender, receiver):
    """A repeated frame is a group of attempts, never a uniquely paired ACK."""
    requests = defaultdict(list)
    for e in sender:
        if e["kind"] == 25 and len(e["data"]) >= 6 and int(e["data"][:2], 16) & 7 == 1:
            requests[frame_key(e)].append(e["attempt"])
    receives = Counter(frame_key(e) for e in receiver if e["kind"] == 22)
    groups = []
    for key, attempts in requests.items():
        length, digest, data = key
        groups.append(dict(length=length, hash=digest, dsn=int(data[4:6], 16),
                           attempts=attempts, peer_rx=receives[key],
                           unique_attempt=len(attempts) == 1 and receives[key] == 1))
    return groups


def summarize(directory):
    parsed = {r: parse((directory / (r + ".uart.log")).read_text(errors="replace")) for r in "AB"}
    result = {}
    for r, peer in (("A", "B"), ("B", "A")):
        radio, mac, complete = parsed[r]
        counts = Counter(e["kind"] for e in radio)
        cca = Counter(str(c) for k, a, b, c, d in mac if k == 3)
        delays = [(c, d) for k, a, b, c, d in mac if k == 6]
        result[r] = dict(radio_complete=complete, radio_kinds=dict(counts),
                         cca_results=dict(cca), sleep_observations=len(delays),
                         requested_backoff_us=sum(x for x, _ in delays),
                         elapsed_backoff_ticks=sum(y for _, y in delays),
                         frames=correlate(radio, parsed[peer][0]))
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    print(json.dumps(summarize(args.directory), indent=2))
