#!/usr/bin/env python3
"""Collect measured PRE12.2.5 results and a checksum-protected evidence archive."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import zipfile

from pre12_2_5_perf import summarize as perf, jain
from pre12_2_5_stages import summarize as stages


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path):
    return json.loads(path.read_text())


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--build", type=Path, required=True)
    p.add_argument("--report", type=Path, required=True)
    p.add_argument("--zephyr", type=Path, required=True)
    p.add_argument("--runtime", type=Path, required=True)
    p.add_argument("--runtime-config", type=Path, required=True)
    a = p.parse_args()
    b = a.build
    results = {"screen": {}, "matrix": {}, "multi": [], "one_way": [], "stages": {},
               "event": [], "causal": [], "packet": [], "baseline_matrix": {}, "energy_scenarios": []}
    for f in sorted(b.glob("screen-*/results.json")):
        rows = []
        for row in read(f):
            directory = f.parent / f"seed-{row['seed']}-1024"
            nodes = {}
            for role in "AB":
                try:
                    nodes[role] = perf((directory / f"{role}.uart.log").read_text(), False, 1080)
                except (ValueError, OSError):
                    nodes[role] = {"complete": False}
            rows.append(dict(seed=row["seed"], passed=row["passed"], nodes=nodes))
        results["screen"][f.parent.name.removeprefix("screen-")] = rows
    for f in sorted(b.glob("matrix-results/*/performance.json")):
        results["matrix"][f.parent.name] = [
            {k: r[k] for k in ("seed", "passed", "returncode", "injected_ack_losses", "performance")}
            for r in read(f)]
    for folder, key in (("multi-results", "multi"), ("oneway-results", "one_way")):
        f = b / folder / "results.json"
        if f.exists():
            results[key] = [{k: v for k, v in row.items() if k != "command"} for row in read(f)]
    for prefix in ("rng-results", "stage-results"):
        for f in sorted(b.glob(prefix + "-*/results.json")):
            profile = f.parent.name.removeprefix(prefix + "-")
            nodes = {}
            for role in "AB":
                path = f.parent / f"seed-12345-1024/{role}.uart.log"
                if not path.exists():
                    continue
                text = path.read_text(errors="replace")
                try:
                    application = perf(text, False, 1080)
                except ValueError:
                    application = {}
                stage = stages(text)
                draws = re.findall(r"C1B_STAGE i=\d+ cycle=\d+ kind=19 id=(\d+) value=(-?\d+)", text)
                stage["random_draw_count"] = len(draws)
                stage["first_draws_hex"] = [f"{int(v) & 0xffffffff:08x}" for _, v in draws[:16]]
                nodes[role] = {"application": application, "stage": stage}
            rows = read(f)
            results["stages"][prefix + "-" + profile] = {"passed": rows[0]["passed"], "nodes": nodes}
            if prefix == "rng-results" and rows[0]["passed"] and len(nodes) == 2 and all(
                    n["stage"].get("complete") and n["application"].get("session_valid") for n in nodes.values()):
                scenarios = []
                for rx_current in (0.00316, 6.53):
                    charge = 0
                    for n in nodes.values():
                        app, stage = n["application"], n["stage"]
                        tx = stage["stage_ms"]["tx_start_to_end"]
                        tx_s = min(app["duration_s"], tx.get("mean", 0) * tx["count"] / 1000)
                        active_s = app.get("scheduler_active_s") or 0
                        charge += 6.40 * tx_s + rx_current * (app["duration_s"] - tx_s)
                        charge += (3.3 - 0.00316) * active_s
                    energy = 3.0 * charge
                    scenarios.append(dict(non_tx_current_mA=rx_current, energy_mJ=energy,
                                          mJ_per_core_byte=energy / 43200, mJ_per_packet=energy / 40))
                results["energy_scenarios"].append(dict(profile=profile, scenarios=scenarios))
    for folder, key in (("cca-causal-access", "causal"), ("event-causal-results", "event")):
        for f in sorted((b / folder).glob("seed-*/*.uart.log")):
            text = f.read_text(errors="replace")
            groups = {}
            for line in text.splitlines():
                if not line.startswith("C1B_CCA i="):
                    continue
                d = dict(re.findall(r"(\w+)=(-?\d+)", line))
                if int(d.get("access", 0)):
                    groups.setdefault(d["access"], []).append(d)
            failures = [g for g in groups.values() if len(g) >= 5 and all(e["result"] == "0" for e in g)]
            results[key].append(dict(file=str(f.relative_to(b)), five_rejections=failures))
    for f in sorted((b / "baseline-matrix").glob("results-*/results.json")):
        profile = f.parent.name.removeprefix("results-")
        rows = []
        for row in read(f):
            nodes = {}
            for role in "AB":
                path = f.parent / f"seed-{row['seed']}-1024/{role}.uart.log"
                try:
                    nodes[role] = perf(path.read_text(errors="replace"), False, 1080)
                except (ValueError, OSError):
                    nodes[role] = {"complete": False}
            rows.append(dict(seed=row["seed"], passed=row["passed"], returncode=row["returncode"], nodes=nodes))
        results["baseline_matrix"][profile] = rows
    for f in sorted((b / "packet-event-results").glob("seed-*")):
        events = {}
        for role in "AB":
            path = f / f"{role}.uart.log"
            if path.exists():
                text = path.read_text(errors="replace")
                events[role] = [tuple(map(int, e)) for e in re.findall(
                    r"C1B_STAGE i=(\d+) cycle=(\d+) kind=(\d+) id=(\d+) value=(-?\d+)", text)]
        node = {}
        for role, peer in (("A", "B"), ("B", "A")):
            own = events.get(role, [])
            received = {e[3] for e in events.get(peer, []) if e[2] == 22}
            failures = [e for e in own if e[2] == 20]
            node[role] = dict(trace_complete=not bool(re.search(r"C1B_STAGE_META[^\n]*lost=[1-9]", (f / f"{role}.uart.log").read_text(errors="replace"))),
                              tx_failure_codes={str(code): sum(e[4] == code for e in failures)
                                                for code in sorted({e[4] for e in failures})},
                              no_ack_unique_hashes=len({e[3] for e in failures if e[4] == 5}),
                              no_ack_hashes_seen_at_peer=len({e[3] for e in failures
                                                             if e[4] == 5} & received))
        results["packet"].append(dict(run=f.name, nodes=node))
    (a.report / "MEASUREMENTS.json").write_text(json.dumps(results, indent=2) + "\n")

    files = {}
    roots = ("screen-*", "matrix-results", "multi-results", "oneway-results", "cca-causal-access",
             "cca-causal-core", "cca-causal-default", "event-causal-results", "stage-results-*",
             "rng-results-*", "packet-event-results", "baseline-matrix/results-*")
    for pattern in roots:
        for root in sorted(b.glob(pattern)):
            if not root.is_dir():
                continue
            for f in root.rglob("*"):
                if f.is_file() and (f.name.endswith(".uart.log") or f.name in (
                        "results.json", "result.json", "performance.json", "summary.json",
                        "runner.log", "robot_output.xml")):
                    files[str(f.relative_to(b))] = f.read_bytes()
    for name in ("host-ctest.log", "python-tests-final.log", "product-build.log", "product-config.log",
                 "ztest-event-verified.log", "ztest-event-verified/robot_output.xml",
                 "ztest-on-run.log", "ztest-off-run.log", "nrf5-cca-test.log",
                 "regression-core_udp.run.log", "regression-ancillary.run.log", "regression-radio.log",
                 "regression-core_udp.uart.log", "regression-ancillary.uart.log", "nrf5-cca-test-run.log",
                 "baseline-ancillary.uart.log", "baseline-ancillary.run.log", "baseline-core_udp.uart.log",
                 "baseline-core_udp.run.log", "baseline-product.build.log",
                 "regression-radio/robot_output.xml", "ztest-event-verified/robot_output.xml", "hardware-check.log",
                 "baseline-ancillary.robot/robot_output.xml", "baseline-core_udp.robot/robot_output.xml",
                 "baseline-product.config.log"):
        f = b / name
        if f.exists():
            files[name] = f.read_bytes()
    artifacts = []
    for elf in sorted(list(b.glob("*/zephyr/zephyr.elf")) + list((b / "baseline-matrix").glob("*/zephyr/zephyr.elf"))):
        config = elf.parent / ".config"
        version = elf.parent / "include/generated/zephyr/version.h"
        match = re.search(r"#define BUILD_VERSION (\S+)", version.read_text()) if version.exists() else None
        data = elf.read_bytes()
        artifacts.append(dict(build=str(elf.parents[1].relative_to(b)), bytes=len(data), sha256=sha(data),
                              config_sha256=sha(config.read_bytes()) if config.exists() else None,
                              zephyr_version=match.group(1) if match else None))
        if config.exists():
            files[f"configs/{elf.parents[1].relative_to(b)}.config"] = config.read_bytes()
    runtime_sha = sha((a.runtime / "output/bin/Release/Infrastructure.dll").read_bytes())
    manifest = dict(artifacts=artifacts, runtime_sha256=runtime_sha,
                    runtime_config_sha256=sha(a.runtime_config.read_bytes()),
                    zephyr_head=subprocess.check_output(["git", "-C", str(a.zephyr), "rev-parse", "HEAD"],
                                                        text=True).strip(),
                    baseline_socket_patch_sha256="130166730d93dfd2da69e27b41197a98e1116f900f27e3f65a18d4fbd9ab6237",
                    uim_build_note="Builds used a working tree with uncommitted test changes. "
                    "The final test sources and per-build Zephyr version strings are preserved. "
                    "ELFs are local build artifacts and are not included in this archive.")
    files["build-artifacts.json"] = (json.dumps(manifest, indent=2) + "\n").encode()
    files["SHA256SUMS"] = "".join(f"{sha(data)}  {name}\n" for name, data in sorted(files.items())).encode()
    with zipfile.ZipFile(a.report / "evidence.zip", "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name, data in sorted(files.items()):
            z.writestr(name, data)
    print(f"collected {len(files)} evidence files and {len(artifacts)} local ELF descriptors")


if __name__ == "__main__":
    main()
