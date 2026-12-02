# UIM-SPEC-001 项目愿景及总体需求恢复

已完成 UIM Specification Baseline Recovery 的第一份规范候选文件，并生成可直接合并至现有 Git 工程的增量评审包。

经过历史会话检索及实际工程文件检查，仍未取得 UIM-SPEC-001 的完整原始正文。因此，本次采用 **RECONSTRUCTED（重建替代规范）** 路径，而不是声称恢复了原文。

<card gap={3}>
  <row align="center" gap={3}>
    <icon name="file-archive" size="3xl" color="secondary"/>
    <box flex="1" gap={1}>
      <title size="xl">UIM-SPEC-001 REC-0.1.0</title>
      <caption>总体需求基线恢复 · 增量评审包</caption>
      <badge color="warning">待人工审批</badge>
    </box>
  </row>
  <divider/>
  <grid columns={3} gap={2}>
    <grid-item>
      <caption>候选需求</caption>
      <title size="2xl">80</title>
    </grid-item>
    <grid-item>
      <caption>候选验收条件</caption>
      <title size="2xl">80</title>
    </grid-item>
    <grid-item>
      <caption>交付文件</caption>
      <title size="2xl">8</title>
    </grid-item>
    <grid-item>
      <caption>历史决策关联</caption>
      <title size="2xl">14</title>
    </grid-item>
    <grid-item>
      <caption>待决事项关联</caption>
      <title size="2xl">13</title>
    </grid-item>
    <grid-item>
      <caption>原始条款核实</caption>
      <title size="2xl">0/80</title>
    </grid-item>
  </grid>
  <divider/>
  [**下载 SPEC-001 完整增量评审包 ZIP**](sandbox:/mnt/data/UIM-SPEC-001-recovery-v0.1.0.zip)

  [直接查看 SPEC-001 重建规范 Markdown](sandbox:/mnt/data/UIM-SPEC-001-recovery-v0.1.0/specifications/recovery/UIM-SPEC-001.RECONSTRUCTED.v0.1.0.md)

  [查看80项需求追踪矩阵 CSV](sandbox:/mnt/data/UIM-SPEC-001-recovery-v0.1.0/engineering/traceability/spec001_recovery.csv)

  [查看人工审批及评审清单](sandbox:/mnt/data/UIM-SPEC-001-recovery-v0.1.0/engineering/recovery/SPEC001_REVIEW.md)
</card>

本次不再生成完整 UIM 工程 ZIP，也不覆盖此前提交的 Bootstrap 和 Context Transfer 工程。

---

## 一、规范基本信息

| 属性 | 当前定义 |
|---|---|
| 规范编号 | UIM-SPEC-001 |
| 规范名称 | 项目愿景及总体需求 |
| 候选版本 | REC-0.1.0 |
| 文档来源 | RECONSTRUCTED |
| 原始版本 | 尚未核实 |
| 原始正文 | MISSING_FULL_ORIGINAL |
| 独立评审 | PENDING |
| 维护者审批 | PENDING |
| 基线状态 | CANDIDATE_NOT_FROZEN |
| 目标产品 | UIM Simulator 0.1 |
| 研发阶段 | M0 |

实际读取了 Context Transfer 工程中的需求注册表、测试注册表、规范来源索引、历史决策、待决问题、场景配置及基线配置。

M0 审计报告明确指出，目前80项候选需求虽具有结构追踪关系，但原始条款尚未核实，80项候选测试也都未执行且不可执行。<FileCite ref="turn2file0" line_range_start={15} line_range_end={26}/>

本次保留了这些真实状态，没有将新编写的验收条件直接标记为已经实现或通过。

# 二、恢复后的项目愿景

## 2.1 项目定义

**UIM — Universal Interconnected Mesh**

一个以能力为中心、以设备为载体、以网络为连接基础的分布式自治系统。

系统中的设备不再只是独立工作的硬件终端，而是能够发现能力、建立连接、共享信息，并在资源和授权约束内参与协作的自治节点。

<box border radius="lg" padding={3} gap={2}>
  <svg viewBox="0 0 340 295" width="100%">
    <rect x="84" y="8" width="172" height="43" rx="7" fill="#244a73"/>
    <text x="170" y="25" fill="#ffffff" fontSize="12" fontWeight="bold" textAnchor="middle">管理平台 / 应用</text>
    <text x="170" y="41" fill="#ffffff" fontSize="10" textAnchor="middle">配置 · 监控 · 任务</text>
    <path d="M170 51V77" stroke="#8295a8" strokeWidth="2" strokeDasharray="4 3"/>
    <rect x="104" y="77" width="132" height="34" rx="6" fill="#187d80"/>
    <text x="170" y="98" fill="white" fontSize="12" textAnchor="middle">区域骨干网络</text>
    <rect x="5" y="136" width="158" height="150" rx="9" fill="#648ca5" fillOpacity=".09" stroke="#648ca5" strokeDasharray="4 3"/>
    <rect x="177" y="136" width="158" height="150" rx="9" fill="#648ca5" fillOpacity=".09" stroke="#648ca5" strokeDasharray="4 3"/>
    <text x="84" y="153" textAnchor="middle" fill="currentColor" fontSize="11">自治区域 A</text>
    <text x="256" y="153" textAnchor="middle" fill="currentColor" fontSize="11">自治区域 B</text>
    <g stroke="#32968e" strokeWidth="1.6" fill="none">
      <path d="M140 111L84 181L36 219L84 261L132 219Z M84 181V261 M36 219H132"/>
      <path d="M200 111L256 181L208 219L256 261L304 219Z M256 181V261 M208 219H304"/>
    </g>
    {#each [[84,181],[256,181]] as n}
      <circle cx={n[0]} cy={n[1]} r="17" fill="#167d80"/>
      <text x={n[0]} y={n[1]+3} fontSize="9" fill="white" textAnchor="middle">路由</text>
    {/each}
    {#each [[36,219,"感知"],[132,219,"移动"],[84,261,"执行"],[208,219,"感知"],[304,219,"移动"],[256,261,"执行"]] as n}
      <circle cx={n[0]} cy={n[1]} r="17" fill="#648ca5"/>
      <text x={n[0]} y={n[1]+3} fontSize="9" fill="white" textAnchor="middle">{n[2]}</text>
    {/each}
  </svg>
  <caption textAlign="center">总体愿景示意：云端管理不是设备局部自治的必要条件，设备依据授权、能力和资源进行协作。</caption>
</box>

## 2.2 核心设计目标

| 目标 | 总体要求 |
|---|---|
| 万物互联 | 不同类型设备能够通过统一网络及协议互联 |
| 能力驱动 | 根据设备提供的能力选择执行者，而不是绑定硬件型号 |
| 自动发现 | 设备自动发现自身真实能力并向平台报告 |
| 分布式自治 | 不依赖始终在线的中心控制服务器 |
| 低功耗 | 能源预算、休眠、通信及任务调度协同设计 |
| 大规模扩展 | 通过局部区域及骨干网络限制节点管理开销 |
| 硬件无关 | Core 与具体硬件、操作系统及仿真平台解耦 |
| 虚实融合 | 仿真和真实设备复用同一核心运行时 |
| 安全可控 | 身份、权限、资源、执行权分别验证 |
| 可验证 | 所有关键行为具备可执行验收及追踪证据 |

特别保留了此前强调的设计要求：**设备必须能够自动发现实际硬件及软件能力，而不是仅通过管理台预先定义设备具备哪些能力。**

# 三、正式限定 MVP 研发范围

为了避免第一阶段研发无限扩大，重建规范保持此前确定的仿真优先策略。

## 3.1 MVP 范围矩阵

| 模块 | MVP包含 | 后续扩展 |
|---|---|---|
| Device Core | C11独立运行时 | 更多实时操作系统适配 |
| HAL / Provider | 虚拟平台及统一接口 | 真实硬件Provider |
| Capability | 自动发现、清单、调用 | 更复杂的能力组合 |
| Resource | 资源预留及容量管理 | 高级资源优化 |
| Energy | 电池、功耗、能量积分 | 实机功耗标定 |
| Environment | 三维环境、移动及观测 | 完整物理环境 |
| Message | 正式消息及请求响应 | 更多原生通信协议 |
| Network | 自治发现、多跳、休眠、分区 | 大规模区域骨干优化 |
| Task | 模板任务、能力匹配、执行及验证 | AI自主任务规划 |
| Security | 逻辑身份授权、防重放、隔离 | 生产级安全部署 |
| Simulator | DES、故障注入、快照、回放 | ns-3、Gazebo等深度集成 |
| Studio | 基础可视化及控制 | 完整云端运营平台 |
| Scale | 100个真实Core实例 | 1000及10000节点 |

## 3.2 设备规模目标

<box border radius="lg" padding={3} gap={3}>
  {#each [
    ["M1",1,"单设备运行"],
    ["M2",2,"两设备通信"],
    ["M3",10,"多跳自治网络"],
    ["M4 / M5",100,"百级真实Core业务协作"],
    ["M6",1000,"后续规模验证"],
    ["M6",10000,"后续大规模优化"]
  ] as v,i}
    <box gap={1}>
      <row align="center">
        <text weight="medium">{v[0]} · {v[2]}</text>
        <spacer/>
        **{v[1].toLocaleString("en-US")} 节点**
      </row>
      <box height="10px" background="surface-tertiary" radius="full" clip={true}>
        <box height="10px" width={`${(Math.log10(v[1])+1)/5*100}%`} background={i<4?"#21867e":"#9ca3af"} radius="full"/>
      </box>
    </box>
  {/each}
  <caption>对数尺度展示研发目标，并非已达到的实际节点规模。灰色部分不属于Simulator 0.1验收范围。</caption>
</box>

100节点必须真正运行100个 Device Core 实例，不能使用简化的业务模拟对象来替代真实核心运行时。

## 3.3 不纳入当前 MVP 的事项

- 真实无人机飞控及复杂动力学。
- 生产级真实硬件部署。
- 完整无线物理层及电磁仿真。
- 万级高精度仿真实时运行。
- 通用AI自主任务规划。
- 真实不可逆及排他性物理操作。
- 完整商业化云端运营平台。

上述内容属于已有长期发展方向或后续阶段，并非本次新增需求。

---

# 四、恢复80项候选需求

本次实际读取 `registry/requirements.yaml` 中的全部80项需求，保留现有 ID 和标题，没有重新分配编号。

| 领域 | 需求范围 | 数量 |
|---|---|---:|
| 核心与运行时 | MVP-REQ-001～006 | 6 |
| 设备与能力 | MVP-REQ-007～015 | 9 |
| 资源与能源 | MVP-REQ-016～023 | 8 |
| 环境与空间 | MVP-REQ-024～030 | 7 |
| 消息通信 | MVP-REQ-031～036 | 6 |
| 网络与路由 | MVP-REQ-037～045 | 9 |
| 任务与自治 | MVP-REQ-046～054 | 9 |
| 安全与信任 | MVP-REQ-055～060 | 6 |
| 仿真及实验 | MVP-REQ-061～074 | 14 |
| 交付与工程 | MVP-REQ-075～080 | 6 |
| **合计** | | **80** |

<box border radius="lg" padding={3} gap={2}>
  <title size="sm">候选需求领域分布</title>
  {#each [["核心运行时",6],["设备能力",9],["资源能源",8],["环境空间",7],["消息通信",6],["网络路由",9],["任务自治",9],["安全信任",6],["仿真实验",14],["交付工程",6]] as s}
    <row align="center" gap={2}>
      <box width="80px"><text size="sm">{s[0]}</text></box>
      <box flex="1" height="16px" background="surface-tertiary" radius="sm" clip={true}>
        <box background="#21867e" width={`${s[1]/14*100}%`} height="16px"/>
      </box>
      <box width="24px"><text size="sm" textAlign="end" tabularNums>{s[1]}</text></box>
    </row>
  {/each}
</box>

## 4.1 部分关键需求及候选验收条件

以下内容摘自本次生成的重建规范，完整文件包含全部80项。

| 需求ID | 需求 | 候选验收条件 |
|---|---|---|
| MVP-REQ-001 | Core独立于Simulator | Core独立构建，不链接Simulator |
| MVP-REQ-003 | 设备实例独立 | 两实例交错执行，状态及资源不串扰 |
| MVP-REQ-007 | 自动发现能力 | 不预配置管理台，仅通过Provider生成并上报实际能力 |
| MVP-REQ-012 | Desired与Reported分离 | 配置失败时不得伪报实际状态 |
| MVP-REQ-017 | 原子多资源预留 | 全部成功或全部回滚 |
| MVP-REQ-020 | 唯一能源扣账 | 同一物理事件仅扣除一次能源 |
| MVP-REQ-028 | 真值与观测隔离 | 设备不得直接访问仿真世界真值 |
| MVP-REQ-034 | 业务幂等 | 同一业务操作重试不重复产生效果 |
| MVP-REQ-039 | 多跳路由 | 非直连设备通过中继通信 |
| MVP-REQ-045 | 禁止全局拓扑Oracle | 路由算法仅使用合法局部观测 |
| MVP-REQ-051 | 执行权验证 | 无有效执行授权的请求被拒绝 |
| MVP-REQ-054 | 无云局部自治 | 云端断开时仍能完成授权范围内的任务 |
| MVP-REQ-059 | 虚实安全隔离 | 测试凭据不得授权生产域操作 |
| MVP-REQ-070 | 快照恢复 | 恢复后的轨迹与连续运行一致 |
| MVP-REQ-077 | 百级集成 | 100个真实Core完成批准的系统场景 |
| MVP-REQ-080 | 工程证据追踪 | 需求、任务、测试与实际Commit双向可查 |

这些验收条件已经从单纯的需求标题进一步细化为可观察行为，但还需要补充测试输入、具体断言、执行程序及量化阈值，才能成为正式可执行测试。

# 五、总体软件架构约束

以下架构边界纳入 SPEC-001 总体要求，详细接口仍由后续 ARCH 和 CONTRACT 规范定义。

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **应用与管理层**
    <text size="sm">应用服务 · Studio · 配置 · 监控</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <box border radius="md" padding={3} align="center">
    **任务与自治层**
    <caption>Task · Collaboration · Rules</caption>
  </box>
  <box border radius="md" padding={3} align="center">
    **设备领域层**
    <caption>Device · Capability · Resource · Energy · Environment</caption>
  </box>
  <box border radius="md" padding={3} align="center">
    **通信与网络层**
    <caption>Message · Network · Routing</caption>
  </box>
  <box background="surface-secondary" radius="md" padding={3} align="center">
    **Device Core Runtime — C11**
    <caption>Context · Event · Timer · Memory · Lifecycle</caption>
  </box>
  <box border radius="md" padding={3} align="center">
    **统一 HAL / Provider**
    <caption>Clock · Sensor · Radio · Storage · Power · Crypto</caption>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <grid columns={2} gap={2}>
    <grid-item>
      <box border radius="md" padding={3} align="center">
        **虚拟设备平台**
        <caption>C++17 Simulator</caption>
        <caption>虚拟时间、环境及无线网络</caption>
      </box>
    </grid-item>
    <grid-item>
      <box border radius="md" padding={3} align="center">
        **真实设备平台**
        <caption>Linux / RTOS / MCU</caption>
        <caption>后续硬件适配</caption>
      </box>
    </grid-item>
  </grid>
  <divider/>
  <caption textAlign="center">Security、Diagnostics、Observability 为跨层能力；Core不得反向依赖Simulator。</caption>
</box>

这意味着 Simulator 不是与 Device Core 平行开发的另一套业务系统，而是通过虚拟 HAL 驱动同一套真实设备核心。

---

# 六、总体场景与验收条件恢复

本次实际读取了工程中的四份 MVP 场景 YAML，而不是直接沿用历史讨论中的所有参数。

| 场景ID | 节点数 | 虚拟运行时间 | 网络模型 | 随机种子 |
|---|---:|---:|---|---:|
| SCN-MVP-001 | 1 | 100秒 | NET-S0 | 2026 |
| SCN-MVP-002 | 2 | 100秒 | NET-S1 | 2026 |
| SCN-MVP-010 | 10 | 600秒 | NET-S2 | 2026 |
| SCN-MVP-100 | 100 | 3600秒 | NET-S2 | 2026 |

以上是现有工程中的候选参数，尚未冻结。

## 6.1 百级设备场景候选构成

<card gap={3}>
  <title size="sm">SCN-MVP-100 设备构成候选</title>
  <row align="center" gap={4}>
    <svg viewBox="0 0 120 120" width="128px">
      {#each Array.from({length:100},(_,i)=>i) as i}
        <rect x={5+(i%10)*11} y={5+Math.floor(i/10)*11} width="8.5" height="8.5" rx="2" fill={i<60?"#21867e":i<80?"#5596d2":i<98?"#d99b42":"#9373c5"}/>
      {/each}
    </svg>
    <box flex="1" gap={2}>
      {#each [["固定感知设备",60,"#21867e"],["移动设备",20,"#5596d2"],["路由设备",18,"#d99b42"],["网关设备",2,"#9373c5"]] as s}
        <row align="center">
          <box size="10px" radius="sm" background={s[2]}/>
          <text size="sm">{s[0]}</text>
          <spacer/>
          **{s[1]}**
        </row>
      {/each}
    </box>
  </row>
  <caption>来自此前上下文中的候选配置，当前场景YAML尚未定义完整设备拓扑，需后续确认。</caption>
</card>

## 6.2 尚未冻结的量化验收指标

历史设计中曾提出以下量化条件，但存在不同场景及版本间的差异。

| 指标 | 历史候选值 | 当前处理 |
|---|---|---|
| 区域环境监测覆盖率 | ≥90% | 待确认 |
| 消息投递成功率 | ≥95% | 待确认 |
| 任务执行成功率 | ≥95% | 待确认 |
| 路由恢复时间 | ≤60秒 | 待确认 |
| 任务能源预算 | 500J | 待确认 |
| 确定性重复实验 | 10次 | 保留候选 |
| 百级仿真时间 | 1800秒或3600秒 | 待裁决 |

不能直接将这些数值组合为一份正式验收标准。例如，区域覆盖率与任务成功率的统计分母不同，500J 的能源预算需要明确对应单任务、区域任务还是统计窗口。

因此，这些指标将由 SPEC-003、SPEC-006、SPEC-007、SPEC-009 及 TEST-001 联合确定。

---

# 七、人工审批的重点事项

下面是建议优先进行人工确认的总体需求级决策。具体的 C ABI、协议字段、状态机等不在此阶段提前冻结。

{@body const decisions=[
["D1","项目核心定位","能力驱动、低功耗、分布式自治、硬件无关。"],
["D2","设备自动发现","设备自动发现实际能力并报告，管理平台不替代真实发现。"],
["D3","仿真优先","先实现Simulator，真实硬件作为后续阶段。"],
["D4","MVP规模","100个真实Device Core实例作为Simulator 0.1目标。"],
["D5","技术架构","C11 Core、C++17 Simulator、统一C ABI及HAL。"],
["D6","局部自治","云端断开后，在授权及资源预算内继续运行。"],
["D7","MVP任务边界","允许只读、幂等及可合并任务，暂不开放真实不可逆操作。"],
["D8","研发框架边界","MAEF保持独立，UIM不重复实现通用工程框架。"],
["D9","规范恢复策略","原文优先；无法恢复时经独立评审采用重建替代规范。"]
]}
{@body const [selected,setSelected]=DIL.useState([])}
<card gap={3}>
  <row align="center">
    **SPEC-001 总体需求确认清单**
    <spacer/>
    <title size="lg">{selected.length}/9</title>
  </row>
  <box height="7px" background="surface-tertiary" radius="full" clip={true}>
    <box height="7px" background="#21867e" width={`${selected.length/9*100}%`}/>
  </box>
  {#each decisions as d,i}
    <checkbox checked={selected.includes(i)} onChange={v=>setSelected(old=>v?[...old,i]:old.filter(x=>x!==i))}>
      **{d[0]} · {d[1]}**

      <caption>{d[2]}</caption>
    </checkbox>
    <divider color="subtle"/>
  {/each}
  <button block disabled={selected.length===0} onClick={()=>GenUI.issueNewTurn("我确认UIM-SPEC-001重建候选中的以下总体设计方向："+decisions.filter((_,i)=>selected.includes(i)).map(d=>d[0]+" "+d[1]+"："+d[2]).join("；")+"。其余项目暂不确认。请记录为总体设计方向确认，不代表完整规范或M0正式验收，继续处理SPEC-002。")}>确认选中的总体设计方向</button>
  <caption>勾选及发送确认仅用于记录设计方向，正式规范审批仍需关联Git版本、文件摘要及独立评审结果。</caption>
</card>

# 八、如何合并到现有 GitHub 工程

本次交付的是增量文件包，不需要重新初始化 Git，也不需要覆盖已有工程。

```text
UIM-SPEC-001-recovery-v0.1.0/
├── README_RECOVERY.md
├── RECOVERY_SHA256SUMS
├── specifications/
│   └── recovery/
│       └── UIM-SPEC-001.RECONSTRUCTED.v0.1.0.md
└── engineering/
    ├── change_requests/
    │   └── CR-SPEC001-RECOVERY-001.yaml
    ├── recovery/
    │   ├── spec001_sources.yaml
    │   ├── SPEC001_REVIEW.md
    │   └── SPEC001_VALIDATION.md
    └── traceability/
        └── spec001_recovery.csv
```

原来的 `specifications/domain/UIM-SPEC-001.md` 占位文件暂时保留，不直接覆盖。这能够避免重建规范被误认为原始规范。

将增量包提供给 Codex，并发送以下指令。

<WritingBlock id="86231" variant="standard">将 UIM-SPEC-001-recovery-v0.1.0.zip 作为规范恢复增量评审包导入现有 UIM Git 工程。

执行以下工作：

1. 检查当前Git状态及最新M0整改成果。
2. 解压并校验RECOVERY_SHA256SUMS。
3. 创建独立评审分支 review/spec001-recovery。
4. 导入重建规范、来源清单、需求追踪矩阵、待决问题评审及变更申请。
5. 保留原始SPEC-001占位和原文缺失状态。
6. 将80项候选需求与当前工程实际注册表逐项核对。
7. 检查是否存在新增业务范围、历史设计冲突、不可执行验收及错误任务引用。
8. 生成独立规范评审报告。
9. 将发现的问题纳入现有M0整改计划，避免重复创建任务。
10. 保存Git提交并推送评审分支。

Commit message:
Propose reconstructed UIM SPEC-001 baseline

不修改正式baseline.lock，不自行批准重建规范，不伪造原始条款，不解除M0阻塞，不提前启动M1。

完成后返回实际Commit SHA、评审发现及需要维护者确认的事项。</WritingBlock>

# 九、本次实际验证结果

| 验证项 | 结果 |
|---|---|
| 原 Context Transfer ZIP 解压 | PASS |
| 15项工程来源文件SHA-256 | PASS |
| 80项候选需求ID唯一性 | PASS |
| 80项需求全部进入重建规范 | PASS |
| 80项需求追踪CSV一致性 | PASS |
| 原有任务及测试引用存在性 | PASS |
| 候选规范元数据解析 | PASS |
| 原始条款保持UNVERIFIED | PASS |
| 测试保持NOT_RUN | PASS |
| 7项交付文件SHA-256 | PASS |
| 新增ZIP完整性 | PASS |
| 完整历史原文恢复 | BLOCKED |
| 需求语义完整性 | 未验证 |
| 独立规范评审 | 待执行 |
| 维护者审批 | 待执行 |
| GitHub提交 | 未执行 |
| M0正式验收 | 未执行 |

[下载本次实际验证报告](sandbox:/mnt/data/UIM-SPEC-001-recovery-v0.1.0/engineering/recovery/SPEC001_VALIDATION.md)

本轮验证使用的是此前生成的本地 Context Transfer 工程快照和你上传的 M0 审计报告，尚未独立核验 GitHub 最新 Commit 的所有文件。因此，Codex 合并前仍需进行最新工程状态核对。

---

# 十、后续15份规范恢复路线

<box border radius="lg" padding={3} gap={2}>
  <row align="center">
    **规范恢复进度**
    <spacer/>
    <title size="lg">1/15</title>
  </row>
  <box height="8px" background="surface-tertiary" radius="full" clip={true}>
    <box background="#21867e" height="8px" width="6.67%"/>
  </box>
  <caption>已形成1份重建候选，正式批准0份，完整历史原文恢复0份。</caption>
  <divider/>
  {#each [
    ["SPEC-001","项目愿景及总体需求"],
    ["SPEC-002","设备与能力模型"],
    ["SPEC-003","资源与能耗模型"],
    ["SPEC-004","环境与空间模型"],
    ["SPEC-005","消息通信模型"],
    ["SPEC-006","网络与路由模型"],
    ["SPEC-007","任务与分布式协作模型"],
    ["SPEC-008","安全与信任模型"],
    ["SPEC-009","统一仿真模型"],
    ["ARCH-001","总体软件架构"],
    ["CONTRACT-001","公共数据契约"],
    ["ARCH-002","仿真平台详细设计"],
    ["TEST-001","系统验收规范"],
    ["PLAN-001","统一研发计划"],
    ["DEV-001","Codex多Agent研发规范"]
  ] as s,i}
    <row align="center" gap={2}>
      <icon name={i===0?"file-check":i===1?"arrow-right-circle":"circle"} color={i===0?"success":"secondary"} size="sm"/>
      <box width="112px"><text size="sm" weight="medium">{s[0]}</text></box>
      <box flex="1"><text size="sm">{s[1]}</text></box>
      <caption>{i===0?"待评审":i===1?"下一项":"待恢复"}</caption>
    </row>
  {/each}
</box>

建议下一步恢复 **UIM-SPEC-002 统一设备与能力模型**。这是整个 UIM 项目的核心领域规范，它将直接决定设备身份、自动能力发现、Capability Registry、Provider、Manifest、云端管理以及分布式任务匹配的基础数据结构。

<card gap={2}>
  **下一项：UIM-SPEC-002 Baseline Recovery**

  重点恢复设备模型、能力定义及实例、能力自动发现、Provider抽象、能力生命周期、Manifest上报、动态配置及能力组合机制，并与现有候选需求和 SPEC-001 保持一致。

  <button block onClick={()=>GenUI.issueNewTurn("开始UIM-SPEC-002统一设备与能力模型规范恢复。优先检索原始完整规范，无法取得则形成RECONSTRUCTED替代候选。继承SPEC-001总体要求，重点核对设备身份、Device Profile、Capability Definition/Instance/Provider、自动发现、Manifest、生命周期、Supported/Available/Desired/Active状态、平台上报及配置、能力组合和验收条件。读取现有工程候选资产，保留历史编号和缺失标记，不新增业务范围，生成可下载Git增量评审包及需求追踪、变更申请和实际验证报告。")}>开始恢复 SPEC-002</button>
</card>

<MemoryCite />