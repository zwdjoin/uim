# UIM-ARCH-001 总体软件架构与跨规范一致性评审

| 文档属性 | 内容 |
|---|---|
| 文档编号 | UIM-ARCH-001 |
| 文档版本 | V0.1.0 |
| 文档状态 | 总体架构评审候选，待冻结 |
| 所属项目 | UIM 万物互联 |
| 输入规范 | UIM-SPEC-002 至 UIM-SPEC-009 |
| 架构范围 | 十大核心领域模型及统一软件运行平台 |
| 首要交付目标 | UIM Simulator 0.1 |
| 长期交付目标 | 硬件无关的低功耗分布式自治能力网络 |
| 研发方式 | Codex 多 Agent 工程研发、自动化测试、CI 质量门禁 |
| 本次设计约束 | 整合已有设计、消除架构冲突、控制 MVP 范围，不新增业务领域 |

---

# 第一部分：总体架构评审

## 1. 本次架构设计目标

此前已经完成十大领域模型的初步设计，但是领域模型完整并不意味着软件架构已经完整。

如果现在直接让多个 Codex Agent 分别实现设备、能力、资源、网络、任务和仿真模块，很可能出现以下问题：

- 不同模块分别定义自己的设备 ID、时间类型和事件结构。
- 网络模块、任务模块和能力模块重复管理能源及资源。
- 仿真引擎为了方便实现，直接访问或修改虚拟设备内部状态。
- 消息层与路由层重复实现可靠传输。
- 安全模块与任务模块分别维护执行授权。
- 各模块独立运行正常，但集成后出现状态冲突、循环依赖及资源泄漏。
- 软件在 PC 仿真环境运行正常，却无法移植到资源受限的 MCU。

因此，本次设计的目标不是让 UIM 拥有更多功能，而是建立一个统一、稳定、可执行的软件架构基线。

**所有领域规范最终必须收敛到同一个 Device Core、同一套公共数据契约、同一个资源管理体系和明确的模块权威边界。**

## 2. UIM 总体架构

<box border radius="xl" padding={3} gap={2}>
  <box background="#6556a0" theme="dark" radius="lg" padding={3} align="center">
    **L6 — Application & Management**
    <text size="xs">UIM Studio · 云端管理 · 用户目标 · 应用服务</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary" size="sm"/></box>
  <box border radius="lg" padding={2} gap={2}>
    <text weight="medium" textAlign="center">UIM Device Core</text>
    <box background="#244a73" theme="dark" radius="md" padding={3} gap={2}>
      <text weight="medium" textAlign="center">L5 — 自治与协作服务</text>
      <grid columns={3} gap={1}>
        {#each ["Task","Collaboration","Rule Engine"] as s}
          <grid-item><box background="#355b87" radius="sm" padding={2} align="center"><text size="sm">{s}</text></box></grid-item>
        {/each}
      </grid>
    </box>
    <box background="#167c80" theme="dark" radius="md" padding={3} gap={2}>
      <text weight="medium" textAlign="center">L4 — 设备领域服务</text>
      <grid columns={2} gap={1}>
        {#each ["Device","Capability","Resource & Energy","Local World"] as s}
          <grid-item><box background="#286f76" radius="sm" padding={2} align="center"><text size="sm">{s}</text></box></grid-item>
        {/each}
      </grid>
    </box>
    <box background="#46765f" theme="dark" radius="md" padding={3} gap={2}>
      <text weight="medium" textAlign="center">L3 — 分布式通信服务</text>
      <grid columns={3} gap={1}>
        {#each ["Message","Network","Routing"] as s}
          <grid-item><box background="#386451" radius="sm" padding={2} align="center"><text size="sm">{s}</text></box></grid-item>
        {/each}
      </grid>
    </box>
    <box background="surface-secondary" radius="md" padding={3} gap={2}>
      <text weight="medium" textAlign="center">L2 — Core Runtime</text>
      <grid columns={3} gap={1}>
        {#each ["Lifecycle","Event Loop","Timer","Memory","Registry","Storage Contract"] as s}
          <grid-item><box border radius="sm" padding={2} align="center"><text size="xs">{s}</text></box></grid-item>
        {/each}
      </grid>
    </box>
    <box border radius="md" padding={2} align="center">
      <row align="center"><icon name="shield-check" size="lg"/> **Security Runtime — 横向安全服务**</row>
      <caption>身份、认证、授权、密钥、审计</caption>
    </box>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary" size="sm"/></box>
  <box background="surface-secondary" radius="lg" padding={3} align="center">
    **L1 — Unified Platform Contract**
    <caption>HAL · OS Abstraction · Provider API</caption>
  </box>
  <grid columns={2} gap={3}>
    <grid-item>
      <box border radius="lg" padding={3} align="center" gap={1}>
        <icon name="monitor" size="2xl"/>
        **UIM Simulator**
        <caption>虚拟时间、环境、无线、能源</caption>
      </box>
    </grid-item>
    <grid-item>
      <box border radius="lg" padding={3} align="center" gap={1}>
        <icon name="cpu" size="2xl"/>
        **Real Platform**
        <caption>MCU、RTOS、Linux、真实硬件</caption>
      </box>
    </grid-item>
  </grid>
</box>

这里的层次属于逻辑架构，不代表所有模块只能调用相邻层。实际代码依赖关系由后面的模块依赖矩阵约束。

需要明确三个独立的软件产品边界：

| 软件产品 | 职责 | 是否部署到普通设备 |
|---|---|---|
| UIM Device Core | 设备运行、能力、资源、通信、任务及安全 | 是，按需裁剪 |
| UIM Simulator | 世界模型、虚拟硬件、事件调度、实验与验证 | 否 |
| UIM Studio / Management | 可视化、设备管理、实验控制及数据分析 | 否 |

普通 MCU 不需要运行完整仿真引擎、Web 服务或复杂任务规划器。

---

## 3. 十大领域模型的整合结果

领域模型不一定与软件模块一一对应。例如 Resource 与 Energy 可以组成统一资源子系统，Task 与 Collaboration 可以共享任务运行时基础设施。

| 领域 | 规范来源 | 软件模块 | 权威职责 |
|---|---|---|---|
| Device | SPEC-002 | `device` | 设备实例及生命周期 |
| Capability | SPEC-002 | `capability` | 能力定义、发现、实例及调用 |
| Resource | SPEC-003 | `resource` | 本地资源准入及租约 |
| Environment | SPEC-004 | `local_world` / `world` | 设备局部知识与仿真真实环境 |
| Message | SPEC-005 | `messaging` | 端到端消息语义 |
| Network | SPEC-006 | `network` / `routing` | 接入、邻居、路径及转发 |
| Task | SPEC-007 | `task` | 任务生命周期及执行 |
| Collaboration | SPEC-007 | `collaboration` | 协商、任务组织及协调 |
| Security | SPEC-008 | `security` | 身份、信任及授权验证 |
| Simulation | SPEC-009 | `simulator` | 虚拟世界、时间及实验 |

特别需要解决 Environment 的归属问题。

仿真世界中的真实环境与设备内部掌握的环境信息不是同一个对象，必须分为两个软件模块：

- `simulator/world`：仿真环境真实值的权威管理者。
- `core/local_world`：设备通过传感器和合法消息获得的局部知识。

真实硬件部署时不存在 `simulator/world`，但 `core/local_world` 仍然能够正常运行。

---

## 4. 跨规范一致性评审

本次将架构冲突划分为三个等级。

| 等级 | 定义 | 处理要求 |
|---|---|---|
| P0 | 影响核心正确性、安全性或跨平台移植 | 必须在核心代码开发前解决 |
| P1 | 影响系统集成、扩展及长期维护 | 必须在 MVP 集成前解决 |
| P2 | 影响性能及高级功能 | 可以在基础系统完成后解决 |

### 4.1 核心冲突检查矩阵

| 编号 | 冲突领域 | 问题 | 统一决策 | 优先级 |
|---|---|---|---|---|
| ARC-C001 | Device / Security | Device ID 与 Principal ID 职责重叠 | 设备身份与安全主体分离并建立绑定 | P0 |
| ARC-C002 | Environment / Simulation | 真实位置与设备观测位置混用 | Ground Truth 与 Local World 隔离 | P0 |
| ARC-C003 | 全领域 | 时间类型及时间基准不一致 | 统一时间契约，明确 Clock Domain | P0 |
| ARC-C004 | Resource / Energy | 多模块可能重复扣减能量 | 单一物理能源账本，多维业务归因 | P0 |
| ARC-C005 | Message / Network | 传输确认与业务确认混用 | 链路、消息、业务确认分离 | P0 |
| ARC-C006 | Network / Platform | Link、Transport、Radio Provider 重叠 | 统一通信适配接口边界 | P0 |
| ARC-C007 | Task / Security | 执行权签发及验证职责重叠 | Task Authority 签发，Security 验证 | P0 |
| ARC-C008 | Resource / Task | 任务预算与设备资源重复分配 | 预算授权与实际本地资源分离 | P0 |
| ARC-C009 | Device / Capability | Profile 与自动发现结果冲突 | Profile 是期望，Manifest 是事实 | P0 |
| ARC-C010 | Simulation / Core | 仿真器直接操纵核心状态 | 只允许经过虚拟 HAL 及公开 API | P0 |
| ARC-C011 | 全领域 | 生命周期状态重复 | 独立状态机及唯一状态权威 | P0 |
| ARC-C012 | 全领域 | ABI 中的内存所有权未定义 | 统一对象、缓冲区及句柄契约 | P0 |
| ARC-C013 | 全领域 | 同步及异步接口语义不明确 | 统一异步操作模型 | P0 |
| ARC-C014 | Security / Simulation | 测试随机数与生产随机数混用 | Random Provider 与 Entropy Provider 分离 | P0 |
| ARC-C015 | Task / Network | 节点失联被视为执行失败 | 不可达与执行结果未知分离 | P0 |
| ARC-C016 | 全领域 | 事件格式及错误码重复 | 公共事件头及统一错误码注册表 | P1 |
| ARC-C017 | 全领域 | 持久化状态与内存状态不一致 | 本地事务、日志及恢复契约 | P0 |
| ARC-C018 | Capability / Task | 组合能力与工作单元边界不明确 | 能力描述服务，任务描述执行过程 | P1 |
| ARC-C019 | Device / Cloud | Desired 与 Reported State 混用 | 期望状态与实际状态分离 | P1 |
| ARC-C020 | Security / Resource | 认证计算没有资源准入 | 安全活动纳入资源管理 | P1 |
| ARC-C021 | Simulation / Network | 全局拓扑参与节点路由 | 参考算法与设备运行时隔离 | P0 |
| ARC-C022 | 全领域 | Schema、ABI、Protocol 版本混用 | 独立版本管理及兼容性检查 | P1 |
| ARC-C023 | Simulation / Persistence | 快照与设备持久化混用 | 独立存储契约 | P1 |
| ARC-C024 | 全领域 | 模块默认支持无限缓存 | 所有运行时状态必须有界 | P0 |
| ARC-C025 | 外部仿真器 | 多模型同时修改物理状态 | 单一状态权威及统一时间协调 | P1 |
| ARC-C026 | Task / Collaboration | 临时协调者切换产生双重授权 | 根据一致性等级限制协调权迁移 | P0 |
| ARC-C027 | 全领域 | 模块之间存在潜在循环依赖 | 统一运行时装配及事件解耦 | P0 |
| ARC-C028 | Simulation / Hardware | 软件仿真结果被当作硬件实测结果 | 明确模型精度及验证范围 | P1 |

以上是本轮根据现有规范草案识别出的候选问题，不是对实际代码进行扫描后的缺陷报告。

### 4.2 当前评审结论

<box border radius="lg" padding={3} gap={2}>
  <title size="lg">总体架构评审：有条件通过</title>
  <row align="center">
    <text size="sm">P0 核心正确性与架构问题</text>
    <spacer/>
    **20 项**
  </row>
  <box background="surface-tertiary" radius="sm" height="9px" clip={true}><box background="#c16e65" width="71.43%" height="9px"/></box>
  <row align="center">
    <text size="sm">P1 集成与扩展问题</text>
    <spacer/>
    **8 项**
  </row>
  <box background="surface-tertiary" radius="sm" height="9px" clip={true}><box background="#c5a15d" width="28.57%" height="9px"/></box>
  <caption>本轮共识别28项架构一致性问题。本文提出统一解决方案，但尚未通过正式契约及实现测试关闭这些问题。</caption>
</box>

在这些 P0 问题形成机器可校验的数据契约之前，不建议启动多个 Agent 并行开发全部领域模块。

可以先开展独立的技术验证，例如离散事件队列、内存池及 C ABI 可移植性测试，但不能由各 Agent 自行定义公共接口。

---

# 第二部分：统一 Device Core 架构

## 5. Device Core 模块划分

建议将 Device Core 划分为基础内核、平台契约、领域服务及可替换算法四个部分。

| 模块 | 职责 | 裁剪要求 |
|---|---|---|
| `common` | 公共类型、错误码、ID、版本、单位 | 必选 |
| `runtime` | 实例装配、事件循环及生命周期 | 必选 |
| `memory` | 内存池、对象句柄及缓冲区 | 必选 |
| `event` | 本地事件调度及订阅 | 必选 |
| `timer` | 定时器及期限管理 | 必选 |
| `platform` | 统一平台接口定义 | 必选 |
| `storage` | 持久化服务契约 | 按能力配置 |
| `device` | 设备身份及运行状态 | 必选 |
| `capability` | 能力发现、注册、配置及执行 | 必选 |
| `resource` | 资源管理及准入 | 必选 |
| `energy` | 能耗计量及能源保护 | 按资源配置 |
| `local_world` | 本地观测及环境知识 | 可选 |
| `messaging` | 消息、端点、可靠性及订阅 | 联网设备必选 |
| `network` | 接入、邻居、网络角色及转发 | 联网设备必选 |
| `routing` | 可替换路由策略 | 根据网络模式裁剪 |
| `task` | 工作单元及执行生命周期 | 可选 |
| `collaboration` | 分布式协商及协调 | 可选 |
| `autonomy` | 本地规则及自治策略 | 可选 |
| `security` | 身份、信任及安全验证 | 受保护设备必选 |
| `diagnostics` | 日志、指标及状态快照 | 基础接口必选 |

### 5.1 不允许每个领域自行建设运行时

Device Core 只有一个基础运行时，每个设备实例只能拥有一套权威的公共基础服务。

例如：

- Capability Manager 不创建自己的全局事件线程。
- Task Manager 不创建自己的定时器系统。
- Network Manager 不直接访问操作系统时钟。
- Security Manager 不维护独立于 Resource Manager 的物理资源账本。

这些领域模块共同使用 Core Runtime 提供的服务。

## 6. 统一设备实例上下文

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center">
    **uim_device_t**
    <text size="xs">一个设备的完整核心运行上下文</text>
  </box>
  <grid columns={2} gap={2}>
    {#each [["Runtime Context","生命周期、事件循环、配置"],["Platform Context","时钟、存储、通信、硬件"],["Memory Context","内存池、对象及容量限制"],["Domain Context","能力、资源、任务及网络"],["Security Context","身份、权限、会话及信任"],["Diagnostics Context","日志、计数器及状态版本"]] as m}
      <grid-item>
        <box border radius="md" padding={3} gap={1}>
          **{m[0]}**
          <caption>{m[1]}</caption>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box background="surface-secondary" radius="md" padding={2} align="center">
    <caption>所有可变状态均属于具体实例，共享对象必须为不可变数据或受控的宿主服务。</caption>
  </box>
</box>

核心头文件应使用不透明类型：

```c
typedef struct uim_device uim_device_t;
typedef struct uim_device_config uim_device_config_t;
typedef struct uim_platform uim_platform_t;
typedef struct uim_allocator uim_allocator_t;

uim_status_t uim_device_create(
    const uim_device_config_t *config,
    const uim_platform_t *platform,
    const uim_allocator_t *allocator,
    uim_device_t **out_device
);

uim_status_t uim_device_start(
    uim_device_t *device
);

uim_status_t uim_device_poll(
    uim_device_t *device,
    uint32_t event_budget
);

uim_status_t uim_device_request_stop(
    uim_device_t *device
);

uim_status_t uim_device_destroy(
    uim_device_t *device
);
```

`uim_device_poll()` 不再由调用方传入任意时间值，而是通过已经注入的 Clock HAL 读取时间，避免定时器和各领域读取到不一致的时间基准。

这是对前面多个规范中 `poll(ctx, now_ns)` 候选接口的统一修订。

### 6.1 实例隔离约束

| 编号 | 强制约束 |
|---|---|
| CORE-ISO-001 | 不存在可变的全局当前设备指针 |
| CORE-ISO-002 | 每个设备具有独立事件队列 |
| CORE-ISO-003 | 每个设备具有独立资源账本 |
| CORE-ISO-004 | 每个设备具有独立安全状态 |
| CORE-ISO-005 | 不允许设备直接读取其他设备内部上下文 |
| CORE-ISO-006 | 跨设备通信必须通过正式通信接口 |
| CORE-ISO-007 | 设备销毁后旧句柄及回调必须安全失效 |
| CORE-ISO-008 | 共享 Schema、常量及 Profile 必须不可变 |
| CORE-ISO-009 | 单进程实例隔离不等于安全沙箱 |

## 7. 统一运行时与生命周期

### 7.1 Device Core 生命周期

```mermaid
stateDiagram-v2
    [*] --> CREATED
    CREATED --> INITIALIZING
    INITIALIZING --> READY
    INITIALIZING --> FAILED
    READY --> STARTING
    STARTING --> RUNNING
    STARTING --> FAILED
    RUNNING --> QUIESCING
    QUIESCING --> STOPPED
    RUNNING --> FAILED
    FAILED --> QUIESCING
    STOPPED --> DESTROYED
    DESTROYED --> [*]
```

设备是否休眠、是否联网、是否具备可用能力，均不是 Core Runtime 的整体生命周期状态。

例如一个设备可以同时处于：

```yaml
runtime_state: running
power_state: deep_sleep
network_state: attached
security_state: normal
task_state: waiting
```

这些状态并不一定矛盾。

### 7.2 模块启动顺序

| 阶段 | 启动内容 |
|---|---|
| INIT-0 | 公共类型、配置及内存管理 |
| INIT-1 | HAL、时钟、事件及定时器 |
| INIT-2 | 持久化及设备身份 |
| INIT-3 | 资源及能源管理 |
| INIT-4 | 安全运行时 |
| INIT-5 | 能力发现及 Local World |
| INIT-6 | 网络、消息及路由 |
| INIT-7 | 任务、协作及本地规则 |
| INIT-8 | 对外服务及设备自描述上报 |

初始化失败必须按已完成步骤的反向顺序释放资源。

在安全服务尚未就绪时，可以初始化通信模块，但不得开放受保护的业务接口。

### 7.3 关闭流程

正常关闭应停止接收新的任务，撤销或终止相应操作，处理待发送消息，完成必要的持久化，然后释放资源。

关闭等待必须具有时间上限。

如果某个远程操作的真实结果无法确认，应保留 `OUTCOME_UNKNOWN`，而不是在设备关闭时擅自将其标记为取消成功。

---

# 第三部分：公共数据契约

## 8. 统一身份与标识体系

前置规范中包含 Device ID、Principal ID、Endpoint ID、Capability ID、Provider ID、Task ID 等多种身份对象，需要建立统一命名规则。

| 标识 | 语义 | 生命周期 |
|---|---|---|
| `DeviceId` | 稳定逻辑设备身份 | 长期 |
| `PrincipalId` | 安全主体身份 | 由身份域管理 |
| `BootId` | 一次设备启动实例 | 每次重启更新 |
| `EndpointId` | 逻辑通信端点 | 对应端点生命周期 |
| `CapabilityTypeId` | 能力类型名称 | 随标准定义管理 |
| `CapabilityInstanceId` | 某设备的具体能力实例 | 由设备维护 |
| `ProviderId` | 实现提供者名称 | 随软件版本管理 |
| `ResourceId` | 本地资源实例 | 由资源所属设备维护 |
| `OperationId` | 一次逻辑业务操作 | 跨重试保持 |
| `RequestId` | 一次异步请求 | 单次请求 |
| `MessageId` | 一条逻辑消息 | 消息重传期间保持 |
| `AttemptId` | 一次执行尝试 | 每次重新执行更新 |
| `EventId` | 一次具体事件 | 事件生命周期 |
| `RunId` | 一次仿真实验运行 | 仅仿真管理范围 |

### 8.1 公共 ID 表达

建议采用以下候选基础类型：

```c
typedef struct {
    uint8_t bytes[16];
} uim_id128_t;

typedef uint64_t uim_local_id_t;
typedef uint64_t uim_revision_t;

typedef struct {
    uint32_t slot;
    uint32_t generation;
} uim_handle_t;
```

用途必须明确：

- 128 位 ID 用于需要跨设备、跨进程持久化的对象。
- Local ID 用于设备本地作用域内的对象。
- Handle 用于运行时对象引用，不作为线上协议身份。
- Generation 用于防止已经释放的句柄错误引用新对象。

能力类型名称如 `sensor.temperature` 应继续保留其稳定语义。资源受限设备可以通过经过版本协商的注册表索引减少字符串开销。

不能把短整数 ID、内存句柄或 IP 地址直接作为长期设备身份。

## 9. 统一时间语义

这是本次必须优先冻结的公共契约之一。

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **统一 Time Contract**
  </box>
  <grid columns={2} gap={2}>
    {#each [["Monotonic Time","定时器、超时、运行周期"],["UTC Estimate","跨设备观测、日历时间"],["Security Time","凭据及授权时效验证"],["Simulation Time","世界事件及虚拟时间推进"]] as t}
      <grid-item>
        <box border radius="md" padding={2} gap={1}>
          **{t[0]}**
          <caption>{t[1]}</caption>
        </box>
      </grid-item>
    {/each}
  </grid>
  <caption>不同时间域之间必须进行显式转换，禁止直接比较没有共同时间基准的时间戳。</caption>
</box>

### 9.1 基础时间类型

```c
typedef uint64_t uim_duration_ns_t;
typedef uint64_t uim_monotonic_ns_t;

typedef struct {
    uim_id128_t clock_domain_id;
    uint64_t ticks_ns;
} uim_timepoint_t;

typedef struct {
    int64_t utc_seconds;
    uint32_t nanoseconds;

    uint64_t uncertainty_ns;
    uint32_t quality_flags;
} uim_utc_estimate_t;
```

以上是公共类型草案，UTC 纪元、闰秒处理及序列化细节必须在 UIM-CONTRACT-001 中明确。

### 9.2 时间规则

| 使用场景 | 时间依据 |
|---|---|
| 本地定时器 | 本地单调时钟 |
| 消息发送超时 | 本地单调时钟 |
| 本地资源租约 | 本地单调时钟及 Boot ID |
| 跨设备数据融合 | 共同时间基准及误差范围 |
| 凭据有效期 | 满足安全策略的可信时间 |
| 仿真事件调度 | Simulation Clock |
| 仿真性能统计 | Host Monotonic Clock |

资源租约和执行权重启后是否继续有效，必须由其具体持久化及时间安全策略决定。

不能将重启后的单调时钟直接与上一次启动的计数进行比较。

### 9.3 跨设备数据融合

假设两台设备分别报告观测时间及误差：

- 设备 A：1000 ms，误差范围 ±20 ms。
- 设备 B：1100 ms，误差范围 ±50 ms。

两次观测的最大可能时间差为170 ms，而不仅仅是两个标称时间之间的100 ms。

因此要求观测时间差不超过150 ms的任务，不能确认这两条数据满足约束。

这样可以避免在设备时钟精度不足时错误地融合环境数据。

## 10. 公共数据类型与单位

### 10.1 标准类型

| 类型 | 内部表示建议 |
|---|---|
| Boolean | 明确的逻辑类型 |
| Integer | 固定宽度整数 |
| Floating Point | 按 Schema 声明精度 |
| String | UTF-8 |
| Bytes | 长度明确的字节缓冲区 |
| Enum | 注册值及版本 |
| Quantity | 数值及标准单位 |
| Vector3 | 三维向量及坐标系 |
| Quaternion | 明确分量顺序 |
| GeoPosition | 地理坐标及高程参考基准 |
| Observation | 测量值、时间、质量及来源 |
| Error | 统一错误码及诊断信息 |

### 10.2 统一物理单位

| 物理量 | 内部标准单位 |
|---|---|
| 时间 | ns |
| 距离 | m |
| 速度 | m/s |
| 加速度 | m/s² |
| 角度 | rad，地理经纬度例外明确使用度 |
| 温度 | K |
| 能量 | J |
| 功率 | W |
| 电流 | A |
| 电压 | V |
| 气压 | Pa |
| 相对湿度 | 0～1 无量纲比例 |
| 数据长度 | byte |
| 数据速率 | bit/s |

温度能力可以通过 Schema 对外提供摄氏度，用户界面可以使用 mAh、µA、%RH 等更符合行业习惯的单位。

但模型计算和跨领域数据交换必须明确单位及转换关系，不能只传递一个没有单位的 `float`。

该规则需要同步修订前置规范中直接使用摄氏度、毫焦及百分比的示例，避免将展示单位误认为内部计算单位。

### 10.3 数值表示策略

逻辑物理单位与底层存储格式分离。

MCU 可以使用固定点数或整数定标表示能量、温度及位置，仿真平台可以使用浮点数。

只要量纲、范围、精度、溢出行为及序列化契约一致，就不要求 MCU 和仿真平台使用相同的内部数值实现。

---

# 第四部分：状态权威与跨领域一致性

## 11. 统一状态所有权

整个 UIM 系统采用 **Single Writer per State Object（每个状态对象具有唯一逻辑写入权威）** 原则。

这并不要求系统存在一个全局中心，而是要求任何一个可变状态对象都有明确的所有者。

| 状态对象 | 权威模块 | 其他模块的访问方式 |
|---|---|---|
| Device Lifecycle | Device Runtime | API / Event |
| Capability Definition | Capability Registry | 只读查询 |
| Capability Instance | Capability Manager | API / Event |
| Capability Observation | 对应 Provider | 观测接口 |
| Resource Capacity | Resource Manager | 查询接口 |
| Resource Lease | 资源所属设备 | 申请、释放及查询 |
| Energy Consumption | Energy Accounting Service | 账本查询 |
| Environment Truth | World Model | 仅模型及测试授权接口 |
| Device Local Knowledge | Local World | 观测查询 |
| Message Delivery | Message Runtime | 投递事件 |
| Network Attachment | Network Manager | 状态查询 |
| Neighbor State | Neighbor Manager | 只读视图 |
| Route State | Routing Provider / Route Manager | 路由服务接口 |
| Task Plan | 合法任务协调者 | 版本化提交 |
| Execution Grant | Execution Authority | 授权验证 |
| Execution Attempt | 实际执行设备 | 结果及状态事件 |
| Credential | Identity / Trust Manager | 安全验证接口 |
| Security Session | Security Runtime | 安全上下文句柄 |
| Simulation Time | Simulation Kernel | 仿真 Provider |
| Desired Configuration | 合法配置管理主体 | 版本化配置请求 |
| Reported Configuration | 实际设备 | 状态同步 |

例如，Task Runtime 可以申请资源租约，但不能直接修改 Resource Manager 中的资源占用状态。

同样，Simulator 可以制造虚拟电池耗尽事件，但不能直接将 Task Runtime 的任务状态设置为 FAILED。

## 12. 设备自描述与配置统一模型

用户此前明确提出，设备不应该完全依赖管理台配置能力，而应该自动发现能力并上报平台。

这一原则在总体架构中必须作为设备核心功能保留。

### 12.1 Profile、Manifest 与 Desired State

<box border radius="xl" padding={3} gap={2}>
  <grid columns={2} gap={2}>
    <grid-item>
      <box border radius="md" padding={3} align="center" gap={1}>
        <icon name="file-text" size="xl"/>
        **Device Profile**
        <caption>设备预期用途及初始配置</caption>
      </box>
    </grid-item>
    <grid-item>
      <box border radius="md" padding={3} align="center" gap={1}>
        <icon name="scan" size="xl"/>
        **Discovery Provider**
        <caption>实际硬件、软件及资源发现</caption>
      </box>
    </grid-item>
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **Local Capability & Resource Registry**
    <text size="xs">设备自身权威状态</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **Device Manifest**
    <text size="xs">实际能力、资源及运行状态</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <box border radius="md" padding={3} align="center">
    **Management Platform**
    <caption>Reported State / Desired State / Reconciliation</caption>
  </box>
</box>

### 12.2 能力状态维度统一

| 状态维度 | 含义 |
|---|---|
| Supported | 存在兼容的能力实现 |
| Present | 已发现对应硬件或软件组件 |
| Available | 当前能够提供对应服务 |
| Desired | 管理策略期望启用 |
| Active | 当前实际启用并运行 |
| Data Quality | 产生的观测是否满足质量要求 |

例如 GNSS 模块存在、初始化成功并正在运行，但没有获得有效定位结果：

```yaml
capability_id: location.gnss

supported: true
present: true
available: true
desired: enabled
active: true

observation_quality:
  valid: false
  reason: no_position_fix
```

不能因为没有 GPS 定位结果，就自动认定设备不存在 GPS 能力。

如果 GNSS 硬件发生故障，导致定位服务无法正常工作，则可以标记 `available: false`。

### 12.3 配置事务

配置更新需要支持版本检查、合法性检查、本地资源预留以及必要的回滚。

```mermaid
flowchart TD
    A[收到 Desired Configuration] --> B[身份及权限检查]
    B --> C[Schema及版本检查]
    C --> D[能力依赖与资源检查]
    D --> E[准备配置变更]
    E --> F{能够提交}
    F -->|否| G[释放预留及报告失败]
    F -->|是| H[应用配置]
    H --> I[更新 Reported State]
    I --> J[生成配置变更事件]
```

配置事务并不意味着所有物理操作都可以回滚。

对于无法逆转的配置或外部操作，必须明确声明副作用并采用独立执行协议。

云端可以请求设备启用某项能力，但不能通过修改数据库中的能力清单，让设备凭空获得一个不存在的物理传感器。

---

## 13. 统一资源与能源记账

### 13.1 资源状态分类

不同类型资源不能强行使用同一计算公式。

| 资源类别 | 示例 | 管理方式 |
|---|---|---|
| Capacity Resource | RAM、队列、存储空间 | 容量与占用管理 |
| Exclusive Resource | 独占硬件、设备控制权 | 互斥租约 |
| Rate Resource | CPU 时间、通信速率 | 时间窗口及额度 |
| Consumable Resource | 电池能量 | 消耗及补充账本 |
| Shared Resource | 多任务共享传感器 | 并发及共享规则 |

对于容量型资源，基本准入不变量为：

\[
R_{used}+R_{reserved}\leq R_{capacity}
\]

其中已激活的预留额度应按照明确规则转换为占用量，不能同时作为占用与预留重复统计。

对于能量资源：

\[
E_{remaining}
=E_{initial}+E_{charged}-E_{consumed}
\]

能源保护阈值则决定其中有多少能量允许继续分配给普通业务任务。

### 13.2 统一能源账本

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **Energy Provider**
    <text size="xs">实际物理活动产生1mJ能源消耗</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **Energy Transaction #001**
    <title size="xl" color="#ffffff">−1 mJ</title>
    <text size="xs">唯一一次物理扣账</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/><caption>关联归因，不重复扣账</caption></box>
  <grid columns={3} gap={2}>
    {#each [["Network","通信归因"],["Capability","能力归因"],["Task","任务归因"]] as d}
      <grid-item><box border radius="md" padding={2} align="center">**{d[0]}**<caption>{d[1]}</caption></box></grid-item>
    {/each}
  </grid>
</box>

### 13.3 Energy Transaction 契约

```yaml
energy_transaction:
  transaction_id: energy-tx-001
  device_id: node-001

  component_id: radio.01
  operation_id: operation-001

  amount_j: 0.001

  accounting:
    source: simulated
    model_ref: energy.radio.v1

  attribution:
    network_message_id: message-001
    capability_instance_id: network.messaging.01
    task_instance_id: task-001
```

能耗归因可以同时属于多个分析维度，但跨维度汇总时必须避免重复相加。

对于同一物理组件由多个任务共享的情况，应明确费用分摊算法及未分配开销。

### 13.4 预算与实际消耗分离

| 对象 | 含义 |
|---|---|
| Resource Lease | 设备实际资源的预留与使用权 |
| Task Budget | 任务允许消耗的资源上限 |
| Estimated Cost | 调度前的成本估计 |
| Actual Consumption | 实际计量结果 |
| Accounting Attribution | 消耗产生的业务归属 |

任务拥有500J预算，不意味着设备实际拥有500J可分配电量。

任务失败和协议重试产生的真实能源消耗也不能因为没有获得成功结果而被删除。

### 13.5 交互式资源记账实验

{@body const [capacityA,setCapacityA]=DIL.useState(100)}
{@body const [usedA,setUsedA]=DIL.useState(30)}
{@body const [reservedA,setReservedA]=DIL.useState(20)}
{@body const [requestA,setRequestA]=DIL.useState(25)}
{@body const availableA=Math.max(0,capacityA-usedA-reservedA)}
{@body const admittedA=requestA<=availableA&&usedA+reservedA<=capacityA}
<card gap={3}>
  **UIM Resource Admission Model**
  <grid columns={2} gap={2}>
    <grid-item><caption>当前可分配容量</caption><title size="2xl">{availableA}</title></grid-item>
    <grid-item><caption>新请求准入结果</caption><title size="xl" color={admittedA?"success":"danger"}>{admittedA?"允许":"拒绝"}</title></grid-item>
  </grid>
  <box direction="row" height="28px" gap={0} radius="sm" clip={true} background="surface-tertiary">
    <box background="#6688b2" width={`${Math.min(100,usedA/capacityA*100)}%`}/>
    <box background="#c5a15d" width={`${Math.max(0,Math.min(100-usedA/capacityA*100,reservedA/capacityA*100))}%`}/>
    <box background="#329b81" width={`${admittedA?requestA/capacityA*100:0}%`}/>
  </box>
  <row wrap="wrap" gap={3}>
    {#each [["#6688b2","已占用"],["#c5a15d","已预留"],["#329b81","新申请"]] as x}
      <row align="center" gap={1}><box background={x[0]} size="9px" radius="sm"/><caption>{x[1]}</caption></row>
    {/each}
  </row>
  {#each [{n:"总资源容量",v:capacityA,s:setCapacityA,min:20,max:200},{n:"当前占用",v:usedA,s:setUsedA,min:0,max:200},{n:"已有预留",v:reservedA,s:setReservedA,min:0,max:200},{n:"新增申请",v:requestA,s:setRequestA,min:1,max:100}] as x}
    <row align="center"><label>{x.n}</label><spacer/>**{x.v}**</row>
    <slider min={x.min} max={x.max} step={1} value={x.v} onChange={x.s}/>
  {/each}
  {#if usedA+reservedA>capacityA}
    <text color="danger" size="sm">当前容量低于已有资源承诺，需要进入资源协调或保护流程。</text>
  {/if}
  <caption>容量型资源的简化准入原型。尚未实现租约事务、并发预留及能源计量。</caption>
</card>

---

# 第五部分：统一通信与安全架构

## 14. Message、Network 与 Platform 的职责边界

前置规范中出现了 Transport Provider、Link Provider、Radio Provider 和 Native Network Provider 等多个概念。

本次将其职责统一为以下结构。

<box border radius="xl" padding={3} gap={2}>
  <box background="#6556a0" theme="dark" radius="md" padding={3} align="center">
    **Capability / Task / Application**
    <text size="xs">业务操作与数据语义</text>
  </box>
  <box align="center"><icon name="arrow-up-down" size="sm" color="secondary"/></box>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **Message Runtime**
    <text size="xs">端点 · 消息 ID · 请求响应 · 可靠性 · 去重</text>
  </box>
  <box align="center"><icon name="arrow-up-down" size="sm" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **Network Runtime**
    <text size="xs">逻辑可达性 · 接入 · 下一跳 · 转发 · 路由</text>
  </box>
  <grid columns={2} gap={2}>
    <grid-item>
      <box border radius="md" padding={2} gap={2} align="center">
        **UIM Managed**
        <box background="surface-secondary" radius="sm" padding={2} width="100%" align="center">Routing Provider</box>
        <icon name="arrow-down" color="secondary"/>
        <box background="surface-secondary" radius="sm" padding={2} width="100%" align="center">Link Provider</box>
      </box>
    </grid-item>
    <grid-item>
      <box border radius="md" padding={2} gap={2} align="center">
        **Native Network**
        <box background="surface-secondary" radius="sm" padding={3} width="100%" align="center">Native Network Provider</box>
        <caption>复用底层协议栈的路径及传输能力</caption>
      </box>
    </grid-item>
  </grid>
  <box align="center"><icon name="arrow-up-down" size="sm" color="secondary"/></box>
  <box background="surface-secondary" radius="md" padding={3} align="center">
    **Platform HAL**
    <caption>Radio / Socket / Bus / Virtual Interface</caption>
  </box>
</box>

### 14.1 接口职责

| 模块 | 负责 | 不负责 |
|---|---|---|
| Message | 端到端消息语义、业务请求关联 | 无线邻居发现 |
| Network | 网络接入、逻辑路径及转发 | 业务结果确认 |
| Routing Provider | 路径选择及路由状态 | 直接操作驱动 |
| Link Provider | 一跳链路收发及质量观测 | 全网任务调度 |
| Native Network Provider | 适配成熟网络协议栈 | 重复实现已有路由 |
| Platform HAL | 实际或虚拟通信接口 | 解释业务消息 |
| Security | 认证、授权、数据保护 | 任务分配决策 |

第一版不再增加独立、功能重叠的通用 Transport Manager。

如果需要适配 TCP、UDP、CoAP 等现有传输方式，则由明确的消息传输适配配置或 Native Network Provider 承担相应职责，并声明底层已经提供的服务保证。

### 14.2 四种确认语义

| 确认类型 | 实际含义 |
|---|---|
| LINK_ACK | 一跳通信已经获得相应确认 |
| MESSAGE_RECEIPT | 目标消息端点已经收到消息 |
| OPERATION_RESULT | 具体业务操作产生了结果 |
| TASK_VERIFIED | 任务结果已经满足验收条件 |

它们不可相互替代。

例如一个设备收到温度采样命令，并返回消息接收确认，不代表采样已经完成，更不代表最终环境监测任务已经达成目标。

### 14.3 消息与操作幂等

对于一次业务操作：

```text
Operation ID: OP-001

第一次请求:
    Request ID: REQ-001
    Message ID: MSG-001

消息重传:
    Request ID: REQ-001
    Message ID: MSG-001

重新建立业务请求:
    Request ID: REQ-002
    Message ID: MSG-002
    Operation ID: OP-001
```

接收端需要根据具体业务幂等策略判断 OP-001 是否已经执行。

系统不承诺通用的端到端 exactly-once 执行。

对于不可逆的物理操作，如果设备在操作生效后、持久化结果前突然断电，那么执行结果可能无法确认。这种情况必须通过设备反馈、业务核查或人工处理解决。

---

## 15. 统一安全授权链

继承 UIM-SPEC-008，并进一步明确安全模块不能代替业务模块拥有状态写入权。

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">Capability Invocation / Task Execution</box>
  <box align="center"><icon name="arrow-down" size="sm" color="secondary"/></box>
  {#each [["身份认证","确认调用主体及安全上下文"],["访问授权","Access Grant：允许访问什么"],["任务执行权","Execution Grant：允许执行哪个工作单元"],["资源准入","Resource Lease：允许消耗多少资源"],["本地安全保护","设备自身的运行及物理保护条件"]] as g,i}
    <box border radius="md" padding={2}>
      <row align="center" gap={2}>
        <icon name="shield-check" color="secondary" size="lg"/>
        <box flex="1" gap={1}>**{g[0]}**<caption>{g[1]}</caption></box>
      </row>
    </box>
    <box align="center"><icon name="arrow-down" size="sm" color="secondary"/></box>
  {/each}
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">Capability Provider — 执行操作</box>
  <caption>任务执行权和资源租约根据具体操作类型及风险要求检查；普通只读查询不一定需要任务执行权。</caption>
</box>

### 15.1 授权对象关系

| 授权对象 | 签发权威 | 验证权威 |
|---|---|---|
| Access Grant | 能力所有者或委托授权机构 | Security Runtime |
| Resource Lease | 本地 Resource Manager | Resource Manager |
| Execution Grant | 合法 Execution Authority | Task Runtime + Security |
| Fencing Token | 排他资源协调权威 | 实际资源控制端 |
| Policy Decision | Authorization Engine | 实际业务执行入口 |

授权通过并不代表操作必须执行。

例如电池进入紧急保护状态时，即使远程设备持有合法执行权，本地设备仍然可以拒绝新的采样或转发任务。

### 15.2 防止权限检查被绕过

关键能力的执行入口必须集中管理。

禁止出现：

```text
Application → Driver
Task Runtime → Actuator Driver
AI Planner → Physical Device
Remote Message → Provider Direct Call
```

正确依赖关系：

```text
Application / Task / Message Handler
                    ↓
             Capability API
                    ↓
       Authorization & Admission
                    ↓
            Capability Provider
                    ↓
               Platform HAL
```

对于持续运行的资源消耗型任务，应在必要的执行边界重新检查授权、租约及安全条件，而不是仅在任务启动时检查一次。

---

# 第六部分：Platform HAL 与 Provider 体系

## 16. 统一平台适配架构

UIM 需要严格区分 HAL 和 Provider。

**HAL 提供平台基础能力，Provider 提供领域功能实现。**

例如：

| 分类 | 示例 |
|---|---|
| HAL | I2C、SPI、Clock、Timer、Storage、Radio |
| Capability Provider | 温度传感器能力实现 |
| Routing Provider | 按需路由算法 |
| Task Planner Provider | 模板任务规划器 |
| Security Provider | 安全认证及密码能力适配 |
| Simulation Model Provider | 虚拟传播、环境及运动模型 |

Capability Provider 可以通过 HAL 访问真实 I2C 设备，也可以通过虚拟传感器服务获得仿真观测。

核心 Capability Manager 不需要知道底层采用了哪一种实现。

## 17. Platform HAL 契约

### 17.1 平台服务目录

| HAL 服务 | 主要功能 |
|---|---|
| Clock HAL | 单调时钟、日历时间及时间质量 |
| Timer HAL | 定时器唤醒及取消 |
| Storage HAL | 本地持久化 |
| Radio HAL | 无线通信 |
| Bus HAL | I2C、SPI、UART 等设备访问 |
| Sensor HAL | 基础传感器访问 |
| Power HAL | 电池状态、休眠及唤醒 |
| Crypto HAL | 安全密钥及密码设施 |
| Entropy HAL | 密码学安全随机数 |
| Diagnostics HAL | 平台日志及诊断信息 |
| Platform Discovery HAL | 平台资源及硬件发现 |

第一版需要的平台服务根据 MVP 场景裁剪，不要求同时实现所有 MCU 总线。

### 17.2 HAL 公共接口头

```c
typedef struct {
    uint32_t abi_major;
    uint32_t abi_minor;

    uint32_t struct_size;
    uint64_t feature_flags;
} uim_abi_header_t;

typedef struct {
    uim_abi_header_t abi;

    void *context;

    const uim_clock_ops_t   *clock;
    const uim_timer_ops_t   *timer;
    const uim_storage_ops_t *storage;
    const uim_radio_ops_t   *radio;
    const uim_sensor_ops_t  *sensor;
    const uim_power_ops_t   *power;
    const uim_crypto_ops_t  *crypto;
    const uim_entropy_ops_t *entropy;

} uim_platform_t;
```

所有 HAL 服务接口均具有独立能力声明。

设备不具备某项硬件或平台能力时，应返回 `UIM_ERR_NOT_SUPPORTED`，不能伪造默认值。

### 17.3 虚拟与真实平台对照

| HAL 服务 | 仿真实现 | Linux 实现 | MCU 实现 |
|---|---|---|---|
| Clock | 虚拟设备时钟 | 单调系统时钟 | 硬件计时器 |
| Timer | 离散事件 | 事件循环或系统定时器 | RTC / RTOS Timer |
| Sensor | 虚拟环境观测 | IIO / 驱动接口 | 传感器驱动 |
| Radio | 虚拟信道 | Socket / 无线驱动 | 无线芯片驱动 |
| Storage | 独立虚拟存储 | 文件或事务型存储 | Flash / NVS |
| Power | 虚拟功耗模型 | 平台电源服务 | PMIC / 低功耗控制 |
| Crypto | 隔离测试密码库 | 成熟密码库或硬件设施 | 密码库 / Secure Element |

这一架构也允许未来将核心软件部署到 Android/Linux 类嵌入式平台，而不需要让领域模块直接依赖特定的设备驱动接口。

---

## 18. Provider 统一注册与发现机制

所有领域 Provider 应使用统一的基础描述结构，但具体操作接口必须按类型分离。

### 18.1 Provider Descriptor

```yaml
provider:
  id: provider.sim.bme280
  version: 1.0.0

  category: capability

  abi:
    major: 1
    minor: 0

  requirements:
    platform_services:
      - sensor
      - clock
      - timer

  provides:
    - sensor.temperature
    - sensor.humidity
    - sensor.pressure

  limits:
    max_instances_per_device: 4

  deployment:
    allowed_domains:
      - simulation
      - test
```

### 18.2 Provider 生命周期

```mermaid
stateDiagram-v2
    [*] --> REGISTERED
    REGISTERED --> PROBING
    PROBING --> NOT_PRESENT
    PROBING --> AVAILABLE
    AVAILABLE --> INITIALIZING
    INITIALIZING --> READY
    INITIALIZING --> ERROR
    READY --> ACTIVE
    ACTIVE --> QUIESCING
    QUIESCING --> READY
    READY --> DEINITIALIZING
    DEINITIALIZING --> RELEASED
    NOT_PRESENT --> PROBING
    ERROR --> DEINITIALIZING
```

Provider 类型注册与 Provider 实例初始化是两个独立过程。

同一个温度传感器 Provider 可以在100台虚拟设备上创建100个独立实例，而不是共享一份可变传感器状态。

### 18.3 Provider 加载策略

| 模式 | 使用场景 |
|---|---|
| Static Registration | MCU、RTOS、MVP |
| Build-time Selection | 不同设备固件配置 |
| Runtime Registration | Linux 或可扩展平台 |
| Dynamic Module | 后续受控插件系统 |
| External Process | 不可信或大型外部模型 |

**第一版只需要静态注册及运行时选择已编译的 Provider。**

不建议立即开发动态代码下载、动态链接插件及任意脚本执行框架。

自动发现设备能力不等于自动下载和执行来源未知的软件。

---

# 第七部分：事件、异步调用与并发模型

## 19. 统一事件机制

UIM 中有三种不同作用域的事件。

| 事件类型 | 作用域 | 用途 |
|---|---|---|
| Local Domain Event | 单设备内部 | 模块之间解耦 |
| Network Message | 跨设备 | 分布式通信 |
| Simulation Event | 仿真引擎内部 | 虚拟物理及硬件调度 |

这三种事件可以共享因果 ID，但不能使用同一个全局 Event Bus。

尤其是一个虚拟设备发布的本地事件，不应该直接进入其他虚拟设备的事件队列，否则会绕过实际网络传输及能耗模型。

### 19.1 公共领域事件头

```c
typedef struct {
    uim_id128_t event_id;
    uim_id128_t source_device_id;
    uim_id128_t boot_id;

    uint32_t event_type;
    uint32_t schema_version;

    uint64_t sequence;
    uim_timepoint_t timestamp;

    uim_id128_t correlation_id;
    uim_id128_t causation_id;

    uint32_t payload_length;
    uint32_t flags;

} uim_event_header_t;
```

### 19.2 事件分类

| 事件类别 | 示例 |
|---|---|
| State Changed | 设备或能力状态变化 |
| Operation Completed | 异步操作完成 |
| Observation Available | 产生传感器数据 |
| Resource Changed | 电量及资源变化 |
| Network Changed | 邻居及路径变化 |
| Task Changed | 工作单元状态变化 |
| Security Changed | 授权及信任状态变化 |
| Diagnostic | 异常及性能诊断 |

### 19.3 事件投递规则

本地 Event Bus 采用有界队列，不承诺所有事件具有相同的可靠性。

| 事件重要性 | 队列满时的行为 |
|---|---|
| 关键操作完成 | 必须通过保留容量或持久状态恢复保证可查询 |
| 安全及资源保护 | 使用受保护的处理路径 |
| 普通状态变化 | 可合并，并支持重新读取权威状态 |
| 高频遥测 | 根据策略采样、合并或丢弃 |
| 调试日志 | 允许有界丢弃并统计 |

不能因为日志队列满而阻塞设备全部运行，也不能因为普通数据队列满而丢失唯一的任务完成记录。

## 20. 统一异步操作模型

### 20.1 调用模式

所有可能耗时、访问硬件或者涉及远端设备的操作，应采用明确的异步请求语义。

<box border radius="lg" padding={3} gap={2}>
  <svg viewBox="0 0 340 260" width="100%">
    {#each [[55,"调用者"],[170,"Core Runtime"],[285,"Provider"]] as p}
      <rect x={p[0]-45} y="5" width="90" height="28" rx="5" fill="#6688b2" fillOpacity=".18" stroke="#6688b2"/>
      <text x={p[0]} y="23" fontSize="10" textAnchor="middle" fill="currentColor">{p[1]}</text>
      <line x1={p[0]} y1="33" x2={p[0]} y2="250" stroke="currentColor" strokeOpacity=".25" strokeDasharray="4 4"/>
    {/each}
    <defs><marker id="asyncarch" markerWidth="7" markerHeight="7" refX="6" refY="3" orient="auto"><path d="M0 0L6 3L0 6" fill="none" stroke="#729b9b"/></marker></defs>
    {#each [[55,170,60,"submit"],[170,55,92,"ACCEPTED + Handle"],[170,285,124,"start"],[285,170,160,"completion"],[170,55,195,"Operation Event"],[55,170,228,"get_result"]] as l}
      <line x1={l[0]} y1={l[2]} x2={l[1]} y2={l[2]} stroke="#729b9b" strokeWidth="1.6" markerEnd="url(#asyncarch)"/>
      <text x={(l[0]+l[1])/2} y={l[2]-7} fontSize="9" textAnchor="middle" fill="currentColor">{l[3]}</text>
    {/each}
  </svg>
  <caption>调用成功只代表请求被受理。最终结果通过运行时事件及结果查询取得。</caption>
</box>

### 20.2 标准操作状态

| 状态 | 含义 |
|---|---|
| CREATED | 请求已经创建 |
| ACCEPTED | 请求已经受理 |
| RUNNING | 正在执行 |
| CANCEL_REQUESTED | 已申请取消 |
| COMPLETED | 已获得成功结果 |
| FAILED | 已获得明确失败结果 |
| CANCELLED | 已确认取消 |
| TIMED_OUT | 本地等待期限已到 |
| OUTCOME_UNKNOWN | 实际副作用或远端结果无法确认 |

对于存在外部副作用的操作，TIMED_OUT 不得直接等同于 FAILED。

### 20.3 异步接口草案

```c
typedef struct {
    uim_id128_t operation_id;
    uim_duration_ns_t timeout_ns;

    uint32_t operation_type;
    uint32_t flags;
} uim_operation_request_t;

typedef struct uim_operation_result uim_operation_result_t;

uim_status_t uim_operation_submit(
    uim_device_t *device,
    const uim_operation_request_t *request,
    uim_handle_t *out_handle
);

uim_status_t uim_operation_get_result(
    uim_device_t *device,
    uim_handle_t handle,
    uim_operation_result_t *out
);

uim_status_t uim_operation_cancel(
    uim_device_t *device,
    uim_handle_t handle
);

uim_status_t uim_operation_release(
    uim_device_t *device,
    uim_handle_t handle
);
```

正式实现时，各领域仍应提供具有类型约束的调用接口。通用 Operation Runtime 只负责请求跟踪、超时、取消和完成状态，不取代能力、消息及任务模块的具体业务语义。

---

## 21. 并发模型

### 21.1 第一版采用设备级单写入事件循环

每个 Device Core 实例采用一个逻辑事件执行器。

同一设备中的状态变更在该执行器内串行提交。

<box border radius="lg" padding={3} gap={2}>
  <grid columns={3} gap={1}>
    {#each ["硬件中断","网络接收","外部控制"] as s}
      <grid-item><box border radius="md" padding={2} align="center"><text size="sm">{s}</text></box></grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="surface-secondary" radius="md" padding={3} align="center">
    **Bounded Ingress Queue**
    <caption>线程安全的外部事件入口</caption>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **Device Event Loop**
    <text size="xs">单一状态提交权威 · Run-to-completion</text>
  </box>
  <grid columns={3} gap={2}>
    {#each ["Capability","Resource","Network","Message","Task","Security"] as s}
      <grid-item><box border radius="md" padding={2} align="center"><text size="xs">{s}</text></box></grid-item>
    {/each}
  </grid>
  <caption>外部线程及中断只投递事件，领域状态由设备运行时统一提交。</caption>
</box>

### 21.2 运行规则

- 同一个 Device Core 不允许同时执行两个 `poll()`。
- Provider 完成回调只能通过规定入口进入运行时。
- 外部工作线程不能直接修改领域状态。
- 事件处理过程中不得阻塞等待未来事件。
- 业务模块不得通过嵌套事件循环等待自己的异步结果。
- 耗时计算通过 Worker Provider 或分步计算完成。
- 所有长时间操作必须能够限制资源消耗或请求取消。

### 21.3 不同平台的调度方式

| 平台 | 调度方式 |
|---|---|
| 裸机 MCU | 主循环驱动事件处理 |
| RTOS | 单设备运行时任务 |
| Linux | 事件循环及可选工作线程 |
| 单线程仿真 | 仿真内核调用各设备运行时 |
| 多线程仿真 | 不同设备实例并行，单实例状态串行 |

**设备内部单写入，并不限制不同设备并行运行。**

这种方式可以显著降低资源账本竞争、跨领域锁死和仿真不确定性的风险。

---

# 第八部分：内存与持久化架构

## 22. 统一内存管理

考虑 UIM 最终可能部署在低功耗 MCU 上，不能默认所有设备均拥有 Linux 级别的内存资源。

### 22.1 内存管理策略

| 模式 | 适用平台 |
|---|---|
| Static Allocation | 极小型 MCU |
| Fixed-size Memory Pool | MCU、RTOS |
| Arena Allocation | 生命周期明确的对象集合 |
| Bounded Heap | 普通嵌入式设备 |
| Host Allocator | PC、Linux、仿真平台 |

Core 模块只能使用注入的 Allocator 服务或者调用方提供的缓冲区。

不允许各领域随意调用宿主系统的 `malloc()` 并且没有任何资源上限。

### 22.2 内存所有权契约

| 对象类型 | 所有权 |
|---|---|
| `const Input` | 调用者拥有，被调用者临时借用 |
| `Owned Buffer` | 明确转移给接收方 |
| `Borrowed View` | 在限定调用或生命周期内有效 |
| `Object Handle` | Runtime 管理实际对象 |
| `Provider Context` | 创建该实例的 Provider 管理 |
| `Immutable Definition` | Registry 或宿主共享管理 |

异步接口不得在调用返回后继续引用调用者栈上的临时数据，除非接口明确要求其生命周期覆盖整个操作。

跨设备数据必须通过序列化契约传递，不能通过共享指针传递。

### 22.3 Allocator 接口

```c
typedef struct {
    void *context;

    void *(*allocate)(
        void *context,
        size_t size,
        size_t alignment,
        uint32_t allocation_tag
    );

    void (*release)(
        void *context,
        void *ptr
    );

} uim_allocator_t;
```

内存分配必须能够关联设备实例及领域模块，便于统计 Capability、Message、Network、Task 等模块的实际内存开销。

### 22.4 硬件内存配置等级

以下为建议用于工程容量验证的候选配置，不是已经确认的最低硬件要求。

| 配置项 | Tiny | Standard | Router | Edge |
|---|---:|---:|---:|---:|
| Core 运行时 RAM 预算 | 32 KiB | 128 KiB | 512 KiB | 8 MiB |
| 活跃能力实例 | 8 | 32 | 64 | 256 |
| 本地事件队列 | 16 | 64 | 128 | 1024 |
| 活跃异步操作 | 4 | 16 | 64 | 256 |
| 邻居记录 | 8 | 32 | 64 | 256 |
| 路由缓存 | 8 | 64 | 256 | 1024 |
| 活跃工作单元 | 2 | 8 | 16 | 256 |
| 任务协调功能 | 不要求 | 可选 | 可选 | 支持 |
| 复杂规划功能 | 不支持 | 不要求 | 不要求 | 可选 |

这些参数需要在实际代码、密码库、无线协议及目标硬件确定后重新校准。

---

## 23. 持久化与事务机制

### 23.1 四类存储必须分离

| 存储类别 | 内容 |
|---|---|
| Configuration Store | 设备配置、Profile、策略版本 |
| Runtime State Store | 必须跨重启保存的业务状态 |
| Secure Store | 密钥、凭据及安全状态 |
| Simulation Snapshot Store | 仿真世界及运行时完整快照 |

仿真快照不能替代普通设备持久化。

真实设备重启时不存在完整的世界快照，只能根据自身保存的状态重新启动、重新发现和恢复通信。

### 23.2 统一存储能力分级

| 等级 | 存储能力 |
|---|---|
| STO0 | 无持久化 |
| STO1 | 有界 Key-Value |
| STO2 | 原子记录更新 |
| STO3 | 本地多记录事务 |
| STO4 | 持久化日志及恢复 |
| STO5 | 外部复制及高可用服务 |

各领域应声明最低存储能力要求。

例如，无持久化能力的传感器可以支持普通观测，但不能承诺跨重启的排他执行授权及永久消息去重。

### 23.3 本地事务模型

对于需要可靠恢复的状态更新，建议采用：

```text
BEGIN LOCAL TRANSACTION

    Validate Expected Revision

    Update Domain State

    Update Resource Commitment

    Append Domain Event

    Append Pending Outbox Record

COMMIT
```

Transactional Outbox 可以用于可靠记录尚未发送的关键消息。

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">Local Transaction</box>
  <grid columns={2} gap={2}>
    <grid-item><box border radius="md" padding={3} align="center">**Domain State**<caption>状态变更</caption></box></grid-item>
    <grid-item><box border radius="md" padding={3} align="center">**Outbox**<caption>待发送消息</caption></box></grid-item>
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="surface-secondary" radius="md" padding={3} align="center">提交后异步发送</box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">Message Runtime</box>
  <caption>设备重启后可以重新处理未完成的 Outbox 记录。接收端仍然需要幂等保护。</caption>
</box>

对于 MCU，可以使用带校验的追加日志、双区提交或者满足所需原子性的存储实现。

Linux 节点可以采用 SQLite 等事务型存储实现，但 Device Core 不应依赖 SQLite 的具体 API。

### 23.4 分布式事务边界

本地事务不能提供跨设备全局原子性。

跨设备任务协调应采用：

- 明确的执行授权及有限期资源预留。
- 幂等操作与状态查询。
- 失败补偿与状态协调。
- 必要情况下的一致性协议。
- 不确定结果的显式记录。

不建议将分布式数据库、全局锁或者所有设备之间的强一致性机制作为 UIM 基础运行的必要条件。

### 23.5 状态版本管理

所有需要协调更新的权威状态对象，应使用 Revision。

```yaml
state_update:
  object_id: object-001

  expected_revision: 12
  new_revision: 13

  operation_id: operation-001

  changes:
    enabled: true
```

如果当前 Revision 已经不是12，则应拒绝该更新或重新读取状态后协调。

Revision 必须与对象的权威作用域绑定。不同设备各自维护的版本号不能直接用于判断全局先后关系。

---

# 第九部分：代码架构与工程依赖

## 24. 统一模块依赖关系

下面定义正式代码架构的目标依赖方向。

```mermaid
flowchart TD
    APP[Application API] --> TASK[Task and Collaboration]
    APP --> CAP[Capability Service]
    TASK --> CAP
    TASK --> RES[Resource Service]
    TASK --> MSG[Message Service]
    TASK --> WORLD[Local World]
    CAP --> RES
    CAP --> WORLD
    MSG --> NET[Network Service]
    NET --> ROUTE[Routing Provider Contract]
    NET --> LINK[Link Provider Contract]
    CAP --> SEC[Security Service]
    TASK --> SEC
    MSG --> SEC
    SEC --> BASE[Runtime Foundation]
    RES --> BASE
    WORLD --> BASE
    NET --> BASE
    CAP --> BASE
    BASE --> CONTRACT[Public Contracts]
    CONTRACT --> COMMON[Common Types]
```

依赖图表示模块编译及接口依赖目标，而非事件流方向。

跨模块事件可以双向传递，但不能因此产生编译依赖循环。

### 24.1 必须禁止的依赖

| 编号 | 禁止依赖 |
|---|---|
| ARCH-DEP-001 | `core → simulator` |
| ARCH-DEP-002 | `core → studio` |
| ARCH-DEP-003 | `core → specific_hardware_driver` |
| ARCH-DEP-004 | `routing → world_truth` |
| ARCH-DEP-005 | `task → reference_scheduler` |
| ARCH-DEP-006 | `capability → remote_device_context` |
| ARCH-DEP-007 | `network → task_internal_state` |
| ARCH-DEP-008 | `provider → unrelated_domain_internal_state` |
| ARCH-DEP-009 | `production → mock_security` |
| ARCH-DEP-010 | `core → host_wall_clock_directly` |
| ARCH-DEP-011 | `schema → runtime_implementation` |
| ARCH-DEP-012 | `common → domain_modules` |

### 24.2 运行时装配解决依赖问题

以 Security 和 Network 为例：

Security 认证可能需要交换网络消息，而 Network 接入又需要 Security 验证。

如果直接相互包含内部接口，就可能形成循环依赖。

解决方案：

- Security 依赖抽象的 Authentication Channel 接口。
- Network 提供受限的认证通信通道。
- Runtime 装配两者。
- 认证结果通过事件和安全服务接口返回。
- 普通业务通信在网络及安全条件均满足后开放。

其他跨领域双向交互采用类似方式处理。

---

## 25. 正式工程目录结构

与此前各专项规范中的候选目录不同，本次建议统一为以下工程基线。

```text
uim/
├── AGENTS.md
├── README.md
├── CMakeLists.txt
├── CMakePresets.json
│
├── specifications/
│   ├── domain/
│   │   ├── UIM-SPEC-002.md
│   │   ├── UIM-SPEC-003.md
│   │   ├── UIM-SPEC-004.md
│   │   ├── UIM-SPEC-005.md
│   │   ├── UIM-SPEC-006.md
│   │   ├── UIM-SPEC-007.md
│   │   ├── UIM-SPEC-008.md
│   │   └── UIM-SPEC-009.md
│   ├── architecture/
│   │   └── UIM-ARCH-001.md
│   ├── contracts/
│   ├── schemas/
│   ├── registry/
│   ├── decisions/
│   └── traceability/
│
├── include/
│   └── uim/
│       ├── common/
│       ├── runtime/
│       ├── platform/
│       ├── device/
│       ├── capability/
│       ├── resource/
│       ├── environment/
│       ├── messaging/
│       ├── network/
│       ├── task/
│       ├── security/
│       └── simulator/
│
├── core/
│   ├── common/
│   ├── runtime/
│   ├── memory/
│   ├── event/
│   ├── timer/
│   ├── storage/
│   ├── device/
│   ├── capability/
│   ├── resource/
│   ├── energy/
│   ├── local_world/
│   ├── messaging/
│   ├── network/
│   ├── task/
│   ├── collaboration/
│   ├── autonomy/
│   ├── security/
│   └── diagnostics/
│
├── providers/
│   ├── capability/
│   ├── routing/
│   ├── planner/
│   ├── scheduler/
│   ├── security/
│   └── storage/
│
├── platforms/
│   ├── simulation/
│   ├── posix/
│   ├── zephyr/
│   ├── freertos/
│   └── baremetal/
│
├── simulator/
│   ├── kernel/
│   ├── runtime_host/
│   ├── world/
│   ├── models/
│   ├── scenario/
│   ├── experiment/
│   ├── fault/
│   ├── snapshot/
│   ├── replay/
│   ├── metrics/
│   └── assertion/
│
├── integrations/
│   ├── ns3/
│   ├── gazebo/
│   └── hil/
│
├── studio/
│   ├── backend/
│   └── frontend/
│
├── profiles/
├── models/
├── scenarios/
├── experiments/
│
├── tools/
│   ├── cli/
│   ├── codegen/
│   ├── schema_validator/
│   ├── architecture_check/
│   └── benchmark/
│
├── tests/
│   ├── unit/
│   ├── contract/
│   ├── integration/
│   ├── simulation/
│   ├── determinism/
│   ├── fault/
│   ├── security/
│   ├── portability/
│   └── acceptance/
│
├── engineering/
│   ├── requirements/
│   ├── tasks/
│   ├── milestones/
│   ├── reviews/
│   └── reports/
│
└── ci/
```

### 25.1 目录管理原则

| 目录 | 管理原则 |
|---|---|
| `include/uim` | 公开接口，不暴露私有实现 |
| `core` | 硬件无关的领域核心 |
| `providers` | 可替换领域算法及能力实现 |
| `platforms` | 操作系统及硬件适配 |
| `simulator` | 仿真特有功能 |
| `integrations` | 外部软件集成 |
| `specifications` | 规范及公共契约 |
| `engineering` | 研发任务、评审及项目证据 |
| `tests` | 独立可执行的验证资产 |

这些目录是目标结构，不要求 Codex 在初始化时创建所有空目录。

只有进入实际开发范围的模块才需要创建具体文件。

---

## 26. 技术选型统一

此前各规范提出了多种技术路线。本次建议形成统一候选技术基线。

| 技术领域 | 第一版建议 | 决策理由 |
|---|---|---|
| Device Core | C11 | 便于 MCU、RTOS 及跨平台部署 |
| Public ABI | C ABI | 跨语言、跨平台适配 |
| Simulation Kernel | C++17 | 便于复杂模型及宿主管理 |
| Build System | CMake | 同时支持核心与宿主工程 |
| Scenario | YAML | 便于人工及 Agent 编辑 |
| Schema | JSON Schema | 机器可校验的数据契约 |
| Wire Encoding | CBOR | 紧凑、支持结构化数据 |
| Debug Encoding | JSON | 便于诊断 |
| Host Persistence | SQLite 等 | 事务及实验管理 |
| MCU Persistence | Flash / NVS Provider | 适应有限硬件资源 |
| Simulation Scheduling | 单线程离散事件 | 正确性及确定性优先 |
| Experiment SDK | Python | 场景编排及结果分析 |
| Studio Backend | FastAPI 候选 | 实验及管理接口 |
| Studio Frontend | React + TypeScript | 交互式管理平台 |
| Visualization | Canvas / WebGL / Three.js | 二维及三维扩展 |
| Security | 成熟密码库及标准协议 | 不自研基础密码算法 |
| Testing | CTest + Python 测试工具 | 无界面自动化测试 |

需要强调，第一版不要求 MCU 运行 Python、SQLite、React、ns-3 或 C++ 仿真内核。

这些属于独立宿主应用或可选适配组件。

---

## 27. 设备功能裁剪与构建配置

低功耗系统不能采用单一固件包含全部功能的方式。

建议支持四种标准构建 Profile。

<grid columns={2} gap={2}>
  <grid-item>
    <box border radius="lg" padding={3} gap={2}>
      <icon name="cpu" size="2xl"/>
      **UIM Tiny**
      <caption>极小型感知设备</caption>
      <divider/>
      <text size="sm">能力发现、基础资源、休眠、消息端点、本地任务执行及必要安全功能。</text>
    </box>
  </grid-item>
  <grid-item>
    <box border radius="lg" padding={3} gap={2}>
      <icon name="radio" size="2xl"/>
      **UIM Standard**
      <caption>普通移动及固定设备</caption>
      <divider/>
      <text size="sm">完整基础运行时、动态能力、环境观测、网络发现及轻量自治。</text>
    </box>
  </grid-item>
  <grid-item>
    <box border radius="lg" padding={3} gap={2}>
      <icon name="network" size="2xl"/>
      **UIM Router**
      <caption>网络基础设施设备</caption>
      <divider/>
      <text size="sm">多跳路由、代理通信、资源感知转发及网络诊断。</text>
    </box>
  </grid-item>
  <grid-item>
    <box border radius="lg" padding={3} gap={2}>
      <icon name="server" size="2xl"/>
      **UIM Edge**
      <caption>区域计算及协调节点</caption>
      <divider/>
      <text size="sm">复杂任务规划、协作协调、数据融合及区域服务。</text>
    </box>
  </grid-item>
</grid>

### 27.1 功能矩阵

| 功能 | Tiny | Standard | Router | Edge |
|---|---|---|---|---|
| 设备自描述 | 必选 | 必选 | 必选 | 必选 |
| 能力自动发现 | 必选 | 必选 | 必选 | 必选 |
| 本地资源管理 | 必选 | 必选 | 必选 | 必选 |
| 安全验证 | 必选 | 必选 | 必选 | 必选 |
| 消息端点 | 支持 | 支持 | 支持 | 支持 |
| 休眠通信 | 支持 | 支持 | 可选 | 可选 |
| 多跳转发 | 可选 | 可选 | 支持 | 可选 |
| Local World | 可选 | 支持 | 可选 | 支持 |
| 本地规则 | 可选 | 支持 | 可选 | 支持 |
| 工作单元执行 | 可选 | 支持 | 可选 | 支持 |
| 协作协调 | 不要求 | 可选 | 可选 | 支持 |
| 复杂规划 | 不要求 | 不要求 | 不要求 | 可选 |
| AI Planner | 不要求 | 不要求 | 不要求 | 可选 |

构建裁剪必须保持协议兼容性及设备自描述真实性。

安全功能不能通过普通构建选项被任意关闭，以换取生产设备更小的内存占用。

### 27.2 候选构建命令

```bash
cmake --preset simulation-debug
cmake --build --preset simulation-debug
ctest --preset simulation-debug

cmake --preset core-tiny
cmake --build --preset core-tiny

cmake --preset core-posix
cmake --build --preset core-posix
```

上述命令属于计划中的工程契约，目前还没有对应的实际 CMake 工程。

---

# 第十部分：仿真与真实硬件统一边界

## 28. 真实核心代码复用

UIM 最核心的架构验收要求之一是：仿真与真实设备使用相同的领域核心代码。

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center">
    **Shared UIM Core**
    <text size="xs">Device / Capability / Resource / Message / Network / Task / Security</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="surface-secondary" radius="md" padding={3} align="center">公共 HAL 与 Provider 契约</box>
  <grid columns={2} gap={3}>
    <grid-item>
      <box border radius="lg" padding={2} gap={2}>
        <box background="#167c80" theme="dark" radius="md" padding={2} align="center">**Simulation Build**</box>
        {#each ["Virtual Clock","Virtual Sensor","Virtual Radio","Virtual Storage","Virtual Power"] as s}
          <box background="surface-secondary" radius="sm" padding={2} align="center"><text size="xs">{s}</text></box>
        {/each}
      </box>
    </grid-item>
    <grid-item>
      <box border radius="lg" padding={2} gap={2}>
        <box background="#946b3c" theme="dark" radius="md" padding={2} align="center">**Hardware Build**</box>
        {#each ["Hardware Clock","Sensor Driver","Radio Driver","Flash / Storage","Power Management"] as s}
          <box background="surface-secondary" radius="sm" padding={2} align="center"><text size="xs">{s}</text></box>
        {/each}
      </box>
    </grid-item>
  </grid>
  <caption>允许根据设备资源裁剪模块，但不得维护两套相互独立的核心业务算法。</caption>
</box>

### 28.1 强制复用规则

| 编号 | 规则 |
|---|---|
| ARCH-SIM-001 | 虚拟设备使用正式 Device Core |
| ARCH-SIM-002 | 同一种路由算法共享实现 |
| ARCH-SIM-003 | 能力生命周期共享实现 |
| ARCH-SIM-004 | 资源准入逻辑共享实现 |
| ARCH-SIM-005 | 任务状态机共享实现 |
| ARCH-SIM-006 | 安全授权逻辑共享实现 |
| ARCH-SIM-007 | 虚拟世界只存在于 Simulator |
| ARCH-SIM-008 | 仿真指标不直接替代设备观测 |
| ARCH-SIM-009 | 参考最优算法不得参与正常设备决策 |
| ARCH-SIM-010 | 生产构建不得加载测试身份及随机数 Provider |

生产设备使用成熟底层协议时，可以替换相应网络实现，但其能力、消息和任务语义仍然遵守统一契约。

## 29. 仿真运行时与设备运行时协调

两个事件循环的职责必须区分。

```mermaid
sequenceDiagram
    participant S as Simulation Kernel
    participant P as Virtual Platform
    participant D as Device Runtime
    participant C as Capability Provider
    S->>P: 虚拟时间到达
    P->>D: Timer Event
    S->>D: poll
    D->>C: 采样请求
    C->>P: Sensor Read Async
    P-->>S: 安排未来采样完成事件
    D-->>S: 当前执行批次结束
    Note over S: 推进虚拟时间
    S->>P: 采样完成事件
    P->>D: Operation Completion
    S->>D: poll
    D->>D: 更新能力及业务状态
```

Simulation Kernel 是仿真时间权威，Device Runtime 是设备业务状态权威。

仿真引擎只能驱动设备运行，不替代设备执行具体业务决策。

### 29.1 快照与回放契约

仿真快照必须通过显式状态序列化进行保存。

快照内容可以包含各 Device Core 实例及仿真模型状态，但不能依赖复制整个进程内存来恢复所有对象。

第一版快照仅承诺：

- 在纯软件仿真环境使用。
- 相同构建和兼容场景恢复。
- 所有参与模型均声明支持快照。
- 在合法的一致性边界保存。
- 恢复后的事件轨迹能够通过指定测试。

不承诺真实硬件回退，也不承诺任意软件版本之间的快照兼容。

---

# 第十一部分：公共版本及错误契约

## 30. 版本管理体系

UIM 必须独立管理不同类型的版本。

| 版本类型 | 用途 |
|---|---|
| Project Version | UIM 整体发布版本 |
| Core ABI Version | 二进制接口兼容性 |
| Schema Version | 数据结构兼容性 |
| Protocol Version | 线上通信兼容性 |
| Provider Version | 算法及驱动实现版本 |
| Capability Version | 能力业务语义版本 |
| Profile Version | 设备配置模板版本 |
| Scenario Version | 仿真实验场景版本 |
| Storage Version | 持久化格式版本 |
| Snapshot Version | 仿真快照格式版本 |

不能只通过一个 `UIM_VERSION` 判断所有对象是否兼容。

例如 Core ABI 兼容并不代表两个路由协议版本一定可以互联。

### 30.1 兼容性策略

建议采用 Major、Minor、Patch 的版本管理语义，但各对象必须定义自己的兼容规则。

ABI 中不得随意修改已经公开的结构体字段布局；Schema 中新增字段也必须明确未知字段的处理方式。

安全相关字段不能因为旧版本不认识就无条件忽略。

### 30.2 Protocol Registry

所有线上协议类型、消息类型、事件类型、错误码及标准能力索引由公共 Registry 管理。

Codex 子 Agent 不允许自行选择一个未登记的消息编号或错误码，然后直接写入生产代码。

---

## 31. 统一错误模型

### 31.1 错误分类

| 类别 | 示例 |
|---|---|
| Argument Error | 参数或类型不合法 |
| State Error | 当前状态不允许操作 |
| Resource Error | 内存、队列及能源不足 |
| Capability Error | 能力不存在或不可用 |
| Network Error | 网络不可达及路由失效 |
| Security Error | 身份、授权及信任失败 |
| Persistence Error | 存储及恢复失败 |
| Compatibility Error | 版本或契约不兼容 |
| Timeout Error | 等待期限到达 |
| Internal Error | 内部不变量异常 |

### 31.2 基础错误码

```c
typedef int32_t uim_status_t;

enum {
    UIM_OK                  =  0,
    UIM_ACCEPTED            =  1,
    UIM_PENDING             =  2,

    UIM_ERR_INVALID_ARG     = -1,
    UIM_ERR_INVALID_STATE   = -2,
    UIM_ERR_NOT_SUPPORTED   = -3,
    UIM_ERR_NOT_FOUND       = -4,
    UIM_ERR_NO_MEMORY       = -5,
    UIM_ERR_QUEUE_FULL      = -6,
    UIM_ERR_RESOURCE_LIMIT  = -7,
    UIM_ERR_TIMEOUT         = -8,
    UIM_ERR_PERMISSION      = -9,
    UIM_ERR_CONFLICT        = -10,
    UIM_ERR_INTERNAL        = -11
};
```

领域专用错误码通过统一注册表进行扩展。

错误码只说明接口调用或操作结果，不能替代业务状态机。

例如 `UIM_ERR_TIMEOUT` 不能证明远端设备没有执行操作。

---

# 第十二部分：MVP 工程范围冻结建议

## 32. 第一版真正需要完成什么

建议将 UIM Simulator 0.1 定义为：

**在普通 PC 上运行100个独立的真实 UIM Core 实例，能够自动发现能力、自动组网、多跳通信、感知环境、记录能耗，并通过分布式任务完成区域环境监测，同时支持故障注入、确定性复现及自动化验收。**

这是一条完整的端到端业务链，而不是十个彼此独立的模块演示。

<box border radius="lg" padding={3} gap={2}>
  {#each [
    ["01","创建虚拟设备","加载 Profile 及虚拟硬件"],
    ["02","自动发现能力","识别温湿度、位置、海拔及电量"],
    ["03","设备自动组网","邻居发现及多跳路径建立"],
    ["04","自主运行任务","根据能力和资源匹配执行设备"],
    ["05","环境数据采集","产生带时间及位置的有效观测"],
    ["06","数据汇聚与验证","完成区域环境监测成果"],
    ["07","故障与恢复","设备离线、低电量、网络分区"],
    ["08","实验结果输出","能源统计、运行日志、断言及回放"]
  ] as d,i}
    <row align="start" gap={3}>
      <box width="38px" align="center" gap={1}>
        <box background="surface-secondary" radius="md" size="34px" align="center" justify="center">**{d[0]}**</box>
        {#if i<7}<box background="border" height="32px" width="2px"/>{/if}
      </box>
      <box flex="1" gap={1}>
        **{d[1]}**
        <caption>{d[2]}</caption>
      </box>
    </row>
  {/each}
</box>

## 33. MVP 功能范围

| 模块 | 必须实现 | 明确延后 |
|---|---|---|
| Core Runtime | 单实例事件循环、多实例隔离 | 复杂并行执行器 |
| Capability | 定义、自动发现、注册、调用、上报 | 任意能力自动编程 |
| Resource | 本地资源预算、租约、基础能源账本 | 全局分布式资源交易 |
| Environment | 三维坐标、温湿度场、基础误差 | 完整复杂物理系统 |
| Messaging | 请求响应、有界队列、幂等及超时 | 完整通用流媒体 |
| Network | 邻居、参考按需路由、多跳传输 | 全部无线协议 |
| Task | 模板任务、基础匹配及结果验证 | 通用 AI 自动规划 |
| Collaboration | 临时协调者、有限协商、可重复任务恢复 | 通用强一致性协调集群 |
| Security | 仿真身份、基本权限、防重放及隔离测试 | 完整生产级 PKI 和远程证明 |
| Simulation | DES、随机数、故障、快照及回放 | 多主机分布式仿真 |
| Studio | 二维拓扑、设备详情、运行控制 | 完整三维工程编辑器 |
| Management | 设备能力清单、配置及状态同步 | 完整多租户云平台 |

特别说明：

MVP 的任务协作优先使用只读、幂等或可合并的任务类型。尚未完成排他执行权一致性验证之前，不允许开放需要全局唯一执行的真实物理操作。

---

## 34. MVP 标准设备模板

建议先冻结四种基础模板。

| 能力 | Fixed Sensor | Mobile Sensor | Router | Gateway |
|---|---|---|---|---|
| 温度 | ✓ | ✓ | 可选 | 可选 |
| 湿度 | ✓ | ✓ | 可选 | 可选 |
| GNSS | 可选 | ✓ | 可选 | 可选 |
| 固定位置 | ✓ | — | ✓ | ✓ |
| 海拔 | 配置或观测 | ✓ | 可选 | 可选 |
| 电池 | ✓ | ✓ | 可选 | 可选 |
| 休眠 | ✓ | ✓ | 可选 | 可选 |
| 网络通信 | ✓ | ✓ | ✓ | ✓ |
| 多跳转发 | 可选 | 可选 | ✓ | ✓ |
| 云端或管理台桥接 | — | — | — | ✓ |
| 基础任务执行 | ✓ | ✓ | 可选 | ✓ |
| 区域数据融合 | — | 可选 | 可选 | ✓ |

这些模板描述初始虚拟硬件及软件配置，设备实际公布的能力仍由 Discovery Provider 自动发现。

---

# 第十三部分：工程验收与质量门禁

## 35. 总体架构验收标准

架构验收不能只依靠人工阅读代码，需要尽可能转换为自动化检查。

| 编号 | 验收要求 | 验证方式 |
|---|---|---|
| ARCH-AC-001 | Device Core 不依赖 Simulator | 代码依赖检查 |
| ARCH-AC-002 | Device Core 不依赖特定硬件 | 独立构建 |
| ARCH-AC-003 | 100个设备实例状态隔离 | 集成仿真 |
| ARCH-AC-004 | 所有关键状态具有唯一权威 | 接口与架构检查 |
| ARCH-AC-005 | 公共时间语义统一 | 时间契约测试 |
| ARCH-AC-006 | 能源不得重复扣账 | 账本不变量测试 |
| ARCH-AC-007 | 资源分配不得超限 | 并发及资源耗尽测试 |
| ARCH-AC-008 | 能力能够自动发现并上报 | 虚拟硬件接入测试 |
| ARCH-AC-009 | 配置期望与实际状态分离 | 状态协调测试 |
| ARCH-AC-010 | 消息确认不代表业务完成 | 协议契约测试 |
| ARCH-AC-011 | 跨设备不能直接读取内部状态 | API及依赖检查 |
| ARCH-AC-012 | 虚拟设备不能读取仿真真实值 | 隔离测试 |
| ARCH-AC-013 | 异步操作具有完整生命周期 | 状态机测试 |
| ARCH-AC-014 | 历史句柄不能访问已释放对象 | 内存及生命周期测试 |
| ARCH-AC-015 | Provider 可独立替换 | Provider 合约测试 |
| ARCH-AC-016 | 设备重启能够安全恢复 | 持久化故障测试 |
| ARCH-AC-017 | 超时不得误报排他操作失败 | 任务恢复测试 |
| ARCH-AC-018 | 所有关键队列具有容量上限 | 压力测试 |
| ARCH-AC-019 | 未授权操作必须被拒绝 | 安全测试 |
| ARCH-AC-020 | 测试 Provider 不进入生产构建 | 构建门禁 |
| ARCH-AC-021 | 支持无界面自动验收 | CLI 测试 |
| ARCH-AC-022 | 支持相同输入确定性复现 | 重复运行比较 |
| ARCH-AC-023 | 支持核心模块功能裁剪 | 多配置构建 |
| ARCH-AC-024 | 所有公开 ABI 具有版本信息 | 接口一致性测试 |
| ARCH-AC-025 | 所有需求具有验收追踪关系 | Traceability 检查 |
| ARCH-AC-026 | 关键错误具备诊断记录 | 异常路径测试 |

## 36. 关键量化验收目标

| 指标 | MVP 候选目标 |
|---|---:|
| 真实 Device Core 仿真实例 | ≥100 |
| 标准设备模板 | ≥4 |
| 基础物理感知能力 | ≥5 |
| 禁止依赖违规 | 0 |
| 跨设备状态污染 | 0 |
| 非授权真实值访问 | 0 |
| 重复能源扣账 | 0 |
| 非法资源超额分配 | 0 |
| 未授权业务操作 | 0 |
| 指定内存安全测试违规 | 0 |
| 确定性重复运行 | 连续10次一致 |
| 指定快照恢复场景 | 100%通过 |
| MVP 强制需求验收 | 100%通过 |
| 核心公共 API 文档覆盖 | 100% |
| P0 架构冲突关闭 | 100% |

这些验收值均是目标，不代表目前已经完成测试。

仿真吞吐量、运行倍速、单设备 RAM、Flash 占用和真实功耗指标，需要先获得工程基准测试结果再冻结。

## 37. CI 质量门禁

<box border radius="xl" padding={3} gap={2}>
  {#each [
    ["G0","需求及任务校验","任务范围、验收标准、规范版本"],
    ["G1","公共契约检查","Schema、ABI、Registry、兼容性"],
    ["G2","代码构建","基础构建及裁剪配置"],
    ["G3","静态架构检查","禁止依赖、模块边界、代码规范"],
    ["G4","单元与合约测试","状态机、接口及 Provider"],
    ["G5","运行时安全测试","内存、未定义行为及资源上限"],
    ["G6","集成仿真","跨设备、多跳、任务及能源"],
    ["G7","故障及回归测试","分区、重启、回放、安全异常"],
    ["G8","评审与证据归档","独立评审、测试报告、需求追踪"]
  ] as g,i}
    <row align="start" gap={3}>
      <box width="40px" align="center" gap={1}>
        <box background="surface-secondary" radius="md" size="36px" align="center" justify="center">**{g[0]}**</box>
        {#if i<8}<box background="border" width="2px" height="35px"/>{/if}
      </box>
      <box flex="1" gap={1}>
        **{g[1]}**
        <caption>{g[2]}</caption>
      </box>
    </row>
  {/each}
  <divider/>
  <box align="center">
    <icon name="git-merge" size="xl"/>
    **通过规定门禁后允许合并**
  </box>
</box>

建议普通提交执行快速检查，完整故障测试、安全测试及大规模基准测试可以在规定的集成门禁中执行。

任何 Agent 都不得通过删除测试、降低验收阈值、跳过安全检查或修改基准场景来使研发任务显示为完成。

---

# 第十四部分：Codex 多 Agent 工程实施架构

## 38. 主 Agent 与子 Agent 的职责划分

结合之前规划的多智能体工程框架、任务状态机、Git Worktree 隔离以及 CI 质量门禁，UIM 比较适合采用契约优先的多 Agent 研发模式。

但不适合在公共契约尚未确定时，让每个领域 Agent 独立决定接口。

<box border radius="xl" padding={3} gap={2}>
  <box background="#6556a0" theme="dark" radius="lg" padding={3} align="center">
    **Coordinator Agent**
    <text size="xs">任务分解 · 依赖管理 · 集成 · 质量控制</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **Architecture & Contract Agent**
    <text size="xs">公共类型、接口、架构决策、契约基线</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <grid columns={2} gap={2}>
    {#each [["Core Agent","基础运行时、内存、事件"],["Device Agent","设备、能力、资源"],["Simulation Agent","DES、世界及虚拟HAL"],["Network Agent","消息、组网及路由"],["Task Agent","任务及分布式协作"],["Security Agent","身份、授权及安全接口"]] as a}
      <grid-item>
        <box border radius="md" padding={2} gap={1}>
          **{a[0]}**
          <caption>{a[1]}</caption>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <grid columns={2} gap={2}>
    <grid-item><box background="surface-secondary" radius="md" padding={3} align="center">**Test Agent**<caption>测试及验收证据</caption></box></grid-item>
    <grid-item><box background="surface-secondary" radius="md" padding={3} align="center">**Review Agent**<caption>架构及代码评审</caption></box></grid-item>
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">**Integration & CI Gate**</box>
</box>

### 38.1 Agent 管理边界

| Agent | 可以修改 | 不得自行修改 |
|---|---|---|
| Architecture Agent | 公共契约及 ADR 候选 | 已冻结的需求目标 |
| Core Agent | Runtime 基础设施 | 领域业务语义 |
| Device Agent | Device、Capability、Resource | 公共 ABI 基线 |
| Simulation Agent | 仿真内核及虚拟模型 | Device Core 私有状态 |
| Network Agent | 消息、网络及路由 | 全局公共时间契约 |
| Task Agent | 任务及协作 | 资源账本内部实现 |
| Security Agent | 安全运行时及验证 | 任务分配业务决策 |
| Test Agent | 测试场景及验证工具 | 为通过测试而降低需求 |
| Review Agent | 评审意见及问题记录 | 未经授权扩大需求范围 |
| Coordinator | 任务组织及集成 | 绕过强制质量门禁 |

### 38.2 工程任务数据契约

```yaml
engineering_task:
  id: UIM-DEV-CORE-001

  title: 实现设备级事件循环

  specification_refs:
    - UIM-ARCH-001
    - UIM-SPEC-009

  requirement_refs:
    - ARCH-AC-003
    - ARCH-AC-013
    - ARCH-AC-018

  owner: core-agent

  allowed_paths:
    - core/runtime/
    - core/event/
    - tests/unit/runtime/

  dependencies:
    - UIM-CONTRACT-COMMON-001
    - UIM-CONTRACT-EVENT-001

  acceptance:
    - bounded_event_queue
    - independent_device_context
    - deterministic_dispatch_order
    - safe_queue_exhaustion

  quality_gates:
    - build
    - architecture_check
    - unit_test
    - contract_test

  state: ready
```

研发任务和 UIM 系统内部的业务任务应使用不同命名空间。

前者属于工程管理框架，后者属于设备运行时。不能将 MAEF 的研发任务状态机直接作为设备任务运行时的实现。

## 39. Codex 强制开发规则

以下内容适合后续写入 UIM 项目的 `AGENTS.md`。

| 规则编号 | 强制要求 |
|---|---|
| DEV-R001 | 开发前读取对应规范及公共契约 |
| DEV-R002 | 不得擅自增加功能或修改需求 |
| DEV-R003 | 不得自行定义重复公共类型 |
| DEV-R004 | 公共接口变更必须关联 ADR 或变更请求 |
| DEV-R005 | 不得跨模块直接修改私有状态 |
| DEV-R006 | 禁止引入违反架构边界的依赖 |
| DEV-R007 | 新增运行时对象必须具有资源上限 |
| DEV-R008 | 新增异步操作必须定义超时及取消行为 |
| DEV-R009 | 所有状态转换必须具有异常处理 |
| DEV-R010 | 新增物理消耗必须纳入统一资源模型 |
| DEV-R011 | 仿真设备必须使用正式 Core |
| DEV-R012 | 不得将演示模型当作正式实现 |
| DEV-R013 | 必须同时交付测试及运行证据 |
| DEV-R014 | 不得修改测试来掩盖代码缺陷 |
| DEV-R015 | 不得未经授权修改其他 Agent 的工作范围 |
| DEV-R016 | 必须保存研发日志及关键技术决策 |
| DEV-R017 | 所有任务完成必须通过规定门禁 |
| DEV-R018 | 遇到契约冲突时提交问题，不得擅自建立第二套契约 |

---

# 第十五部分：工程实施路线

## 40. 研发阶段及依赖关系

<box border radius="xl" padding={3} gap={2}>
  {#each [
    ["M0","总体架构与契约冻结","公共类型、接口、状态权威、资源语义、工程规则"],
    ["M1","Core Foundation","设备上下文、内存、事件、时钟、Provider、基础存储"],
    ["M2","最小仿真闭环","虚拟时间、单设备运行、虚拟硬件、能力发现"],
    ["M3","基础多设备系统","多实例、环境观测、消息、资源及多跳网络"],
    ["M4","百级自治仿真","低功耗、动态路由、任务协作、故障及基础安全"],
    ["M5","完整实验平台","管理台、场景、快照、回放及自动验收"],
    ["M6","规模与性能扩展","万级设备、空间索引、并行及性能基准"],
    ["M7","外部模型与硬件","ns-3、Gazebo、真实平台及HIL"]
  ] as m,i}
    <row align="start" gap={3}>
      <box width="44px" align="center" gap={1}>
        <box background={i===0?"#244a73":"surface-secondary"} theme={i===0?"dark":undefined} radius="md" size="40px" align="center" justify="center">**{m[0]}**</box>
        {#if i<7}<box background="border" width="2px" height="50px"/>{/if}
      </box>
      <box flex="1" gap={1}>
        **{m[1]}**
        <caption>{m[2]}</caption>
        <text size="xs" color="secondary">{i===0?"当前阶段":i<=5?"MVP 研发阶段":"MVP 后扩展阶段"}</text>
      </box>
    </row>
  {/each}
</box>

### 40.1 各里程碑交付标准

| 里程碑 | 最小可验证成果 |
|---|---|
| M0 | 所有 P0 冲突具有冻结的解决契约 |
| M1 | 多设备上下文能够独立创建、运行和销毁 |
| M2 | 单个虚拟设备发现传感器并产生观测 |
| M3 | 多个设备通过真实网络运行时交换消息 |
| M4 | 100个设备完成指定环境监测任务 |
| M5 | 通过 CLI 与管理台运行、复现及验收完整场景 |
| M6 | 在明确模型精度下验证万级节点性能 |
| M7 | 相同 Core 通过真实平台及外部仿真适配验证 |

### 40.2 第一条端到端研发链

不需要等到所有领域模块完成后才进行首次集成。

建议从一个最小场景开始：

```text
创建两个虚拟设备
        ↓
自动发现温度能力
        ↓
建立直接通信
        ↓
设备 A 请求设备 B 采样
        ↓
设备 B 返回温度观测
        ↓
记录资源及能源消耗
        ↓
生成可验证的运行结果
```

这个场景虽然只有两台设备，却已经穿过 Core、HAL、Capability、Resource、Message、Network、Security 和 Simulation 等主要边界。

它适合成为第一个跨领域集成测试资产。

---

## 41. 核心架构决策清单 ADR

| ADR | 候选架构决策 |
|---|---|
| ADR-ARCH-001 | Device Core、Simulator、Studio 独立产品边界 |
| ADR-ARCH-002 | Core 采用 C11 及公开 C ABI |
| ADR-ARCH-003 | 仿真内核采用 C++17 离散事件机制 |
| ADR-ARCH-004 | 每个设备具有独立运行上下文 |
| ADR-ARCH-005 | 每个状态对象具有唯一逻辑写入权威 |
| ADR-ARCH-006 | 设备级状态变更采用串行提交 |
| ADR-ARCH-007 | 公共类型及 Registry 统一管理 |
| ADR-ARCH-008 | 时间域显式区分 |
| ADR-ARCH-009 | 物理量采用统一单位契约 |
| ADR-ARCH-010 | HAL 与领域 Provider 分离 |
| ADR-ARCH-011 | Provider 注册与实例生命周期分离 |
| ADR-ARCH-012 | 能力发现结果优先于模板假设 |
| ADR-ARCH-013 | Desired State 与 Reported State 分离 |
| ADR-ARCH-014 | 统一物理能源账本 |
| ADR-ARCH-015 | 任务预算与设备资源租约分离 |
| ADR-ARCH-016 | 消息、网络及路由职责分离 |
| ADR-ARCH-017 | 链路确认与业务确认分离 |
| ADR-ARCH-018 | 安全授权与执行权分离 |
| ADR-ARCH-019 | 本地领域事件与跨设备消息分离 |
| ADR-ARCH-020 | 统一异步操作模型 |
| ADR-ARCH-021 | 显式内存所有权及有界分配 |
| ADR-ARCH-022 | 通过对象句柄管理运行时引用 |
| ADR-ARCH-023 | 本地持久化事务及恢复 |
| ADR-ARCH-024 | 设备持久化与仿真快照分离 |
| ADR-ARCH-025 | 各类版本独立管理 |
| ADR-ARCH-026 | 虚实共享领域核心代码 |
| ADR-ARCH-027 | 仿真真实值与局部设备知识隔离 |
| ADR-ARCH-028 | 支持按目标硬件进行构建裁剪 |
| ADR-ARCH-029 | 先完成单线程百级仿真 |
| ADR-ARCH-030 | AI 规划不作为基础运行时依赖 |
| ADR-ARCH-031 | CI 强制架构及验收门禁 |
| ADR-ARCH-032 | 多 Agent 按冻结契约并行开发 |

---

## 42. 当前架构冻结检查清单

在正式启动 Codex 工程研发之前，需要完成以下评审事项。

{@body const freezeTasksA=[["公共 ID 及对象标识契约","P0"],["统一时间及 Clock Domain","P0"],["公共单位及数据类型","P0"],["Device Core 生命周期","P0"],["模块状态权威矩阵","P0"],["内存所有权及句柄规则","P0"],["统一事件及异步操作契约","P0"],["Platform HAL 接口","P0"],["Provider ABI 及生命周期","P0"],["资源准入、租约及能源账本","P0"],["消息、路由及传输边界","P0"],["授权、执行权及资源准入","P0"],["设备级并发及事件提交模型","P0"],["本地事务及重启恢复机制","P0"],["仿真真实值及虚实隔离","P0"],["能力 Manifest 及配置协调","P1"],["Schema 及 Protocol Registry","P1"],["版本及兼容性规则","P1"],["MVP 功能范围","P1"],["自动化验收及测试追踪","P1"],["Codex AGENTS.md","P1"],["多 Agent 工作范围及集成流程","P1"],["规模测试及性能基线","P2"],["外部仿真器接口","P2"],["真实硬件适配配置","P2"]]}
{@body const [freezeDoneA,setFreezeDoneA]=DIL.useState([])}
{@body const [freezeFilterA,setFreezeFilterA]=DIL.useState("all")}
<card gap={3}>
  <row align="center">
    **UIM Architecture Freeze Checklist**
    <spacer/>
    <caption>{freezeDoneA.length} / {freezeTasksA.length}</caption>
  </row>
  <grid columns={3} gap={2}>
    {#each ["P0","P1","P2"] as p}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2}>
          <caption>{p} {p==="P0"?"核心契约":p==="P1"?"MVP集成":"后续扩展"}</caption>
          <title size="xl">{freezeTasksA.filter(t=>t[1]===p&&freezeDoneA.includes(t[0])).length}/{freezeTasksA.filter(t=>t[1]===p).length}</title>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box background="surface-tertiary" height="8px" radius="full" clip={true}>
    <box background="#329b81" height="8px" width={`${freezeDoneA.length/freezeTasksA.length*100}%`}/>
  </box>
  <segmented-control value={freezeFilterA} onChange={setFreezeFilterA} options={[{"label":"全部","value":"all"},{"label":"P0","value":"P0"},{"label":"P1","value":"P1"},{"label":"P2","value":"P2"}]}/>
  {#each freezeTasksA.filter(t=>freezeFilterA==="all"||t[1]===freezeFilterA) as t}
    <row align="center">
      <checkbox checked={freezeDoneA.includes(t[0])} onChange={v=>setFreezeDoneA(old=>v?[...old,t[0]]:old.filter(x=>x!==t[0]))}>{t[0]}</checkbox>
      <spacer/>
      <caption>{t[1]}</caption>
    </row>
  {/each}
  <divider/>
  <text weight="medium" color={freezeTasksA.filter(t=>t[1]==="P0").every(t=>freezeDoneA.includes(t[0]))?"success":"secondary"}>{freezeTasksA.filter(t=>t[1]==="P0").every(t=>freezeDoneA.includes(t[0]))?"清单中的P0事项均已勾选，仍需核对实际冻结证据。":"P0 核心契约尚未全部确认"}</text>
  <button block variant="outline" color="secondary" onClick={()=>GenUI.copy(freezeTasksA.map(t=>`- [${freezeDoneA.includes(t[0])?"x":" "}] ${t[1]} ${t[0]}`).join("\n"))}><icon name="copy" size="sm"/> 复制架构冻结清单</button>
  <caption>勾选仅用于本轮规划及评审，不代表已经生成正式契约或修改工程仓库。</caption>
</card>

---

# 第十六部分：评审结论与下一步工作

## 43. 当前项目进度

<card gap={3}>
  <title size="lg">UIM 设计与研发状态</title>
  {#each [
    ["项目愿景与总体目标","已有设计","#329b81",100],
    ["十大核心领域模型","已有草案","#329b81",100],
    ["UIM-ARCH-001 总体架构","本轮草案","#329b81",100],
    ["核心数据契约","待设计","#8899a6",0],
    ["仿真平台详细设计","待设计","#8899a6",0],
    ["系统验收规范","待整合","#8899a6",0],
    ["Codex 工程研发计划","待生成","#8899a6",0],
    ["实际代码实现","未验证","#8899a6",0]
  ] as p}
    <box gap={1}>
      <row align="center">
        <text size="sm" weight="medium">{p[0]}</text>
        <spacer/>
        <caption>{p[1]}</caption>
      </row>
      <box background="surface-tertiary" height="7px" radius="full" clip={true}>
        <box background={p[2]} height="7px" width={`${p[3]}%`}/>
      </box>
    </box>
  {/each}
  <caption>条形表示是否已有该阶段的初步设计，不是经过工时测量的项目完成百分比。正式架构基线尚未冻结。</caption>
</card>

## 44. 尚未解决的技术问题

| 编号 | 待决事项 | 处理阶段 |
|---|---|---|
| ARCH-OPEN-001 | 完整 C ABI 类型布局及缓冲区语义 | CONTRACT-001 |
| ARCH-OPEN-002 | 事件编号、消息编号及错误码注册表 | CONTRACT-001 |
| ARCH-OPEN-003 | 时间戳及可信时间具体编码 | CONTRACT-001 |
| ARCH-OPEN-004 | 固定点及浮点数精度与溢出规则 | CONTRACT-001 |
| ARCH-OPEN-005 | 正式 JSON Schema 与线上编码 | CONTRACT-001 |
| ARCH-OPEN-006 | 资源租约原子事务及持久化格式 | CONTRACT-001 |
| ARCH-OPEN-007 | RRP-001 参考路由完整协议 | 网络详细设计 |
| ARCH-OPEN-008 | 第一版安全协议配置 | 安全详细设计 |
| ARCH-OPEN-009 | 离散事件调度及快照实现 | ARCH-002 |
| ARCH-OPEN-010 | MCU 真实 RAM、ROM 及能源预算 | 实际工程基准 |
| ARCH-OPEN-011 | 跨规范完整需求追踪矩阵 | TEST-001 |
| ARCH-OPEN-012 | 多 Agent 工程任务及执行顺序 | PLAN-001 |

本轮主要自主确定了 C11 Core、C++17 仿真内核、设备级单写入事件循环、静态 Provider 优先、统一 Allocator、本地事务机制以及百级仿真 MVP 等候选技术方案。

这些方案仍然需要正式评审。

另外，本轮是基于前面会话中的规范草案和可获取的历史设计摘要进行架构评审，并没有逐行校验一套已经冻结的八份规范源文件。因此，本轮识别出的28项冲突不能被视为完整的形式化一致性检查结果。

目前没有生成实际工程仓库、可编译头文件、完整 Schema 或真实测试报告。

---

## 45. 下一阶段文档规划

现在不应该再重复设计总体架构，而应该把总体架构中的各项语义转化为机器能够检查、Codex 能够直接实现的公共契约。

| 顺序 | 文档 | 交付目标 |
|---:|---|---|
| 1 | **UIM-CONTRACT-001 核心数据契约** | 公共类型、Schema、ABI、状态机及注册表 |
| 2 | UIM-ARCH-002 仿真平台详细设计 | 仿真内核及虚拟平台的可执行设计 |
| 3 | UIM-TEST-001 系统验收规范 | 测试场景、断言及需求追踪 |
| 4 | UIM-PLAN-001 MVP 研发计划 | 研发任务、优先级、依赖及里程碑 |
| 5 | UIM-DEV-001 Codex 工程规范 | AGENTS.md、多 Agent、CI及工作流 |
| 6 | UIM 工程初始化 | Git 仓库、构建系统、公共接口及测试 |
| 7 | UIM Simulator 0.1 | 第一版可运行的百级仿真平台 |

## 46. 建议立即开展 UIM-CONTRACT-001

<box border radius="lg" padding={3} gap={2}>
  <title size="lg">UIM-CONTRACT-001 统一核心数据契约</title>
  这是从架构设计进入实际 Coding 的关键桥梁。
  <divider/>
  {#each [
    ["Common Types","公共 ID、时间、单位、错误码及版本"],
    ["Domain Schema","设备、能力、资源、消息及任务等领域数据"],
    ["C ABI","完整公开头文件及接口契约"],
    ["State Machine","状态转换表、守卫条件及异常行为"],
    ["Event Registry","统一事件、消息及错误编号"],
    ["Provider Contract","注册、实例化、异步操作及生命周期"],
    ["Memory Contract","内存所有权、分配、释放及句柄"],
    ["Persistence Contract","事务、日志、状态恢复及兼容性"],
    ["Test Vectors","标准输入输出及自动化合约测试"]
  ] as c}
    <row align="center" gap={2}>
      <icon name="file-check" size="sm" color="secondary"/>
      <box flex="1" gap={1}><text weight="medium" size="sm">{c[0]}</text><caption>{c[1]}</caption></box>
    </row>
  {/each}
  <button block onClick={()=>GenUI.issueNewTurn("开始设计 UIM-CONTRACT-001 统一核心数据契约，继承 UIM-ARCH-001 及 UIM-SPEC-002 至 UIM-SPEC-009，将总体架构转化为机器可校验的公共类型、JSON Schema、C ABI、身份与时间契约、统一事件及错误码注册表、Provider 接口、内存所有权、异步操作、状态机转换表、资源及能耗账本、消息与网络边界、安全授权、持久化及仿真契约。要求消除重复定义，明确版本兼容性，提供标准测试向量和契约验收标准，形成后续 Codex 开发可以直接遵循的统一接口基线，不增加新的业务功能。")}>开始设计 UIM-CONTRACT-001</button>
</box>

---

## 47. UIM 总体架构最终定位

经过目前的领域设计和总体架构整合，UIM 已经不再只是传统意义上的物联网管理平台。

它的整体定位应该是：

<box border radius="xl" padding={3} gap={3}>
  <title size="xl" textAlign="center">Universal Interconnected Mesh</title>
  <caption textAlign="center">硬件无关的分布式自治能力网络运行平台</caption>
  <grid columns={2} gap={2}>
    {#each [["cpu","Device Core","让每个设备独立运行"],["blocks","Capability System","让设备自动发现自身能力"],["network","Autonomous Network","让设备自主互联"],["battery","Resource Runtime","让设备合理使用有限资源"],["workflow","Collaboration Runtime","让设备自主组织并完成目标"],["shield-check","Security Runtime","让协作具有可信边界"],["flask-conical","Simulation Platform","让所有行为可验证及复现"],["monitor","Management Studio","让用户管理整个能力网络"]] as p}
      <grid-item>
        <box border radius="md" padding={3} align="center" gap={1}>
          <icon name={p[0]} size="2xl" color="secondary"/>
          **{p[1]}**
          <caption textAlign="center">{p[2]}</caption>
        </box>
      </grid-item>
    {/each}
  </grid>
</box>

项目后续应始终坚持四条架构主线：

**能力自动发现、低功耗分布式自治、仿真与真实软件复用、可持续规模扩展。**

现在最重要的工作不是继续扩大系统功能，而是冻结公共契约，建立第一个真正运行的设备实例，再逐步扩展到两个设备、十个设备、一百个设备以及万级设备。

每一次扩展都必须有可以执行的测试、可以追踪的结果以及可以复现的工程证据。

<MemoryCite />