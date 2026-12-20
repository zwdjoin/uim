"""Terminal Worker records; keep live presentation separate from stored evidence."""

import hashlib
import json
import os
import sqlite3
import subprocess
from contextlib import closing
from pathlib import Path

from fastapi import APIRouter, HTTPException
from fastapi.responses import Response

ROOT = Path(__file__).resolve().parents[2]
router = APIRouter(prefix="/api/experiments")


def connect():
    path = Path(os.environ.get("STUDIO_DB", ROOT / "runs" / "studio.sqlite3"))
    path.parent.mkdir(exist_ok=True, parents=True)
    db = sqlite3.connect(path, timeout=1)
    db.row_factory = sqlite3.Row
    db.execute("""CREATE TABLE IF NOT EXISTS experiments(
       id INTEGER PRIMARY KEY, saved TEXT DEFAULT CURRENT_TIMESTAMP,
       scenario_id TEXT, seed TEXT, status TEXT, event_count INTEGER, data TEXT)""")
    return db


def build(worker):
    try:
        revision = (
            subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, timeout=2)
            .decode()
            .strip()
        )
    except (OSError, subprocess.SubprocessError):
        revision = None
    with worker.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    return {"checkout": revision, "worker_sha256": digest}


class Record:
    def __init__(self, worker):
        self.version = build(worker)
        self.events = []
        self.bytes = 0

    def append(self, event, size):
        self.bytes += size
        if self.bytes <= 16 * 1024 * 1024:
            self.events.append(event)

    def save(self, state, total):
        scenario = state["scenario"]
        payload = json.dumps(
            dict(
                version=1,
                build=self.version,
                **state,
                events=self.events,
                event_count=total,
                events_truncated=len(self.events) != total,
            ),
            allow_nan=False,
        )
        with closing(connect()) as db, db:
            return db.execute(
                """INSERT INTO experiments
             (scenario_id,seed,status,event_count,data) VALUES (?,?,?,?,?)""",
                (
                    scenario["scenario_id"],
                    scenario["random"]["seed"],
                    state["status"],
                    total,
                    payload,
                ),
            ).lastrowid


@router.get("")
def history(before: int | None = None):
    with closing(connect()) as db:
        return [
            dict(row)
            for row in db.execute(
                """SELECT id,saved,scenario_id,seed,status,event_count
            FROM experiments WHERE (? IS NULL OR id < ?) ORDER BY id DESC LIMIT 25""",
                (before, before),
            )
        ]


@router.get("/{record_id}")
def experiment(record_id: int, download: bool = False):
    with closing(connect()) as db:
        row = db.execute(
            "SELECT data FROM experiments WHERE id=?", (record_id,)
        ).fetchone()
    if row is None:
        raise HTTPException(404, "实验记录不存在")
    headers = (
        {"Content-Disposition": f'attachment; filename="experiment-{record_id}.json"'}
        if download
        else {}
    )
    return Response(row["data"], media_type="application/json", headers=headers)
