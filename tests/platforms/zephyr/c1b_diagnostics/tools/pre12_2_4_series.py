#!/usr/bin/env python3
"""Run seed-controlled independent MAC sessions. Requires existing local Renode/ELFs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import time

p = argparse.ArgumentParser()
for name in ("runtime", "config", "build", "output"):
    p.add_argument("--" + name, type=Path, required=True)
p.add_argument("--template", default="observe-{size}-{role}/zephyr/zephyr.elf")
p.add_argument("--seed", type=int, action="append", required=True)
p.add_argument("--size", type=int, action="append", default=[])
p.add_argument("--barrier", action="store_true", help="Use the synchronized startup controller")
p.add_argument("--continuous", action="store_true", help="Require 20 completed round trips")
p.add_argument("--robot", help="Override the Robot suite selected by the mode")
p.add_argument("--drop-ack", action="store_true", help="Use the verified ACK-loss packet hook")
p.add_argument("--quantum", default="0.00001")
p.add_argument("--timeout", type=int, default=900, help="Host timeout per Renode session in seconds")
a = p.parse_args()
a.output.mkdir(parents=True, exist_ok=False)
if a.robot:
    robot_name = a.robot
elif a.continuous:
    robot_name = "pre12_2_4_continuous_fault.robot" if a.drop_ack else "pre12_2_4_continuous.robot"
elif a.barrier:
    robot_name = "pre12_2_4_barrier_fault.robot" if a.drop_ack else "pre12_2_4_barrier.robot"
else:
    robot_name = "pre12_2_4_fault.robot" if a.drop_ack else "pre12_2_4_control.robot"
robot = Path(__file__).with_name(robot_name).resolve()
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
results = []
for seed in a.seed:
    for size in a.size or [0, 456, 1024]:
        out = a.output / f"seed-{seed}-{size}"
        out.mkdir()
        elfs = {r: (a.build / a.template.format(size=size, role=r)).resolve() for r in "AB"}
        cmd = [str(a.runtime.resolve() / "renode-test"), "--skip-building",
               "--robot-framework-remote-server-port", "0", "--save-logs", "always",
               "--renode-config", str(a.config.resolve()), "-r", str((out / "robot").resolve()),
               "--variable", f"RENODE_ROOT:{a.runtime.resolve()}", "--variable", f"SEED:{seed}",
               "--variable", f"QUANTUM:{a.quantum}"]
        for r in "AB":
            cmd += ["--variable", f"ELF_{r}:{elfs[r]}", "--variable",
                    f"UART_{r}:{(out / (r + '.uart.log')).resolve()}"]
        cmd.append(str(robot))
        env = os.environ.copy()
        for key in ("UIM_PRE12_DROP_ACK_ONCE", "UIM_WINDOW_TRACE", "UIM_TRACE_MODE",
                    "UIM_PRE12_TRACE"):
            env.pop(key, None)
        start = time.monotonic()
        with (out / "runner.log").open("wb") as log:
            with subprocess.Popen(cmd, env=env, stdout=log, stderr=subprocess.STDOUT,
                                  start_new_session=True) as process:
                try:
                    rc = process.wait(timeout=a.timeout)
                except subprocess.TimeoutExpired:
                    # Terminate this session and its Renode children together.
                    os.killpg(process.pid, signal.SIGTERM)
                    try:
                        process.wait(timeout=10)
                    except subprocess.TimeoutExpired:
                        os.killpg(process.pid, signal.SIGKILL)
                        process.wait()
                    rc = 124
        nodes = {}
        for r in "AB":
            f = out / f"{r}.uart.log"
            text = f.read_text(errors="replace") if f.exists() else ""
            nodes[r] = re.findall(r"C1B_WIRELESS_RESULT[^\n]*", text)
        fault_log = "\n".join(f.read_text(errors="replace") for f in
                              (out / "robot" / "logs").glob("*.log"))
        injected = fault_log.count("UIM_TEST_ACK_DROPPED")
        expected = "done=1 failed=0 status=0" if a.continuous else "done=1 failed=0 status=0 received=1"
        ok = rc == 0 and (not a.drop_ack or injected == 2) and all(
            any(expected in x for x in nodes[r]) for r in "AB")
        exchanges = {}
        if a.continuous:
            for r in "AB":
                path = out / (r + ".uart.log")
                exchanges[r] = re.findall(r"C1B_EXCHANGES[^\n]*", path.read_text(errors="replace"))
            ok = ok and all(any("count=20 expected=20" in x for x in exchanges[r]) for r in "AB")
        results.append(dict(seed=seed, core_bytes=size + 56, passed=ok, returncode=rc,
                            nodes=nodes, exchanges=exchanges, drop_ack=a.drop_ack, injected_ack_losses=injected, quantum=a.quantum, command=cmd,
                            elf_sha256={r: sha(elfs[r]) for r in "AB"},
                            config_sha256={r: sha(elfs[r].parent / ".config") for r in "AB"},
                            runtime_sha256=sha(a.runtime / "output/bin/Release/Infrastructure.dll"),
                            seconds=round(time.monotonic() - start, 3)))
        (a.output / "results.json").write_text(json.dumps(results, indent=2) + "\n")
        print(seed, size, "PASS" if ok else "FAIL", flush=True)
