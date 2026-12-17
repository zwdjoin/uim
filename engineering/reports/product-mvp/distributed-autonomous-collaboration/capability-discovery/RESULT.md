# 设备能力自主发现与多跳查询

实现提交：`381b510`（`feat(core): discover capabilities over authenticated routes`）。验证使用该提交对应的代码树；本地 MAEF 记录只用于恢复协作，不构成正式任务执行或验收。

## 交付内容

- 新增只读 Core API，可枚举 Core 自己的 Capability Registry；数据来自实际 Capability 和 Provider 注册，不由 Simulator 生成。
- 新增有界远端能力查询缓存的 count/at 接口，记录认证响应的 `observed_at_ns`、到期时间和 `LAST_CONFIRMED` 状态。缓存过期后不再枚举；该状态不承诺后续调用一定成功。
- Remote Capability 新请求统一使用带请求方会话代次的 V2 消息。邻居链路可直发，非邻居通过逻辑 Device ID 路由；仍接受 V1 消息。V2 查询每页一项，最大载荷 92 B，不提高既有 228 B 认证消息容量要求。
- 3 个真实 Core 的链式拓扑测试验证跨两跳查询、受限调用、缓存边界和关闭。另验证直连与多跳中，旧请求方会话的有效签名迟到响应不能完成当前请求。
- 公开既有结构布局及符号未变；仅增加只读 API、V2 消息类型和缓存视图。

## 验证

配置为 Debug，仓库启用严格 C11/C++17（关闭编译器扩展）。全仓 51 项 CTest 均通过：

- Debug：51/51。
- ASan/LSan：51/51，设置 `detect_leaks=1:halt_on_error=1`。
- UBSan：51/51，设置 `halt_on_error=1:print_stacktrace=1`。
- 独立只读评审：通过；审查 V2 会话绑定、V1 接收兼容、重放去重、直连/多跳响应及分页边界，未发现阻断项。评审未运行测试。

原始构建和测试日志及 SHA256：见 `*-build.log`、`*-ctest.log` 和 `sha256sums.txt`。CI 尚需在 PR 精确 Head 上执行；macOS 仍是延期验证 Backlog，不记为通过。

## 范围限制

远端缓存由实际认证查询建立并按 TTL 失效；本切片没有实现后台周期刷新或完整能力目录服务。设备身份发现、资源状态、任务管理、任务分配及协作 Demo 留给本阶段后续独立切片。正式 GATE、DAG、REQ/TC、任务状态及 M0/M1 验收未改变。
