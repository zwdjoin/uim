#!/usr/bin/env python3
"""Compare observed thread stack watermarks and build-time RAM, on vs off."""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
import statistics
from verify_capture import STACK

def summarize(root, on_log, off_log):
    result = {"static_ram": {}, "threads": {}, "wall_seconds": {}}
    for mode, log in (("on",on_log),("off",off_log)):
        text=log.read_text()
        ram=re.search(r"RAM:\s*(\d+) B",text)
        if not ram: raise ValueError(f"missing RAM size in {log}")
        result["static_ram"][mode]=int(ram[1])
        samples=defaultdict(list)
        for p in sorted(root.glob(f"{mode}-[0-9][0-9]")):
            for role in ("a","b"):
                data=(p/f"{role}.uart.log").read_text()
                for m in STACK.finditer(data):
                    if int(m[5]) == 0:
                        # Names can be absent. Size distinguishes unnamed
                        # threads only in this controlled test image.
                        key=f"{role}:{m[2] or '(unnamed)'}:{m[3]}"
                        samples[key].append(int(m[3])-int(m[4]))
        result["threads"][mode]={k:{"samples":len(v),"peak_used":max(v)} for k,v in samples.items()}
    rows=json.loads((root/"runs.json").read_text())
    for mode in ("on","off"):
        v=[r["seconds"] for r in rows if r["run"].startswith(mode+"-")]
        result["wall_seconds"][mode]={"count":len(v),"median":statistics.median(v),"min":min(v),"max":max(v)}
    result["static_ram_delta"]=result["static_ram"]["on"]-result["static_ram"]["off"]
    a,b=result["threads"]["on"],result["threads"]["off"]
    result["stack_peak_delta"]={k:a[k]["peak_used"]-b[k]["peak_used"] for k in a.keys() & b.keys()}
    return result

if __name__ == "__main__":
    p=argparse.ArgumentParser()
    p.add_argument("runs",type=Path)
    p.add_argument("--on-build",type=Path,required=True)
    p.add_argument("--off-build",type=Path,required=True)
    a=p.parse_args()
    print(json.dumps(summarize(a.runs,a.on_build,a.off_build),indent=2,sort_keys=True))
