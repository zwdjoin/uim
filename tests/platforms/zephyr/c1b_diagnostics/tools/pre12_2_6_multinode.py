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
    match = re.fullmatch(r"event-direct(?:-([3678])(?:-.*)?|-verified)?", profile)
    if not match:
        if profile.startswith("event-direct"):
            raise ValueError(f"Unknown event profile: {profile}")
        return
    required = [
        "CONFIG_NET_L2_IEEE802154_COMBINED_CCA=y",
        "CONFIG_NET_L2_IEEE802154_CCA_EVENT_RETRY=y",
        f"CONFIG_NET_L2_IEEE802154_RADIO_CSMA_CA_MIN_BE={match.group(1) or 3}",
    ]
    expected_max = 5 if (match.group(1) or "3") == "3" else 8
    required.append(f"CONFIG_NET_L2_IEEE802154_RADIO_CSMA_CA_MAX_BE={expected_max}")
    if "-paced" in profile:
        required.extend(f"CONFIG_NET_L2_IEEE802154_{option}=y" for option in (
            "CONTENTION_MEMORY", "AIRTIME_FAIR", "EVENT_AIRTIME_PACING"))
    if "-burst" in profile:
        required.extend(f"CONFIG_NET_L2_IEEE802154_{option}=y" for option in (
            "CONTENTION_MEMORY", "AIRTIME_FAIR", "BURST_FAIR"))
    if "-trace" in profile:
        required.append("CONFIG_IEEE802154_NRF5_REQUEST_TRACE=y")
    if "-priority" in profile:
        required.append("CONFIG_NET_L2_IEEE802154_ACCESS_PRIORITY=y")
    if "-noboost" in profile:
        required.append("CONFIG_NET_L2_IEEE802154_PACING_NO_BOOST=y")
    lines = set(config.read_text().splitlines())
    missing = [line for line in required if line not in lines]
    disabled = {
        "NET_L2_IEEE802154_CONTENTION_MEMORY": "-paced" in profile or "-burst" in profile,
        "NET_L2_IEEE802154_AIRTIME_FAIR": "-paced" in profile or "-burst" in profile,
        "NET_L2_IEEE802154_BURST_FAIR": "-burst" in profile,
        "NET_L2_IEEE802154_EVENT_AIRTIME_PACING": "-paced" in profile,
        "NET_L2_IEEE802154_ACCESS_PRIORITY": "-priority" in profile,
        "NET_L2_IEEE802154_PACING_NO_BOOST": "-noboost" in profile,
        "IEEE802154_NRF5_REQUEST_TRACE": "-trace" in profile,
    }
    unexpected = [key for key, enabled in disabled.items()
                  if not enabled and f"CONFIG_{key}=y" in lines]
    if missing or unexpected:
        raise ValueError(f"{profile} configuration mismatch: missing={missing}, "
                         f"unexpected={unexpected}")


def validate_harness(profile, cache):
    if not cache.exists():
        raise ValueError(f"Missing build cache: {cache}")
    text = cache.read_text()
    for option, marker in (("C1B_MULTI_RX_THREAD", "-rxthread"),
                           ("C1B_MULTI_GLOBAL_WINDOW", "-window")):
        value = re.search(rf"^{option}:BOOL=(.*)$", text, re.M)
        if value is None or value.group(1).upper() not in {"ON", "OFF", "TRUE", "FALSE", "YES", "NO", "1", "0", "Y", "N"}:
            raise ValueError(f"{profile}: missing or invalid {option}")
        enabled = value.group(1).upper() in {"ON", "TRUE", "YES", "1", "Y"}
        if enabled != (marker in profile):
            raise ValueError(f"{profile}: {option}={enabled} disagrees with profile name")


def rx_status(text, threaded):
    mode = re.search(r"C1B_MULTI_RX_MODE (thread|inline)", text)
    errors = re.search(r"C1B_MULTI_RX_ERRORS count=(\d+)", text)
    expected = "thread" if threaded else "inline"
    return dict(mode=mode.group(1) if mode else None,
                errors=int(errors.group(1)) if errors else None,
                valid=(mode is None and errors is None and not threaded) or
                      (mode is not None and mode.group(1) == expected and
                       errors is not None and int(errors.group(1)) == 0 and
                       "C1B_MULTI_DONE" in text))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("runtime", "config", "build", "output", "cases"):
        p.add_argument("--" + key, type=Path, required=True)
    p.add_argument("--profile", required=True)
    p.add_argument("--seed", action="append", type=int, required=True)
    p.add_argument("--case", action="append", help="Run only the named case, repeatable")
    p.add_argument("--air-trace", action="store_true", help="Observe passive Renode radio ingress")
    p.add_argument("--workers", type=int, default=2)
    p.add_argument("--wall-timeout", type=int, default=360)
    a = p.parse_args()
    if a.wall_timeout < 60:
        p.error("--wall-timeout must be at least 60 seconds")
    cases = json.loads(a.cases.read_text())
    if a.case:
        unknown = set(a.case) - {case["name"] for case in cases}
        if unknown:
            p.error(f"unknown cases: {sorted(unknown)}")
        cases = [case for case in cases if case["name"] in a.case]
    if a.air_trace and (not "-window" in a.profile or any(c.get("drop_ack") for c in cases)):
        p.error("--air-trace requires a window profile without ACK-drop injection")
    elf = a.build / ("multi-" + a.profile) / "zephyr/zephyr.elf"
    validate_profile(a.profile, elf.parent / ".config")
    validate_harness(a.profile, elf.parent.parent / "CMakeCache.txt")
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
        window_ms = 20 * max(periods) + case.get("recovery_ms", 0) + 10000
        global_window = "-window" in a.profile
        if global_window:
            variables.update(WINDOW_MS=window_ms, ROBOT_TIMEOUT=f"{a.wall_timeout - 30} seconds")
        cmd = [str(a.runtime / "renode-test"), "--skip-building",
               "--robot-framework-remote-server-port", "0", "--save-logs", "always",
               "--renode-config", str(a.config), "-r", str(out / "robot")]
        for k, v in variables.items():
            cmd += ["--variable", f"{k}:{v}"]
        robot = (Path(__file__).with_name("pre12_2_6_multinode_air.robot") if a.air_trace else
                 Path(__file__).with_name("pre12_2_6_multinode_window.robot") if global_window else
                 Path(__file__).with_suffix(".robot"))
        cmd.append(str(robot))
        with (out / "runner.log").open("wb") as log:
            try:
                rc = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, timeout=a.wall_timeout).returncode
            except subprocess.TimeoutExpired:
                rc = 124
        nodes = {}
        for i in range(1, n + 1):
            path = out / f"N{i}.uart.log"
            nodes[str(i)] = summarize(path) if path.exists() else {"complete_trace": False}
            text = path.read_text(errors="replace") if path.exists() else ""
            nodes[str(i)]["rx_status"] = rx_status(text, "-rxthread" in a.profile)
            if global_window:
                elapsed = re.search(r"C1B_MULTI_WINDOW_ELAPSED ms=(\d+)", text)
                actual = int(elapsed.group(1)) if elapsed else None
                nodes[str(i)]["window_elapsed_ms"] = actual
                nodes[str(i)]["window_valid"] = (f"C1B_MULTI_WINDOW ms={window_ms}\n" in text
                                                   and actual is not None
                                                   and window_ms <= actual <= window_ms + 2000)
            if "-trace" in a.profile and (not path.exists() or
                    "C1B_REQUEST_TRACE cap=" not in text):
                raise ValueError(f"{a.profile}: node {i} has no request trace output")
            if nodes[str(i)]["rx_status"]["mode"] == ("inline" if "-rxthread" in a.profile else "thread"):
                raise ValueError(f"{a.profile}: node {i} used the wrong RX mode")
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
        valid = rc == 0 and all(node.get("complete_trace", False) and node["rx_status"]["valid"]
                                and node.get("window_valid", not global_window)
                                for node in nodes.values())
        result = dict(case=case, seed=seed, returncode=rc, nodes=nodes, valid_run=valid,
                      jain_throughput=jain(rates) if valid else None, elf_sha256=digest(elf),
                      config_sha256=digest(elf.parent / ".config"), command=cmd)
        (out / "result.json").write_text(json.dumps(result, indent=2) + "\n")
        print(case["name"], seed, [nodes[str(i)]["delivered"] for i in range(1,n+1)], flush=True)
        return result

    with ThreadPoolExecutor(max_workers=a.workers) as pool:
        results = list(pool.map(run, [(c, s) for c in cases for s in a.seed]))
    (a.output / "results.json").write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
