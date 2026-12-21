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
        if state["status"] not in ("running", "stopping", "saving"):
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
    assert finish(api)["status"] == "stopped"
    assert (
        api.get("/api/experiments").json()[0]["status"]
        == api.get("/api/state").json()["status"]
    )
    assert server.session.process is None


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


def test_storage_retention_days_are_bounded(api):
    assert api.get("/api/experiments/storage?retention_days=0").status_code == 422
    assert api.get("/api/experiments/storage?retention_days=36501").status_code == 422
