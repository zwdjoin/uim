#!/usr/bin/env python3
"""Repeat isolated paired Renode sessions with a bounded worker pool."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import sys
from pre12_2_6_multinode import validate_profile


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("runtime", "config", "build", "output"):
        p.add_argument("--" + key, type=Path, required=True)
    p.add_argument("--profile", required=True)
    p.add_argument("--size", type=int, action="append", required=True)
    p.add_argument("--first-seed", type=int, default=1001)
    p.add_argument("--count", type=int, default=30)
    p.add_argument("--workers", type=int, default=3)
    a = p.parse_args()
    for size in a.size:
        for role in "AB":
            config = a.build / f"{a.profile}-simultaneous-{size}-{role}" / "zephyr/.config"
            validate_profile(a.profile, config)
    a.output.mkdir(parents=True, exist_ok=False)
    jobs = [(size, fault, start) for size in a.size for fault in (False, True)
            for start in range(0, a.count, 5)]

    def run(job):
        size, fault, start = job
        name = f"size{size}-fault{int(fault)}-part{start // 5}"
        out = a.output / name
        cmd = [sys.executable, str(Path(__file__).with_name("pre12_2_4_series.py")),
               "--runtime", str(a.runtime), "--config", str(a.config), "--build", str(a.build),
               "--output", str(out), "--template", a.profile + "-simultaneous-{size}-{role}/zephyr/zephyr.elf",
               "--size", str(size), "--continuous", "--barrier", "--timeout", "300"]
        for seed in range(a.first_seed + start, a.first_seed + min(start + 5, a.count)):
            cmd += ["--seed", str(seed)]
        if fault:
            cmd.append("--drop-ack")
        with (a.output / (name + ".log")).open("wb") as log:
            rc = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT).returncode
        if rc:
            raise RuntimeError(f"{name}: runner exit {rc}")
        rows = json.loads((out / "results.json").read_text())
        print(name, sum(r["passed"] for r in rows), "/", len(rows), flush=True)
        return dict(size=size, fault=fault, rows=rows)

    with ThreadPoolExecutor(max_workers=a.workers) as pool:
        results = list(pool.map(run, jobs))
    summary = []
    for size in a.size:
        for fault in (False, True):
            rows = [r for x in results if x["size"] == size and x["fault"] == fault for r in x["rows"]]
            summary.append(dict(core_bytes=size+56, fault=fault, passed=sum(r["passed"] for r in rows),
                                total=len(rows), failed_seeds=[r["seed"] for r in rows if not r["passed"]]))
    (a.output / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")


if __name__ == "__main__":
    main()
