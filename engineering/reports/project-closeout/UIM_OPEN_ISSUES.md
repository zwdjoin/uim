# UIM 未解决问题与后续工作

本表仅记录本次证据支持的问题；最终冻结基线为 main `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`。不改变正式任务或验收状态。

| 优先级 | 问题 | 证据与当前影响 | 依赖/阻塞范围 | 建议及授权 |
|---|---|---|---|---|
| P0 | 本轮未确认有已交付功能的普遍性故障 | 当前材料未证明此类故障；不能据此推定不存在 | 无 | 不设虚假 P0；后续按真实故障升级 |
| P1 | Renode nRF52840 默认 MAC ACK 闭环未通过 | WP3-A 历史和 C0 默认配置都出现 NO_ACK；ACK 生成、TX、RX、匹配缺完整正向证据 | 阻塞 WP3-A PASS 和依赖默认 MAC ACK 的 C0 PASS；不阻塞无关 Core/Studio 工作 | 维护者决定是否授权独立 Renode/driver 技术根因工作；WP3-C 禁止擅自修模型或改驱动 |
| P1 | CCA/CSMA-CA 忙信道闭环不完整 | 有模型/驱动片段观察，但无受控 BUSY→release→IDLE 三轮稳定闭环及可解释 backoff/retry 证据 | WP3-A 的忙信道验收与无线可靠性结论 | 另行明确授权和验收标准；真实 RF 能量检测仍需硬件 |
| P1 | WP3-C.0 默认 ACK 场景未达到验收 | C0 报告 PARTIAL；UDP 应用 echo 不能代替 MAC ACK；诊断路径关闭 ACK/CSMA | C0 未 PASS，故 C1/C2/C3 不具备进入条件且未获授权 | 维护者先决定 ACK 问题归属/方案，再决定是否恢复 C0；不得以 no-ACK 结果放行 |
| P2 | C0 网络镜像运行峰值 RAM 未测 | 静态链接 RAM 有数据，但运行时峰值 instrumentation 未建立 | 不能声称通过网络配置资源峰值门槛；未单独阻止无关工作 | 若重启 C0，需获批范围内补充可复现峰值测量；C1–C3 仍需独立授权 |
| P2 | C0 受控 CCA 三轮实验未完成 | 报告保留 PARTIAL/UNKNOWN，未以软件 BUSY 标志冒充介质活动 | 无线信道行为结论不完整 | 在合法授权内设计可重复介质活动源；否则明确为模型能力限制 |
| P2 | PR #112 仍 OPEN，正式 GitHub Review 未见证据 | PR head `e3b022213e959b30ee03d5efd01e87e4f8754f34`；checks 有成功及 macOS skipped；reviewDecision 空 | PR 集成受正常 Review/门禁约束；不得把 CI 当产品验收 | 维护者/独立 Reviewer 正常处理；本次不修改 PR #112 |
| P2 | C0 结果仅在本地实验分支 | C0 两提交在 `/workspace/uim-wp3-c0`，未推送，未 PR；独立 review PASS 绑定最终 SHA | 当前 main 无 C0 报告/实验代码；文档 PR 可引用精确 commit，但不能表示已集成 | 维护者决定是否要求保留/提交实验成果；按授权与正常审查处理 |
| P3 | MAEF 正式执行能力未验证 | 锁 v0.5.2、host NOT_CONFIGURED；CLI 不可用；Progress rev 35 | 不证明当前产品任务不合法；不能声称 MAEF Runner/Lease/Fencing 闭环 | 后续选择合规环境完成验证或维持有限例外；不要伪造证据 |
| P3 | 历史开放 PR #80/#6/#1 | 与当前 WP3 closeout 无直接关系 | 不阻塞本次阶段结论 | 由维护者分别决定是否关闭/整理，不在本轮代为关闭 |

## 状态约束

- WP3-A：PARTIAL，不因模型单元测试或一向通信提高为 PASS。
- WP3-B：四个切片已合并并有报告支持的验收结果；其边界是 Renode 单节点软件验证。
- WP3-C.0：PARTIAL，不因独立 review 或 no-ACK 诊断通过提高为 PASS。
- WP3-C1–C3：未授权、未启动。
- 未解决问题不自动改变正式 REQ/TC/DAG/Gate 或 M0/M1。
