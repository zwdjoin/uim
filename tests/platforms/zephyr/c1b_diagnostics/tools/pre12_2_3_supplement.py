#!/usr/bin/env python3
"""Run reverse, continuous and untraced comparisons using separately built ELFs."""
import argparse
import hashlib
import json
import os
import re
import subprocess
import time
from pathlib import Path

p = argparse.ArgumentParser()
for name in ("runtime", "config", "robot", "build", "output"):
    p.add_argument("--" + name, required=True, type=Path)
a = p.parse_args()
a.output.mkdir(parents=True, exist_ok=False)
cases = [(f"untraced-{mode}-{size}", a.build / f"{mode}-{size}-A",
          a.build / f"{mode}-{size}-B", False)
         for mode in ("fw", "sim") for size in (0, 456, 1024)]
cases += [(f"reverse-{size}", a.build.parent / "supplement-v2" / f"reverse-{size}-A",
           a.build.parent / "supplement-v2" / f"reverse-{size}-B", False)
          for size in (0, 456, 1024)]
cases += [("continuous", a.build.parent / "supplement-v2/continuous-0-A",
           a.build.parent / "supplement-v2/continuous-0-B", True)]
results = []
for label, ba, bb, continuous in cases:
    out = a.output / label
    out.mkdir()
    env = os.environ.copy()
    for key in ("UIM_PRE12_DROP_ACK_ONCE", "UIM_WINDOW_TRACE", "UIM_TRACE_MODE",
                "UIM_PRE12_TRACE"):
        env.pop(key, None)
    cmd = [str(a.runtime.resolve() / "renode-test"), "--robot-framework-remote-server-port",
           "0", "--skip-building", "--save-logs", "always", "--renode-config",
           str(a.config.resolve()), "-r", str((out / "robot").resolve()),
           "--variable", f"RENODE_ROOT:{a.runtime.resolve()}"]
    hashes = {}
    for role, directory in (("A", ba), ("B", bb)):
        elf = (directory / "zephyr/zephyr.elf").resolve()
        hashes[role] = hashlib.sha256(elf.read_bytes()).hexdigest()
        cmd += ["--variable", f"ELF_{role}:{elf}", "--variable",
                f"UART_{role}:{(out / (role + '.uart.log')).resolve()}"]
    cmd.append(str(a.robot.resolve()))
    start = time.monotonic()
    with (out / "runner.log").open("wb") as log:
        try:
            rc = subprocess.run(cmd, env=env, stdout=log, stderr=subprocess.STDOUT,
                                timeout=360).returncode
        except subprocess.TimeoutExpired:
            rc = 124
    nodes = {}
    for role in "AB":
        path = out / (role + ".uart.log")
        text = path.read_text(errors="replace") if path.exists() else ""
        nodes[role] = re.findall(r"C1B_(?:WIRELESS_RESULT|EXCHANGES)[^\n]*", text)
    ok = rc == 0 and all(any("done=1 failed=0 status=0" in s for s in nodes[r])
                         for r in "AB")
    if continuous:
        ok = ok and all(any("count=20 expected=20" in s for s in nodes[r]) for r in "AB")
    results.append(dict(label=label, passed=ok, returncode=rc, nodes=nodes,
                        elf_sha256=hashes, seconds=round(time.monotonic() - start, 3)))
    (a.output / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    print(label, "PASS" if ok else "FAIL", flush=True)
