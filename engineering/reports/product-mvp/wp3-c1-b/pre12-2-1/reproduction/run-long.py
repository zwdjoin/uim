#!/usr/bin/env python3
"""Run independent two-node Renode sessions and preserve unmodified UART logs."""
import argparse
import collections
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time

def sha(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def observations(text):
    events = collections.Counter(re.findall(r"C1B_RADIO [^\n]*?event=(\w+)", text))
    fragments = collections.Counter(re.findall(r"C1B_FRAG [^\n]*?dispatch=(\d+)", text))
    return {
        "result": re.findall(r"C1B_WIRELESS_RESULT[^\n]*", text),
        "radio_events": dict(events),
        "fragment_dispatch": dict(fragments),
        "fragment_summary": re.findall(r"C1B_FRAG_END[^\n]*", text),
        "radio_summary": re.findall(r"C1B_RADIO_END[^\n]*", text),
        "queue_summary": re.findall(r"(?:C1B_STACK_END|PRE12_ACK_DIAG_END)[^\n]*", text),
    }

def main():
    p = argparse.ArgumentParser()
    for name in ("runtime", "config", "robot", "elf-a", "elf-b", "output"):
        p.add_argument("--" + name, required=True, type=Path)
    p.add_argument("--repeat", type=int, default=1)
    args = p.parse_args()
    if args.repeat < 1:
        p.error("repeat must be positive")
    args.output.mkdir(parents=True, exist_ok=False)
    env = os.environ.copy()
    env.pop("UIM_PRE12_DROP_ACK_ONCE", None)
    env.pop("UIM_PRE12_TRACE", None)
    meta = {
        "elf_a_sha256": sha(args.elf_a), "elf_b_sha256": sha(args.elf_b),
        "infrastructure_sha256": sha(args.runtime / "output/bin/Release/Infrastructure.dll"),
        "platform_sha256": sha(args.runtime / "platforms/cpus/nrf52840.repl"),
        "robot_sha256": sha(args.robot), "runs": [],
    }
    for i in range(1, args.repeat + 1):
        out = args.output.resolve() / f"run-{i:02}"
        out.mkdir()
        cmd = [str(args.runtime.resolve() / "renode-test"), "--skip-building",
               "--save-logs", "always", "--renode-config", str(args.config.resolve()),
               "-r", str(out / "robot"), "--variable", f"RENODE_ROOT:{args.runtime.resolve()}"]
        for role, elf in (("A", args.elf_a), ("B", args.elf_b)):
            cmd += ["--variable", f"ELF_{role}:{elf.resolve()}",
                    "--variable", f"UART_{role}:{out / (role + '.uart.log')}"]
        cmd.append(str(args.robot.resolve()))
        start = time.monotonic()
        with (out / "runner.log").open("w") as log:
            try:
                rc = subprocess.run(cmd, env=env, stdout=log, stderr=subprocess.STDOUT,
                                    timeout=360, check=False).returncode
            except subprocess.TimeoutExpired:
                rc = 124
        nodes = {}
        for role in "AB":
            path = out / (role + ".uart.log")
            nodes[role] = observations(path.read_text(errors="replace") if path.exists() else "")
        delivered = rc == 0 and all(
            any("done=1 failed=0 status=0" in r for r in nodes[role]["result"]) for role in "AB")
        meta["runs"].append({"run": i, "returncode": rc, "delivered": delivered,
                             "seconds": round(time.monotonic() - start, 3), "nodes": nodes,
                             "command": cmd})
        (args.output / "results.json").write_text(json.dumps(meta, indent=2) + "\n")
        print(f"run {i}/{args.repeat}: rc={rc} delivered={delivered}", flush=True)

if __name__ == "__main__":
    main()
