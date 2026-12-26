#!/usr/bin/env python3
"""Run dual-node test images sequentially. Output directory must not exist."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import time

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--tools", type=Path, required=True)
    p.add_argument("--worktree", type=Path, required=True)
    p.add_argument("--images", type=Path, required=True, help="prefix ending in ON-A/B and OFF-A/B")
    p.add_argument("--output", type=Path, required=True)
    args = p.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    t = args.tools
    env = os.environ.copy()
    env.update(DOTNET_ROOT=str(t/"dotnet-10"), DOTNET_CLI_HOME=str(t/"dotnet-home"),
               NUGET_PACKAGES=str(t/"nuget"), RENODE_CI_MODE="YES")
    env["PATH"] = f"{t}/venv-robot/bin:{t}/venv/bin:{t}/dotnet-10:" + env["PATH"]
    robot = args.worktree/"tests/platforms/zephyr/c1b_diagnostics/radio_probe"
    rows = []
    for mode, total in (("ON", 12), ("OFF", 3)):
        for i in range(1, total+1):
            name = f"{mode.lower()}-{i:02}"
            out = args.output/name
            out.mkdir()
            cmd = [str(t/"renode-host/renode-test"), "--skip-building", "--test-timeout", "120",
                   "--renode-config", str(t/"renode-config.ini"), "-r", str(out/"robot"),
                   "--variable", f"RENODE_ROOT:{t}/renode-host"]
            for role in ("A","B"):
                image = Path(f"{args.images}-{mode}-{role}")/"zephyr/zephyr.elf"
                cmd += ["--variable", f"ELF_{role}:{image}", "--variable",
                        f"UART_{role}:{out}/{role.lower()}.uart.log"]
            cmd.append(str(robot/("trace.robot" if mode == "ON" else "control.robot")))
            start = time.monotonic()
            with (out/"runner.log").open("w") as log:
                try:
                    rc = subprocess.run(cmd, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=180).returncode
                except subprocess.TimeoutExpired:
                    rc = 124
            rows.append(dict(run=name, rc=rc, seconds=round(time.monotonic()-start, 3), command=cmd))
            (args.output/"runs.json").write_text(json.dumps(rows, indent=2)+"\n")
            print(name, rc, flush=True)
    return any(row["rc"] for row in rows)

if __name__ == "__main__":
    raise SystemExit(main())
