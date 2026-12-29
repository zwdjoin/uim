#!/usr/bin/env python3
"""Run mixed-size and mixed-rate contention on a shared Renode medium."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import re
import subprocess
from pre12_2_5_multinode import summarize
from pre12_2_5_perf import jain


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def validate_profile(profile, config):
    """Reject mislabeled event-retry builds before starting simulations."""
    match = re.fullmatch(r"event-direct-([67])(?:-.*)?", profile)
    if not match:
        return
    required = [
        "CONFIG_NET_L2_IEEE802154_COMBINED_CCA=y",
        "CONFIG_NET_L2_IEEE802154_CCA_EVENT_RETRY=y",
        f"CONFIG_NET_L2_IEEE802154_RADIO_CSMA_CA_MIN_BE={match.group(1)}",
    ]
    lines = set(config.read_text().splitlines())
    missing = [line for line in required if line not in lines]
    if missing:
        raise ValueError(f"{profile} configuration mismatch: {missing}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("runtime", "config", "build", "output", "cases"):
        p.add_argument("--" + key, type=Path, required=True)
    p.add_argument("--profile", required=True)
    p.add_argument("--seed", action="append", type=int, required=True)
    p.add_argument("--workers", type=int, default=2)
    a = p.parse_args()
    cases = json.loads(a.cases.read_text())
    elf = a.build / ("multi-" + a.profile) / "zephyr/zephyr.elf"
    validate_profile(a.profile, elf.parent / ".config")
    a.output.mkdir(parents=True, exist_ok=False)

    def run(job):
        case, seed = job
        sizes, periods = case["sizes"], case["periods"]
        n = len(sizes)
        if n not in (2, 3, 4) or len(periods) != n:
            raise ValueError("invalid node configuration")
        out = a.output / f"{case['name']}-{seed}"
        out.mkdir()
        variables = dict(RENODE_ROOT=a.runtime, ELF=elf, UART_DIR=out, NODES=n, SEED=seed,
                         SIZES=",".join(map(str, sizes)), PERIODS=",".join(map(str, periods)),
                         DROP_ACK=str(bool(case.get("drop_ack"))).lower() == "true",
                         RECOVERY_MS=case.get("recovery_ms", 0), QUANTUM="0.00001")
        cmd = [str(a.runtime / "renode-test"), "--skip-building",
               "--robot-framework-remote-server-port", "0", "--save-logs", "always",
               "--renode-config", str(a.config), "-r", str(out / "robot")]
        for k, v in variables.items():
            cmd += ["--variable", f"{k}:{v}"]
        cmd.append(str(Path(__file__).with_suffix(".robot")))
        with (out / "runner.log").open("wb") as log:
            try:
                rc = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, timeout=360).returncode
            except subprocess.TimeoutExpired:
                rc = 124
        nodes = {}
        for i in range(1, n + 1):
            path = out / f"N{i}.uart.log"
            nodes[str(i)] = summarize(path) if path.exists() else {"complete_trace": False}
        rates = []
        for i in range(1, n + 1):
            got = set(nodes[str(i % n + 1)].get("received", []))
            streak = maximum = 0
            for seq in range(20):
                streak = 0 if seq in got else streak + 1
                maximum = max(maximum, streak)
            duration = nodes[str(i)].get("duration_s", 0)
            nodes[str(i)].update(delivered=len(got), missing=20-len(got),
                                 max_consecutive_missing=maximum,
                                 recovery_delivered=sum(x >= 15 for x in got))
            rates.append(len(got) * sizes[i-1] / duration if duration else 0)
        result = dict(case=case, seed=seed, returncode=rc, nodes=nodes,
                      jain_throughput=jain(rates), elf_sha256=digest(elf),
                      config_sha256=digest(elf.parent / ".config"), command=cmd)
        (out / "result.json").write_text(json.dumps(result, indent=2) + "\n")
        print(case["name"], seed, [nodes[str(i)]["delivered"] for i in range(1,n+1)], flush=True)
        return result

    with ThreadPoolExecutor(max_workers=a.workers) as pool:
        results = list(pool.map(run, [(c, s) for c in cases for s in a.seed]))
    (a.output / "results.json").write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
