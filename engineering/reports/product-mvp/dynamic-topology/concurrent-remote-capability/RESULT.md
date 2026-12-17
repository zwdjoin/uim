# 并发远程 Capability 与复杂拓扑验证

本次功能五验证基于主线 `ece0f6e0fa88f31bbd48021e554b571f9f8837ef`，分支 `feature/concurrent-remote-capability`。只扩充测试场景和运行证据，没有改动产品实现或公开 ABI。PR #71 精确 Head `f1043193473cc98e85508deeb441131dc666e7a1` 于 2026-12-17T11:26:59Z 普通合并，merge commit `66ef4da08468b9259b01f1e734302cb5332e7092`。精确 Head CI run `50041319181` 的 Ubuntu Bootstrap、product-batch、ASan、UBSan 全部通过；重复 run `50041311427` 对应检查也通过。macOS Job 为 SKIPPED，仍延期、不视为通过。阶段计数达到 5/5，授权结束。

## 验证结果

- Debug、ASan/LSan、UBSan 全仓 CTest 各 **51/51 通过**；对应原始 build/ctest 日志位于本目录。
- 1/2/10/100 Core 本地规模场景均执行真实 Core。100 Core Ring 网络完成远程查询/调用；计数为 201 Provider 请求与响应、200 个外部 completion 消费、0 丢帧、0 关闭后残留包，100 个 Core 全部关闭成功。
- 新增并发场景使用 100 个真实 C11 Core、两个调用者和十个不同 Provider。两个调用者各提交 4 个并发操作，共接受 8 个；各自第 5 个请求均因既有 `max_in_flight=4` 被有界拒绝。消费完成结果后，两次重试均被接受。
- 并发场景总计 210 Provider 请求/响应，其中 10 个内部 completion、200 个外部 completion 均消费；100 个 Core 全部停止关闭，无丢包或残留包。
- 断链超时后恢复链路、重新认证、远程查询和受限调用成功；已有确定性和动态拓扑测试继续通过。

## 证据与口径

`scale-{debug,asan,ubsan}.jsonl` 和 `concurrent-remote-{debug,asan,ubsan}.jsonl` 保存三种构建下的实际运行输出；构建/CTest 原始日志及所有证据的 SHA256 在 `SHA256SUMS`。规模报告中的内存值区分 Core allocator、Host 缓冲区、DES/HAL 派生估算及进程 RSS，不把估算值称为进程实际分配总量。

本地和远端全仓测试结果均不构成正式需求验收或 macOS 验证。macOS 仍是延期 Backlog；结果不改变正式 GATE-M0、DAG、REQ/TC 或 M0/M1 验收状态。
