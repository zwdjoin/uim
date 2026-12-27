#!/usr/bin/env python3
"""Archive selected completed runs and build metadata from the isolated validation lab."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import shutil

def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for part in iter(lambda: f.read(1024 * 1024), b""):
            h.update(part)
    return h.hexdigest()

def archive(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    with src.open("rb") as inp, dst.open("wb") as raw:
        with gzip.GzipFile(filename="", fileobj=raw, mode="wb", mtime=0) as out:
            shutil.copyfileobj(inp, out)

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--lab", required=True, type=Path)
    p.add_argument("--report", required=True, type=Path)
    p.add_argument("--temp-logs", required=True, type=Path)
    args = p.parse_args()
    lab, dest = args.lab, args.report / "evidence"
    for folder in sorted(lab.glob("runs-*")):
        result = folder / "results.json"
        if not result.exists():
            continue
        out = dest / folder.name
        out.mkdir(parents=True, exist_ok=True)
        shutil.copy2(result, out / result.name)
        for run in sorted(folder.glob("run-*")):
            for src in sorted(run.iterdir()):
                if src.is_file() and src.suffix == ".log":
                    archive(src, out / run.name / (src.name + ".gz"))
            xml = run / "robot/robot_output.xml"
            if xml.exists():
                archive(xml, out / run.name / "robot_output.xml.gz")
    for pattern in ("workqueue-*",):
        for folder in sorted(lab.glob(pattern)):
            if not folder.is_dir():
                continue
            for name in ("uart.log", "runner.log", "exit-code"):
                src = folder / name
                if src.exists():
                    archive(src, dest / folder.name / (name + ".gz"))
            xml = folder / "robot/robot_output.xml"
            if xml.exists():
                archive(xml, dest / folder.name / "robot_output.xml.gz")
    logs = dest / "logs"
    patterns = ("host-*.log", "core-*.log", "ci-*.log", "pre6-patch-*.log",
                "hal-lifecycle.log", "pre12-1-sha-check.log", "fw-original-*-*.log", "final-hal-v2-build-index.log",
                "final-hal/*-*.log", "final-hal-v2/*-*.log", "observe-*-*.log",
                "continuous-*.log", "temp-workqueue-*.log",
                "model-diagnostic/*-check.log", "model-diagnostic/*-apply.log",
                "model-diagnostic/build.log")
    for pattern in patterns:
        for src in sorted(lab.glob(pattern)):
            if src.is_file():
                name = src.relative_to(lab).as_posix().replace("/", "__")
                archive(src, logs / (name + ".gz"))
    for name in ("build-temp.log", "test-temp.log", "test-temp-v2.log", "test-radio-temp.log"):
        archive(args.temp_logs / name, logs / (name + ".gz"))
    artifacts = []
    candidates = list((lab / "final-hal-v2").glob("fw-*/zephyr/zephyr.elf"))
    for pattern in ("fw-original-*", "observe-*", "continuous-*", "ci-core",
                    "ci-pre6", "ci-core-final-hal", "core-clean", "temp-workqueue-fw-v2"):
        candidates.extend(x / "zephyr/zephyr.elf" for x in lab.glob(pattern) if x.is_dir())
    configs = dest / "configs"
    for elf in sorted(set(candidates)):
        if not elf.is_file():
            continue
        config = elf.parent / ".config"
        cfg_hash = sha(config) if config.exists() else None
        if cfg_hash and not (configs / (cfg_hash + ".config.gz")).exists():
            archive(config, configs / (cfg_hash + ".config.gz"))
        artifacts.append({"path": elf.relative_to(lab).as_posix(), "bytes": elf.stat().st_size,
                          "sha256": sha(elf), "config_sha256": cfg_hash})
    (dest / "LOCAL-BUILD-ARTIFACTS.json").write_text(json.dumps({
        "scope": "Local build outputs only; ELF binaries are not archived",
        "artifacts": artifacts}, indent=2) + "\n")

if __name__ == "__main__":
    main()
