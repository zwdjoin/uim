# 远程只读 Capability 查询与受限调用

## 产品结果

在真实 C11 Device Core 中新增独立版本化的 `core_remote_capability.h` 公共 ABI。Core 通过认证消息查询对端真实 Capability Registry，返回限页描述及 session-scoped remote token；调用端不暴露或接受对端 Core-local Capability ID。首个远程操作仅允许无参数、只读、幂等温度读取，受 Core allowlist 默认拒绝控制。Provider request、Operation 与完成结果仍由真实 Core/Provider Runtime 持有；Simulator 只负责直连虚拟网络和确定性事件驱动。

Remote Capability 配置要求认证 payload 至少 228 B（132 B 最大查询页 + 96 B authenticated envelope）。请求到期会产生 QUERY/TIMEOUT 或 INVOKE/UNKNOWN 本地终态；UNKNOWN 不表示远端未执行。每个已接纳的在途请求预留一个 completion queue 槽，停机仍受原 Core/Host drain 与 UNKNOWN 保护约束。

Session 的 query/invoke/retry 在请求入 Core 后立即驱动一次 Host poll/service，以把新请求的期限并入下一 wake。若请求提交成功而 Host 随后的 wake/service 安排失败，API 可能返回调度错误但 request ID 仍有效；调用者应检查已写出的 request ID，不应将此类错误视作确定未提交。该低概率调度容量边界已由独立评审指出，未发现本地当前配置下阻断。

## 验证

环境：Linux x86_64，GCC/G++ 14.2.0，CMake 4.5.1，OpenSSL 3.5.7。启用 C11/C++17、extensions OFF；strict 构建额外使用 `-pedantic-errors`。

- Debug 完整构建及 CTest：44/44。
- strict C11/C++17 Debug 构建及 CTest：44/44。
- ASan + LeakSanitizer 完整构建及 CTest：44/44。
- UBSan 完整构建及 CTest：44/44。
- ABI C/C++ 编译时布局检查：配置、Peer、Remote Reference、Descriptor、Response 尺寸及关键 offset。
- 双真实 Core Demo：认证远程查询成功，温度读取返回 `20000` milli-C；Provider requests=2，DES events=45，两个 Core 均正常关闭。结构化输出见 `two-core-remote-capability.json`。
- 新增端到端测试覆盖：认证查询与受限调用、Core-local ID 不泄漏、默认拒绝、伪造 token、非法 operation、重试去重、响应消费、断链超时、payload 最低容量和正常关闭。

独立技术复核 PASS，无阻断问题。复核确认 228 B 校验、poll 时间更新顺序、请求 deadline 触发的 Host wake 和 response queue 终态槽预留。低优先级注意项为上文“已提交但 wake/service 安排失败”的状态语义。

完整原始构建与 CTest 输出及 SHA256 汇总在本目录。该结果是产品切片验证，不是正式 REQ/TC、GATE-M0 或 M0/M1 验收。PR #63 精确 Head 的 CI 与普通合并结果需另行记录。
