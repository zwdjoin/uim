#!/usr/bin/env python3
"""Compare passive Renode radio ingress fragments with test-only reassembly traces."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
from pre12_2_6_reassembly import summarize


def parse_air(text):
    groups = defaultdict(list)
    for receiver, encoded in re.findall(r"n(\d+)/radio: UIM_AIR_RX ([0-9a-f]+)", text):
        try:
            data = bytes.fromhex(encoded)
        except ValueError:
            continue
        if len(data) < 16:
            continue
        fcf = int.from_bytes(data[2:4], "little")
        if (fcf & 7 != 1 or (fcf >> 10) & 3 != 2 or (fcf >> 14) & 3 != 2
                or not fcf & 0x40):
            continue
        dispatch = data[11] & 0xf8
        if dispatch not in (0xc0, 0xe0):
            continue
        src, dst = int.from_bytes(data[9:11], "little"), int.from_bytes(data[7:9], "little")
        if dst != int(receiver):
            continue
        size = ((data[11] & 7) << 8) | data[12]
        tag = int.from_bytes(data[13:15], "big")
        offset = 0 if dispatch == 0xc0 else data[15] * 8
        groups[(dst, src, size, tag)].append(dict(offset=offset, dsn=data[4]))
    return groups


def tx_trace(text):
    meta = re.search(r"C1B_TX_FRAME_META cap=(\d+) count=(\d+) lost=(\d+)", text)
    if not meta:
        return None, {}
    rows = re.findall(r"C1B_TX_FRAME i=(\d+) src=(\d+) dst=(\d+) dsn=(\d+) len=(\d+) "
                      r"dispatch=(\d+) size=(\d+) tag=(\d+) offset=(\d+) "
                      r"start=(\d+) end=(\d+) rc=(-?\d+)", text)
    groups = defaultdict(list)
    for row in rows:
        i, src, dst, dsn, length, dispatch, size, tag, offset, start, end, rc = map(int, row)
        if dispatch in (0xc0, 0xe0):
            groups[(src, dst, size, tag)].append(dict(offset_bytes=offset * 8, dsn=dsn, rc=rc))
    valid = len(rows) == int(meta[2]) and int(meta[3]) == 0
    return valid, groups


def compare(text, uart_dir):
    groups = parse_air(text)
    results = []
    transmissions = {}
    tx_validity = {}
    for node in range(1, 5):
        path = uart_dir / f"N{node}.uart.log"
        if path.exists():
            valid, tx = tx_trace(path.read_text(errors="replace"))
            transmissions.update(tx)
            tx_validity[node] = valid
    for (dst, src, size, tag), events in sorted(groups.items()):
        uart = uart_dir / f"N{dst}.uart.log"
        trace = summarize(uart.read_text(errors="replace")) if uart.exists() else None
        matching = [g for g in (trace or {}).get("fragment_groups", [])
                    if g["size"] == size and g["tag"] == tag]
        seen = sorted({e["offset"] for e in events})
        accepted = sorted({e["offset"] * 8 for g in matching for e in g["events"] if e["verdict"] != 2})
        results.append(dict(destination=dst, source=src, size=size, tag=tag,
                            ingress_offsets_bytes=seen, reassembly_offsets_bytes=accepted,
                            reassembly_completed=any(g["completed"] for g in matching),
                            ingress_events=len(events),
                            reassembly_trace_valid=bool(trace and trace["complete_trace"]),
                            reassembly_source_verified=False,
                            tx_trace_valid=tx_validity.get(src),
                            tx_attempts=transmissions.get((src, dst, size, tag), [])))
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("uart_dir", type=Path)
    args = parser.parse_args()
    print(json.dumps(compare(args.log.read_text(errors="replace"), args.uart_dir), indent=2))


if __name__ == "__main__":
    main()
