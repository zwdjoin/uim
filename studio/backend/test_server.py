import json
import time

import pytest
import server
from fastapi.testclient import TestClient


@pytest.fixture
def api():
    with TestClient(server.app) as client:
        yield client


def load(api, name="three-device-chain"):
    data = api.get(f"/api/examples/{name}.json").json()
    response = api.post("/api/load", json=data)
    assert response.status_code == 200, response.text
    return {
        "instance": response.json()["instance"],
        "generation": response.json()["generation"],
        "request_id": "run",
    }


def finish(api):
    for _ in range(3000):
        state = api.get("/api/state").json()
        if state["status"] not in (
            "running",
            "stopping",
            "saving",
            "pausing",
            "paused",
            "resuming",
            "stepping",
        ):
            return state
        time.sleep(0.03)
    pytest.fail("worker timeout")


def test_validation(api):
    assert api.post("/api/load", json={}).status_code == 422
    assert (
        api.post(
            "/api/load", json={}, headers={"Origin": "https://example.com"}
        ).status_code
        == 403
    )
    old = load(api)
    cmd = load(api)
    assert api.post("/api/start", json=old).status_code == 409
    assert api.post("/api/stop", json=cmd).status_code == 409
    assert api.post("/api/pause", json=old).status_code == 409


@pytest.mark.parametrize(
    "name",
    [
        "three-device-chain",
        "one-hundred-chain-partition-recovery",
        "four-device-heterogeneous-environment",
    ],
)
def test_run(api, name):
    cmd = load(api, name)
    with api.websocket_connect("/api/ws") as ws:
        assert ws.receive_json()["status"] == "loaded"
        assert api.post("/api/start", json=cmd).json()["status"] == "running"
        assert api.post("/api/start", json=cmd).status_code == 200
        assert api.post("/api/stop", json=cmd).status_code == 409
    state = finish(api)
    assert state["status"] == "completed", state["error"]
    assert state["result"]["cores_closed"] == len(state["scenario"]["devices"])
    assert len(state["snapshot"]["devices"]) == len(state["scenario"]["devices"])
    assert state["time_ns"] > 0
    if "chain" in name:
        assert {"link_down", "link_up"} <= {e["kind"] for e in state["events"]}


def test_stop(api):
    cmd = load(api, "one-hundred-chain-baseline")
    api.post("/api/start", json=cmd)
    time.sleep(0.1)
    assert api.post("/api/stop", json={**cmd, "request_id": "stop"}).status_code == 200
    final = finish(api)
    assert final["status"] == "stopped", final.get("error")
    assert (
        api.get("/api/experiments").json()[0]["status"]
        == api.get("/api/state").json()["status"]
    )
    assert server.session.process is None


def test_pause_time_step_event_step_resume_and_stop(api):
    cmd = load(api, "one-hundred-chain-baseline")
    assert api.post("/api/start", json=cmd).status_code == 200
    deadline = time.monotonic() + 10
    while api.get("/api/state").json()["status"] not in ("running", "completed"):
        assert time.monotonic() < deadline
        time.sleep(0.01)
    assert (
        api.post("/api/pause", json={**cmd, "request_id": "pause"}).status_code == 200
    )
    deadline = time.monotonic() + 10
    while api.get("/api/state").json()["status"] != "paused":
        assert time.monotonic() < deadline
        time.sleep(0.01)
    paused = api.get("/api/state").json()
    assert (
        api.post("/api/pause", json={**cmd, "request_id": "pause"}).status_code == 200
    )
    assert (
        api.post("/api/resume", json={**cmd, "request_id": "pause"}).status_code == 409
    )
    time.sleep(0.15)
    assert api.get("/api/state").json()["time_ns"] == paused["time_ns"]

    assert (
        api.post(
            "/api/step-time", json={**cmd, "request_id": "time-step", "step_ns": 1000}
        ).status_code
        == 200
    )
    deadline = time.monotonic() + 10
    while api.get("/api/state").json()["status"] != "paused":
        assert time.monotonic() < deadline
        time.sleep(0.01)
    after_time_step = api.get("/api/state").json()
    assert after_time_step["time_ns"] > paused["time_ns"]
    step_events = [event for event in after_time_step["events"] if event.get("control")]
    assert any(event["kind"] == "control_step_completed" for event in step_events)

    assert (
        api.post(
            "/api/step-event", json={**cmd, "request_id": "event-step"}
        ).status_code
        == 200
    )
    deadline = time.monotonic() + 10
    while api.get("/api/state").json()["status"] != "paused":
        assert time.monotonic() < deadline
        time.sleep(0.01)
    event_stepped = api.get("/api/state").json()
    assert (
        sum(e.get("kind") == "control_step_completed" for e in event_stepped["events"])
        == 2
    )
    assert (
        api.post("/api/resume", json={**cmd, "request_id": "resume"}).status_code == 200
    )
    deadline = time.monotonic() + 10
    while not any(
        event.get("kind") == "control_resumed"
        for event in api.get("/api/state").json()["events"]
    ):
        assert time.monotonic() < deadline
        time.sleep(0.01)
    assert api.post("/api/stop", json={**cmd, "request_id": "stop"}).status_code == 200
    final = finish(api)
    assert final["status"] == "stopped", final.get("error")
    assert server.session.process is None


def test_event_step_applies_external_scenario_boundary(api):
    scenario = api.get("/api/examples/three-device-chain.json").json()
    scenario["scenario_id"] = "control-external-event-step"
    scenario["simulation"]["period_ns"] = 10000
    scenario["simulation"]["duration_ns"] = 30000
    scenario["workload"]["task_count"] = 0
    scenario["events"] = [
        {
            "kind": "link_down",
            "time_ns": 1,
            "first_device": 0,
            "second_device": 1,
        }
    ]
    loaded = api.post("/api/load", json=scenario)
    assert loaded.status_code == 200, loaded.text
    cmd = {
        "instance": loaded.json()["instance"],
        "generation": loaded.json()["generation"],
        "request_id": "external-event-run",
    }
    assert api.post("/api/start", json=cmd).status_code == 200
    deadline = time.monotonic() + 10
    while api.get("/api/state").json()["status"] != "running":
        assert time.monotonic() < deadline
        time.sleep(0.01)
    assert (
        api.post("/api/pause", json={**cmd, "request_id": "pause"}).status_code == 200
    )
    deadline = time.monotonic() + 10
    while api.get("/api/state").json()["status"] != "paused":
        assert time.monotonic() < deadline
        time.sleep(0.01)
    before = api.get("/api/state").json()
    assert not any(event.get("kind") == "link_down" for event in before["events"])
    assert (
        api.post(
            "/api/step-event", json={**cmd, "request_id": "external-event"}
        ).status_code
        == 200
    )
    deadline = time.monotonic() + 10
    while True:
        after = api.get("/api/state").json()
        if after["status"] == "paused" and any(
            event.get("kind") == "control_step_completed" for event in after["events"]
        ):
            break
        assert time.monotonic() < deadline
        time.sleep(0.01)
    assert after["time_ns"] == 1
    assert sum(event.get("kind") == "link_down" for event in after["events"]) == 1
    assert after["snapshot"]["links"] == [[1, 2]]
    assert api.post("/api/stop", json={**cmd, "request_id": "stop"}).status_code == 200
    final = finish(api)
    assert final["status"] == "stopped", final.get("error")
    assert server.session.process is None


def test_event_step_without_scheduled_event_stays_at_safe_boundary(api):
    scenario = api.get("/api/examples/three-device-chain.json").json()
    scenario["scenario_id"] = "control-no-pending-event"
    scenario["simulation"]["period_ns"] = 100000000
    scenario["simulation"]["duration_ns"] = 5000000
    scenario["devices"] = [scenario["devices"][0]]
    scenario["network"]["topology"] = "full"
    scenario["workload"]["task_count"] = 0
    scenario["events"] = []
    loaded = api.post("/api/load", json=scenario)
    assert loaded.status_code == 200, loaded.text
    cmd = {
        "instance": loaded.json()["instance"],
        "generation": loaded.json()["generation"],
        "request_id": "no-event-run",
    }
    assert api.post("/api/start", json=cmd).status_code == 200
    deadline = time.monotonic() + 10
    while api.get("/api/state").json()["status"] != "running":
        assert time.monotonic() < deadline
        time.sleep(0.01)
    assert (
        api.post("/api/pause", json={**cmd, "request_id": "pause"}).status_code == 200
    )
    deadline = time.monotonic() + 10
    while api.get("/api/state").json()["status"] != "paused":
        assert time.monotonic() < deadline
        time.sleep(0.01)
    paused_time = api.get("/api/state").json()["time_ns"]
    assert (
        api.post(
            "/api/step-event", json={**cmd, "request_id": "empty-step"}
        ).status_code
        == 200
    )
    deadline = time.monotonic() + 10
    while True:
        state = api.get("/api/state").json()
        completed = [
            event["time_ns"]
            for event in state["events"]
            if event.get("kind") == "control_step_completed"
        ]
        if state["status"] == "paused" and completed:
            break
        assert time.monotonic() < deadline
        time.sleep(0.01)
    assert completed[-1] == paused_time
    assert api.post("/api/stop", json={**cmd, "request_id": "stop"}).status_code == 200
    final = finish(api)
    assert final["status"] == "stopped", final.get("error")


@pytest.mark.parametrize("failure", ["timeout", "crash"])
def test_unknown(api, monkeypatch, failure):
    cmd = load(api, "one-hundred-chain-baseline")
    if failure == "timeout":
        monkeypatch.setattr(server, "TIMEOUT", 0.001)
    api.post("/api/start", json=cmd)
    if failure == "crash":
        import os
        import signal

        os.kill(server.session.process.pid, signal.SIGKILL)
    assert finish(api)["status"] == "unknown"
    assert (
        api.get("/api/experiments").json()[0]["status"]
        == api.get("/api/state").json()["status"]
    )


def test_restart():
    with TestClient(server.app) as client:
        old = load(client)
    with TestClient(server.app) as client:
        cmd = load(client)
        assert client.post("/api/start", json=old).status_code == 409
        with client.websocket_connect("/api/ws") as ws:
            assert ws.receive_json()["status"] == "loaded"
            client.post("/api/start", json=cmd)
            assert ws.receive_json()["status"] in ("running", "completed")


@pytest.fixture(autouse=True)
def isolated_database(tmp_path, monkeypatch):
    monkeypatch.setenv("STUDIO_DB", str(tmp_path / "test.sqlite3"))


def test_restart_history():
    with TestClient(server.app) as client:
        client.post(
            "/api/start", json=load(client, "four-device-heterogeneous-environment")
        )
        state = finish(client)
    with TestClient(server.app) as client:
        (row,) = client.get("/api/experiments").json()
        assert row["id"] == state["experiment_id"]
        response = client.get(f"/api/experiments/{row['id']}?download=true")
        assert "attachment" in response.headers["content-disposition"]
        record = response.json()
        assert record["result"] == state["result"]
        assert record["scenario"] == state["scenario"]
        assert record["events"] == state["events"]
        assert not record["events_truncated"]
        assert len(record["build"]["worker_sha256"]) == 64
        assert client.get("/api/experiments/0").status_code == 404


def _comparison_payload(
    scenario_id="comparison-run",
    seed="7",
    status="completed",
    event_count=3,
    schema_version=1,
    events_truncated=False,
):
    return {
        "version": 1,
        "scenario": {
            "schema_version": schema_version,
            "scenario_id": scenario_id,
            "random": {"seed": seed},
            "devices": [{"id": "device-a"}],
            "events": [],
        },
        "status": status,
        "event_count": event_count,
        "result": {"tasks_succeeded": 1},
        "build": {"checkout": "abc123", "worker_sha256": "f" * 64},
        "events": [{"seq": 1, "time_ns": 9, "kind": "link_up"}],
        "events_truncated": events_truncated,
    }


def _insert_comparison_record(db, record_id, payload, **overrides):
    values = {
        "saved": "2026-12-22 09:00:00",
        "scenario_id": payload["scenario"]["scenario_id"],
        "seed": payload["scenario"]["random"]["seed"],
        "status": payload["status"],
        "event_count": payload["event_count"],
        "data": json.dumps(payload, separators=(",", ":")),
    }
    values.update(overrides)
    db.execute(
        """INSERT INTO experiments
           (id,saved,scenario_id,seed,status,event_count,data)
           VALUES (?,?,?,?,?,?,?)""",
        (
            record_id,
            values["saved"],
            values["scenario_id"],
            values["seed"],
            values["status"],
            values["event_count"],
            values["data"],
        ),
    )


def test_comparison_projects_two_to_four_records_without_event_payload(api):
    from contextlib import closing

    with closing(server.experiments.connect()) as db, db:
        _insert_comparison_record(db, 1, _comparison_payload())
        _insert_comparison_record(
            db,
            2,
            _comparison_payload(
                scenario_id="second-run",
                seed="9",
                schema_version=2,
                events_truncated=True,
            ),
        )
    path = server.experiments.database_path()
    before = path.read_bytes()
    response = api.get("/api/experiments/compare", params=[("ids", 2), ("ids", 1)])
    assert response.status_code == 200, response.text
    records = response.json()["records"]
    assert [record["record_id"] for record in records] == [2, 1]
    assert records[0]["scenario"]["schema_version"] == 2
    assert records[0]["events_truncated"] is True
    assert records[0]["stored_event_count"] == 1
    assert "events" not in records[0]
    assert records[0]["source_sha256"]
    assert records[0]["metadata_matches"] == {
        "scenario_id": True,
        "seed": True,
        "status": True,
        "event_count": True,
    }
    assert path.read_bytes() == before


def test_comparison_marks_conflicting_metadata_unknown(api):
    from contextlib import closing

    with closing(server.experiments.connect()) as db, db:
        _insert_comparison_record(db, 1, _comparison_payload())
        _insert_comparison_record(
            db,
            2,
            _comparison_payload(),
            seed="8",
            status="unknown",
            event_count=4,
        )
    records = api.get(
        "/api/experiments/compare", params=[("ids", 1), ("ids", 2)]
    ).json()["records"]
    assert records[1]["metadata_matches"] == {
        "scenario_id": True,
        "seed": False,
        "status": False,
        "event_count": False,
    }


def test_comparison_rejects_invalid_or_missing_records_without_creating_database(
    api, monkeypatch, tmp_path
):
    missing = tmp_path / "missing" / "studio.sqlite3"
    monkeypatch.setenv("STUDIO_DB", str(missing))
    assert api.get("/api/experiments/compare", params=[("ids", 1)]).status_code == 422
    assert (
        api.get("/api/experiments/compare", params=[("ids", 1), ("ids", 1)]).status_code
        == 422
    )
    assert (
        api.get(
            "/api/experiments/compare",
            params=[("ids", 1), ("ids", 2), ("ids", 3), ("ids", 4), ("ids", 5)],
        ).status_code
        == 422
    )
    assert (
        api.get("/api/experiments/compare", params=[("ids", 1), ("ids", 2)]).status_code
        == 404
    )
    assert not missing.exists()
    assert not missing.parent.exists()


def test_comparison_reads_legacy_database_without_migrating_it(
    api, monkeypatch, tmp_path
):
    import hashlib
    import sqlite3

    path = tmp_path / "legacy studio.sqlite3"
    monkeypatch.setenv("STUDIO_DB", str(path))
    db = sqlite3.connect(path)
    db.execute(
        """CREATE TABLE experiments(
           id INTEGER PRIMARY KEY, saved TEXT, scenario_id TEXT, seed TEXT,
           status TEXT, event_count INTEGER, data TEXT)"""
    )
    _insert_comparison_record(db, 1, _comparison_payload())
    _insert_comparison_record(db, 2, _comparison_payload(scenario_id="legacy-second"))
    db.commit()
    db.close()
    before = hashlib.sha256(path.read_bytes()).digest()
    response = api.get("/api/experiments/compare", params=[("ids", 1), ("ids", 2)])
    assert response.status_code == 200, response.text
    assert hashlib.sha256(path.read_bytes()).digest() == before
    db = sqlite3.connect(path)
    columns = {row[1] for row in db.execute("PRAGMA table_info(experiments)")}
    db.close()
    assert "evidence_classification" not in columns


def test_comparison_reports_unreadable_record_without_mutating_database(api):
    from contextlib import closing

    with closing(server.experiments.connect()) as db, db:
        _insert_comparison_record(db, 1, _comparison_payload())
        _insert_comparison_record(db, 2, _comparison_payload(), data="not-json")
    path = server.experiments.database_path()
    before = path.read_bytes()
    response = api.get("/api/experiments/compare", params=[("ids", 1), ("ids", 2)])
    assert response.status_code == 422
    assert path.read_bytes() == before


def test_comparison_returns_real_worker_records_without_changing_database(api):
    ids = []
    for name in ("three-device-chain", "four-device-heterogeneous-environment"):
        cmd = load(api, name)
        assert api.post("/api/start", json=cmd).status_code == 200
        state = finish(api)
        assert state["status"] == "completed", state.get("error")
        ids.append(state["experiment_id"])
    path = server.experiments.database_path()
    before = path.read_bytes()
    response = api.get(
        "/api/experiments/compare", params=[("ids", ids[0]), ("ids", ids[1])]
    )
    assert response.status_code == 200, response.text
    records = response.json()["records"]
    assert [record["scenario"]["scenario_id"] for record in records] == [
        "three-device-chain-temperature-v1",
        "four-device-heterogeneous-environment-v1",
    ]
    assert all(record["build"]["worker_sha256"] for record in records)
    assert all(record["result"] for record in records)
    assert path.read_bytes() == before


def test_storage_overview_previews_without_changing_records(api):
    from contextlib import closing

    with closing(server.experiments.connect()) as db, db:
        old_id = db.execute(
            """INSERT INTO experiments
               (saved, scenario_id, seed, status, event_count, data)
               VALUES (datetime('now', '-120 days'), 'old-test', '1',
                       'completed', 7, '{"events": []}')"""
        ).lastrowid
        db.execute(
            """INSERT INTO experiments
               (saved, scenario_id, seed, status, event_count, data)
               VALUES (datetime('now'), 'recent-run', '2',
                       'completed', 3, '{"events": []}')"""
        )
        unknown_id = db.execute(
            """INSERT INTO experiments
               (saved, scenario_id, seed, status, event_count, data)
               VALUES (NULL, 'unknown-time', '3', 'completed', 0, '{}')"""
        ).lastrowid
        malformed_id = db.execute(
            """INSERT INTO experiments
               (saved, scenario_id, seed, status, event_count, data)
               VALUES ('not-a-date', 'malformed-time', '4', 'completed', 0, '{}')"""
        ).lastrowid
    path = server.experiments.database_path()
    size_before = path.stat().st_size

    response = api.get("/api/experiments/storage?retention_days=90")

    assert response.status_code == 200, response.text
    report = response.json()
    assert report["database_exists"]
    assert report["database_bytes"] == size_before
    assert report["allocated_bytes"] == report["page_size"] * report["page_count"]
    assert report["record_count"] == 4
    assert report["event_count"] == 10
    assert report["older_record_count"] == 1
    assert report["unclassified_record_count"] == 1
    assert report["unknown_age_count"] == 2
    assert report["cleanup_eligible_count"] == 0
    assert report["preview_records"][0]["id"] == old_id
    assert {row["id"] for row in api.get("/api/experiments").json()} == {
        old_id,
        old_id + 1,
        unknown_id,
        malformed_id,
    }
    assert path.stat().st_size == size_before


def test_storage_overview_does_not_create_missing_database(api, tmp_path, monkeypatch):
    path = tmp_path / "not-created.sqlite3"
    monkeypatch.setenv("STUDIO_DB", str(path))

    response = api.get("/api/experiments/storage")

    assert response.status_code == 200
    assert response.json()["database_exists"] is False
    assert not path.exists()
    preview = api.get("/api/experiments/cleanup/preview")
    assert preview.status_code == 200
    assert preview.json()["cleanup_snapshot_token"] is None
    assert not path.exists()


def test_storage_retention_days_are_bounded(api):
    assert api.get("/api/experiments/storage?retention_days=0").status_code == 422
    assert api.get("/api/experiments/storage?retention_days=36501").status_code == 422


def _insert_cleanup_record(db, scenario_id, age_days=120):
    return db.execute(
        """INSERT INTO experiments
           (saved, scenario_id, seed, status, event_count, data)
           VALUES (datetime('now', ?), ?, '1', 'completed', 1, '{"events": []}')""",
        (f"-{age_days} days", scenario_id),
    ).lastrowid


def test_legacy_records_are_unknown_and_never_cleanup_eligible(
    api, tmp_path, monkeypatch
):
    import sqlite3

    path = tmp_path / "legacy.sqlite3"
    with sqlite3.connect(path) as db:
        db.execute(
            """CREATE TABLE experiments(
               id INTEGER PRIMARY KEY, saved TEXT, scenario_id TEXT, seed TEXT,
               status TEXT, event_count INTEGER, data TEXT)"""
        )
        db.execute(
            """INSERT INTO experiments VALUES
               (1, datetime('now','-120 days'), 'legacy', '1', 'completed', 1, '{}')"""
        )
    monkeypatch.setenv("STUDIO_DB", str(path))

    overview = api.get("/api/experiments/storage").json()
    assert overview["cleanup_eligible_count"] == 0
    assert overview["unclassified_record_count"] == 1
    assert overview["preview_records"][0]["evidence_classification"] == "unknown"
    cleanup = api.get("/api/experiments/cleanup/preview").json()
    assert cleanup["cleanup_eligible_count"] == 0
    with sqlite3.connect(path) as db:
        assert "evidence_classification" not in {
            row[1] for row in db.execute("PRAGMA table_info(experiments)")
        }
    assert api.get("/api/experiments").json()[0]["evidence_classification"] == "unknown"
    with server.experiments.connect() as db:
        assert (
            db.execute(
                "SELECT evidence_classification FROM experiments WHERE id=1"
            ).fetchone()[0]
            == "unknown"
        )


def test_concurrent_first_access_serializes_classification_migration(
    tmp_path, monkeypatch
):
    import sqlite3
    from concurrent.futures import ThreadPoolExecutor

    path = tmp_path / "concurrent-legacy.sqlite3"
    with sqlite3.connect(path) as db:
        db.execute(
            """CREATE TABLE experiments(
               id INTEGER PRIMARY KEY, saved TEXT, scenario_id TEXT, seed TEXT,
               status TEXT, event_count INTEGER, data TEXT)"""
        )
        db.execute(
            """INSERT INTO experiments VALUES
               (1, datetime('now','-120 days'), 'legacy', '1', 'completed', 1, '{}')"""
        )
    monkeypatch.setenv("STUDIO_DB", str(path))

    def open_and_read():
        db = server.experiments.connect()
        try:
            return db.execute(
                "SELECT evidence_classification FROM experiments WHERE id=1"
            ).fetchone()[0]
        finally:
            db.close()

    with ThreadPoolExecutor(max_workers=8) as pool:
        assert list(pool.map(lambda _: open_and_read(), range(16))) == ["unknown"] * 16
    with sqlite3.connect(path) as db:
        assert (
            sum(
                row[1] == "evidence_classification"
                for row in db.execute("PRAGMA table_info(experiments)")
            )
            == 1
        )


def test_cleanup_requires_explicit_classification_confirmation_and_deletes_one(api):
    from contextlib import closing

    with closing(server.experiments.connect()) as db, db:
        record_id = _insert_cleanup_record(db, "old-unclassified")
    preview = api.get("/api/experiments/cleanup/preview").json()
    assert preview["cleanup_eligible_count"] == 0
    denied = api.post(
        f"/api/experiments/{record_id}/classification",
        json={"classification": "ordinary", "confirmation": ""},
    )
    assert denied.status_code == 422
    classified = api.post(
        f"/api/experiments/{record_id}/classification",
        json={
            "classification": "ordinary",
            "confirmation": "I reviewed this record and it is not test or acceptance evidence",
        },
    )
    assert classified.status_code == 200
    preview = api.get("/api/experiments/cleanup/preview").json()
    assert preview["cleanup_eligible_count"] == 1
    assert preview["cleanup_preview_records"][0]["id"] == record_id
    deleted = api.request(
        "DELETE",
        f"/api/experiments/{record_id}",
        json={
            "retention_days": 90,
            "snapshot_token": preview["cleanup_snapshot_token"],
            "confirmation": f"DELETE #{record_id}",
        },
    )
    assert deleted.status_code == 200, deleted.text
    assert deleted.json() == {"status": "deleted", "record_id": record_id}
    assert api.get(f"/api/experiments/{record_id}").status_code == 404


def test_cleanup_rejects_stale_snapshot_and_protected_rows(api):
    from contextlib import closing

    with closing(server.experiments.connect()) as db, db:
        record_id = _insert_cleanup_record(db, "old-explicit-ordinary")
    assert (
        api.post(
            f"/api/experiments/{record_id}/classification",
            json={
                "classification": "ordinary",
                "confirmation": "I reviewed this record and it is not test or acceptance evidence",
            },
        ).status_code
        == 200
    )
    preview = api.get("/api/experiments/cleanup/preview").json()
    with closing(server.experiments.connect()) as db, db:
        _insert_cleanup_record(db, "new-record-after-preview", age_days=200)
    stale = api.request(
        "DELETE",
        f"/api/experiments/{record_id}",
        json={
            "retention_days": 90,
            "snapshot_token": preview["cleanup_snapshot_token"],
            "confirmation": f"DELETE #{record_id}",
        },
    )
    assert stale.status_code == 409
    assert api.get(f"/api/experiments/{record_id}").status_code == 200
    protected = api.post(
        f"/api/experiments/{record_id}/classification",
        json={"classification": "protected", "confirmation": ""},
    )
    assert protected.status_code == 200
    latest = api.get("/api/experiments/cleanup/preview").json()
    assert latest["cleanup_eligible_count"] == 0


def test_cleanup_delete_failure_rolls_back_and_preserves_record(api):
    from contextlib import closing

    with closing(server.experiments.connect()) as db, db:
        record_id = _insert_cleanup_record(db, "delete-trigger-failure")
    assert (
        api.post(
            f"/api/experiments/{record_id}/classification",
            json={
                "classification": "ordinary",
                "confirmation": "I reviewed this record and it is not test or acceptance evidence",
            },
        ).status_code
        == 200
    )
    preview = api.get("/api/experiments/cleanup/preview").json()
    with closing(server.experiments.connect()) as db, db:
        db.execute(
            """CREATE TRIGGER reject_experiment_delete BEFORE DELETE ON experiments
               BEGIN SELECT RAISE(ABORT, 'blocked'); END"""
        )
    failed = api.request(
        "DELETE",
        f"/api/experiments/{record_id}",
        json={
            "retention_days": 90,
            "snapshot_token": preview["cleanup_snapshot_token"],
            "confirmation": f"DELETE #{record_id}",
        },
    )
    assert failed.status_code == 503
    assert api.get(f"/api/experiments/{record_id}").status_code == 200


def _insert_archive_source(db):
    import json

    scenario = json.loads(
        (server.ROOT / "scenarios/runtime/three-device-chain.json").read_text()
    )
    data = {
        "version": 1,
        "build": {"checkout": "a" * 40, "worker_sha256": "b" * 64},
        "status": "completed",
        "event_count": 0,
        "scenario": scenario,
        "events": [],
        "events_truncated": False,
    }
    payload = json.dumps(data, separators=(",", ":"))
    db.execute(
        """INSERT INTO experiments
           (id, saved, scenario_id, seed, status, event_count, data)
               VALUES (7, '2026-12-21 00:00:00', ?, ?, 'completed', 0, ?)""",
        (scenario["scenario_id"], scenario["random"]["seed"], payload),
    )


def _insert_event_trace_record(
    db, record_id, events, *, truncated=False, total_count=None
):
    import json

    scenario = json.loads(
        (server.ROOT / "scenarios/runtime/three-device-chain.json").read_text()
    )
    data = {
        "version": 1,
        "build": {"checkout": "a" * 40, "worker_sha256": "b" * 64},
        "status": "completed",
        "event_count": (
            total_count
            if total_count is not None
            else len(events) + (4 if truncated else 0)
        ),
        "scenario": scenario,
        "events": events,
        "events_truncated": truncated,
    }
    db.execute(
        """INSERT INTO experiments
           (id, scenario_id, seed, status, event_count, data)
           VALUES (?, ?, ?, 'completed', ?, ?)""",
        (
            record_id,
            scenario["scenario_id"],
            scenario["random"]["seed"],
            data["event_count"],
            json.dumps(data, separators=(",", ":")),
        ),
    )


def test_persisted_event_trace_paginates_filters_and_preserves_sequence(api):
    from contextlib import closing

    events = [
        {
            "type": "event",
            "seq": 1,
            "time_ns": 10,
            "kind": "link_down",
            "first": 0,
            "second": 1,
        },
        {
            "type": "event",
            "seq": 2,
            "time_ns": 10,
            "kind": "task_result",
            "executor_device_id": "abcd",
        },
        {
            "type": "event",
            "seq": 4,
            "time_ns": 20,
            "kind": "link_up",
            "first": 0,
            "second": 1,
        },
    ]
    with closing(server.experiments.connect()) as db, db:
        _insert_event_trace_record(db, 41, events, truncated=True)
    before = server.experiments.database_path().read_bytes()

    first = api.get("/api/experiments/41/events", params={"limit": 2})
    assert first.status_code == 200, first.text
    page = first.json()
    assert [event["seq"] for event in page["events"]] == [1, 2]
    assert [event["time_ns"] for event in page["events"]] == [10, 10]
    assert page["next_offset"] == 2
    assert page["stored_event_count"] == 3
    assert page["event_count"] == 7
    assert page["events_truncated"] is True
    assert page["sequence_gaps"] == [{"after": 2, "before": 4, "missing": 1}]
    assert page["events"][0]["device_ids"] == ["sensor-0", "relay-1"]

    filtered = api.get(
        "/api/experiments/41/events",
        params={"kind": "link_up", "device_id": "sensor-0", "from_ns": 20},
    )
    assert filtered.status_code == 200, filtered.text
    assert [event["seq"] for event in filtered.json()["events"]] == [4]
    assert filtered.json()["sequence_gaps"] == [{"after": 2, "before": 4, "missing": 1}]
    assert server.experiments.database_path().read_bytes() == before


def test_persisted_event_trace_detects_sequence_boundary_gaps(api):
    from contextlib import closing

    with closing(server.experiments.connect()) as db, db:
        _insert_event_trace_record(
            db,
            43,
            [{"seq": 2, "time_ns": 10, "kind": "link_down"}],
            total_count=2,
        )
        _insert_event_trace_record(
            db,
            44,
            [
                {"seq": 1, "time_ns": 10, "kind": "link_down"},
                {"seq": 2, "time_ns": 20, "kind": "link_up"},
            ],
            total_count=3,
        )
        _insert_event_trace_record(db, 45, [], total_count=3)
        _insert_event_trace_record(
            db,
            46,
            [{"seq": 1, "time_ns": 10, "kind": "link_down"}],
            truncated=True,
            total_count=5,
        )
        _insert_event_trace_record(
            db,
            47,
            [{"seq": 0, "time_ns": 10, "kind": "invalid"}],
            total_count=1,
        )

    assert api.get("/api/experiments/43/events").json()["sequence_gaps"] == [
        {"after": 0, "before": 2, "missing": 1}
    ]
    assert api.get("/api/experiments/44/events").json()["sequence_gaps"] == [
        {"after": 2, "before": 4, "missing": 1}
    ]
    assert api.get("/api/experiments/45/events").json()["sequence_gaps"] == [
        {"after": 0, "before": 4, "missing": 3}
    ]
    truncated = api.get("/api/experiments/46/events").json()
    assert truncated["events_truncated"] is True
    assert truncated["sequence_gaps"] == []
    malformed = api.get("/api/experiments/47/events").json()
    assert malformed["sequence_order_valid"] is False
    assert malformed["sequence_gaps"] is None


def test_persisted_event_trace_rejects_invalid_ranges_and_handles_missing_data(
    api, monkeypatch, tmp_path
):
    assert (
        api.get("/api/experiments/41/events", params={"offset": -1}).status_code == 422
    )
    assert (
        api.get(
            "/api/experiments/41/events", params={"from_ns": 20, "to_ns": 10}
        ).status_code
        == 422
    )
    monkeypatch.setenv("STUDIO_DB", str(tmp_path / "missing.sqlite3"))
    response = api.get("/api/experiments/41/events")
    assert response.status_code == 404
    assert not (tmp_path / "missing.sqlite3").exists()


def test_experiment_summary_is_readonly_and_omits_event_payload(api):
    from contextlib import closing

    events = [{"type": "event", "seq": 1, "time_ns": 5, "kind": "scenario_loaded"}]
    with closing(server.experiments.connect()) as db, db:
        _insert_event_trace_record(db, 42, events)
    path = server.experiments.database_path()
    before = path.read_bytes()
    response = api.get("/api/experiments/42/summary")
    assert response.status_code == 200, response.text
    summary = response.json()
    assert summary["stored_event_count"] == 1
    assert summary["scenario"]["scenario_id"] == "three-device-chain-temperature-v1"
    assert "events" not in summary
    assert path.read_bytes() == before


def test_experiment_archive_restores_without_overwrite(api, tmp_path, monkeypatch):
    import hashlib
    import json
    from contextlib import closing

    source = server.experiments.database_path()
    with closing(server.experiments.connect()) as db, db:
        _insert_archive_source(db)

    response = api.get("/api/experiments/7/archive")
    assert response.status_code == 200, response.text
    assert "uim-experiment-7.json" in response.headers["content-disposition"]
    archive = response.json()
    assert server.experiments.ARCHIVE_SCHEMA.is_valid(archive)
    canonical = json.dumps(
        archive["record"],
        ensure_ascii=False,
        allow_nan=False,
        sort_keys=True,
        separators=(",", ":"),
    ).encode("utf-8")
    assert archive["manifest"]["payload_bytes"] == len(canonical)
    assert archive["manifest"]["sha256"] == hashlib.sha256(canonical).hexdigest()

    target = tmp_path / "restored.sqlite3"
    monkeypatch.setenv("STUDIO_DB", str(target))
    restored = api.post("/api/experiments/restore", json=archive)
    assert restored.status_code == 200, restored.text
    assert restored.json() == {"status": "restored", "record_id": 7}
    assert api.get("/api/experiments/7").text == archive["record"]["data"]
    repeated = api.post("/api/experiments/restore", json=archive)
    assert repeated.status_code == 200
    assert repeated.json() == {"status": "already_present", "record_id": 7}
    assert len(api.get("/api/experiments").json()) == 1
    assert api.get("/api/experiments").json()[0]["evidence_classification"] == "unknown"
    assert source.is_file()


def test_experiment_archive_rejects_tampering_and_id_conflicts(
    api, tmp_path, monkeypatch
):
    from contextlib import closing

    with closing(server.experiments.connect()) as db, db:
        _insert_archive_source(db)
    archive = api.get("/api/experiments/7/archive").json()
    archive["record"]["status"] = "stopped"

    target = tmp_path / "untouched.sqlite3"
    monkeypatch.setenv("STUDIO_DB", str(target))
    tampered = api.post("/api/experiments/restore", json=archive)
    assert tampered.status_code == 422
    assert not target.exists()

    with closing(server.experiments.connect()) as db, db:
        db.execute(
            """INSERT INTO experiments
               (id, saved, scenario_id, seed, status, event_count, data)
               VALUES (7, '2026-12-21 00:00:00', 'different', '17',
                       'completed', 0, '{}')"""
        )
    original = api.get("/api/experiments/7").text
    source = tmp_path / "source.sqlite3"
    monkeypatch.setenv("STUDIO_DB", str(source))
    with closing(server.experiments.connect()) as db, db:
        _insert_archive_source(db)
    valid_archive = api.get("/api/experiments/7/archive").json()
    monkeypatch.setenv("STUDIO_DB", str(target))
    conflict = api.post("/api/experiments/restore", json=valid_archive)
    assert conflict.status_code == 409
    assert api.get("/api/experiments/7").text == original


def test_experiment_archive_rejects_unknown_format_and_missing_id(api):
    assert api.get("/api/experiments/999/archive").status_code == 404
    assert api.post("/api/experiments/restore", json={}).status_code == 422


def test_experiment_restore_rejects_simple_cross_origin_submission(api):
    assert (
        api.post(
            "/api/experiments/restore",
            content='{"manifest":{},"record":{}}',
            headers={
                "Origin": "http://127.0.0.1:5174",
                "Content-Type": "text/plain",
            },
        ).status_code
        == 403
    )


def test_experiment_restore_rejects_malformed_events_even_with_valid_digest(
    api, tmp_path, monkeypatch
):
    import hashlib
    import json
    from contextlib import closing

    archive = api.get("/api/experiments/7/archive")
    if archive.status_code == 404:
        with closing(server.experiments.connect()) as db, db:
            _insert_archive_source(db)
        archive = api.get("/api/experiments/7/archive")
    payload = archive.json()
    data = json.loads(payload["record"]["data"])
    data["events"] = [None]
    data["event_count"] = 1
    data["events_truncated"] = False
    payload["record"]["event_count"] = 1
    payload["record"]["data"] = json.dumps(data, separators=(",", ":"))
    canonical = json.dumps(
        payload["record"],
        ensure_ascii=False,
        allow_nan=False,
        sort_keys=True,
        separators=(",", ":"),
    ).encode("utf-8")
    payload["manifest"]["payload_bytes"] = len(canonical)
    payload["manifest"]["sha256"] = hashlib.sha256(canonical).hexdigest()
    target = tmp_path / "malformed-events.sqlite3"
    monkeypatch.setenv("STUDIO_DB", str(target))
    response = api.post("/api/experiments/restore", json=payload)
    assert response.status_code == 422
    assert not target.exists()
    data["events"] = [{"type": "event", "seq": 1, "time_ns": 0, "kind": "x"}]
    data["event_count"] = 0
    data["events_truncated"] = True
    payload["record"]["event_count"] = 0
    payload["record"]["data"] = json.dumps(data, separators=(",", ":"))
    canonical = json.dumps(
        payload["record"],
        ensure_ascii=False,
        allow_nan=False,
        sort_keys=True,
        separators=(",", ":"),
    ).encode("utf-8")
    payload["manifest"]["payload_bytes"] = len(canonical)
    payload["manifest"]["sha256"] = hashlib.sha256(canonical).hexdigest()
    contradictory_target = tmp_path / "contradictory-events.sqlite3"
    monkeypatch.setenv("STUDIO_DB", str(contradictory_target))
    contradictory = api.post("/api/experiments/restore", json=payload)
    assert contradictory.status_code == 422
    assert not contradictory_target.exists()
    assert (
        api.post(
            "/api/experiments/restore",
            content='{"manifest":{},"record":{}}',
            headers={"Content-Type": "text/plain"},
        ).status_code
        == 415
    )
