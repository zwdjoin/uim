"""Summarize observed RX lifetime and delivery without extrapolating loss causes."""
import json
import re
import sys
from pathlib import Path
from pre12_2_5_perf import delta, distribution, jain


def parse(text, pause):
    line = re.search(r"C1B_LIFE ([^\r\n]+)", text)
    stats = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line[1])}
    if not stats['alloc'] or not stats['entered'] or stats['live'] != stats['alloc'] - stats['freed']:
        raise ValueError("incomplete RX accounting")
    hz, begin = map(int, re.search(r"C1B_MULTI_META .*?hz=(\d+) begin=(\d+)", text).groups())
    sends = {int(i): tuple(map(int, data)) for i, *data in re.findall(
        r"C1B_MULTI_SEND seq=(\d+) scheduled_ms=(\d+) start=(\d+) end=(\d+) rc=(-?\d+)", text)}
    if set(sends) != set(range(20)):
        raise ValueError("incomplete sends")
    gap = delta(sends[14][2], sends[15][1]) * 1000 / hz
    if gap < pause:
        raise ValueError("missing recovery pause")
    waits = [delta(begin, start) * 1000 / hz - scheduled - (pause if i >= 15 else 0)
             for i, (scheduled, start, end, rc) in sends.items()]
    return dict(stats, gap_ms=gap, wait_ms=distribution(waits))


def summarize(root):
    for f in sorted(root.glob("*/result.json")):
        row = json.loads(f.read_text())
        if not row['valid_run'] or row['returncode']:
            yield dict(case=row["case"]["name"], seed=row["seed"], valid=False, returncode=row["returncode"])
            continue
        case = row['case']
        nodes = {}
        for i, n in row['nodes'].items():
            text = (f.parent / f"N{i}.uart.log").read_text()
            record = parse(text, case.get('recovery_ms', 0))
            record.update(sent=20, delivered=n['delivered'], missing=n['missing'],
                          max_consecutive_missing=n['max_consecutive_missing'],
                          bytes_per_s=n['delivered'] * case['sizes'][int(i)-1] * 1000 / n['window_elapsed_ms'])
            nodes[i] = record
        yield dict(case=case['name'], seed=row['seed'], valid=True, nodes=nodes,
                   jain_delivery=jain([v['delivered'] for v in nodes.values()]))


if __name__ == '__main__':
    print(json.dumps({p.name: list(summarize(p)) for p in map(Path, sys.argv[1:])}, indent=2))
