# CR-S1-START-001 限定开工变更候选

状态APPROVAL_REQUIRED；不是M0通过、任务领取或产品实现许可。审批对象为本目录原稿四份及CANDIDATE_V0_2.md、tasks.json、审批清单中精确摘要。未经批准不得把文件状态改为APPROVED或开始产品实现。

|项|明确请求批准的例外|未覆盖范围|
|---|---|---|
|G1|仅S1隔离原型首批任务可在M0整体BLOCKED时实施|M0/M1整体、M2–M5、生产均未放行|
|G2|原件RECONSTRUCTED保持；以新S1需求和实际总体约束为局部依据，删除REC映射效力|source_manifest的15份缺失与CR-M0-003整体不改变|
|G3|uim_s1_同步、uint64测试域、精简Manifest仅作为隔离内部基线|现有include/uim、公共ABI、Schema、六维模型不改|
|G4|仅列明S1任务由原生Codex按独立worktree/允许路径/准确SHA/独立测试评审执行，MAEF只作文件协作记录|不声称scheduler/Runner/lease/fencing；不伪造token，不写状态DB，不产生ACCEPTED|
|G5|仅列明Git路径及专用临时构建根；先批CT/CORE/SIM/TEST组件阶段|CLI仍依赖许可决策；不改根CMake/CI/AGENTS/.codex配置/正式tasks/engineering锁/adapter|

## 生效机制候选

G4申请对AGENTS.md“正式任务由MAEF调度、每次验证lease/fencing”及engineering/policies/development.yaml的valid_lease要求建立仅S1的显式例外；CR-M0-005签名/适配正式接线仍未满足，本例外不自称完成它。AGENTS第一段原文/冻结门禁由G1–G3的局部重建依据例外覆盖；其余MUST/HUMAN仍有效。

批准记录必须逐项给出G1–G5的批准/拒绝、精确基线SHA、文件摘要、任务ID、路径、执行模式、批准人/时间/来源、撤销方式和到期。建议有效期仅一次获批S1批次，至该批独立PR交付或七个自然日孰先；延期另批。原规则冲突未被明确覆盖、批准缺字段或失效即不启动。

批准后还需受控落盘例外记录，并由维护者确认该记录是当前规则的有效特例；若宿主/上级规则仍禁止执行，不绕过，先提交最小规则更新供批准。当前不修改根AGENTS或政策文件。实施者不能自己填写人的批准结果，也不能从本次“编写审批包”授权推导批准。

停止条件：范围扩大、未知外部结果、依赖许可未批、契约歧义、构建/测试反复失败、额度或权限不足、撤销/到期。停止相关任务并保留差异/输入/失败/下一步，不自动降低门禁。回退用正常revert或停止分支，保留证据，不强推删除历史。
