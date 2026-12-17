# 多跳 Device ID 路由验证记录

本记录对应功能二的当前源代码树（分支 `feature/multihop-messaging`，基于 main `c53b27d9d835e4cc2430d6775f53515d8ed7ffba`）。实现提交尚未创建；提交后应将实际 Head 和 CI 结果补入当前恢复检查点，不能将本地结果写成远端 CI。

## 设计与边界

- 16 字节逻辑 Device ID 是最终目的地址，并由 Ed25519 可信身份表校验。
- 旧 `uim_core_runtime_message_send(address, ...)` 保持当前链路直连语义；新增 `uim_core_runtime_routed_message_send(device_id, ...)`。
- 签名 Routed Application 封装绑定目的 Device ID、应用消息类型及负载；中继只改变逐跳 Transit 封装，不改内层签名帧。
- 路由证明由目标设备自身签名，绑定原始源 ID、session、sequence 和目标 ID；中继只能按已认证邻居 locator 转发。
- 发现、去重、pending、路由均有固定容量和有限期限；重放分支须匹配已缓存 Discovery、只验证签名、不提交新 replay acceptance、不重复交付业务，并限制最多两次 reply attempt。
- 多跳远程 Capability 请求/响应业务集成未包含在本次功能二交付中，留待后续已授权切片。

## 本地验证

在 Linux、C11/C++17 Debug 构建上运行全仓 CTest：51/51 通过。

在 AddressSanitizer + LeakSanitizer 构建上运行全仓 CTest（`detect_leaks=1:halt_on_error=1`）：51/51 通过。

在 UndefinedBehaviorSanitizer 构建上运行全仓 CTest（`halt_on_error=1:print_stacktrace=1`）：51/51 通过。

新增负向/边界覆盖包括：受信任中继改写源 ID、目的 ID、业务类型、负载、locator、session 和 sequence；伪造目标签名者及错关联 proof；有限 reply 重试及重复业务不再交付。三真实 Core 链式投递、TTL 耗尽、有界 pending、停机恢复及路由缓存路径由平台测试覆盖。

原始 CTest 输出分别保存在 `debug-ctest.log`、`asan-lsan-ctest.log`、`ubsan-ctest.log`。文件 SHA256 见 `SHA256SUMS`。最终提交后的远端 CI 尚未运行。
