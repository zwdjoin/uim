# Core 身份绑定与邻居发现

## 交付范围

第二项切片基于 PR #61 普通合并后的主线 `67eb6a857208bdcc6c68a7e61edd4f6cfc0bd588`。Core 新增 `include/uim/core_identity.h`：配置本地 128-bit 逻辑设备 ID、Ed25519 私有 seed、有限预置信任表及 Hello/邻居租约；读取邻居快照；通过新增的带时间域消息投递接口认证入站消息；并提供返回已认证逻辑来源的应用接收 API。原 `core.h` 和既有消息结构布局未改变。

身份 envelope v1 固定为 32-byte header、业务负载和 64-byte Ed25519 签名；签名覆盖协议域分隔符、source/destination locator、session generation、sequence、设备逻辑 ID、业务类型和负载。每个已信任身份最多保存 64 个序号的滑动重放窗口，支持窗口内乱序。身份启用后，Core 只允许向有效邻居单播；只有私有身份轮询可发签名 Hello 广播。广播哨兵不能用作本地 locator。Core 的邻居表、认证及重放逻辑不读取 Simulator 拓扑；Simulation VirtualNetwork 仅按有向直连边确定性扇出广播帧。

Simulation Session 使用明确标记的固定测试域凭据；不提供生产密钥配置、签发、轮换或撤销。邻居租约由接收 Core 的本地 DES 时钟确定，不比较不同设备时钟。Hello 与消息处理受 Core 有界队列和每实例资源配置约束。OpenSSL EVP 的临时内部 heap 分配不计入 Core allocator 指标；该实现需 OpenSSL 1.1.1+ Crypto，未来嵌入式目标应按目标固件 footprint/分配器政策评估。当前验证仅覆盖仿真目标，不代表生产密钥体系或嵌入式硬件认证验收。

## 测试与评审

Linux x86_64，GCC/G++ 14.2.0，CMake 4.5.1，OpenSSL 3.5.7。C11/C++17 extensions 关闭。

- strict C11/C++17 + `-pedantic-errors`：完整构建成功；CTest 40/40。
- Debug：完整构建成功；CTest 40/40。
- ASan + LeakSanitizer（`detect_leaks=1:halt_on_error=1`）：完整构建成功；CTest 40/40。
- UBSan（`halt_on_error=1`）：完整构建成功；CTest 40/40。
- `two_core_identity_demo` 使用两个真实 C11 Core、Runtime Host、DES、Virtual HAL 和直连虚拟网络：双方发现一个邻居，完成经认证消息收发，2 ns 虚拟延迟后正常关闭。
- Core 负测覆盖未信任 ID、签名篡改、重放、64 序号乱序、时间域不匹配、身份启用时禁止旧式未认证接收、目标缓冲区太小时保留队首、入队满时不提交 replay 状态并可重试。C/C++ ABI 尺寸与字段 offset 有静态断言。
- Session 负测覆盖单向链路、邻居租约过期、断链/重连、重复 Hello/消息拒绝和未发现邻居时拒绝应用发送。
- 独立安全/API 技术评审 PASS。首轮发现的广播哨兵本地地址冲突已修复；针对性复核确认配置拒绝保留地址、普通广播仅允许身份 Hello、失败配置会清除临时私钥 seed，且无遗留阻断。

原始构建/CTest 输出、Demo JSON、工具版本与 SHA256 汇总在本目录。日志记录本地当前源码工作树验证；提交后 PR 的精确 Head CI 仍需单独确认。结果是局部产品验证，不构成正式需求验收或 M0/M1 验收。

## 已知边界

此切片只提供预置信任下的身份认证、直连邻居发现和消息防重放。没有公钥签发/撤销/轮换、访问控制策略、远程 Capability、可靠重传、业务幂等或多跳路由。不同 Core 的仿真时间必须由同一 Session domain/epoch 驱动；跨会话的 session generation 由调用方配置，必须避免在需识别旧会话帧的场景中复用。正式 REQ/TC、DAG、GATE-M0、任务状态和 M0/M1 结论均未改变。


## PR CI 平台状态更新（2026-12-17）

PR #62 旧精确 Head `faf2339f81e61c866cda890c8cdda8a0cae677d6` 的 Ubuntu bootstrap、product-batch、ASan 和 UBSan 均通过。macOS Job 长时间未分配 runner，最终为取消且无执行步骤；该结论属于平台验证未执行，不是产品代码失败，也不是 macOS 测试通过。维护者已批准本阶段临时将 macOS 调整为非阻塞：`.github/workflows/bootstrap.yml` 保留 macOS runner 和同一验证命令，PR/push 事件跳过并显示 skipped；手动 workflow_dispatch 会运行 macOS Job。待 runner 恢复后补测，现列为 Backlog。Ubuntu、产品功能、sanitizer、ABI 兼容和独立评审门禁不变。CI 策略修改不计产品 PR，不延长授权；正式 GATE-M0、DAG、REQ/TC、任务状态及 M0/M1 结论未更改。


## 最终 PR 集成记录

PR #62 精确 Head `9e038e422652189aaea539cf05429b0c59c6d8fe` 的 GitHub Actions run `49963662503` 成功结束：Ubuntu bootstrap、product-batch、AddressSanitizer/LeakSanitizer、UndefinedBehaviorSanitizer 均成功；macOS bootstrap 为 `SKIPPED`，明确延期而非通过。该策略调整保留 macOS runner 与验证步骤，后续可由 workflow_dispatch 执行。PR #62 于 2026-12-17 03:01:11 UTC 通过普通 GitHub merge 集成，merge commit `910afa8e40cbbf0a81ae1c2e79ddd22d54c2f5b7`；没有使用管理员、强制、自动或绕过合并。分支保护详情 API 返回 403，未声称读取完整规则。
