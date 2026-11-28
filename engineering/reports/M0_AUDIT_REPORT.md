# M0 Engineering Bootstrap 工程审计
日期：2026-11-28（Asia/Shanghai）。审计基线：a859152cdea8da2fe733f2f19e9acc60b9620ed8。
结论：M0工程资产审计已执行，M0验收未通过。没有实现UIM产品业务，未修改候选或冻结契约，未降低验收要求。

## 范围与证据
已读取用户指定的13份入口及相关规则、策略、任务、注册表、4份Schema、契约、头文件、场景、构建、CI及工具代码。
基线303个Git文件逐文件记录路径/大小/SHA-256；297条交付摘要全部匹配；211个YAML及11个JSON均可解析。
main起始干净，origin为git@github.com:zwdjoin/uim.git，远程main与基线一致；审计在audit/m0-engineering独立Worktree执行。
原始命令、退出码、stdout/stderr、完整171项任务、80项需求/测试、15规范及文件清单均在M0_AUDIT_REPORT.json。
手工M0核对依据maef_adapter.yaml的manual_m0_only；没有正式领取任务、伪造租约或修改状态数据库。

## 实际检查
|检查|结果|范围|
|---|---|---|
|Schema/DAG/追踪|PASS|171节点542边无环，无悬空引用；补充任务→需求和迁移CSV→注册表核对，无引用错误|
|来源清单|PASS（完整性）|297交付摘要、15来源记录、8片段资产摘要；不代表全文完整|
|候选需求|PARTIAL|80项结构可追踪，80条原文条款UNVERIFIED|
|上下文迁移|PASS（结构）|15记录/8片段/80候选追踪行|
|PCG32/能源参考向量|PASS|独立参考计算，不执行产品|
|CMake配置/构建/CTest|PASS|macOS AppleClang，C11/C++17探针2/2；仅检查ID宽度及头文件可编译|
|strict冻结|BLOCKED|实际退出2；代码无条件返回2，不构成完整验收引擎|
|uint64越界Schema探针|发现缺陷|2个越界字符串均被接受|
|远程CI/Linux/独立评审|NOT VERIFIED|本轮未执行或读取|

M0/M1/M2/M3/M4/M5分别24/33/24/30/25/35项任务。全部171项保持CREATED，165项交付物为待细化文本；100项没有需求和测试引用。6项Gate只写独立验收证据，未定义可执行判定器。
80候选测试全部NOT_RUN、executable=false、expected=null。编号和链接一致不能证明原始规范、AC/INV覆盖完整。

## 能力分级
- 已实现：结构校验、参考向量计算、候选头文件构建探针；原文暂存工具代码存在（本轮只读审查，未运行）。
- 部分实现：任务/追踪/契约/Schema、CI及角色配置。
- 未实现：UIM Core、DES、Studio、产品CLI、产品验收执行器。
- 未验证：MAEF执行能力、Codex真实runner/权限/恢复、远程CI与Linux。
- 阻塞：15份全文、审批冻结、M0验收及M1–M5正式研发。

## 发现与建议

### M0-A01 P0 完整规范缺失 — BLOCKED
证据：engineering/source_manifest.yaml; engineering/context_sources.yaml。

15/15仍为占位，4份文档共8片段；不能核实原始需求完整覆盖。

下一步：取得全文、版本、来源与人工完整性审批。

### M0-A02 P0 任务定义不足 — PARTIAL
证据：engineering/tasks/**; schemas/task.schema.json。

171任务全部CREATED/proposed/BLOCKED_PENDING_DEFINITION；165项交付物含待细化，100项无需求/测试引用。工程支撑任务可无产品需求，但仍须工程验收。

下一步：逐项具体化交付物、权限、可执行验收；不可直接投入调度。

### M0-A03 P0 产品验收不可执行 — NOT_IMPLEMENTED
证据：registry/test_cases.yaml; engineering/traceability/source_traceability.csv。

80测试executable=false、expected=null、NOT_RUN；80条原文条款UNVERIFIED。双向链接一致不证明原文覆盖或行为正确。

下一步：恢复原TC/AC/INV并设计独立断言。

### M0-A04 P0 时间Schema允许ABI溢出 — CONFIRMED_DEFECT
证据：schemas/time.schema.json; include/uim/candidate.h。

time_ns/uncertainty_ns正则允许20位数，接受18446744073709551616及99999999999999999999；ABI为uint64_t。两条真实Schema探针均接受越界值。

下一步：先提候选契约修订与上下界测试，经评审后统一表示范围。

### M0-A05 P0 跨表示语义缺口 — PARTIAL
证据：schemas/time.schema.json; include/uim/candidate.h; contracts/candidate.yaml。

Schema含clock_domain/clock_id/epoch_id/uncertainty；C时间仅uint64_t，未定义映射。HAL所有权、错误码、序列化、安全profile均pending。

下一步：恢复原文并提映射/所有权/生命周期候选ADR，不自行冻结。

### M0-A06 P0 任务写入范围不覆盖工程目标 — CONFIRMED_MISMATCH
证据：engineering/tasks/M0/UIM-ENG-CI-001.yaml; engineering/tasks/M0/UIM-ENG-CT-003.yaml; engineering/tasks/M0/UIM-ENG-TEST-001.yaml。

CI仅ci/**但工作流位于.github/workflows；ABI仅contracts/**但头文件位于include/uim；Schema追踪仅tests/**但资产位于schemas和engineering/traceability。

下一步：在正式领取前明确各文件主要任务及最小写入范围；提交审批提案。

### M0-A07 P0 MAEF兼容性不可核验 — UNVERIFIED
证据：engineering/framework.lock.yaml; engineering/maef_adapter.yaml。

版本/提交/interface_mapping为空；PATH无maef；受限目录名搜索未找到框架源码。

下一步：定位真实框架，锁定版本后验证租约、fencing、outbox、恢复和证据。

### M0-A08 P1 门禁为固定阻塞脚手架 — PARTIAL
证据：tools/bootstrap/validate.py; tools/bootstrap/validate_context.py; .github/workflows/bootstrap.yml。

strict始终返回2；上下文校验assert强制complete/approved全false。未来真实全文归档后此校验会拒绝合法状态。freeze-readiness作业无预期阻塞处理，将随当前状态非零结束；未查询远程运行。

下一步：建立门禁状态设计提案，保持强制验收要求，批准前不改实现。

### M0-A09 P1 状态模型边界未冻结 — PARTIAL
证据：schemas/task.schema.json; schemas/agent_result.schema.json; engineering/CHANGE_SYNC.md。

task Schema只接受CREATED；agent_result无revision/lease/fencing/evidence commit字段；CR状态机只有文档。未见设备/请求/资源租约状态机与转移测试。

下一步：区分静态任务定义、框架执行状态、产品状态；明确外层证据绑定契约。

### M0-A10 P1 工具存在不等于执行兼容 — UNVERIFIED
证据：tools/bootstrap/check_environment.py; .codex/config.toml; .codex/agents/*.toml。

Codex 0.166.0版本/help可运行；exec帮助提供JSON/schema输出、resume、worktree选项。未执行模型任务、崩溃恢复、策略和角色配置加载；help出现PATH别名创建受限警告。

下一步：在批准框架环境做无业务副作用的runner兼容探针。

### M0-A11 P1 产品与场景仅有候选资产 — NOT_IMPLEMENTED
证据：CMakeLists.txt; core/; simulator/; studio/; scenarios/。

Core/Simulator/Studio/platforms仅AGENTS.md；CMake仅2个头文件探针。场景Schema无拓扑/负载/QoS字段，不能执行1/2/10/100节点产品验收。

下一步：M0冻结前只补齐定义，不启动产品实现。

## 交付及恢复
SPECIFICATION_GAPS.md列出逐份规范缺口；CONTRACT_CONFLICTS.md区分实证冲突与尚不能裁决的语义；MAEF_COMPATIBILITY.md给出能力边界。
engineering/M0_ACTION_ITEMS.yaml为审计后续提案，不是MAEF执行队列。PROJECT_STATUS.md更新为本轮事实，171份候选任务状态保持原值。
本审计没有独立评审和验收引擎结论，不标记ACCEPTED。没有自动持续调度。历史报告保留各自时点含义。
交付摘要中仅PROJECT_STATUS.md因授权更新而重新计算，其余297条中的296条保持原值。JSON文件清单描述审计基线，不是报告提交后的全仓摘要。
