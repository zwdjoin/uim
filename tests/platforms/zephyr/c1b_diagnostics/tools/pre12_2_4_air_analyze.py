#!/usr/bin/env python3
"""Parse passive Renode ingress logs for the test's short-address PAN profile."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re


def parse_air(text):
    events = []
    groups = defaultdict(list)
    for line in text.splitlines():
        match = re.search(r"([ab])/radio: UIM_AIR_RX ([0-9a-f]+)", line)
        if not match:
            continue
        role, encoded = match.groups()
        try:
            data = bytes.fromhex(encoded)
        except ValueError:
            continue
        if len(data) < 5 or data[1] < 5:
            continue
        fcf, dsn = int.from_bytes(data[2:4], "little"), data[4]
        if fcf & 7 == 2:
            events.append(dict(receiver=role, type="ack", dsn=dsn))
            continue
        # Only the PAN-compressed, short/short data frame used by this test.
        if (fcf & 7 != 1 or (fcf >> 10) & 3 != 2 or
                (fcf >> 14) & 3 != 2 or not fcf & 0x40 or len(data) < 16):
            continue
        dispatch = data[11] & 0xf8
        if dispatch not in (0xc0, 0xe0):
            continue
        size = ((data[11] & 7) << 8) | data[12]
        tag = int.from_bytes(data[13:15], "big")
        offset = 0 if dispatch == 0xc0 else data[15] * 8
        src, dst = int.from_bytes(data[9:11], "little"), int.from_bytes(data[7:9], "little")
        event = dict(receiver=role, type="fragment", dsn=dsn, source=src,
                     destination=dst, size=size, tag=tag, offset=offset)
        events.append(event)
        groups[(role, src, dst, size, tag)].append(dict(dsn=dsn, offset=offset))
    return dict(events=events, groups=[
        dict(receiver=r, source=s, destination=d, size=n, tag=t, fragments=v)
        for (r, s, d, n, t), v in groups.items()])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    print(json.dumps(parse_air(parser.parse_args().log.read_text(errors="replace")), indent=2))
