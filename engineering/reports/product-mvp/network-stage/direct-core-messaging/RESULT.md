# 确定性虚拟直连与有界消息传输

## 范围

实现第一项多设备网络产品切片：新增版本化 `core_messaging.h` C ABI；Core 在自己的资源预算内拥有固定容量出站/入站队列；Simulator 通过共享 DES 调度不透明 wire frame；Session 支持确定性延迟、丢包、重复、重排延迟及定向直连链路断开/恢复；`two_core_message_demo` 使用两个真实 C11 Core 演示发送、传输、目标收件和应用消费。现有 `core.h` ABI 未改。网络地址仅用于路由定位，不代表设备身份；认证、去重、发现和远程 Capability 不属于本切片。

授权主线基线：`87594431e22ae85dae7805b462de19105bcffe5b`。产品实现提交 `316e8dcc3fbbbd4b82592a3dc35ccf3028e267b5` 已交付为 PR #61，阶段计数为 1/4；PR Head CI 正在运行。正式 GATE-M0、DAG、REQ/TC、任务状态及 M0/M1 验收未改。

## 验证

环境：GNU C 14.2.0、GNU C++ 14.2.0；CMake 4.5.1 临时安装在 `/tmp/uim-cmake-tool`。项目使用 strict C11/C++17（关闭 compiler extensions）。

- Debug：全仓 CTest 35/35。
- ASan + LeakSanitizer + UBSan：全仓 CTest 35/35，`ASAN_OPTIONS=detect_leaks=1:halt_on_error=1`。
- 双 Core Demo：输出 `two-core-demo.json`；2 个真实 Core，虚拟延迟 3 ns，22-byte 消息到达目标 Core 并被应用读取，正常停止关闭。
- 消息专项覆盖 ABI 布局、wire 版本/保留位/目标地址校验、入出队容量、buffer-too-small 保留、传输接收与应用消费分层、重复暴露、延迟、重排、定向断连恢复、Session 关闭 BUSY 及预算排队行为。

原始构建和 CTest 日志在本目录。`SHA256SUMS` 列出每份日志及 Demo 结果的摘要。日志对应本文件所在工作树的第一切片最终实现状态；独立技术评审对最终工作树 PASS；PR #61 的最新 Head CI 与集成条件仍须单独通过。

## 已知限制

消息 wire v1 不认证 source address，不做防重放、可靠重传或业务确认；重复 frame 会被应用观察到。单跳直连介质只由 Simulator 配置，尚无 Core-owned 邻居发现。队列满时保留 Core 出站 head；运行期关闭在队列或在途数据报未排空时返回 BUSY，不强制释放。性能和百设备网络能力尚未测量。
