# Studio 本地运行服务

在仓库根目录执行，使用 Python 3.12 和 uv，单进程运行。

```bash
cmake --preset bootstrap
cmake --build --preset bootstrap --target uim_worker --parallel 2
uv run --locked --project studio/backend pytest -q studio/backend
uv run --locked --project studio/backend uvicorn server:app --app-dir studio/backend --host 127.0.0.1 --port 8000
```

仅用于可信本机。GET /api/examples 和 /api/examples/{name} 读取示例。POST /api/load 接收最多 4 MiB 场景 JSON，返回 generation。POST /api/start 和 /api/stop 传入 instance、generation 和唯一 request_id。一次加载对应一次运行。相同命令重试返回当前状态。通过 GET /api/state 或 WebSocket /api/ws 查询结果。重连使用完整最新快照和最近 256 条事件，按 instance、generation 和事件 seq 区分历史。运行中不允许换场景。Worker 超时或异常退出后结果未知，重新加载再开始。

内部 v1 协议使用一次性子进程，--validate 或 --scenario 加私有临时文件路径。stdout 每行一个 JSON，type 为 validated、snapshot、event 或 result。运行消息包含 time_ns。SIGTERM 请求停止，正常退出且有 result 才确认完成。时间单位为纳秒，能源为虚拟微焦。页面刷新与仿真时间独立。
