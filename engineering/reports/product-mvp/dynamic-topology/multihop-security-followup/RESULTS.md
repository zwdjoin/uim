# 多跳路由安全回归补充

测试提交 `23f531a31b623023a5bbcaa04f305b3d6ec080b9` 基于 PR #68 合并提交 `ca1eb16249741653fdf6667352ef36be1ec3ab18`。本次只增加测试，不修改产品代码、C ABI、协议行为或正式需求/验收状态。起因是对已合并多跳实现的安全复核建议为两个未显式覆盖的负向路径补证据。

## 新增测试

- 旧会话 route proof：目标身份在同一可信密钥下已被接受到更高 session generation 后，注入与当前未完成 discovery nonce 相匹配、但由旧 generation 签名的路由响应。Core 返回 replay 错误，路由表条目数不变。
- 环形拓扑重复发现：四个真实 Core 在 Ring 拓扑以可控链路延迟发起同一目的发现。断言目的 inbox 只交付一次、后续读取为空，并且路由去重计数增加；再安全关闭所有实例。

既有覆盖仍包括 Device ID/Locator 分离、端到端签名篡改、错误/伪造 route proof、身份地址绑定、重放窗口、TTL 上限/耗尽、有界 pending/duplicate 缓存、队列容量和停机恢复。

## 验证

- strict C11/C++17 Debug 全仓 CTest：51/51 通过。
- ASan+LSan（`detect_leaks=1:halt_on_error=1`）全仓 CTest：51/51 通过。
- UBSan（`halt_on_error=1:print_stacktrace=1`）全仓 CTest：51/51 通过。
- 定向 `core_identity` 与 `simulation_multihop`：2/2 通过。

构建、测试原始日志、工具版本及 SHA256 清单保存在本目录。macOS 验证仍是延期 Backlog，不记为通过。以上是局部产品回归证据，不代表正式 GATE-M0、REQ/TC 或 M0/M1 验收。
