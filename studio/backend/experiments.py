"""Terminal Worker records; keep live presentation separate from stored evidence."""

import hashlib
import hmac
import json
import os
import sqlite3
import subprocess
from contextlib import closing
from itertools import pairwise
from pathlib import Path
from typing import Annotated

from fastapi import APIRouter, HTTPException, Query, Request
from fastapi.responses import Response
from jsonschema import Draft202012Validator

ROOT = Path(__file__).resolve().parents[2]
router = APIRouter(prefix="/api/experiments")
PREVIEW_LIMIT = 25
ARCHIVE_FORMAT = "uim-studio-experiment"
ARCHIVE_VERSION = 1
MAX_ARCHIVE_BYTES = 64 * 1024 * 1024
ARCHIVE_SCHEMA = Draft202012Validator(
    json.loads(
        Path(__file__).with_name("experiment-archive-v1.schema.json").read_text()
    )
)
SCENARIO_SCHEMA = Draft202012Validator(
    json.loads((ROOT / "schemas/simulation-scenario-v1.schema.json").read_text())
)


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
    columns = {row[1] for row in db.execute("PRAGMA table_info(experiments)")}
    if "evidence_classification" not in columns:
        # Serialize first access and recheck under the write lock so concurrent
        # connections cannot both try to add the same migration column.
        db.execute("BEGIN IMMEDIATE")
        columns = {row[1] for row in db.execute("PRAGMA table_info(experiments)")}
        if "evidence_classification" not in columns:
            # Existing rows cannot be classified from their contents or age.
            # Unknown is the safe default, never eligible for cleanup.
            db.execute(
                """ALTER TABLE experiments ADD COLUMN evidence_classification TEXT
                   NOT NULL DEFAULT 'unknown'
                   CHECK (evidence_classification IN ('unknown','protected','ordinary'))"""
            )
        db.commit()
    return db


def connect_readonly():
    """Open an existing experiment database without schema creation or migration."""
    path = database_path().resolve()
    if not path.is_file():
        raise FileNotFoundError(path)
    db = sqlite3.connect(f"{path.as_uri()}?mode=ro", uri=True, timeout=1)
    db.row_factory = sqlite3.Row
    db.execute("PRAGMA query_only=ON")
    return db


def _has_classification(db):
    return "evidence_classification" in {
        row[1] for row in db.execute("PRAGMA table_info(experiments)")
    }


def _snapshot(db):
    """Hash all experiment content and classifications for stale-preview checks."""
    has_classification = _has_classification(db)
    classification = "evidence_classification" if has_classification else "'unknown'"
    rows = db.execute(
        f"""SELECT id, saved, scenario_id, seed, status, event_count, data,
                   {classification} AS evidence_classification
            FROM experiments ORDER BY id"""
    )
    digest = hashlib.sha256()
    for row in rows:
        payload = [
            row["id"],
            row["saved"],
            row["scenario_id"],
            row["seed"],
            row["status"],
            row["event_count"],
            hashlib.sha256((row["data"] or "").encode("utf-8")).hexdigest(),
            row["evidence_classification"],
        ]
        digest.update(
            json.dumps(payload, ensure_ascii=False, separators=(",", ":")).encode()
        )
        digest.update(b"\n")
    return digest.hexdigest()


def _cleanup_preview(db, retention_days):
    if not 1 <= retention_days <= 36500:
        raise HTTPException(422, "保留预览天数必须在 1 到 36500 之间")
    classification = (
        "evidence_classification"
        if _has_classification(db)
        else "'unknown' AS evidence_classification"
    )
    rows = (
        db.execute(
            f"""SELECT id, saved, scenario_id, status, event_count,
                   length(CAST(data AS BLOB)) AS payload_bytes,
                   {classification}
            FROM experiments
            WHERE evidence_classification = 'ordinary'
              AND julianday(saved) IS NOT NULL
              AND julianday(saved) < julianday('now', ?)
            ORDER BY saved ASC, id ASC LIMIT ?""",
            (f"-{retention_days} days", PREVIEW_LIMIT + 1),
        ).fetchall()
        if _has_classification(db)
        else []
    )
    count = (
        db.execute(
            """SELECT count(*), coalesce(sum(length(CAST(data AS BLOB))), 0)
           FROM experiments
           WHERE evidence_classification = 'ordinary'
             AND julianday(saved) IS NOT NULL
             AND julianday(saved) < julianday('now', ?)""",
            (f"-{retention_days} days",),
        ).fetchone()
        if _has_classification(db)
        else (0, 0)
    )
    return {
        "retention_days": retention_days,
        "cleanup_eligible_count": count[0],
        "cleanup_candidate_bytes": count[1],
        "cleanup_preview_records": [dict(row) for row in rows[:PREVIEW_LIMIT]],
        "cleanup_preview_truncated": len(rows) > PREVIEW_LIMIT,
        "cleanup_snapshot_token": hashlib.sha256(
            f"{retention_days}:{_snapshot(db)}".encode("ascii")
        ).hexdigest(),
    }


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
        "protected_record_count": 0,
        "cleanup_eligible_count": 0,
        "cleanup_candidate_bytes": 0,
        "cleanup_preview_records": [],
        "cleanup_preview_truncated": False,
        "cleanup_snapshot_token": None,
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
        has_classification = _has_classification(db)
        classification = (
            "evidence_classification"
            if has_classification
            else "'unknown' AS evidence_classification"
        )
        preview = db.execute(
            f"""SELECT id, saved, scenario_id, status, event_count,
                      length(CAST(data AS BLOB)) AS payload_bytes,
                      {classification}
               FROM experiments
               WHERE julianday(saved) IS NOT NULL
                 AND julianday(saved) < julianday('now', ?)
               ORDER BY saved ASC, id ASC LIMIT ?""",
            (f"-{retention_days} days", PREVIEW_LIMIT + 1),
        ).fetchall()
        unknown_count = (
            db.execute(
                """SELECT count(*) FROM experiments
                   WHERE evidence_classification = 'unknown'
                     AND julianday(saved) IS NOT NULL
                     AND julianday(saved) < julianday('now', ?)""",
                (f"-{retention_days} days",),
            ).fetchone()[0]
            if has_classification
            else older["record_count"]
        )
        protected_count = (
            db.execute(
                """SELECT count(*) FROM experiments
                   WHERE evidence_classification = 'protected'
                     AND julianday(saved) IS NOT NULL
                     AND julianday(saved) < julianday('now', ?)""",
                (f"-{retention_days} days",),
            ).fetchone()[0]
            if has_classification
            else 0
        )
        cleanup = _cleanup_preview(db, retention_days)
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
        # Unknown legacy records remain ineligible until explicit review.
        "unclassified_record_count": unknown_count,
        "protected_record_count": protected_count,
        **cleanup,
    }


def _archive_payload(record):
    return json.dumps(
        record,
        ensure_ascii=False,
        allow_nan=False,
        sort_keys=True,
        separators=(",", ":"),
    ).encode("utf-8")


def export_archive(record_id):
    with closing(connect()) as db:
        row = db.execute(
            """SELECT id,saved,scenario_id,seed,status,event_count,data
               FROM experiments WHERE id=?""",
            (record_id,),
        ).fetchone()
    if row is None:
        raise HTTPException(404, "实验记录不存在")
    record = dict(row)
    payload = _archive_payload(record)
    archive = {
        "manifest": {
            "format": ARCHIVE_FORMAT,
            "version": ARCHIVE_VERSION,
            "record_id": record["id"],
            "payload_bytes": len(payload),
            "sha256": hashlib.sha256(payload).hexdigest(),
        },
        "record": record,
    }
    body = json.dumps(archive, ensure_ascii=False, allow_nan=False, indent=2).encode(
        "utf-8"
    )
    if len(body) > MAX_ARCHIVE_BYTES:
        raise HTTPException(413, "实验归档超过 64 MiB")
    return Response(
        body,
        media_type="application/json",
        headers={
            "Content-Disposition": f'attachment; filename="uim-experiment-{record_id}.json"'
        },
    )


def restore_archive(archive):
    schema_error = next(ARCHIVE_SCHEMA.iter_errors(archive), None)
    if schema_error:
        raise HTTPException(422, "归档不符合 v1 格式")
    if not isinstance(archive, dict) or set(archive) != {"manifest", "record"}:
        raise HTTPException(422, "归档结构无效")
    manifest = archive["manifest"]
    record = archive["record"]
    manifest_keys = {"format", "version", "record_id", "payload_bytes", "sha256"}
    record_keys = {
        "id",
        "saved",
        "scenario_id",
        "seed",
        "status",
        "event_count",
        "data",
    }
    if (
        not isinstance(manifest, dict)
        or set(manifest) != manifest_keys
        or manifest["format"] != ARCHIVE_FORMAT
        or not isinstance(manifest["version"], int)
        or isinstance(manifest["version"], bool)
        or manifest["version"] != ARCHIVE_VERSION
        or not isinstance(record, dict)
        or set(record) != record_keys
    ):
        raise HTTPException(422, "不支持的实验归档格式")

    record_id = record["id"]
    if (
        not isinstance(record_id, int)
        or isinstance(record_id, bool)
        or record_id < 1
        or not isinstance(manifest["record_id"], int)
        or isinstance(manifest["record_id"], bool)
        or manifest["record_id"] != record_id
        or (record["saved"] is not None and not isinstance(record["saved"], str))
        or not all(
            isinstance(record[key], str)
            for key in ("scenario_id", "seed", "status", "data")
        )
        or not isinstance(record["event_count"], int)
        or isinstance(record["event_count"], bool)
        or record["event_count"] < 0
    ):
        raise HTTPException(422, "归档记录字段无效")

    try:
        data = json.loads(record["data"])
        json.dumps(data, allow_nan=False)
        canonical = _archive_payload(record)
    except (ValueError, TypeError, RecursionError):
        raise HTTPException(422, "归档实验数据不是有效 JSON")
    if not isinstance(data, dict):
        raise HTTPException(422, "归档实验数据结构无效")
    scenario = data.get("scenario")
    if (
        not isinstance(data.get("version"), int)
        or isinstance(data["version"], bool)
        or data["version"] != 1
        or not isinstance(data.get("events"), list)
        or any(
            not isinstance(event, dict)
            or event.get("type") != "event"
            or not isinstance(event.get("seq"), int)
            or isinstance(event.get("seq"), bool)
            or event["seq"] < 1
            or not isinstance(event.get("time_ns"), int)
            or isinstance(event.get("time_ns"), bool)
            or event["time_ns"] < 0
            or not isinstance(event.get("kind"), str)
            for event in data["events"]
        )
        or not isinstance(data.get("events_truncated"), bool)
        or not isinstance(data.get("event_count"), int)
        or isinstance(data.get("event_count"), bool)
        or data["event_count"] < 0
        or data["event_count"] < len(data["events"])
        or any(
            event["seq"] != index for index, event in enumerate(data["events"], start=1)
        )
        or data["events_truncated"] != (len(data["events"]) != data["event_count"])
        or not isinstance(data.get("build"), dict)
        or not isinstance(data["build"].get("worker_sha256"), str)
        or len(data["build"]["worker_sha256"]) != 64
        or any(
            char not in "0123456789abcdef" for char in data["build"]["worker_sha256"]
        )
        or (
            data["build"].get("checkout") is not None
            and not isinstance(data["build"].get("checkout"), str)
        )
        or not isinstance(scenario, dict)
        or scenario.get("scenario_id") != record["scenario_id"]
        or not isinstance(scenario.get("random"), dict)
        or scenario["random"].get("seed") != record["seed"]
        or data.get("status") != record["status"]
        or data.get("event_count") != record["event_count"]
    ):
        raise HTTPException(422, "归档记录摘要与实验数据不一致")
    try:
        scenario_error = next(SCENARIO_SCHEMA.iter_errors(scenario), None)
    except (RecursionError, ValueError):
        raise HTTPException(422, "归档场景结构无效")
    if scenario_error:
        raise HTTPException(422, "归档场景不符合 simulation-scenario-v1")

    digest = hashlib.sha256(canonical).hexdigest()
    if (
        not isinstance(manifest["payload_bytes"], int)
        or isinstance(manifest["payload_bytes"], bool)
        or manifest["payload_bytes"] != len(canonical)
        or not isinstance(manifest["sha256"], str)
        or not hmac.compare_digest(manifest["sha256"], digest)
    ):
        raise HTTPException(422, "归档校验失败")

    values = tuple(
        record[key]
        for key in ("saved", "scenario_id", "seed", "status", "event_count", "data")
    )
    try:
        with closing(connect()) as db, db:
            db.execute("BEGIN IMMEDIATE")
            existing = db.execute(
                """SELECT saved,scenario_id,seed,status,event_count,data
                   FROM experiments WHERE id=?""",
                (record_id,),
            ).fetchone()
            if existing is not None:
                if tuple(existing) != values:
                    raise HTTPException(409, "记录 ID 已存在且内容不同，未导入任何数据")
                return {"status": "already_present", "record_id": record_id}
            db.execute(
                """INSERT INTO experiments
                   (id,saved,scenario_id,seed,status,event_count,data)
                   VALUES (?,?,?,?,?,?,?)""",
                (record_id, *values),
            )
    except sqlite3.Error as exc:
        raise HTTPException(503, "无法恢复实验归档") from exc
    return {"status": "restored", "record_id": record_id}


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
                """SELECT id,saved,scenario_id,seed,status,event_count,
                          evidence_classification
            FROM experiments WHERE (? IS NULL OR id < ?) ORDER BY id DESC LIMIT 25""",
                (before, before),
            )
        ]


@router.get("/compare")
def compare(ids: Annotated[list[int], Query(min_length=2, max_length=4)]):
    if len(set(ids)) != len(ids) or any(record_id < 1 for record_id in ids):
        raise HTTPException(422, "请选择 2 到 4 条不同的实验记录")
    path = database_path()
    if not path.is_file():
        raise HTTPException(404, "实验记录不存在")
    placeholders = ",".join("?" for _ in ids)
    try:
        with closing(connect_readonly()) as db:
            rows = db.execute(
                f"""SELECT id,saved,scenario_id,seed,status,event_count,data
                    FROM experiments WHERE id IN ({placeholders})""",
                ids,
            ).fetchall()
    except (OSError, sqlite3.Error) as exc:
        raise HTTPException(503, "无法只读读取实验记录") from exc
    records = {row["id"]: row for row in rows}
    if len(records) != len(ids):
        raise HTTPException(404, "一个或多个实验记录不存在")

    result = []
    for record_id in ids:
        row = records[record_id]
        try:
            payload = json.loads(row["data"])
        except (TypeError, ValueError, RecursionError) as exc:
            raise HTTPException(422, f"实验记录 #{record_id} 的数据无法解析") from exc
        if not isinstance(payload, dict):
            raise HTTPException(422, f"实验记录 #{record_id} 的数据格式无效")

        scenario = payload.get("scenario")
        if not isinstance(scenario, dict):
            scenario = None
        random = scenario.get("random") if scenario else None
        scenario_seed = random.get("seed") if isinstance(random, dict) else None
        payload_status = payload.get("status")
        payload_event_count = payload.get("event_count")
        events = payload.get("events")
        result.append(
            {
                "record_id": row["id"],
                "saved": row["saved"],
                "scenario_id": row["scenario_id"],
                "seed": row["seed"],
                "status": row["status"],
                "event_count": row["event_count"],
                "payload_version": (
                    payload.get("version")
                    if isinstance(payload.get("version"), int)
                    and not isinstance(payload.get("version"), bool)
                    else None
                ),
                "scenario": scenario,
                "result": (
                    payload.get("result")
                    if isinstance(payload.get("result"), dict)
                    else None
                ),
                "build": (
                    payload.get("build")
                    if isinstance(payload.get("build"), dict)
                    else None
                ),
                "events_truncated": (
                    payload.get("events_truncated")
                    if isinstance(payload.get("events_truncated"), bool)
                    else None
                ),
                "stored_event_count": len(events) if isinstance(events, list) else None,
                "metadata_matches": {
                    "scenario_id": (
                        scenario.get("scenario_id") == row["scenario_id"]
                        if scenario and isinstance(scenario.get("scenario_id"), str)
                        else None
                    ),
                    "seed": (
                        scenario_seed == row["seed"]
                        if isinstance(scenario_seed, str)
                        else None
                    ),
                    "status": (
                        payload_status == row["status"]
                        if isinstance(payload_status, str)
                        else None
                    ),
                    "event_count": (
                        payload_event_count == row["event_count"]
                        if isinstance(payload_event_count, int)
                        and not isinstance(payload_event_count, bool)
                        else None
                    ),
                },
                "source_sha256": hashlib.sha256(
                    _archive_payload(dict(row))
                ).hexdigest(),
            }
        )
    return {"records": result}


def _event_device_ids(event, devices):
    found = []
    for field in ("device", "first", "second"):
        index = event.get(field)
        if isinstance(index, int) and not isinstance(index, bool):
            if 0 <= index < len(devices):
                device = devices[index]
                if isinstance(device, dict) and isinstance(device.get("id"), str):
                    found.append(device["id"])
        elif isinstance(index, str):
            found.append(index)
    executor = event.get("executor_device_id")
    if isinstance(executor, str):
        found.append(executor)
    return list(dict.fromkeys(found))


@router.get("/{record_id}/events")
def event_trace(
    record_id: int,
    offset: Annotated[int, Query(ge=0)] = 0,
    limit: Annotated[int, Query(ge=1, le=256)] = 100,
    kind: str | None = None,
    device_id: str | None = None,
    from_ns: Annotated[int | None, Query(ge=0)] = None,
    to_ns: Annotated[int | None, Query(ge=0)] = None,
):
    if from_ns is not None and to_ns is not None and from_ns > to_ns:
        raise HTTPException(422, "虚拟时间范围无效")
    try:
        with closing(connect_readonly()) as db:
            row = db.execute(
                "SELECT event_count,data FROM experiments WHERE id=?", (record_id,)
            ).fetchone()
    except FileNotFoundError as exc:
        raise HTTPException(404, "实验记录不存在") from exc
    except (OSError, sqlite3.Error) as exc:
        raise HTTPException(503, "无法只读读取实验记录") from exc
    if row is None:
        raise HTTPException(404, "实验记录不存在")
    try:
        payload = json.loads(row["data"])
    except (TypeError, ValueError, RecursionError) as exc:
        raise HTTPException(422, "实验记录数据无法解析") from exc
    if not isinstance(payload, dict) or not isinstance(payload.get("events"), list):
        raise HTTPException(422, "实验记录没有可读取的持久化事件列表")

    scenario = payload.get("scenario")
    devices = scenario.get("devices", []) if isinstance(scenario, dict) else []
    if not isinstance(devices, list):
        devices = []
    stored = payload["events"]
    filtered = []
    sequences = []
    ordered = True
    previous = None
    for item in stored:
        if not isinstance(item, dict):
            raise HTTPException(422, "实验事件数据格式无效")
        sequence = item.get("seq")
        if isinstance(sequence, int) and not isinstance(sequence, bool):
            if sequence < 1 or (previous is not None and sequence <= previous):
                ordered = False
            previous = sequence
            sequences.append(sequence)
        else:
            ordered = False
        time_ns = item.get("time_ns")
        if kind is not None and item.get("kind") != kind:
            continue
        if from_ns is not None and (
            not isinstance(time_ns, int)
            or isinstance(time_ns, bool)
            or time_ns < from_ns
        ):
            continue
        if to_ns is not None and (
            not isinstance(time_ns, int) or isinstance(time_ns, bool) or time_ns > to_ns
        ):
            continue
        device_ids = _event_device_ids(item, devices)
        if device_id is not None and device_id not in device_ids:
            continue
        filtered.append({**item, "device_ids": device_ids})

    gaps = []
    if ordered:
        if sequences and sequences[0] > 1:
            gaps.append(
                {"after": 0, "before": sequences[0], "missing": sequences[0] - 1}
            )
        gaps.extend(
            {"after": left, "before": right, "missing": right - left - 1}
            for left, right in pairwise(sequences)
            if right > left + 1
        )
        expected_count = payload.get("event_count")
        if (
            payload.get("events_truncated") is False
            and isinstance(expected_count, int)
            and not isinstance(expected_count, bool)
            and expected_count > 0
        ):
            last_sequence = sequences[-1] if sequences else 0
            if last_sequence < expected_count:
                gaps.append(
                    {
                        "after": last_sequence,
                        "before": expected_count + 1,
                        "missing": expected_count - last_sequence,
                    }
                )
    page = filtered[offset : offset + limit]
    next_offset = offset + len(page) if offset + len(page) < len(filtered) else None
    total_event_count = row["event_count"]
    payload_event_count = payload.get("event_count")
    events_truncated = payload.get("events_truncated")
    return {
        "record_id": record_id,
        "offset": offset,
        "limit": limit,
        "total_matching": len(filtered),
        "stored_event_count": len(stored),
        "event_count": total_event_count,
        "payload_event_count": payload_event_count,
        "events_truncated": events_truncated,
        "sequence_order_valid": ordered,
        "sequence_gaps": gaps if ordered else None,
        "events": page,
        "next_offset": next_offset,
    }


@router.get("/{record_id}/summary")
def experiment_summary(record_id: int):
    try:
        with closing(connect_readonly()) as db:
            row = db.execute(
                "SELECT saved,scenario_id,seed,status,event_count,data "
                "FROM experiments WHERE id=?",
                (record_id,),
            ).fetchone()
    except FileNotFoundError as exc:
        raise HTTPException(404, "实验记录不存在") from exc
    except (OSError, sqlite3.Error) as exc:
        raise HTTPException(503, "无法只读读取实验记录") from exc
    if row is None:
        raise HTTPException(404, "实验记录不存在")
    try:
        payload = json.loads(row["data"])
    except (TypeError, ValueError, RecursionError) as exc:
        raise HTTPException(422, "实验记录数据无法解析") from exc
    if not isinstance(payload, dict):
        raise HTTPException(422, "实验记录格式无效")
    events = payload.get("events")
    return {
        "record_id": record_id,
        "saved": row["saved"],
        "scenario_id": row["scenario_id"],
        "seed": row["seed"],
        "status": row["status"],
        "event_count": row["event_count"],
        "payload_event_count": payload.get("event_count"),
        "stored_event_count": len(events) if isinstance(events, list) else None,
        "events_truncated": payload.get("events_truncated"),
        "scenario": payload.get("scenario"),
        "result": payload.get("result"),
        "build": payload.get("build"),
        "error": payload.get("error"),
    }


@router.get("/storage")
def storage(retention_days: int = 90):
    if not 1 <= retention_days <= 36500:
        raise HTTPException(422, "保留预览天数必须在 1 到 36500 之间")
    try:
        return storage_overview(retention_days)
    except (OSError, sqlite3.Error) as exc:
        raise HTTPException(503, "无法读取实验数据库统计") from exc


@router.get("/cleanup/preview")
def cleanup_preview(retention_days: int = 90):
    """Return an evidence-safe snapshot; this route never deletes data."""
    if not 1 <= retention_days <= 36500:
        raise HTTPException(422, "保留预览天数必须在 1 到 36500 之间")
    path = database_path()
    if not path.is_file():
        return {
            "retention_days": retention_days,
            "cleanup_eligible_count": 0,
            "cleanup_candidate_bytes": 0,
            "cleanup_preview_records": [],
            "cleanup_preview_truncated": False,
            "cleanup_snapshot_token": None,
        }
    try:
        uri = path.resolve().as_uri() + "?mode=ro"
        with closing(sqlite3.connect(uri, uri=True, timeout=1)) as db:
            db.row_factory = sqlite3.Row
            db.execute("BEGIN")
            return _cleanup_preview(db, retention_days)
    except (OSError, sqlite3.Error) as exc:
        raise HTTPException(503, "无法生成实验清理预览") from exc


@router.post("/{record_id}/classification")
async def classify_record(record_id: int, request: Request):
    """Explicitly classify a record; unknown legacy records stay protected."""
    try:
        body = await request.json()
    except ValueError as exc:
        raise HTTPException(422, "保护分类请求无效") from exc
    if not isinstance(body, dict) or set(body) != {"classification", "confirmation"}:
        raise HTTPException(422, "保护分类请求无效")
    classification = body["classification"]
    if classification not in ("ordinary", "protected"):
        raise HTTPException(422, "分类必须为 ordinary 或 protected")
    if classification == "ordinary" and body["confirmation"] != (
        "I reviewed this record and it is not test or acceptance evidence"
    ):
        raise HTTPException(422, "将记录标为普通记录前必须确认已检查其证据用途")
    try:
        with closing(connect()) as db, db:
            cursor = db.execute(
                "UPDATE experiments SET evidence_classification=? WHERE id=?",
                (classification, record_id),
            )
            if cursor.rowcount != 1:
                raise HTTPException(404, "实验记录不存在")
    except sqlite3.Error as exc:
        raise HTTPException(503, "无法更新实验保护分类") from exc
    return {"record_id": record_id, "classification": classification}


@router.delete("/{record_id}")
async def cleanup_record(record_id: int, request: Request):
    """Delete one explicitly classified ordinary record after stale checks."""
    try:
        body = await request.json()
    except ValueError as exc:
        raise HTTPException(422, "清理确认无效") from exc
    if (
        not isinstance(body, dict)
        or set(body) != {"retention_days", "snapshot_token", "confirmation"}
        or not isinstance(body["retention_days"], int)
        or isinstance(body["retention_days"], bool)
        or not isinstance(body["snapshot_token"], str)
        or body["confirmation"] != f"DELETE #{record_id}"
    ):
        raise HTTPException(422, "清理确认无效")
    retention_days = body["retention_days"]
    if not 1 <= retention_days <= 36500:
        raise HTTPException(422, "保留预览天数必须在 1 到 36500 之间")
    try:
        with closing(connect()) as db:
            db.execute("BEGIN IMMEDIATE")
            current = _cleanup_preview(db, retention_days)
            if not hmac.compare_digest(
                body["snapshot_token"], current["cleanup_snapshot_token"]
            ):
                raise HTTPException(409, "数据库已变化，清理预览已过期，请重新预览")
            candidate = db.execute(
                """SELECT 1 FROM experiments
                   WHERE id=? AND evidence_classification='ordinary'
                     AND julianday(saved) IS NOT NULL
                     AND julianday(saved) < julianday('now', ?)""",
                (record_id, f"-{retention_days} days"),
            ).fetchone()
            if candidate is None:
                raise HTTPException(409, "记录不再符合清理条件，未删除")
            deleted = db.execute(
                "DELETE FROM experiments WHERE id=? AND evidence_classification='ordinary'",
                (record_id,),
            ).rowcount
            if deleted != 1:
                raise HTTPException(409, "记录状态已变化，未删除")
            db.commit()
    except sqlite3.Error as exc:
        raise HTTPException(503, "实验记录未能清理") from exc
    return {"status": "deleted", "record_id": record_id}


@router.get("/{record_id}/archive")
def archive(record_id: int):
    return export_archive(record_id)


@router.post("/restore")
async def restore(request: Request):
    if (
        request.headers.get("content-type", "").split(";", 1)[0].strip().lower()
        != "application/json"
    ):
        raise HTTPException(415, "实验归档必须使用 application/json")
    raw = bytearray()
    async for chunk in request.stream():
        if len(raw) + len(chunk) > MAX_ARCHIVE_BYTES:
            raise HTTPException(413, "实验归档超过 64 MiB")
        raw.extend(chunk)
    try:
        archive_data = json.loads(raw)
        json.dumps(archive_data, allow_nan=False)
    except (ValueError, RecursionError):
        raise HTTPException(422, "实验归档不是有效 JSON")
    return restore_archive(archive_data)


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
