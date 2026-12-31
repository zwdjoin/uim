#!/usr/bin/env python3
"""Run isolated unordered multi-node Renode UDP workloads using existing ELF images."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import re
import subprocess

from pre12_2_5_perf import delta, distribution, jain


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def summarize(path, one_way=False):
    text = path.read_text(errors="replace")
    m = re.search(r"C1B_MULTI_META role=(\d+) nodes=(\d+) bytes=(\d+) period=(\d+) "
                  r"hz=(\d+) begin=(\d+) end=(\d+) bitmap=(\d+)", text)
    if not m:
        return {"complete_trace": False}
    role, nodes, size, period, hz, begin, end, bitmap = map(int, m.groups())
    sends = [(int(i), int(s), int(e), int(rc)) for i, s, e, rc in re.findall(
        r"C1B_MULTI_SEND seq=(\d+) scheduled_ms=\d+ start=(\d+) end=(\d+) rc=(-?\d+)", text)]
    received = [int(i) for i in re.findall(r"C1B_MULTI_RECV seq=(\d+) cycle=\d+", text)]
    queue = [delta(begin, start) * 1000 / hz - i * period for i, start, _, _ in sends]
    duration = delta(begin, end) / hz
    return dict(complete_trace=len(sends) == (0 if one_way and role == 2 else 20) and len(received) == bin(bitmap).count('1'),
                role=role, received=received, send_errors=sum(rc != size for _, _, _, rc in sends),
                queue_wait_ms=distribution(queue),
                send_call_ms=distribution([delta(s, e) * 1000 / hz for _, s, e, _ in sends]),
                duration_s=duration)


def main():
    p = argparse.ArgumentParser()
    for k in ("runtime", "config", "build", "output"):
        p.add_argument("--" + k, required=True, type=Path)
    p.add_argument("--workers", type=int, default=3)
    p.add_argument("--profile", action="append", default=[])
    p.add_argument("--seed", type=int, action="append", default=[])
    p.add_argument("--nodes", type=int, action="append", default=[])
    p.add_argument("--bytes", type=int, action="append", default=[])
    p.add_argument("--period", type=int, action="append", default=[])
    p.add_argument("--one-way", action="store_true", help="Use one-way two-node ELF images")
    a = p.parse_args()
    if a.one_way and any(n != 2 for n in a.nodes):
        p.error("--one-way requires two nodes")
    a.output.mkdir(parents=True, exist_ok=False)
    jobs = [(profile, n, size, period, seed) for profile in a.profile for n in a.nodes
            for size in a.bytes for period in a.period for seed in a.seed]

    def run(job):
        profile, n, size, period, seed = job
        out = a.output / f"{profile}-{n}-{size}-{period}-{seed}"
        out.mkdir()
        elf = (a.build / f"{'oneway' if a.one_way else 'multi'}-{profile}/zephyr/zephyr.elf").resolve()
        cmd = [str(a.runtime / "renode-test"), "--skip-building",
               "--robot-framework-remote-server-port", "0", "--save-logs", "always",
               "--renode-config", str(a.config), "-r", str(out / "robot")]
        for key, value in dict(RENODE_ROOT=a.runtime, ELF=elf, UART_DIR=out, NODES=n,
                               BYTES=size, PERIOD=period, SEED=seed, QUANTUM="0.00001").items():
            cmd += ["--variable", f"{key}:{value}"]
        cmd.append(str(Path(__file__).with_suffix(".robot")))
        with (out / "runner.log").open("wb") as log:
            try:
                rc = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, timeout=360).returncode
            except subprocess.TimeoutExpired:
                rc = 124
        nodes = {}
        for i in range(1, n + 1):
            path = out / f"N{i}.uart.log"
            nodes[str(i)] = summarize(path, a.one_way) if path.exists() else {"complete_trace": False}
        # Delivery at the next node measures each sender's success. Count missing
        # sequence numbers, including gaps, without assuming a send order.
        rates = []
        for i in range(1, n + 1):
            receiver = nodes[str(i % n + 1)]
            got = set(receiver.get("received", []))
            streak = maximum = 0
            for seq in range(20):
                streak = 0 if seq in got else streak + 1
                maximum = max(maximum, streak)
            duration = nodes[str(i)].get("duration_s", 0)
            nodes[str(i)].update(delivered=len(got), missing=20-len(got),
                                 max_consecutive_missing=maximum)
            if not a.one_way or i == 1:
                rates.append(len(got) * size / duration if duration else 0)
        result = dict(profile=profile, nodes_count=n, bytes=size, period_ms=period, seed=seed,
                      one_way=a.one_way, returncode=rc, elf_sha256=sha(elf), config_sha256=sha(elf.parent / ".config"),
                      infrastructure_sha256=sha(a.runtime / "output/bin/Release/Infrastructure.dll"),
                      command=cmd, nodes=nodes, jain_throughput=jain(rates))
        (out / "result.json").write_text(json.dumps(result, indent=2) + "\n")
        print(out.name, rc, flush=True)
        return result

    with ThreadPoolExecutor(max_workers=a.workers) as pool:
        results = list(pool.map(run, jobs))
    (a.output / "results.json").write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
