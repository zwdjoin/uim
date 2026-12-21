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
PREVIEW_LIMIT = 25


def database_path():
    return Path(os.environ.get("STUDIO_DB", ROOT / "runs" / "studio.sqlite3"))


def connect():
    path = database_path()
    path.parent.mkdir(exist_ok=True, parents=True)
    db = sqlite3.connect(path, timeout=1)
    db.row_factory = sqlite3.Row
    db.execute("""CREATE TABLE IF NOT EXISTS experiments(
       id INTEGER PRIMARY KEY, saved TEXT DEFAULT CURRENT_TIMESTAMP,
       scenario_id TEXT, seed TEXT, status TEXT, event_count INTEGER, data TEXT)""")
    return db


def _empty_storage(retention_days):
    return {
        "database_exists": False,
        "database_bytes": 0,
        "page_size": 0,
        "page_count": 0,
        "allocated_bytes": 0,
        "free_bytes": 0,
        "record_count": 0,
        "payload_bytes": 0,
        "event_count": 0,
        "retention_days": retention_days,
        "older_record_count": 0,
        "older_payload_bytes": 0,
        "oldest_older_saved": None,
        "unknown_age_count": 0,
        "preview_records": [],
        "preview_truncated": False,
        "unclassified_record_count": 0,
        "cleanup_eligible_count": 0,
    }


def storage_overview(retention_days):
    """Read actual SQLite storage without creating or modifying the database."""
    path = database_path()
    if not path.is_file():
        return _empty_storage(retention_days)

    uri = path.resolve().as_uri() + "?mode=ro"
    with closing(sqlite3.connect(uri, uri=True, timeout=1)) as db:
        db.row_factory = sqlite3.Row
        db.execute("BEGIN")
        table = db.execute(
            "SELECT 1 FROM sqlite_master WHERE type='table' AND name='experiments'"
        ).fetchone()
        if table is None:
            raise sqlite3.DatabaseError("experiments table is missing")

        page_size = db.execute("PRAGMA page_size").fetchone()[0]
        page_count = db.execute("PRAGMA page_count").fetchone()[0]
        free_pages = db.execute("PRAGMA freelist_count").fetchone()[0]
        totals = db.execute(
            """SELECT count(*) AS record_count,
                      coalesce(sum(length(CAST(data AS BLOB))), 0) AS payload_bytes,
                      coalesce(sum(event_count), 0) AS event_count
               FROM experiments"""
        ).fetchone()
        older = db.execute(
            """SELECT count(*) AS record_count,
                      coalesce(sum(length(CAST(data AS BLOB))), 0) AS payload_bytes,
                      min(saved) AS oldest_saved
               FROM experiments
               WHERE julianday(saved) IS NOT NULL
                 AND julianday(saved) < julianday('now', ?)""",
            (f"-{retention_days} days",),
        ).fetchone()
        unknown_age_count = db.execute(
            "SELECT count(*) FROM experiments WHERE saved IS NULL OR julianday(saved) IS NULL"
        ).fetchone()[0]
        preview = db.execute(
            """SELECT id, saved, scenario_id, status, event_count,
                      length(CAST(data AS BLOB)) AS payload_bytes
               FROM experiments
               WHERE julianday(saved) IS NOT NULL
                 AND julianday(saved) < julianday('now', ?)
               ORDER BY saved ASC, id ASC LIMIT ?""",
            (f"-{retention_days} days", PREVIEW_LIMIT + 1),
        ).fetchall()
        database_bytes = path.stat().st_size

    preview_truncated = len(preview) > PREVIEW_LIMIT
    preview = preview[:PREVIEW_LIMIT]
    return {
        "database_exists": True,
        "database_bytes": database_bytes,
        "page_size": page_size,
        "page_count": page_count,
        "allocated_bytes": page_size * page_count,
        "free_bytes": page_size * free_pages,
        "record_count": totals["record_count"],
        "payload_bytes": totals["payload_bytes"],
        "event_count": totals["event_count"],
        "retention_days": retention_days,
        "older_record_count": older["record_count"],
        "older_payload_bytes": older["payload_bytes"],
        "oldest_older_saved": older["oldest_saved"],
        "unknown_age_count": unknown_age_count,
        "preview_records": [dict(row) for row in preview],
        "preview_truncated": preview_truncated,
        # No reliable evidence classification exists yet. Keep every record.
        "unclassified_record_count": older["record_count"],
        "cleanup_eligible_count": 0,
    }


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


@router.get("/storage")
def storage(retention_days: int = 90):
    if not 1 <= retention_days <= 36500:
        raise HTTPException(422, "保留预览天数必须在 1 到 36500 之间")
    try:
        return storage_overview(retention_days)
    except (OSError, sqlite3.Error) as exc:
        raise HTTPException(503, "无法读取实验数据库统计") from exc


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
