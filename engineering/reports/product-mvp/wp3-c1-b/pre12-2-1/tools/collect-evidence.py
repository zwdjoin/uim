#!/usr/bin/env python3
"""Archive exact runner outputs; never edits the source experiment directory."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path

def digest(data):
    return hashlib.sha256(data).hexdigest()

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("lab", type=Path)
    ap.add_argument("output", type=Path)
    args = ap.parse_args()
    lab, out = args.lab.resolve(), args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    manifest = []
    names = sorted(p for p in lab.iterdir() if p.is_dir() and (p / "results.json").is_file())
    for directory in names:
        dest = out / directory.name
        dest.mkdir(exist_ok=True)
        data = (directory / "results.json").read_bytes()
        (dest / "results.json").write_bytes(data)
        manifest.append({"file": str((dest / "results.json").relative_to(out)), "sha256": digest(data)})
        for run in sorted(directory.glob("run-*")):
            for name in ("A.uart.log", "B.uart.log", "runner.log"):
                src = run / name
                if not src.is_file():
                    continue
                raw = src.read_bytes()
                target = dest / run.name / (name + ".gz")
                target.parent.mkdir(exist_ok=True)
                target.write_bytes(gzip.compress(raw, mtime=0))
                manifest.append({"file": str(target.relative_to(out)), "sha256": digest(target.read_bytes()),
                                 "uncompressed_sha256": digest(raw), "bytes": len(raw)})
    for pattern in ("trace-ring-v2-*.csv*", "K-filtered-*.csv*", "K-trace-*.csv*"):
        for src in sorted(lab.glob(pattern)):
            raw = src.read_bytes()
            target = out / (src.name + ".gz")
            target.write_bytes(gzip.compress(raw, mtime=0))
            manifest.append({"file": target.name, "sha256": digest(target.read_bytes()),
                             "uncompressed_sha256": digest(raw), "bytes": len(raw)})
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")

if __name__ == "__main__":
    main()
