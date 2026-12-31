#!/usr/bin/env python3
"""Run independent two-node sessions without forcing the senders to serialize."""
import argparse
import hashlib
import json
import os
import re
import subprocess
import time
from pathlib import Path

p = argparse.ArgumentParser()
for name in ("runtime", "trace-runtime", "config", "build", "output"):
    p.add_argument("--" + name, type=Path, required=True)
p.add_argument("--trace-all", action="store_true")
a = p.parse_args()
a.output.mkdir(parents=True, exist_ok=False)
robot = Path(__file__).with_name("pre12_2_3_control.robot").resolve()

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

results = []
for phase in ("normal", "fault", "contention"):
    for i in range(10):
        size = (0, 456, 1024)[i % 3]
        label = f"{phase}-{i + 1:02}-{size}"
        out = a.output / label
        out.mkdir()
        mode = "sim" if phase == "contention" else "fw"
        elfs = {role: (a.build / f"{mode}-{size}-{role}/zephyr/zephyr.elf").resolve()
                for role in "AB"}
        env = os.environ.copy()
        for key in ("UIM_PRE12_DROP_ACK_ONCE", "UIM_WINDOW_TRACE", "UIM_TRACE_MODE",
                    "UIM_PRE12_TRACE"):
            env.pop(key, None)
        trace = phase == "fault" or a.trace_all
        runtime = a.trace_runtime if trace else a.runtime
        if trace:
            env.update(UIM_TRACE_MODE="FILTERED",
                       UIM_WINDOW_TRACE=str((out / "trace.csv").resolve()))
        if phase == "fault":
            env["UIM_PRE12_DROP_ACK_ONCE"] = "1"
        cmd = [str(runtime.resolve() / "renode-test"), "--skip-building",
               "--save-logs", "always", "--renode-config", str(a.config.resolve()),
               "-r", str((out / "robot").resolve()),
               "--variable", f"RENODE_ROOT:{runtime.resolve()}"]
        for role in "AB":
            cmd += ["--variable", f"ELF_{role}:{elfs[role]}",
                    "--variable", f"UART_{role}:{(out / (role + '.uart.log')).resolve()}"]
        cmd.append(str(robot))
        start = time.monotonic()
        with (out / "runner.log").open("wb") as log:
            try:
                rc = subprocess.run(cmd, env=env, stdout=log, stderr=subprocess.STDOUT,
                                    timeout=360).returncode
            except subprocess.TimeoutExpired:
                rc = 124
        nodes = {}
        for role in "AB":
            uart = out / (role + ".uart.log")
            text = uart.read_text(errors="replace") if uart.exists() else ""
            nodes[role] = re.findall(r"C1B_WIRELESS_RESULT[^\n]*", text)
        ok = rc == 0 and all(any("done=1 failed=0 status=0 received=1" in line
                                  for line in nodes[r]) for r in "AB")
        results.append(dict(label=label, phase=phase, core_frame_bytes=size + 56,
                            passed=ok, returncode=rc, nodes=nodes, traced=trace,
                            infrastructure_sha256=sha(runtime / "output/bin/Release/Infrastructure.dll"),
                            seconds=round(time.monotonic() - start, 3),
                            elf_sha256={r: sha(elfs[r]) for r in "AB"}, command=cmd))
        (a.output / "results.json").write_text(json.dumps(results, indent=2) + "\n")
        print(label, "PASS" if ok else "FAIL", flush=True)
