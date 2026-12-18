# 异构环境能力协作验证

日期：2026-12-18。工作分支 `feature/heterogeneous-environment-capabilities`，基于主线 `54ddf4eb71b44a0ef086140c6dae6f9e571f8189`。本报告记录功能三分支验证，不代表正式需求验收或阶段功能 PR 已交付。

## 实现范围

- 为既有 Remote Capability ABI 增加湿度、气压 Capability/Operation 常量；不改变现有结构布局、函数签名或温度编号。
- Core 继续按认证邻居、session、已注册 Capability/Provider 和 operation kind 校验远程只读调用。
- 现有虚拟 Provider 接收温度、湿度、气压请求代码并返回 int32 观测值。
- JSON 场景可配置三种真实注册能力及环境任务需求；任务能力必须对应在线 Provider。模拟器仅提供场景输入，不注入或伪造 Core 能力。
- 没有周期采样器的 Host 在接收消息后通过现有 DES/HAL 同刻唤醒；调度容量不足时使用有限次 Session 服务，不忙轮询。原样保留样本队列 Capacity 语义。

## 产品闭环实测

场景 `scenarios/runtime/four-device-heterogeneous-environment.json` 使用四个真实 C11 Core 和链形网络：协调节点分别调用温度、湿度、气压 Provider。两次运行的确定性摘要均为 `fdcffbf5600d36b0`；各次均为 3/3 成功、失败/UNKNOWN 为 0、Provider request/response 为 113/113、丢帧及关闭后待处理帧为 0、4/4 Core 正常关闭。结果分别为 21000 milli-Celsius、48500 milli-percent、100850 Pascal。报告的任务观察时间是首次结果轮询的上界，不是精确完成时刻；RSS、墙钟和阶段耗时不进入确定性摘要。

另有并发远程 Capability 测试使用100个真实 Core、2个调用者和10个 Provider：210请求/响应，10个内部和200个外部 completion 消费，容量拒绝按既有契约发生，丢帧0，关闭正常。

## 回归与评审

Debug、ASan/LSan、UBSan 各直接运行47个测试可执行文件，全部退出码0。包括 Core C/C++ ABI 测试、Remote Capability、Runtime Host/Session、身份发现、多跳、资源、生命周期、规模及场景解析测试。专项异构场景在 Debug、ASan/LSan、UBSan 下均完成并安全关闭。CMake 构建成功，`git diff --check` 与 JSON 解析通过。环境未安装 `ctest`，因此以上全仓结果来自构建树中47个测试程序的逐个直接执行，并非 CTest 报告。

PR 首轮 CI 的 Bootstrap CTest 暴露四个现有 100-Core 业务拓扑场景失败，产品批次及 ASan/UBSan CI 成功。失败原因为任务等待窗口误取 `identity_hello_interval_ns`（百万 ns），而 CLI 默认每 Core 按10 ns产生周期样本，长时间推进耗尽 DES 有界事件预算。修复为用真实 Provider 周期作为 Host Poll 窗口；非周期 Host 的消息推进继续由新增的 DES/HAL 到达唤醒触发，不依赖身份公告。修复后 Debug、ASan/LSan、UBSan 下 chain、ring、grid、explicit sparse 四个100-Core任务 Demo 均为1/1成功、100/100关闭、0丢帧、0积压。最终修复 Head 的 GitHub CTest 仍待重跑确认。

独立技术评审未发现阻断问题：ABI 布局未变，认证/授权检查保留，Host 唤醒与有界容量回退均有测试覆盖。评审建议已落实：修正 JSON Schema 格式，并注释说明旧的温度命名字段承载所选环境能力的 int32 读数。

日志、两次场景 JSONL 输出及 SHA256 清单位于本目录。macOS 未运行，仍为延期验证；正式 GATE、DAG、REQ/TC、M5 与里程碑验收状态不变。产品 PR/CI/合并尚未完成，授权计数仍为2/5。
