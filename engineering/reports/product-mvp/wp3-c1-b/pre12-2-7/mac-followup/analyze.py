"""Inspect recorded frame failures. Tag-to-application sequence is not a proven identity."""
import json
import re
import sys
import zipfile

with zipfile.ZipFile(sys.argv[1]) as z:
    rows = []
    for name in z.namelist():
        if "6-rxthread-window-frames/mixed-1006/" not in name or not name.endswith(".uart.log"):
            continue
        text = z.read(name).decode(errors="replace")
        frames = re.findall(r"C1B_TX_FRAME i=(\d+) src=(\d+) dst=(\d+) dsn=(\d+) len=(\d+) dispatch=(\d+) size=(\d+) tag=(\d+) offset=(\d+) start=(\d+) end=(\d+) rc=(-?\d+)", text)
        for frame in frames:
            if int(frame[-1]) < 0:
                rows.append(dict(zip("index src dst dsn length dispatch size tag offset start end rc".split(), map(int, frame)), log=name))
    print(json.dumps(rows, indent=2))
