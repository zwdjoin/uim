#!/usr/bin/env python3
"""Archive measured sessions, configurations and local firmware identities."""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
import re
from pathlib import Path
import subprocess
import zipfile
from pre12_2_5_perf import summarize


def repeat_label(core_bytes, drop_ack):
    """Match the payload-byte labels consumed by downstream reports."""
    return f"{core_bytes - 56}-fault{int(drop_ack)}"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def mac_summary(text):
    counts = re.search(r"C1B_MAC_COUNTS ([^\r\n]+)", text)
    if not counts:
        return None
    fields = lambda line: {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)}
    untracked = re.search(r"C1B_MAC_UNTRACKED ([^\r\n]+)", text)
    hist = defaultdict(Counter)
    for kind, bin_id, count in re.findall(r"C1B_MAC_HIST kind=(\d+) bin=(\d+) count=(\d+)", text):
        hist[int(kind)][int(bin_id)] += int(count)
    def bounds(bins):
        n = sum(bins.values())
        out = {"count": n, "bins": dict(bins)}
        if n:
            for label, p in (("p50", .5), ("p95", .95), ("p99", .99)):
                rank, cumulative = max(1, __import__("math").ceil(n*p)), 0
                for b, c in sorted(bins.items()):
                    cumulative += c
                    if cumulative >= rank:
                        out[label + "_us_range"] = [2**b if b else 0, 2**(b+1)-1]
                        break
        return out
    return dict(counts=fields(counts.group(1)),
                tracking=fields(untracked.group(1)) if untracked else None,
                histograms={str(k): bounds(v) for k, v in hist.items()})


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("build", "report", "zephyr", "runtime", "runtime-config"):
        p.add_argument("--" + name, type=Path, required=True)
    a = p.parse_args()
    b = a.build
    files = {}
    summaries = {}
    roots = list(b.glob("*-screen")) + list(b.glob("memory-trace-result")) + list(b.glob("multi-results-*"))
    roots += list(b.glob("multi-*-results")) + [p for p in b.glob("repeat-*") if p.is_dir()]
    for root in sorted(roots):
        for f in root.rglob("*"):
            if not f.is_file():
                continue
            name = str(f.relative_to(b))
            if (f.name.endswith(".uart.log") or f.name in ("results.json", "result.json", "runner.log",
                                                           "robot_output.xml") or
                    (f.suffix == ".log" and f.parent.name == "logs" and
                     (b"UIM_TEST_ACK_DROPPED" in f.read_bytes() or
                      b"UIM_AIR_RX" in f.read_bytes()))):
                files[name] = f.read_bytes()
    for f in sorted(b.glob("*.log")):
        if f.name.startswith(("combined", "memory", "sticky", "multi-", "repeat-", "ztest-",
                              "regression-", "host-", "python-", "product-", "event-", "receive-", "recovery-",
                              "final-", "reproduction-", "reverse-", "reass-cache-")):
            files[f.name] = f.read_bytes()
    for f in sorted(b.glob("air-*-comparison.json")):
        files[f.name] = f.read_bytes()
    for f in sorted(b.glob("reass-cache-test-*-final-robot/robot_output.xml")):
        files[str(f.relative_to(b))] = f.read_bytes()
    for f in sorted(b.glob("regression-radio/*.trx")):
        files[str(f.relative_to(b))] = f.read_bytes()
    for f in sorted(b.glob("ztest-*-verified/robot_output.xml")) + sorted(b.glob("ztest-*-robot/robot_output.xml")):
        files[str(f.relative_to(b))] = f.read_bytes()
    for f in sorted(b.glob("*-screen/results.json")) + sorted(b.glob("memory-trace-result/results.json")):
        summaries[f.parent.name] = json.loads(f.read_text())
    for profile in sorted(p.name.removeprefix("repeat-") for p in b.glob("repeat-*") if p.is_dir()):
        repeat = defaultdict(list)
        for f in sorted((b / ("repeat-" + profile)).glob("*/results.json")):
            for row in json.loads(f.read_text()):
                seed = row["seed"]
                size = row["core_bytes"] - 56
                name = repeat_label(row["core_bytes"], row["drop_ack"])
                nodes = {}
                for role in "AB":
                    log = f.parent / f"seed-{seed}-{size}/{role}.uart.log"
                    try:
                        nodes[role] = summarize(log.read_text(errors="replace"), False, size + 56)
                    except (OSError, ValueError):
                        nodes[role] = {"complete": False}
                repeat[name].append(dict(seed=seed, passed=row["passed"], returncode=row["returncode"],
                                         injected_ack_losses=row["injected_ack_losses"], nodes=nodes))
        summaries["repeat_" + profile] = repeat
    multi = {}
    for f in sorted(b.glob("multi-*/**/result.json")):
        row = json.loads(f.read_text())
        row["valid_for_profile_comparison"] = (row.get("returncode") == 0 and
            row.get("valid_run", True) and
            all(n.get("complete_trace", False) for n in row["nodes"].values()) and not any(
            part in {"multi-results-event-direct-7-verified", "multi-results-event-direct-6-counts"}
            for part in f.relative_to(b).parts
        ))
        for i, node in row["nodes"].items():
            uart = f.parent / f"N{i}.uart.log"
            if uart.exists():
                node["mac"] = mac_summary(uart.read_text(errors="replace"))
        rates = [n.get("delivered", 0) / 20 for n in row["nodes"].values()]
        row["delivery_ratio_jain"] = (sum(rates)**2 / (len(rates)*sum(x*x for x in rates))
                                      if any(rates) and row["valid_for_profile_comparison"] else None)
        multi[str(f.relative_to(b))] = row
    summaries["multi"] = multi
    (a.report / "MEASUREMENTS.json").write_text(json.dumps(summaries, indent=2) + "\n")
    artifacts = []
    for f in sorted(b.glob("*/zephyr/zephyr.elf")):
        config = f.parent / ".config"
        version = f.parent / "include/generated/zephyr/version.h"
        cache = f.parents[1] / "CMakeCache.txt"
        base = None
        if cache.exists():
            match = re.search(r"^ZEPHYR_BASE:PATH=(.*)$", cache.read_text(errors="replace"), re.M)
            base = match.group(1) if match else None
        artifacts.append(dict(build=str(f.parents[1].relative_to(b)), zephyr_base=base, bytes=f.stat().st_size,
                              sha256=sha(f.read_bytes()), config_sha256=sha(config.read_bytes()) if config.exists() else None,
                              version=version.read_text() if version.exists() else None))
        if config.exists():
            files["configs/" + str(f.parents[1].relative_to(b)) + ".config"] = config.read_bytes()
    manifest = dict(artifacts=artifacts, zephyr_head=subprocess.check_output(
        ["git", "-C", str(a.zephyr), "rev-parse", "HEAD"], text=True).strip(),
        runtime_sha256=sha((a.runtime / "output/bin/Release/Infrastructure.dll").read_bytes()),
        runtime_config_sha256=sha(a.runtime_config.read_bytes()),
        note="Local ELF files are not in Git. Builds used multiple experimental Zephyr revisions and dirty test trees. "
             "Version headers and configuration hashes are recorded per build; see BASELINE.md for revision mapping.")
    files["build-artifacts.json"] = (json.dumps(manifest, indent=2) + "\n").encode()
    files["SHA256SUMS"] = "".join(f"{sha(data)}  {name}\n" for name, data in sorted(files.items())).encode()
    with zipfile.ZipFile(a.report / "evidence.zip", "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name, data in sorted(files.items()):
            z.writestr(name, data)
    print(f"{len(files)} evidence files, {len(artifacts)} local ELF descriptors")


if __name__ == "__main__":
    main()
