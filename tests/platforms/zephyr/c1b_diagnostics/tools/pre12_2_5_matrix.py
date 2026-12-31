#!/usr/bin/env python3
"""Run the PRE12.2.5 paired workload matrix on previously built local images."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import time

from pre12_2_5_perf import summarize, jain


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("runtime", "config", "build", "output"):
        p.add_argument("--" + name, type=Path, required=True)
    p.add_argument("--profile", action="append", required=True)
    p.add_argument("--seed", type=int, action="append", required=True)
    p.add_argument("--workers", type=int, default=3)
    a = p.parse_args()
    a.output.mkdir(parents=True, exist_ok=False)
    jobs = [(profile, mode, size, fault) for profile in a.profile
            for mode in ("simultaneous", "alternating") for size in (0, 456, 1024)
            for fault in (False, True)]

    def run(job):
        profile, mode, size, fault = job
        # Wait for the two clean-build outputs; the caller must not modify them during runs.
        paths = [a.build / f"{profile}-{mode}-{size}-{r}/zephyr/zephyr.elf" for r in "AB"]
        deadline = time.monotonic() + 1800
        while not all(path.exists() for path in paths):
            if time.monotonic() > deadline:
                raise TimeoutError(f"missing build {job}")
            time.sleep(5)
        name = f"{profile}-{mode}-{size}-fault{int(fault)}"
        out = a.output / name
        cmd = ["python3", str(Path(__file__).with_name("pre12_2_4_series.py")),
               "--runtime", str(a.runtime), "--config", str(a.config), "--build", str(a.build),
               "--output", str(out), "--template", f"{profile}-{mode}-{size}-{{role}}/zephyr/zephyr.elf",
               "--size", str(size), "--continuous", "--barrier", "--timeout", "300"]
        for seed in a.seed:
            cmd += ["--seed", str(seed)]
        if fault:
            cmd.append("--drop-ack")
        with (a.output / (name + ".log")).open("wb") as log:
            rc = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT).returncode
        if rc:
            raise RuntimeError(f"{name}: runner exit {rc}")
        rows = json.loads((out / "results.json").read_text())
        for row in rows:
            directory = out / f"seed-{row['seed']}-{size}"
            nodes = {}
            for r in "AB":
                f = directory / f"{r}.uart.log"
                try:
                    nodes[r] = summarize(f.read_text(errors="replace"), mode == "alternating", size + 56)
                except (ValueError, OSError):
                    nodes[r] = {"complete": False}
            rates = [nodes[r].get("delivered_core_bytes_per_s") or 0 for r in "AB"]
            row["performance"] = dict(nodes=nodes, jain_throughput=jain(rates))
        (out / "performance.json").write_text(json.dumps(rows, indent=2) + "\n")
        print(name, sum(r["passed"] for r in rows), "/", len(rows), flush=True)
        return dict(name=name, passed=sum(r["passed"] for r in rows), total=len(rows))

    with ThreadPoolExecutor(max_workers=a.workers) as pool:
        summary = list(pool.map(run, jobs))
    (a.output / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")


if __name__ == "__main__":
    main()
