#!/usr/bin/env python3
"""Estimate illustrative energy scenarios from emulator scheduler observations."""
import argparse
import json
from pathlib import Path
import re
from pre12_2_5_perf import distribution


def estimate(measurements):
    result = {}
    for profile, groups in measurements.items():
        if not profile.startswith("repeat_"):
            continue
        result[profile] = {}
        for label, runs in groups.items():
            match = re.fullmatch(r"(\d+)-fault[01]", label)
            if not match:
                continue
            size = int(match[1]) + 56  # Collector labels use application payload bytes.
            cpu, rx, per_byte = [], [], []
            for run in runs:
                if not run["passed"]:
                    continue
                for node in run["nodes"].values():
                    active, idle = node.get("scheduler_active_s"), node.get("scheduler_idle_s")
                    received = node.get("received", 0)
                    if active is None or idle is None or not received:
                        continue
                    # mA * s * V gives mJ. These are scenarios, not hardware measurements.
                    cpu_mj = 3 * (3.3 * active + .00316 * idle)
                    rx_mj = 3 * 6.53 * (active + idle)
                    cpu.append(cpu_mj)
                    rx.append(rx_mj)
                    per_byte.append((cpu_mj + rx_mj) / (received * size))
            result[profile][label] = dict(cpu_only_mj=distribution(cpu),
                continuous_rx_radio_component_mj=distribution(rx),
                cpu_plus_continuous_rx_mj_per_received_core_byte=distribution(per_byte))
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--measurements", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    a = p.parse_args()
    data = estimate(json.loads(a.measurements.read_text()))
    a.output.write_text(json.dumps(data, indent=2) + "\n")


if __name__ == "__main__":
    main()
