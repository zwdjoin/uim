"""One local Studio session. Run with a single uvicorn worker."""

import asyncio
import json
import os
import secrets
import sqlite3
import tempfile
import uuid
from collections import OrderedDict, deque
from contextlib import asynccontextmanager
from pathlib import Path

from fastapi import FastAPI, HTTPException, Request, WebSocket, WebSocketDisconnect
from jsonschema import Draft202012Validator
from pydantic import BaseModel, Field
from starlette.middleware.trustedhost import TrustedHostMiddleware

import experiments

ROOT = Path(__file__).resolve().parents[2]
WORKER = ROOT / "build/bootstrap/simulator/apps/uim_worker"
EXAMPLES = ROOT / "scenarios/runtime"
SCHEMA = Draft202012Validator(
    json.loads((ROOT / "schemas/simulation-scenario-v1.schema.json").read_text())
)
TIMEOUT = 120
LIMIT = 4 * 1024 * 1024


async def reap(proc):
    if proc.returncode is None:
        try:
            proc.terminate()
            await asyncio.wait_for(proc.communicate(), 3)
        except TimeoutError:
            proc.kill()
            await proc.communicate()
        except ProcessLookupError:
            await proc.wait()


class Session:
    def __init__(self):
        self.lock = asyncio.Lock()
        self.task = None
        self.process = None
        self.directory = tempfile.TemporaryDirectory()
        self.state = {
            "status": "idle",
            "generation": secrets.randbits(48),
            "instance": uuid.uuid4().hex,
            "scenario": None,
            "time_ns": 0,
            "snapshot": None,
            "result": None,
            "error": None,
        }
        self.events = deque(maxlen=256)
        self.seq = 0
        self.requests = OrderedDict()

    def view(self):
        return {**self.state, "events": list(self.events), "event_seq": self.seq}

    async def launch(self, flag, path):
        return await asyncio.create_subprocess_exec(
            str(WORKER),
            flag,
            str(path),
            env={**os.environ, "UIM_INTERACTIVE_CONTROL": "1"}
            if flag == "--scenario"
            else None,
            stdin=asyncio.subprocess.PIPE
            if flag == "--scenario"
            else asyncio.subprocess.DEVNULL,
            stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.PIPE,
            limit=LIMIT,
        )

    async def load(self, data):
        if self.task and not self.task.done():
            raise HTTPException(409, "运行尚未结束")
        try:
            error = next(SCHEMA.iter_errors(data), None)
        except (RecursionError, ValueError):
            raise HTTPException(422, "场景结构无效")
        if error:
            raise HTTPException(422, f"{error.json_path} {error.message[:240]}")
        candidate = Path(self.directory.name) / "candidate.json"
        candidate.write_text(json.dumps(data, ensure_ascii=False, allow_nan=False))
        proc = await self.launch("--validate", candidate)
        try:
            out, err = await asyncio.wait_for(proc.communicate(), 10)
            if proc.returncode or json.loads(out).get("type") != "validated":
                raise HTTPException(
                    422, err.decode(errors="replace")[:300] or "场景校验失败"
                )
        except TimeoutError:
            raise HTTPException(504, "校验超时")
        finally:
            await reap(proc)
        self.path = candidate.replace(candidate.with_name("scenario.json"))
        self.state.update(
            experiment_id=None,
            storage_error=None,
            status="loaded",
            generation=self.state["generation"] + 1,
            scenario=data,
            time_ns=0,
            snapshot=None,
            result=None,
            error=None,
        )
        self.events.clear()
        self.seq = 0
        self.requests.clear()
        return self.view()

    async def monitor(self, proc):
        state = self.state
        try:
            async with asyncio.timeout(TIMEOUT):
                async for line in proc.stdout:
                    msg = json.loads(line)
                    kind = msg["type"]
                    if not self.ready:
                        self.ready = True
                        if state["status"] == "stopping" and proc.returncode is None:
                            proc.terminate()
                    state["time_ns"] = msg["time_ns"]
                    if kind == "snapshot":
                        state["snapshot"] = msg
                    elif kind == "event":
                        self.seq += 1
                        self.events.append({**msg, "seq": self.seq})
                        self.record.append(self.events[-1], len(line))
                        control_status = {
                            "control_paused": "paused",
                            "control_resumed": "running",
                            "control_step_started": "stepping",
                            "control_step_completed": "paused",
                        }.get(msg.get("kind"))
                        if control_status:
                            state["status"] = control_status
                    elif kind == "result":
                        state["result"] = msg
                    else:
                        raise ValueError("unexpected message")
                code = await proc.wait()
                stderr = await proc.stderr.read() if proc.stderr else b""
                if code == 4 and state["result"]:
                    state.update(status="failed", error="任务未全部成功，详见运行结果")
                elif code or not state["result"]:
                    state.update(
                        status="unknown",
                        error=(
                            stderr.decode(errors="replace")[-500:]
                            or f"Worker exit {code}, 未确认运行结果"
                        ),
                    )
                else:
                    state["status"] = (
                        "stopped" if state["result"].get("stopped") else "completed"
                    )
        except (ValueError, KeyError, TypeError, TimeoutError, OSError) as exc:
            state.update(status="unknown", error=type(exc).__name__)
        finally:
            if state["status"] in (
                "running",
                "stopping",
                "paused",
                "pausing",
                "resuming",
                "stepping",
            ):
                state.update(status="unknown", error="服务关闭，运行结果未确认")
            terminal_status = state["status"]
            state["status"] = "saving"
            await reap(proc)
            self.process = None
            record_state = {**state, "status": terminal_status}
            try:
                state["experiment_id"] = self.record.save(record_state, self.seq)
            except (OSError, sqlite3.Error, ValueError):
                state["storage_error"] = "实验记录保存失败，请检查磁盘和数据库权限"
            state["status"] = terminal_status

    async def command(self, op, cmd):
        state = self.state
        if cmd.generation != state["generation"] or cmd.instance != state["instance"]:
            raise HTTPException(409, "会话已过期")
        if cmd.request_id in self.requests:
            if self.requests[cmd.request_id] != op:
                raise HTTPException(409, "请求 ID 冲突")
            self.requests.move_to_end(cmd.request_id)
            return self.view()
        if op == "start" and state["status"] == "loaded":
            self.record = experiments.Record(WORKER)
            self.ready = False
            self.process = await self.launch("--scenario", self.path)
            state["status"] = "running"
            self.task = asyncio.create_task(self.monitor(self.process))
        elif op in ("pause", "resume", "step_event", "step_time", "stop"):
            allowed = {
                "pause": ("running",),
                "resume": ("paused",),
                "step_event": ("paused",),
                "step_time": ("paused",),
                "stop": ("running", "paused", "stepping", "pausing", "resuming"),
            }
            if (
                state["status"] not in allowed[op]
                or self.process is None
                or self.process.returncode is not None
                or self.process.stdin is None
            ):
                raise HTTPException(409, "运行状态不允许该操作")
            payload = {"op": op}
            if op == "step_time":
                payload["step_ns"] = cmd.step_ns
            self.process.stdin.write((json.dumps(payload) + "\n").encode())
            await self.process.stdin.drain()
            state["status"] = {
                "pause": "pausing",
                "resume": "resuming",
                "step_event": "stepping",
                "step_time": "stepping",
                "stop": "stopping",
            }[op]
        else:
            raise HTTPException(409, "运行状态不允许该操作")
        self.requests[cmd.request_id] = op
        while len(self.requests) > 256:
            self.requests.popitem(last=False)
        return self.view()


@asynccontextmanager
async def lifespan(app):
    global session
    session = Session()
    session.state["instance"] = uuid.uuid4().hex
    try:
        yield
    finally:
        if session.task and not session.task.done():
            session.task.cancel()
            await asyncio.gather(session.task, return_exceptions=True)
        if session.process:
            await reap(session.process)
        session.directory.cleanup()


app = FastAPI(lifespan=lifespan)
app.include_router(experiments.router)
app.add_middleware(
    TrustedHostMiddleware, allowed_hosts=["localhost", "127.0.0.1", "testserver"]
)
LOCAL_PORTS = set()
try:
    LOCAL_PORTS.add(int(os.environ.get("STUDIO_FRONTEND_PORT", "5173")))
except ValueError:
    pass
ORIGINS = {
    f"http://{host}:{port}"
    for host in ("localhost", "127.0.0.1")
    for port in LOCAL_PORTS
}


@app.middleware("http")
async def local_only(request: Request, call_next):
    if request.headers.get("origin") and request.headers["origin"] not in ORIGINS:
        from fastapi.responses import Response

        return Response(status_code=403)
    return await call_next(request)


@app.get("/api/examples")
def examples():
    return sorted(p.name for p in EXAMPLES.glob("*.json"))


@app.get("/api/examples/{name}")
def example(name: str):
    if name not in examples():
        raise HTTPException(404)
    return json.loads((EXAMPLES / name).read_text())


@app.post("/api/load")
async def load(request: Request):
    raw = bytearray()
    async for chunk in request.stream():
        if len(raw) + len(chunk) > LIMIT:
            raise HTTPException(413)
        raw.extend(chunk)
    try:
        data = json.loads(raw)
        json.dumps(data, allow_nan=False, ensure_ascii=False).encode()
    except (ValueError, RecursionError):
        raise HTTPException(422, "无效 JSON")
    async with session.lock:
        return await session.load(data)


class Command(BaseModel):
    instance: str
    generation: int
    request_id: str = Field(min_length=1, max_length=128)
    step_ns: int | None = Field(default=None, ge=1, le=86_400_000_000_000)


@app.post("/api/start")
async def start(cmd: Command):
    async with session.lock:
        return await session.command("start", cmd)


@app.post("/api/stop")
async def stop(cmd: Command):
    async with session.lock:
        return await session.command("stop", cmd)


@app.post("/api/pause")
async def pause(cmd: Command):
    async with session.lock:
        return await session.command("pause", cmd)


@app.post("/api/resume")
async def resume(cmd: Command):
    async with session.lock:
        return await session.command("resume", cmd)


@app.post("/api/step-event")
async def step_event(cmd: Command):
    async with session.lock:
        return await session.command("step_event", cmd)


@app.post("/api/step-time")
async def step_time(cmd: Command):
    if cmd.step_ns is None:
        raise HTTPException(422, "step_ns 必须大于零")
    async with session.lock:
        return await session.command("step_time", cmd)


@app.get("/api/state")
async def state():
    return session.view()


@app.websocket("/api/ws")
async def websocket(ws: WebSocket):
    if ws.headers.get("origin") and ws.headers["origin"] not in ORIGINS:
        return await ws.close(code=1008)
    await ws.accept()
    try:
        while True:
            await ws.send_json(session.view())
            await asyncio.sleep(0.2)
    except (WebSocketDisconnect, OSError):
        pass
