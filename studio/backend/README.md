# Studio 本地运行服务

在仓库根目录执行，使用 Python 3.12 和 uv，单进程运行。

```bash
cmake --preset bootstrap
cmake --build --preset bootstrap --target uim_worker --parallel 2
uv run --locked --project studio/backend pytest -q studio/backend
uv run --locked --project studio/backend uvicorn server:app --app-dir studio/backend --host 127.0.0.1 --port 8000
```

仅用于可信本机。GET /api/examples 和 /api/examples/{name} 读取示例。POST /api/load 接收最多 4 MiB 场景 JSON，返回 generation。POST /api/start 和 /api/stop 传入 instance、generation 和唯一 request_id。一次加载对应一次运行。相同命令重试返回当前状态。通过 GET /api/state 或 WebSocket /api/ws 查询结果。重连使用完整最新快照和最近 256 条事件，按 instance、generation 和事件 seq 区分历史。运行中不允许换场景。Worker 超时或异常退出后结果未知，重新加载再开始。

交互控制 POST /api/pause、/api/resume、/api/step-event 和 /api/step-time 使用相同的 instance、generation、request_id 契约；时间步进另带正整数 `step_ns`，Studio 按 1000 ns 发出。暂停只在同一虚拟时间戳的全部 DES 事件完成后受理，等待命令时不泵网络或服务 Host。事件步进执行下一个完整时间戳批次；时间步进推进至指定增量或下一个场景事件边界，以先到者为准。继续回到当前原运行目标；若步进跨过内部 run_until 目标，外层 Worker 游标在安全场景边界恢复。停止沿用 Worker 的安全停止与清理流程。

内部 v1 协议使用一次性子进程，--validate 或 --scenario 加私有临时文件路径。stdout 每行一个 JSON，type 为 validated、snapshot、event 或 result。运行消息包含 time_ns。SIGTERM 请求停止，正常退出且有 result 才确认完成。时间单位为纳秒，能源为虚拟微焦。页面刷新与仿真时间独立。

实验历史仍支持单条 JSON 查看与下载。`GET /api/experiments/{id}/archive` 导出符合 `experiment-archive-v1.schema.json` 的单实验归档；manifest 的 SHA-256 校验归档负载完整性，不代表来源身份认证。`POST /api/experiments/restore` 接受最多 64 MiB 的归档并追加到当前 `STUDIO_DB`。目标数据库由运行服务时配置的 `STUDIO_DB` 决定，不通过请求接受任意路径。完全相同的记录 ID 和内容幂等返回 `already_present`；相同 ID 内容不同时返回 409，事务不覆盖已有行。导入无效、校验失败或未知格式时不写记录。该 API 不删除数据库或实验。
