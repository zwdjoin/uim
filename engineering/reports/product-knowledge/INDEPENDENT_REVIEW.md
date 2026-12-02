# UIM 产品知识体系独立理解测试记录

- 日期：2026-12-02
- 方式：未参与文档实现的独立 Agent，从新上下文只读项目知识入口和其引用的代码/记录；无文件修改，未运行构建或产品测试。
- 题目与标准：`engineering/knowledge/INDEPENDENT_KNOWLEDGE_TEST.md`
- 结论：第一次审查 FAIL；修复加载路径、路线依赖表述及“无就绪批次”的判定标准后，复核为 PASS WITH BLOCKERS。记录本文后，独立Agent最终只读复核为 **PASS**。
- 剩余限制：历史完整规范原文与维护者批准基线仍缺失，M0/M1仍阻塞，因此这次理解测试不能替代规范审批、正式验收或开工授权。独立Agent未发现知识表述层面的重大误导。

## 独立答题要点与证据

1. **愿景和确认边界。** 仅D1–D9的总体方向有用户确认，确认摘录及原始消息定位见 `engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md`。完整SPEC、80项REQ、量化验收与M0通过未被确认；`engineering/source_manifest.yaml`的15份规范仍缺完整且获批原文。助手历史稿、后续助手的“已确认”表述无单独批准效力。
2. **100节点与100个Core。** S4的100节点Mesh实验不能证明100个真实Device Core实例。`experiments/mvp-s4/autonomous_routing_demo.cpp`构造Mesh节点并测路由/投递；D4指向Simulator 0.1的100个真实Device Core实例。二者目标不同，且全部S4仍是实验。
3. **GPS能力自动发现。** 用户原始愿景包含温湿度、海拔、GPS，D2确认自动发现方向；SPEC-002与自动发现补充是历史助手草案/修订。现有S1 Provider仅枚举/读取温度，`experiments/mvp-s1/include/uim_s1.h`与`core/core.c`没有GPS产品契约。REQ-007/CAND-007与测试均未正式批准/未运行。若实现GPS，Capability身份、Provider发现/注册/生命周期、坐标单位/质量/时间、权限与接口契约均需走正式批准。
4. **断网无人机。** 只能形成待评审候选，例如经许可、预算约束、有界可暂停的只读航路观测/汇总；不能据此允许生成/修改航路或真实飞控。身份、任务副作用、离线权限撤销、能源耗尽、分区消息与UNKNOWN结果均需边界定义和正/负测试。依据D6/D7及`PRODUCT_VISION.md`、`engineering/knowledge/DOMAIN_MODEL.md`、`engineering/knowledge/TEST_AND_ACCEPTANCE.md`。
5. **领域权威关系。** Device是载体/身份主体，Device Instance拥有隔离运行状态；Capability应由设备/Provider真实发现，Resource归运行实例，Energy的物理消耗只能有一个权威账本。Provider registry尚无产品实现，S4 energy ledger只是实验；各状态机和详细字段仍属候选。来源与边界在`engineering/knowledge/DOMAIN_MODEL.md`。
6. **冲突与OPEN项。** 仿真同时间事件排序与delta因果闭包尚未统一，影响确定性和回放；时间跨重启、HAL所有权/异步、能源计量等也仍OPEN。不能自行选定语义。另有SPEC-006、ARCH-001多版本及15份规范原文缺失，见`engineering/CONTEXT_OPEN_ISSUES.md`与历史恢复索引。
7. **超时语义。** 消息超时不能证明远端停止或失败；远端执行可能UNKNOWN。需分离链路确认、网络托管、设备投递、业务接受、执行结果和验证。候选测试尚NOT_RUN，超时/重试/去重语义待正式确定。
8. **最小Core切片。** 可评审候选为单Device Instance创建、隔离、销毁，候选目录`core/runtime/**`，参考S1实验代码和组件测试；候选REQ-001/003/078及正式任务`engineering/tasks/M1/UIM-ENG-CORE-001.yaml`仍受GATE-M0、契约和任务状态限制。C ABI、错误语义、精确测试与验收未批准，因此当前不得把它称为可执行或已授权任务。
9. **MAEF边界。** MAEF是研发任务、租约/凭据和验收框架，不是UIM产品需求权威。`engineering/project.yaml`及`engineering/maef_adapter.yaml`显示项目基线/适配器未达到正式运行态。正式执行凭据必须来自执行器；只有验收引擎能签发ACCEPTED。文档、实验、CI绿色或Agent自述都不能代替。
10. **正式需求及门禁。** 新功能需按`engineering/knowledge/REASONING_RULES.md`给出来源、推导、既有能力关系、契约、异常、安全/资源、测试、依赖/风险及审批等十项；正式registry和冻结契约须经维护者批准。`engineering/project.yaml`仍是bootstrap_candidate，M0报告为M0_AUDITED_NOT_ACCEPTED，80项候选TC不可执行/NOT_RUN，M0/M1阻塞。

## 首轮发现及改进

- 根入口曾错误写成根目录`DOMAIN_MODEL.md`；实际文件在`engineering/knowledge/DOMAIN_MODEL.md`。已修正AGENTS、CONTEXT和知识README入口。
- README未链接独立理解测试题/结果位置；已补入发现路径和记录要求。
- 路线图未清楚区分Identity基础和Task授权，可能被读成依赖倒置；已拆分身份/消息前置与授权/任务后置，并明确当前是候选依赖图、无可立即开工的产品批次。
- 路线图原验收标准可能诱导在缺契约时编造API/测试命令；已改为在源基线/门禁未满足时明确报告“无就绪批次”，不伪造接口或授权。

## 本次静态完整性检查

- 历史恢复清单18个正文均与SHA-256一致。
- 产品能力地图覆盖registry中的80个REQ，80个均唯一映射。
- 检查到的Markdown本地链接无断链，`git diff --check origin/main...HEAD`复核发现CSV CRLF和README末尾空行告警；在后续修正提交中统一为LF并移除多余空行。
- 这些是知识文档的一致性检查，不是产品测试或M0/M1验收。
