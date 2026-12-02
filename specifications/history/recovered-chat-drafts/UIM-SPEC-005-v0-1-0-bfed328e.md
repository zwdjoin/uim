# UIM-SPEC-005 统一消息通信规范

| 文档属性 | 内容 |
|---|---|
| 文档编号 | UIM-SPEC-005 |
| 文档版本 | V0.1.0 |
| 文档状态 | 初始设计，待评审 |
| 所属项目 | UIM 万物互联 |
| 前置规范 | UIM-SPEC-002 统一设备与能力模型 |
| 前置规范 | UIM-SPEC-003 统一资源与能耗模型 |
| 前置规范 | UIM-SPEC-004 统一环境与空间模型 |
| 适用范围 | 虚拟设备、真实设备、移动设备、网关、云端平台 |
| 核心目标 | 统一通信、能力互联、低功耗传输、分布式自治、持续扩展 |

## 1. 设计背景与目标

之前已经建立了 UIM 的四个基础领域模型：

| 模型 | 解决的问题 |
|---|---|
| Device | 设备是谁？ |
| Capability | 设备能够做什么？ |
| Resource | 设备能够承担多少工作？ |
| Environment | 设备处于什么样的世界？ |
| **Message** | **设备之间如何交换信息、知识和能力？** |

本规范需要建立一个独立于具体硬件、无线通信协议、网络拓扑和路由算法的统一消息通信体系。

消息系统不能仅仅实现设备之间的数据收发，还需要支撑整个分布式能力网络的运行。

<box border radius="xl" padding={3} gap={2}>
  <grid columns={3} gap={2}>
    {#each [["blocks","能力发现"],["battery","资源共享"],["globe","环境感知"],["workflow","任务协作"],["settings","设备配置"],["activity","状态同步"]] as c}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2} align="center" gap={1}>
          <icon name={c[0]} size="xl"/>
          <text size="sm">{c[1]}</text>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center" gap={1}>
    **UIM Message Runtime**
    <text size="xs">统一消息 · 逻辑寻址 · 发布订阅 · 请求响应</text>
    <text size="xs">可靠性 · 安全 · 去重 · 优先级 · 生命周期</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **Network & Transport Interface**
    <text size="xs">动态路由 · 链路适配 · 跨区域转发</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <grid columns={3} gap={1}>
    {#each ["虚拟网络","802.15.4","BLE","Sub-GHz","Wi-Fi / IP","其他通信介质"] as c}
      <grid-item>
        <box border radius="md" padding={2} align="center"><text size="xs">{c}</text></box>
      </grid-item>
    {/each}
  </grid>
</box>

**最重要的设计决策：UIM 消息协议不是某一种无线通信协议，而是运行在各种通信网络之上的统一分布式通信语义。**

同一条温度采集消息，可以通过虚拟网络、Thread、Wi-SUN、BLE 或 TCP/IP 传输，而不需要修改设备能力逻辑。

---

## 2. 核心设计原则

| 编号 | 原则 | 规范要求 |
|---|---|---|
| MP-001 | 传输无关 | 消息语义不依赖物理通信介质 |
| MP-002 | 逻辑寻址 | 设备身份与当前网络地址分离 |
| MP-003 | 能力驱动 | 支持基于能力和服务进行通信 |
| MP-004 | 分布式自治 | 无云端连接时仍可进行设备间通信 |
| MP-005 | 低功耗 | 控制消息数量、长度、频率和重传次数 |
| MP-006 | 有界资源 | 消息队列、缓存、订阅及重组空间必须有限 |
| MP-007 | 可扩展性 | 新增消息类型不需要修改核心通信框架 |
| MP-008 | 可靠性可配置 | 根据消息用途选择不同可靠性等级 |
| MP-009 | 异步通信 | 不要求通信双方同时在线 |
| MP-010 | 安全可信 | 消息来源、完整性及访问权限可验证 |
| MP-011 | 幂等处理 | 重复消息不得造成非预期的重复操作 |
| MP-012 | 仿真一致性 | 虚拟网络与真实网络共用消息运行时 |
| MP-013 | 时间与空间关联 | 消息能够携带统一时间和空间上下文 |
| MP-014 | 分层扩展 | 禁止无约束的全网广播 |
| MP-015 | 端到端语义 | 消息送达与业务执行成功必须区分 |
| MP-016 | 自描述 | 消息负载具有明确的数据类型及版本 |

---

## 3. 消息通信分层架构

为了避免未来更换无线芯片或路由协议时影响整个系统，建议明确六层通信结构。

<box border radius="xl" padding={3} gap={2}>
  {#each [
    ["L6","Application Layer 应用层","环境监测、设备协作、业务规则","#6556a0"],
    ["L5","Capability Service Layer 能力服务层","能力发现、属性读取、能力调用","#37699b"],
    ["L4","Message Runtime Layer 消息层","消息信封、可靠性、请求响应、发布订阅","#167c80"],
    ["L3","Network Layer 网络层","逻辑地址解析、多跳路由、网络分区","#46765f"],
    ["L2","Transport Adapter Layer 传输适配层","数据包收发、分片适配、链路状态","#95703f"],
    ["L1","Physical Layer 物理层","无线芯片、有线接口、虚拟通信介质","#657383"]
  ] as l,i}
    <box background={l[3]} theme="dark" radius="md" padding={3} gap={1}>
      <row align="center" gap={2}>
        <text size="xs" weight="medium">{l[0]}</text>
        **{l[1]}**
      </row>
      <text size="xs">{l[2]}</text>
    </box>
    {#if i<5}<box align="center"><icon name="arrow-up-down" color="secondary" size="sm"/></box>{/if}
  {/each}
</box>

本规范主要定义 L4 消息层，以及它与 L5 能力服务层、L3 网络层之间的接口。

具体的路由算法、邻居维护、网络自组织、无线信道选择，将在下一份 **UIM-SPEC-006 网络与路由模型规范**中定义。

### 3.1 消息、数据包及物理帧的区别

| 对象 | 英文名称 | 职责 |
|---|---|---|
| 业务消息 | Message | 表达一次业务交互 |
| 消息片段 | Message Fragment | 大消息拆分后的逻辑片段 |
| 网络数据包 | Network Packet | 网络层传输及路由单位 |
| 物理帧 | Link Frame | 实际通信链路的收发单位 |

一条业务消息可能拆分为多个网络数据包，每个数据包也可能由底层协议进一步封装。

业务消息不应该感知实际经过多少个物理帧，也不应该因为底层协议变化而改变业务数据格式。

---

## 4. 统一消息领域模型

### 4.1 核心实体定义

| 实体 | 英文名称 | 定义 |
|---|---|---|
| 消息 | Message | 一个独立的信息交换单元 |
| 消息信封 | Envelope | 描述消息身份、来源、目标和传输策略 |
| 消息负载 | Payload | 消息承载的业务数据 |
| 消息端点 | Endpoint | 可以发送或接收消息的逻辑对象 |
| 消息地址 | Address | 用于描述消息目的地 |
| 消息主题 | Topic | 用于发布订阅的逻辑名称 |
| 订阅 | Subscription | 接收特定事件或数据的规则 |
| 会话 | Session | 一组相关通信交互的上下文 |
| 请求 | Request | 请求远端执行操作或返回信息 |
| 响应 | Response | 对请求的处理结果 |
| 投递 | Delivery | 消息向特定接收者的传输过程 |
| 消息队列 | Message Queue | 等待发送或处理的消息集合 |
| 投递策略 | Delivery Policy | 可靠性、优先级及过期策略 |
| 消息处理器 | Message Handler | 根据消息类型执行业务处理 |
| 消息存储 | Message Store | 对待发送、待确认消息进行有界存储 |

### 4.2 消息结构

<box border radius="lg" padding={3} gap={2}>
  <title size="md">UIM Message</title>
  {#each [
    ["Identity","消息 ID、协议版本、类型"],
    ["Addressing","源端点、目标地址"],
    ["Correlation","请求关联、会话及追踪 ID"],
    ["Temporal Context","生成时间、有效期"],
    ["Delivery Policy","优先级、可靠性、重传限制"],
    ["Security Context","认证、授权及完整性"],
    ["Payload Metadata","Schema、版本、编码"],
    ["Payload","实际业务数据"]
  ] as c}
    <row align="center" gap={2}>
      <box background="surface-secondary" radius="sm" width="114px" padding={2}>
        <text size="xs" weight="medium">{c[0]}</text>
      </box>
      <text size="sm">{c[1]}</text>
    </row>
  {/each}
</box>

消息信封负责公共通信语义，消息负载负责具体业务语义。

例如温度、湿度、GPS、资源申请及设备配置都可以使用相同的消息信封，但是具有不同的 Payload Schema。

---

## 5. 统一消息信封规范

### 5.1 标准消息结构

以下是一条设备温度观测上报消息的逻辑表示。

```json
{
  "protocol_version": "1.0",
  "message_id": "019b0000-0000-7000-8000-000000000001",
  "message_type": "capability.event",

  "source": {
    "device_id": "node-001",
    "endpoint": "temperature.01"
  },

  "destination": {
    "type": "topic",
    "value": "environment/temperature"
  },

  "correlation": {
    "request_id": null,
    "session_id": null
  },

  "time": {
    "clock_id": "clock.node-001",
    "clock_domain": "simulation",
    "epoch_id": "world-001",
    "created_at_ns": "1000000000",
    "ttl_ms": 60000
  },

  "delivery": {
    "priority": "normal",
    "reliability": "best_effort",
    "max_attempts": 1,
    "store_and_forward": false
  },

  "payload_schema": {
    "id": "uim.observation.temperature",
    "version": "1.0.0",
    "encoding": "cbor"
  },

  "payload": {
    "instance_id": "temperature.01",
    "temperature": 25.6,
    "unit": "Cel",
    "quality": "normal"
  }
}
```

这里使用 JSON 展示逻辑结构，实际传输不必携带完整的字段名称和字符串 ID，可以通过紧凑编码降低通信开销。

温度观测负载正式实现时应引用 UIM-SPEC-004 中定义的完整 Observation Schema，不再重复建立独立的观测模型。

### 5.2 消息字段定义

| 字段 | 必需性 | 说明 |
|---|---|---|
| `protocol_version` | 必需 | 消息协议版本 |
| `message_id` | 必需 | 全局唯一消息标识 |
| `message_type` | 必需 | 消息语义类型 |
| `source` | 必需 | 原始发送者身份及端点 |
| `destination` | 必需 | 逻辑目的地址 |
| `correlation` | 条件必需 | 请求响应及会话关联 |
| `time` | 必需 | 消息时间信息及有效期 |
| `delivery` | 必需 | 消息传输策略，可引用默认配置 |
| `payload_schema` | 条件必需 | 业务负载类型与版本 |
| `security` | 条件必需 | 安全协议所需上下文 |
| `payload` | 可选 | 实际业务数据 |
| `extensions` | 可选 | 兼容的扩展字段 |

必需字段可以通过安全会话上下文或已协商的协议配置进行隐式表达，但接收端必须能够无歧义地恢复其语义。

### 5.3 消息身份体系

每条消息必须具有唯一身份，用于：

- 消息去重。
- 请求响应匹配。
- 重传识别。
- 分布式日志追踪。
- 消息分片重组。
- 幂等执行及故障恢复。

建议支持两种消息 ID 生成方式。

| 方式 | 适用场景 |
|---|---|
| 128 位全局唯一 ID | 云端、网关、资源充足设备 |
| Device ID + Boot Epoch + Sequence | 资源有限的嵌入式设备 |

设备重启后必须避免重新生成仍可能存在于网络中的消息 ID。

消息重传应保留原始 Message ID；如果只是重新发送同一个业务操作，也应保留对应的业务操作 ID。

### 5.4 不可变字段与逐跳可变字段

这是消息层与路由层之间必须明确的边界。

| 字段类别 | 示例 | 修改权限 |
|---|---|---|
| 端到端不可变字段 | Message ID、Source、Payload、Schema | 原始发送者 |
| 业务关联字段 | Request ID、Operation ID | 原始发送者 |
| 网络逐跳字段 | 下一跳、Hop Limit、链路信息 | 网络路由层 |
| 投递状态字段 | 剩余重试次数、排队状态 | 对应投递管理器 |
| 本地观测字段 | 接收时间、RSSI | 接收节点本地记录 |

中继节点不得修改原始业务负载，也不得将自己替换为原始业务消息发送者。

网络逐跳信息应放在独立的 Network Header 或明确的可变传输扩展中，避免破坏端到端认证。

---

## 6. 统一消息类型体系

### 6.1 一级消息分类

| 消息分类 | 标识 | 用途 |
|---|---|---|
| 设备管理 | `device.*` | 设备注册、心跳、状态管理 |
| 能力管理 | `capability.*` | 能力发现、配置及调用 |
| 资源管理 | `resource.*` | 资源查询、申请及释放 |
| 能源管理 | `energy.*` | 能耗报告及能源事件 |
| 环境感知 | `environment.*` | 环境观测及空间数据 |
| 网络管理 | `network.*` | 网络相关控制信息 |
| 任务管理 | `task.*` | 任务发布、状态及结果 |
| 分布式协作 | `collaboration.*` | 多设备协同 |
| 安全管理 | `security.*` | 身份认证及权限信息 |
| 系统管理 | `system.*` | 时间同步、诊断、升级 |
| 通信管理 | `message.*` | 确认、错误及投递控制 |
| 扩展业务 | `application.*` | 第三方业务功能 |

### 6.2 首批标准消息目录

| 领域 | 标准消息类型 |
|---|---|
| Device | `announce`、`register`、`heartbeat`、`status` |
| Capability | `manifest`、`delta`、`query`、`invoke`、`configure`、`event` |
| Resource | `manifest`、`snapshot`、`query`、`request`、`grant`、`release` |
| Energy | `report`、`alert`、`policy` |
| Environment | `observation`、`query`、`estimate` |
| Task | `offer`、`accept`、`reject`、`status`、`result`、`cancel` |
| Message | `ack`、`error`、`receipt` |
| System | `time_sync`、`diagnostics`、`ota` |

之前规范中的 `CAPABILITY_MANIFEST`、`RESOURCE_SNAPSHOT` 等名称，可以作为对应逻辑消息类型的符号常量，不需要建立两套消息机制。

### 6.3 消息自描述与自动注册

继承 UIM 的设备能力自发现理念，消息类型也应该支持动态扩展。

每个能力提供者可以声明自己支持：

| 声明项 | 示例 |
|---|---|
| 可发送消息 | `sensor.temperature.event` |
| 可接收消息 | `sensor.temperature.sample_request` |
| 请求 Schema | 温度采样请求 |
| 响应 Schema | 温度观测数据 |
| 事件 Schema | 温度超限事件 |
| 权限要求 | `capability.invoke` |
| 默认可靠性 | `at_least_once` |

新能力接入后，其消息定义可以一并注册到 Message Registry，并通过能力清单向其他设备或平台公布支持的交互接口。

未知消息类型应通过 Schema 和版本校验进行处理，而不是要求所有设备都升级固件才能识别新增的业务消息。

资源受限的中继节点不必理解未知业务类型，只要其网络转发和安全策略允许，就可以转发相应数据包。

---

## 7. 统一逻辑寻址模型

传统网络主要使用 IP 地址或 MAC 地址，但 UIM 需要支持以设备、能力、服务和空间区域为目标的通信。

### 7.1 地址类型

| 地址类型 | 标识 | 说明 |
|---|---|---|
| 设备地址 | `device` | 指定唯一设备 |
| 能力实例地址 | `endpoint` | 指定设备上的某个能力实例 |
| 能力类型地址 | `capability` | 查找具备特定能力的设备 |
| 服务地址 | `service` | 查找能够提供某项服务的节点 |
| 设备组地址 | `group` | 向逻辑分组内设备发送消息 |
| 区域地址 | `region` | 向指定区域内的匹配设备发送消息 |
| 主题地址 | `topic` | 向符合订阅条件的节点发布事件 |
| 局部广播地址 | `local_broadcast` | 在受限网络范围内广播 |

### 7.2 设备身份与网络地址分离

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **Device ID：node-0001**
    <text size="xs">长期稳定的逻辑身份</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/><caption>地址解析</caption></box>
  <grid columns={2} gap={2}>
    {#each [["虚拟网络","sim-node:32"],["IPv6 网络","fd00::1234"],["BLE 网络","临时链路地址"],["Mesh 网络","区域节点地址"]] as c}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2} align="center">
          **{c[0]}**
          <caption>{c[1]}</caption>
        </box>
      </grid-item>
    {/each}
  </grid>
  <caption textAlign="center">同一设备改变网络接入方式或移动到其他区域时，逻辑身份保持不变。</caption>
</box>

Device ID 不应直接等于 IP 地址、MAC 地址或者无线协议节点编号。

设备可能具有多个通信接口，因此一个 Device ID 可以同时关联多个网络地址。

### 7.3 能力寻址

设备可以直接向指定能力实例发送请求：

```yaml
destination:
  type: endpoint
  device_id: node-001
  instance_id: temperature.01
```

也可以描述自己需要的能力，而不指定具体设备：

```yaml
destination:
  type: capability

  selector:
    capability_id: sensor.temperature
    version_range: ">=1.0.0 <2.0.0"

    scope:
      region_id: region-001
      max_hops: 5

    constraints:
      max_distance_m: 200
      min_battery_percent: 20
      max_data_age_ms: 10000

  resolution:
    mode: any
    limit: 1
```

能力寻址实际上包含两个步骤：

先通过能力目录解析出满足要求的候选设备，再向具体设备的能力端点发送消息。

这样可以避免让每一个中继节点都执行复杂的能力匹配逻辑。

### 7.4 多目标解析模式

| 模式 | 语义 |
|---|---|
| `one` | 指定一个明确目标 |
| `any` | 从符合条件的设备中选择一个 |
| `all` | 向有界范围内所有符合条件的目标投递 |
| `quorum` | 等待达到指定数量或比例的有效响应 |
| `best_k` | 选择评分最高的 K 个候选节点 |

`all` 不能理解为向整个全球网络广播。

所有多目标查询必须明确范围、目标数量上限、超时及响应汇聚策略。

对于可能产生实际副作用的命令，`any` 模式在首次执行对象不明确时，不能直接切换到其他设备重试，否则可能导致多个设备重复执行同一操作。

---

## 8. 标准通信交互模式

UIM 不应仅使用一种通信模式，而应为不同业务提供相应的交互语义。

<box border radius="xl" padding={3} gap={3}>
  {#each [
    ["单向通知","One-way",[[50,38,270,38]],"设备状态、普通遥测"],
    ["请求响应","Request / Response",[[50,26,270,26],[270,57,50,57]],"能力调用、资源查询"],
    ["发布订阅","Publish / Subscribe",[[50,40,160,40],[160,40,270,16],[160,40,270,64]],"环境观测、状态变化"],
    ["多目标查询","Query / Collect",[[50,40,270,16],[50,40,270,64],[270,24,50,48],[270,72,50,48]],"能力发现、区域资源查询"]
  ] as c}
    <box gap={1}>
      <row align="center">
        **{c[0]}**
        <spacer/>
        <caption>{c[1]}</caption>
      </row>
      <svg viewBox="0 0 320 84" width="100%" height="84px">
        <defs><marker id="msgmode" markerWidth="7" markerHeight="7" refX="6" refY="3" orient="auto"><path d="M0 0L6 3L0 6" stroke="#6f9f9a" strokeWidth="1.4" fill="none"/></marker></defs>
        {#each c[2] as l}<line x1={l[0]} y1={l[1]} x2={l[2]} y2={l[3]} stroke="#6f9f9a" strokeWidth="1.5" markerEnd="url(#msgmode)"/>{/each}
        <rect x="8" y="22" width="42" height="36" rx="5" fill="#6688b2"/>
        <text x="29" y="44" fill="white" textAnchor="middle" fontSize="10">A</text>
        {#if c[0]==="发布订阅"}
          <rect x="140" y="26" width="40" height="28" rx="4" fill="#d1a054"/>
          <text x="160" y="43" fill="white" textAnchor="middle" fontSize="9">目录</text>
        {/if}
        {#if c[0]==="发布订阅"||c[0]==="多目标查询"}
          {#each [[270,4,"B"],[270,52,"C"]] as n}
            <rect x={n[0]} y={n[1]} width="42" height="24" rx="4" fill="#329b81"/>
            <text x="291" y={n[1]+16} fill="white" textAnchor="middle" fontSize="10">{n[2]}</text>
          {/each}
        {:else}
          <rect x="270" y="15" width="42" height="51" rx="5" fill="#329b81"/>
          <text x="291" y="44" fill="white" textAnchor="middle" fontSize="10">B</text>
        {/if}
      </svg>
      <caption>适用：{c[3]}</caption>
    </box>
    <divider color="subtle"/>
  {/each}
</box>

### 8.1 单向消息

发送者只负责发布信息，不等待业务响应。

适用于周期性温湿度上报、普通设备状态及非关键事件。

### 8.2 请求响应

每个请求应具有请求 ID、业务操作 ID、截止时间和响应类型。

```yaml
message_type: capability.invoke

correlation:
  request_id: req-001
  operation_id: op-001

destination:
  type: endpoint
  device_id: node-002
  instance_id: humidity.01

payload:
  action: sample
  parameters: {}
```

响应示例：

```yaml
message_type: capability.result

correlation:
  request_id: req-001
  operation_id: op-001

payload:
  status: success
  result:
    humidity: 62.3
    unit: "%RH"
```

长时间运行的能力操作可以先返回 `accepted`，之后通过状态事件或结果消息报告执行结果。

### 8.3 发布订阅

设备可以发布某类事件，其他设备根据自身需求订阅。

例如：

```yaml
subscription:
  id: sub-001
  subscriber: node-003

  topic: environment/temperature

  filters:
    region_id: region-001
    minimum_value: 30

  delivery:
    reliability: best_effort
    min_interval_ms: 10000

  lease:
    ttl_ms: 3600000
```

订阅可以具有空间过滤、数据阈值、最小通知间隔、资源预算及有效期。

订阅不应该导致提供者无条件增加采样频率。只有授权、资源准入及能力策略允许时，才可以调整采样行为。

### 8.4 数据流与批量传输

对于 IMU、图像、点云、日志等连续数据，不能全部作为互不相关的独立消息处理。

建议预留：

| 模式 | 功能 |
|---|---|
| `stream.open` | 建立数据流 |
| `stream.data` | 传输带序列号的数据块 |
| `stream.credit` | 接收端授予传输额度 |
| `stream.close` | 正常结束数据流 |
| `stream.abort` | 异常中断 |

高带宽数据流不属于第一版低功耗网络的强制功能。设备需要根据通信能力自动协商是否支持数据流、最大速率及可用缓存。

---

## 9. 消息可靠性与端到端语义

并不是所有消息都需要可靠送达。

如果每一条温度数据都必须等待确认并多次重传，那么大量低功耗节点会因为确认消息和持续监听而消耗额外能源。

### 9.1 可靠性等级

| 等级 | 标识 | 语义 | 使用场景 |
|---|---|---|---|
| R0 | `best_effort` | 尽力投递，不保证送达 | 周期性环境数据 |
| R1 | `at_most_once` | 有界去重，不主动重复执行业务 | 可容忍丢失的通知 |
| R2 | `at_least_once` | 有界重试，允许出现重复消息 | 配置、资源同步 |
| R3 | `effect_once` | 通过持久化幂等机制保护业务副作用 | 资源分配、关键配置事务 |

这里的 R2 只是在网络恢复、目标可达且未超出截止时间等条件下提供重复投递机制，并不保证永久离线的设备最终收到消息。

R3 也不是通信协议能够无条件实现的绝对 Exactly Once。它需要业务操作具备幂等性，或者执行结果与去重记录具有可靠的事务边界。

对于无法原子化的真实物理操作，如果执行过程中发生断电，系统应返回结果未知状态并进行实际状态核查，而不是盲目重试。

### 9.2 分层确认机制

<box border radius="lg" padding={3}>
  <svg viewBox="0 0 340 335" width="100%">
    {#each [[42,"发送设备"],[170,"中继设备"],[298,"目标设备"]] as n}
      <rect x={n[0]-37} y="5" width="74" height="30" rx="5" fill="#66839b" fillOpacity=".17" stroke="#66839b"/>
      <text x={n[0]} y="24" textAnchor="middle" fontSize="11" fill="currentColor">{n[1]}</text>
      <line x1={n[0]} y1="35" x2={n[0]} y2="326" stroke="currentColor" opacity=".18" strokeDasharray="4 4"/>
    {/each}
    <defs><marker id="ackarr" markerWidth="6" markerHeight="6" refX="5" refY="3" orient="auto"><path d="M0 0L5 3L0 6" fill="none" stroke="#739a9a"/></marker></defs>
    {#each [
      [42,170,65,"1. 发送数据包"],
      [170,42,101,"2. 链路 ACK"],
      [170,298,137,"3. 转发数据包"],
      [298,170,173,"4. 链路 ACK"],
      [298,42,209,"5. 消息接收确认"],
      [298,42,251,"6. 业务受理确认"],
      [298,42,306,"7. 业务执行结果"]
    ] as l}
      <line x1={l[0]} y1={l[2]} x2={l[1]} y2={l[2]} stroke="#739a9a" strokeWidth="1.5" markerEnd="url(#ackarr)"/>
      <text x={(l[0]+l[1])/2} y={l[2]-7} textAnchor="middle" fontSize="10" fill="currentColor">{l[3]}</text>
    {/each}
    <rect x="254" y="261" width="84" height="25" rx="4" fill="#329b81" fillOpacity=".2"/>
    <text x="296" y="277" textAnchor="middle" fontSize="10" fill="currentColor">执行能力</text>
  </svg>
</box>

| 确认级别 | 含义 |
|---|---|
| Link ACK | 下一跳收到数据包 |
| Custody ACK | 中继接受有界缓存及后续转发责任 |
| Delivery ACK | 最终设备收到并接受消息信封 |
| Acceptance ACK | 目标业务模块接受执行请求 |
| Execution Result | 业务操作实际完成或失败 |

这些确认可以根据底层网络、可靠性配置及业务要求选择启用，不需要每条消息都执行全部确认过程。

**网关收到消息，不代表目标设备收到消息；目标设备收到消息，也不代表对应任务已经成功执行。**

云端管理台必须准确显示这些状态。

### 9.3 重传策略

可靠消息应支持：

- 最大重试次数和最大累计通信成本。
- 指数退避及随机抖动。
- 根据链路状态和目标休眠计划安排重试。
- 消息过期后停止重试。
- 网络拥塞时限制非关键重传。
- 达到能量预算上限时终止或延迟投递。

重传不应该无限持续，尤其不能因为单个失联节点导致整个网络长期产生额外流量。

---

## 10. 消息生命周期与状态机

### 10.1 发送端状态机

```mermaid
stateDiagram-v2
    [*] --> CREATED
    CREATED --> VALIDATED
    CREATED --> REJECTED
    VALIDATED --> QUEUED
    QUEUED --> SENDING
    SENDING --> WAIT_ACK
    SENDING --> SENT_UNCONFIRMED
    WAIT_ACK --> DELIVERED
    WAIT_ACK --> RETRY_PENDING
    RETRY_PENDING --> QUEUED
    WAIT_ACK --> FAILED
    QUEUED --> EXPIRED
    RETRY_PENDING --> EXPIRED
    QUEUED --> CANCELLED
    SENDING --> FAILED
    DELIVERED --> [*]
    SENT_UNCONFIRMED --> [*]
    REJECTED --> [*]
    EXPIRED --> [*]
    FAILED --> [*]
    CANCELLED --> [*]
```

| 状态 | 含义 |
|---|---|
| CREATED | 已创建消息 |
| VALIDATED | 通过 Schema、权限及资源初步检查 |
| QUEUED | 等待传输 |
| SENDING | 已交给网络或传输适配层 |
| WAIT_ACK | 等待相应级别的确认 |
| RETRY_PENDING | 等待下一次重试 |
| SENT_UNCONFIRMED | 已发送，但未确认最终送达 |
| DELIVERED | 已达到要求的投递确认级别 |
| FAILED | 投递失败或结果无法确认 |
| EXPIRED | 超过消息有效期 |
| REJECTED | 因权限、格式或资源限制被拒绝 |
| CANCELLED | 尚未发送的消息被取消 |

这里的消息状态属于某个接收目标对应的 Delivery 实例。

如果一条发布消息有十个订阅者，就可能存在十个不同的投递状态，不能用单个 DELIVERED 状态代表所有订阅者。

### 10.2 接收端处理状态机

```mermaid
flowchart TD
    A[接收消息] --> B{格式及安全校验}
    B -->|失败| C[拒绝或安全丢弃]
    B -->|通过| D{是否过期}
    D -->|是| E[丢弃过期消息]
    D -->|否| F{消息是否重复}
    F -->|是| G[复用已有处理状态]
    F -->|否| H{资源及权限检查}
    H -->|不满足| I[拒绝或延迟]
    H -->|满足| J[业务受理]
    J --> K[执行消息处理]
    K --> L[记录处理结果]
    L --> M[按策略返回结果]
```

接收端的业务执行状态应独立于发送端消息状态。

例如发送端已经超时，不意味着接收端正在执行的操作一定已经停止。涉及取消的业务需要独立的取消协议和结果确认。

---

## 11. 消息去重、幂等及顺序管理

### 11.1 去重机制

系统需要同时处理三种重复：

| 重复类型 | 原因 | 处理方式 |
|---|---|---|
| 网络包重复 | 路由变化、链路重传 | Packet ID、分片编号 |
| 消息重复 | 消息级超时重传 | Message ID |
| 业务操作重复 | 客户端重新发起同一操作 | Operation ID |

建议在资源受限设备上使用有界去重缓存，结合序列号窗口及消息有效期管理。

缓存的生命周期不能短于该消息可能被合法重传的时间窗口，否则过期的去重记录会导致再次执行业务。

### 11.2 业务幂等机制

以设备配置为例：

```yaml
message_type: capability.configure

correlation:
  operation_id: config-op-001

payload:
  instance_id: temperature.01

  expected_revision: 12
  target_revision: 13

  configuration:
    sample_interval_ms: 5000
```

设备收到同一配置操作多次时：

第一次执行，将配置版本从 12 更新到 13；之后收到重复操作，只返回已有执行结果，不再次修改配置。

如果设备当前版本不是预期版本，则返回版本冲突，由管理平台重新协调。

资源租约申请、任务分配及状态同步应采用相同的幂等设计原则。

### 11.3 消息顺序

UIM 默认不提供全网全局顺序。

| 顺序模式 | 适用范围 |
|---|---|
| Unordered | 普通遥测和独立事件 |
| Per Source | 同一发送设备的消息序列 |
| Per Stream | 同一数据流内部 |
| Per Entity | 同一配置对象或资源实例 |
| Causal | 有明确因果依赖的消息 |

对温度观测，可以根据采集时间和序列号处理乱序；对配置及资源状态，则应通过版本检查防止旧消息覆盖新状态。

不应该为普通环境数据引入昂贵的全局一致性协议。

---

## 12. 低功耗消息通信机制

低功耗不能只依靠无线芯片的休眠功能。消息协议本身也必须具备能源意识。

### 12.1 消息优先级

| 优先级 | 标识 | 示例 |
|---|---|---|
| P0 | Critical | 能源保护事件、关键状态告警 |
| P1 | Control | 配置命令、关键任务控制 |
| P2 | Interactive | 能力调用、资源查询 |
| P3 | Normal | 周期性环境观测 |
| P4 | Bulk | 批量日志、历史数据、升级数据 |

优先级必须经过权限检查，不能允许普通设备将所有消息标记为 Critical。

即便是 Critical 消息，也必须遵守设备物理安全限制。优先级不能成为绕过资源管理的手段。

### 12.2 消息调度策略

<box border radius="xl" padding={3} gap={2}>
  {#each [
    ["P0 Critical","#c06c62","关键告警"],
    ["P1 Control","#d0a04e","设备配置"],
    ["P2 Interactive","#6789b6","能力请求"],
    ["P3 Normal","#329b81","环境数据"],
    ["P4 Bulk","#8696a5","批量数据"]
  ] as q}
    <row align="center" gap={2}>
      <text size="xs" width="94px">{q[0]}</text>
      <box flex="1" direction="row" gap={1}>
        {#each Array.from({length:q[0].startsWith("P4")?6:q[0].startsWith("P3")?4:2},(_,i)=>i) as n}
          <box background={q[1]} height="22px" width="20px" radius="sm"/>
        {/each}
      </box>
      <caption>{q[2]}</caption>
    </row>
  {/each}
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **Message Scheduler**
    <text size="xs">优先级 · 截止时间 · 能量预算 · 公平性</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="surface-secondary" radius="md" padding={2} align="center">
    **Network Adapter**
  </box>
</box>

建议采用优先级队列结合加权公平调度、截止时间检查和令牌桶流量限制。

低优先级消息不能永久饥饿，但当能源不足或网络拥塞时，可以根据业务策略延迟、聚合或丢弃允许丢弃的消息。

### 12.3 消息资源需求

每次消息发送或转发都应该纳入 UIM-SPEC-003 的资源管理体系。

```yaml
message_resource_requirement:
  owner: message-001

  estimated:
    payload_bytes: 64
    encoded_bytes: 96
    tx_airtime_ms: 8
    rx_airtime_ms: 4
    energy_j: 0.001
    buffer_bytes: 128

  budget:
    max_total_energy_j: 0.005
    max_attempts: 3
```

以上数值为示例，不对应任何指定无线硬件。

发送节点和中继节点都需要对各自消耗的通信资源进行计量。消息最终失败也不能忽略已经发生的能耗。

### 12.4 低功耗优化方法

| 优化方法 | 目的 |
|---|---|
| 消息聚合 | 降低协议头及唤醒次数 |
| 增量同步 | 只发送发生变化的状态 |
| 字段压缩 | 缩小消息长度 |
| 状态摘要 | 避免频繁传输完整能力清单 |
| 事件触发 | 减少无效周期上报 |
| 延迟发送 | 集中处理非实时消息 |
| 区域过滤 | 限制消息传播范围 |
| 批量确认 | 降低确认消息数量 |
| 休眠协调 | 减少无效接收及重复发送 |
| 本地处理 | 避免所有数据经过云端 |

---

## 13. 休眠设备与异步消息通信

这是 UIM 低功耗网络必须解决的关键问题。

设备不能因为需要接受云端控制而始终保持无线接收器开启。

### 13.1 休眠通信模型

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={2} align="center">
    **云端 / 其他设备**
    <text size="xs">发送配置命令</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box border radius="md" padding={3} gap={2}>
    <row align="center">
      <icon name="router" size="xl"/>
      **代理节点 / 父节点**
    </row>
    <row align="center">
      <icon name="inbox" color="secondary"/>
      <caption>有界消息缓存</caption>
      <spacer/>
      {#each [1,2,3] as n}<box background="#6688b2" size="20px" radius="sm" align="center" justify="center"><text color="#ffffff" size="xs">{n}</text></box>{/each}
    </row>
  </box>
  <box align="center">
    <icon name="arrow-up-down" color="secondary"/>
    <caption>设备唤醒后主动获取待处理消息</caption>
  </box>
  <box background="surface-secondary" radius="md" padding={3} align="center">
    <icon name="battery-medium" size="2xl"/>
    **Sleepy Device**
    <caption>休眠 → 唤醒 → 获取消息 → 执行 → 休眠</caption>
  </box>
</box>

代理节点可以是父路由器、区域网关，也可以是经过授权的其他存储转发节点。

代理职责及选择机制由后续网络规范确定。代理节点不自动拥有解密或执行业务命令的权限。

### 13.2 休眠计划描述

```yaml
sleep_schedule:
  device_id: node-001

  mode: periodic_poll

  wake_interval_ms: 300000
  receive_window_ms: 200

  clock_uncertainty_ms: 100

  mailbox:
    enabled: true
    max_messages: 16
    max_bytes: 4096

  urgent_delivery:
    supported: false
```

如果设备每五分钟唤醒一次，那么普通远程命令可能需要等待接近五分钟才能送达。

平台应该根据设备声明的通信能力显示预计投递窗口，而不能承诺即时控制。

### 13.3 交互式休眠通信仿真

下面模拟休眠终端接收缓存消息的过程，观察休眠周期对消息延迟和功耗的影响。

{@body const [wakeInterval,setWakeInterval]=DIL.useState(60)}
{@body const [windowMs,setWindowMs]=DIL.useState(200)}
{@body const [arrival,setArrival]=DIL.useState(12)}
{@body const [messageTtl,setMessageTtl]=DIL.useState(120)}
{@body const nextWake=Math.ceil(arrival/wakeInterval)*wakeInterval}
{@body const wait=nextWake-arrival}
{@body const delivered=wait<messageTtl}
{@body const duty=Math.min(1,windowMs/1000/wakeInterval)}
{@body const avgPower=.025*(1-duty)+45*duty}
<card gap={3}>
  **UIM Sleepy Node Communication**
  <grid columns={3} gap={2}>
    <grid-item>
      <caption>等待下一次唤醒</caption>
      <title size="xl" tabularNums={true}>{wait} s</title>
    </grid-item>
    <grid-item>
      <caption>无线接收占空比</caption>
      <title size="xl" tabularNums={true}>{(duty*100).toFixed(3)}%</title>
    </grid-item>
    <grid-item>
      <caption>投递结果</caption>
      <title size="lg" color={delivered?"success":"danger"}>{delivered?"可尝试投递":"已过期"}</title>
    </grid-item>
  </grid>
  <svg viewBox="0 0 340 148" width="100%">
    <rect x="20" y="44" width="300" height="26" rx="3" fill="#8b9aa6" fillOpacity=".15"/>
    {#each [0,1,2,3] as i}
      <rect x={20+i*100-1} y="39" width="5" height="36" rx="2" fill="#329b81"/>
      <text x={20+i*100} y="90" textAnchor="middle" fontSize="9" fill="currentColor">{i*wakeInterval}s</text>
    {/each}
    <text x="170" y="60" fontSize="10" textAnchor="middle" fill="currentColor">SLEEP</text>
    {#if arrival<=wakeInterval*3}
      <line x1={20+arrival/wakeInterval*100} x2={20+arrival/wakeInterval*100} y1="16" y2="42" stroke="#d0a04e" strokeWidth="2"/>
      <circle cx={20+arrival/wakeInterval*100} cy="16" r="4" fill="#d0a04e"/>
      <text x={Math.max(43,Math.min(297,20+arrival/wakeInterval*100))} y="10" textAnchor="middle" fontSize="9" fill="currentColor">消息到达</text>
      <path d={`M${20+arrival/wakeInterval*100} 102V111H${20+Math.min(delivered?nextWake:arrival+messageTtl,wakeInterval*3)/wakeInterval*100}V102`} stroke={delivered?"#329b81":"#c66b62"} strokeWidth="1.5" fill="none"/>
      <text x={Math.max(42,Math.min(298,20+(arrival+Math.min(delivered?nextWake:arrival+messageTtl,wakeInterval*3))/2/wakeInterval*100))} y="129" fontSize="10" textAnchor="middle" fill="currentColor">{delivered?`缓存等待 ${wait}s`:"有效期结束"}</text>
    {/if}
  </svg>
  {#each [
    {l:"设备唤醒周期",v:wakeInterval,s:setWakeInterval,min:10,max:300,step:10,u:"s"},
    {l:"每次接收窗口",v:windowMs,s:setWindowMs,min:50,max:1000,step:50,u:"ms"},
    {l:"消息到达时间",v:arrival,s:setArrival,min:1,max:120,step:1,u:"s"},
    {l:"消息有效期",v:messageTtl,s:setMessageTtl,min:10,max:600,step:10,u:"s"}
  ] as c}
    <row align="center">
      <label>{c.l}</label>
      <spacer/>
      **{c.v} {c.u}**
    </row>
    <slider value={c.v} onChange={c.s} min={c.min} max={c.max} step={c.step}/>
  {/each}
  <divider/>
  <row align="center">
    <caption>休眠及周期监听平均功率</caption>
    <spacer/>
    <title size="lg" tabularNums={true}>{avgPower.toFixed(3)} mW</title>
  </row>
  <caption>假设休眠功率为 0.025mW、接收功率为 45mW。设备在周期边界轮询缓存，图中接收窗口进行了视觉放大。未模拟实际消息长度、唤醒开销、丢包、发送能耗和时钟漂移，因此仅用于展示延迟与功耗的关系。</caption>
</card>

### 13.4 离线缓存规则

代理节点需要遵守：

| 约束 | 处理原则 |
|---|---|
| 消息过期 | 自动删除，不再投递 |
| 缓存已满 | 按优先级和业务策略拒绝或淘汰 |
| 配置消息更新 | 允许合并可替代的期望状态 |
| 独立业务命令 | 不得擅自合并或覆盖 |
| 设备重新上线 | 按授权及有效期投递 |
| 设备更换父节点 | 缓存迁移或由发送者重新投递 |
| 代理节点故障 | 根据可靠性策略恢复或报告失败 |

对于离线时间很长、拓扑经常断开的网络，未来还可以增加 Store-Carry-Forward 模式：移动节点携带有界消息缓存，在重新接触目标网络后继续转发。

这使 UIM 不仅能够支持实时连接网络，也能够支持间歇连接网络。

---

## 14. 消息编码与紧凑传输

### 14.1 两层数据表示

建议采用如下方式管理消息定义。

| 层次 | 表示形式 | 用途 |
|---|---|---|
| 逻辑描述 | JSON / YAML | 规范、调试、配置、Schema |
| 线上编码 | CBOR 或协商后的紧凑二进制编码 | 低功耗通信 |

设备不应该在每次无线传输中携带完整的字符串类型名称、字段名称及长格式设备 ID。

### 14.2 紧凑编码机制

例如逻辑消息：

```json
{
  "message_type": "environment.observation",
  "device_id": "node-001",
  "capability_id": "sensor.temperature",
  "instance_id": "temperature.01",
  "value": 25.6,
  "unit": "Cel"
}
```

经过类型编号、设备地址上下文和字段映射后，可以表示为类似以下逻辑数组：

```text
[17, 32, 5, 1, 256]
```

最后一个数值使用 0.1°C 的定点表示。

实际映射规则必须由版本化的编码配置定义，包括单位、比例因子、编号作用域及兼容性处理。

不能让不同设备自行约定同一个数字代表不同能力类型。

### 14.3 消息字典

建议建立两级字典。

| 字典 | 职责 |
|---|---|
| Global Message Dictionary | 标准消息及常用能力编号 |
| Local Session Dictionary | 当前网络或会话中的临时编号 |

局部编号只能在其有效上下文中使用。跨区域转发时，网关需要恢复或安全映射其对应逻辑身份。

### 14.4 编码原则

- 支持定长及变长数据类型。
- 规定整数范围、字节顺序和浮点格式。
- 支持有界解码，防止恶意长度字段耗尽内存。
- 支持未知可选字段跳过。
- 不兼容的必需字段应明确拒绝。
- 编码结果不得依赖宿主机 C 结构体内存布局。
- 签名或摘要计算必须基于明确定义的字节表示。

第一版建议优先实现 CBOR，不同时开发多套完全独立的二进制编码器。

---

## 15. 消息分片、重组与聚合

不同无线网络的最大有效载荷不同，因此消息层必须能够适应底层通信限制。

### 15.1 消息分片结构

<box border radius="lg" padding={3} gap={2}>
  <box direction="row" gap={1} height="34px">
    <box background="#6688b2" width="23%" radius="sm" align="center" justify="center" theme="dark"><text size="xs">Header</text></box>
    <box background="#329b81" flex="1" radius="sm" align="center" justify="center" theme="dark"><text size="xs">Payload</text></box>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/><caption>分片</caption></box>
  <grid columns={3} gap={2}>
    {#each [1,2,3] as i}
      <grid-item>
        <box direction="row" height="27px" gap={1}>
          <box width="27%" background="#6688b2" radius="sm"/>
          <box flex="1" background="#329b81" radius="sm" align="center" justify="center" theme="dark"><text size="xs">#{i}</text></box>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/><caption>传输及重组</caption></box>
  <box direction="row" height="34px" gap={1}>
    <box background="#6688b2" width="23%" radius="sm" align="center" justify="center" theme="dark"><text size="xs">Header</text></box>
    <box background="#329b81" flex="1" radius="sm" align="center" justify="center" theme="dark"><text size="xs">完整消息</text></box>
  </box>
</box>

每个分片应能够关联原始消息身份，并包含分片位置、完整消息长度、必要的安全及重组上下文。

分片应支持乱序接收、有界重组缓存、重组超时及重复分片处理。

底层网络已经提供可靠分片时，消息层应尽可能复用，避免无必要的多层重复分片。

### 15.2 交互式消息传输开销估算

{@body const [payloadSize,setPayloadSize]=DIL.useState(256)}
{@body const [packetLimit,setPacketLimit]=DIL.useState(100)}
{@body const [headerSize,setHeaderSize]=DIL.useState(16)}
{@body const [fragmentHeader,setFragmentHeader]=DIL.useState(8)}
{@body const [hopCount,setHopCount]=DIL.useState(3)}
{@body const [lossRate,setLossRate]=DIL.useState(5)}
{@body const logicalSize=payloadSize+headerSize}
{@body const fragments=logicalSize<=packetLimit?1:Math.ceil(logicalSize/(packetLimit-fragmentHeader))}
{@body const wireBytes=logicalSize+(fragments===1?0:fragments*fragmentHeader)}
{@body const attempts=fragments*hopCount}
{@body const expectedBytes=wireBytes*hopCount/(1-lossRate/100)}
{@body const successNoRetry=Math.pow(1-lossRate/100,attempts)*100}
<card gap={3}>
  **UIM Message Overhead Simulator**
  <grid columns={2} gap={2}>
    <grid-item>
      <caption>每跳数据包数量</caption>
      <title size="2xl">{fragments}</title>
    </grid-item>
    <grid-item>
      <caption>预计全路径传输量</caption>
      <title size="2xl" tabularNums={true}>{expectedBytes.toFixed(0)} B</title>
    </grid-item>
    <grid-item>
      <caption>单跳编码效率</caption>
      <title size="xl" tabularNums={true}>{(payloadSize/wireBytes*100).toFixed(1)}%</title>
    </grid-item>
    <grid-item>
      <caption>无重试完整送达概率</caption>
      <title size="xl" tabularNums={true}>{successNoRetry.toFixed(1)}%</title>
    </grid-item>
  </grid>
  <box direction="row" height="24px" gap={0} radius="sm" clip={true}>
    <box background="#329b81" width={`${payloadSize/wireBytes*100}%`}/>
    <box background="#6688b2" width={`${headerSize/wireBytes*100}%`}/>
    <box background="#d0a04e" width={`${(wireBytes-logicalSize)/wireBytes*100}%`}/>
  </box>
  <row wrap="wrap" gap={3}>
    {#each [["#329b81","业务负载"],["#6688b2","消息头"],["#d0a04e","分片头"]] as c}
      <row align="center" gap={1}><box background={c[0]} size="9px" radius="sm"/><caption>{c[1]}</caption></row>
    {/each}
  </row>
  {#each [
    {l:"业务数据长度",v:payloadSize,s:setPayloadSize,min:16,max:2048,step:16,u:"B"},
    {l:"每包可用空间",v:packetLimit,s:setPacketLimit,min:32,max:240,step:4,u:"B"},
    {l:"消息信封长度",v:headerSize,s:setHeaderSize,min:8,max:40,step:4,u:"B"},
    {l:"分片头长度",v:fragmentHeader,s:setFragmentHeader,min:4,max:16,step:4,u:"B"},
    {l:"网络传输跳数",v:hopCount,s:setHopCount,min:1,max:10,step:1,u:"跳"},
    {l:"单包每跳丢失率",v:lossRate,s:setLossRate,min:0,max:30,step:1,u:"%"}
  ] as c}
    <row align="center">
      <label>{c.l}</label>
      <spacer/>
      **{c.v} {c.u}**
    </row>
    <slider value={c.v} onChange={c.s} min={c.min} max={c.max} step={c.step}/>
  {/each}
  <caption>假设各跳及各包独立丢失，每跳采用理想的逐包重试。预计传输量以无限重试的数学期望计算，不代表正式协议允许无限重试。未计入物理帧头、ACK、安全封装、路由控制及碰撞开销。</caption>
</card>

这个模型说明：在多跳网络中，大消息、过多分片以及较高丢包率会迅速增加通信成本。

因此系统应优先采用紧凑消息和合理的数据聚合，而不是单纯依赖重传提高可靠性。

### 15.3 消息聚合

多个观测值可以组合到一个消息中发送：

```yaml
message_type: environment.observation_batch

payload:
  observations:
    - type: sensor.temperature
      time_offset_ms: 0
      value: 25.6

    - type: sensor.humidity
      time_offset_ms: 10
      value: 62.3

    - type: system.battery
      time_offset_ms: 20
      value: 85
```

聚合时必须保留每条观测的身份、时间、来源和必要的数据质量信息。共同字段可以通过批次上下文共享。

聚合不能超过最早到期消息的截止时间，也不能延迟需要立即处理的关键事件。

---

## 16. 消息流量控制与网络规模扩展

UIM 的长期目标是持续扩展设备数量，因此消息协议必须从设计阶段避免全网通信开销随设备数量急剧增长。

### 16.1 分层消息传播

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center">
    **全局消息服务**
    <text size="xs">跨区域消息 · 全局索引 · 云端控制</text>
  </box>
  <box align="center">
    <icon name="arrow-up-down" color="secondary"/>
    <caption>按需转发及区域摘要</caption>
  </box>
  <grid columns={2} gap={2}>
    {#each ["区域 A","区域 B"] as r}
      <grid-item>
        <box border radius="lg" padding={2} gap={2}>
          <box background="#167c80" theme="dark" radius="md" padding={2} align="center">
            **{r}**
            <text size="xs">区域消息代理</text>
          </box>
          <svg viewBox="0 0 160 100" width="100%">
            <g stroke="#739a9a" strokeWidth="1.3" opacity=".6" fill="none">
              <path d="M80 10L30 45L80 87L130 45L80 10 M30 45H130 M80 10V87"/>
            </g>
            {#each [[80,10],[30,45],[130,45],[80,87],[80,45]] as n}
              <circle cx={n[0]} cy={n[1]} r="8" fill="#329b81"/>
              <circle cx={n[0]} cy={n[1]} r="2.5" fill="white"/>
            {/each}
          </svg>
          <caption textAlign="center">区域内自主通信</caption>
        </box>
      </grid-item>
    {/each}
  </grid>
  <caption>区域内消息优先在区域内处理，不需要全部经过全局消息服务。</caption>
</box>

逻辑上应支持以下传播范围：

| 范围 | 说明 |
|---|---|
| Local | 设备内部不同能力间通信 |
| Neighbor | 直接邻居设备 |
| Mesh | 当前局部 Mesh 网络 |
| Region | 指定区域内设备 |
| Inter-region | 多区域间通信 |
| Global | 全局授权范围内的逻辑服务 |

区域代理是可选的网络组织角色，不要求每个区域始终依赖固定中心。

### 16.2 流量保护机制

| 机制 | 职责 |
|---|---|
| Rate Limiting | 限制单位时间消息数量 |
| Token Bucket | 控制平均流量及突发流量 |
| Backpressure | 接收资源不足时通知发送者降低速率 |
| Hop Limit | 限制消息网络传播跳数 |
| Deadline | 限制消息生命周期 |
| Fan-out Limit | 限制多目标传播规模 |
| Queue Quota | 限制不同业务占用的缓存 |
| Congestion Control | 根据网络负载调整发送策略 |
| Admission Control | 检查通信资源及能源预算 |

### 16.3 大规模网络流量估算

以下模型用于分析设备数量、上报周期和平均跳数对网络整体数据量的影响。

{@body const [networkNodes,setNetworkNodes]=DIL.useState(10000)}
{@body const [reportInterval,setReportInterval]=DIL.useState(60)}
{@body const [encodedSize,setEncodedSize]=DIL.useState(80)}
{@body const [meanHops,setMeanHops]=DIL.useState(3)}
{@body const [aggregateRatio,setAggregateRatio]=DIL.useState(0)}
{@body const messagesPerSec=networkNodes/reportInterval}
{@body const sourceRate=messagesPerSec*encodedSize*8}
{@body const meshRate=sourceRate*(1-aggregateRatio/100)*meanHops}
{@body const humanRate=v=>v>=1000000?(v/1000000).toFixed(2)+" Mbps":v>=1000?(v/1000).toFixed(2)+" kbps":v.toFixed(1)+" bps"}
<card gap={3}>
  **UIM Network Traffic Estimator**
  <grid columns={2} gap={3}>
    <grid-item>
      <caption>业务消息产生速率</caption>
      <title size="xl">{messagesPerSec.toFixed(1)} 条/s</title>
    </grid-item>
    <grid-item>
      <caption>源消息总数据速率</caption>
      <title size="xl">{humanRate(sourceRate)}</title>
    </grid-item>
    <grid-item>
      <caption>网络累计转发速率</caption>
      <title size="xl">{humanRate(meshRate)}</title>
    </grid-item>
    <grid-item>
      <caption>每日累计传输量</caption>
      <title size="xl">{(meshRate/8*86400/1e9).toFixed(2)} GB</title>
    </grid-item>
  </grid>
  {#each [
    {l:"设备数量",v:networkNodes,s:setNetworkNodes,min:100,max:100000,step:100,u:"台"},
    {l:"数据上报周期",v:reportInterval,s:setReportInterval,min:10,max:3600,step:10,u:"s"},
    {l:"单条编码消息长度",v:encodedSize,s:setEncodedSize,min:20,max:512,step:4,u:"B"},
    {l:"平均传输跳数",v:meanHops,s:setMeanHops,min:1,max:10,step:1,u:"跳"},
    {l:"假设路径上的平均数据削减比例",v:aggregateRatio,s:setAggregateRatio,min:0,max:80,step:5,u:"%"}
  ] as c}
    <row align="center">
      <label>{c.l}</label>
      <spacer/>
      **{c.v.toLocaleString()} {c.u}**
    </row>
    <slider value={c.v} onChange={c.s} min={c.min} max={c.max} step={c.step}/>
  {/each}
  <text weight="medium" size="sm">不同上报周期下的累计传输速率</text>
  {#each [10,30,60,300,600] as p}
    <row align="center" gap={2}>
      <caption>{p}s</caption>
      <box flex="1" height="17px">
        <box background="#329b81" height="17px" width={`${10/p*100}%`} radius="sm"/>
      </box>
      <text size="xs" tabularNums={true}>{humanRate(networkNodes/p*encodedSize*8*meanHops*(1-aggregateRatio/100))}</text>
    </row>
  {/each}
  <caption>这是整个网络各跳传输量之和，不是单个信道所需带宽。假设设备均匀上报，且数据削减比例为路径加权平均值；未计入 ACK、重传、路由控制及无线帧开销，也未分析网关附近的局部拥塞。</caption>
</card>

这个估算可以作为后续规模仿真的输入。

实际系统需要进一步验证网络局部热点、无线信道竞争、不同区域负载及网关出口容量。

**无限扩展的关键不是无限提高单个网络的吞吐量，而是限制每个局部网络的通信规模，使整个系统能够通过增加区域持续扩展。**

---

## 17. 消息时间与有效期管理

继承 UIM-SPEC-004 的统一时间模型。

### 17.1 时间信息分类

| 时间属性 | 用途 |
|---|---|
| `created_at` | 消息创建时间 |
| `phenomenon_time` | 业务观测实际发生时间 |
| `sent_at` | 消息发送时间 |
| `received_at` | 本节点接收时间 |
| `deadline` | 业务执行截止时间 |
| `ttl` | 消息允许存在的时间 |
| `queue_age` | 消息在本地缓存的时长 |

设备可能没有高精度统一时钟，因此不能直接使用两个设备的本地单调时钟计算消息延迟。

### 17.2 消息有效期与跳数限制

需要区分：

| 参数 | 含义 |
|---|---|
| TTL | 消息有效时间 |
| Hop Limit | 最大网络传播跳数 |
| Max Attempts | 最大投递尝试次数 |
| Max Queue Age | 单个节点允许的最大缓存时间 |
| Execution Deadline | 业务完成截止时间 |

这些参数相互独立。

例如一条消息只能存活 60 秒、最多经过 5 跳，并且最多尝试发送 3 次。

没有同步时钟的网络，可以采用可信的逐跳剩余有效期扣减机制，记录本地缓存和可估计的传输时间。

对于严格的业务截止时间，如果接收者无法确认时间转换误差是否满足要求，应当拒绝执行或请求重新确认，而不是假设消息仍然有效。

---

## 18. 消息安全模型

消息通信是 UIM 所有远程能力调用及设备控制的入口，因此安全机制不能等到最后再添加。

### 18.1 安全职责划分

| 安全机制 | 目标 |
|---|---|
| 身份认证 | 确认消息来自哪个设备 |
| 完整性保护 | 防止消息被非法修改 |
| 加密保护 | 防止未授权节点读取负载 |
| 授权检查 | 确认发送者是否有权访问目标能力 |
| 防重放 | 防止历史有效消息被再次利用 |
| 隔离机制 | 防止跨组织、跨世界的非法消息访问 |
| 资源防护 | 防止消息洪泛及缓存耗尽 |
| 密钥管理 | 支持凭据更新、撤销及设备退出 |

### 18.2 端到端安全与逐跳安全

<box border radius="lg" padding={3} gap={2}>
  <svg viewBox="0 0 340 145" width="100%">
    <path d="M37 50Q170 -14 303 50" stroke="#329b81" strokeWidth="2" fill="none"/>
    <text x="170" y="16" textAnchor="middle" fill="#329b81" fontSize="11" fontWeight="600">端到端认证与加密</text>
    {#each [37,126,215,303] as x,i}
      <rect x={x-26} y="50" width="52" height="44" rx="6" fill={i===0||i===3?"#329b81":"#6688b2"}/>
      <text x={x} y="69" textAnchor="middle" fontSize="10" fill="white">{i===0?"发送端":i===3?"目标端":"中继"}</text>
      <text x={x} y="82" textAnchor="middle" fontSize="8" fill="white">{["A","B","C","D"][i]}</text>
    {/each}
    {#each [[63,100],[152,189],[241,277]] as l}
      <path d={`M${l[0]} 72H${l[1]}`} stroke="#d0a04e" strokeWidth="2.5"/>
      <path d={`M${l[1]-5} 68L${l[1]} 72L${l[1]-5} 76`} stroke="#d0a04e" strokeWidth="1.5" fill="none"/>
    {/each}
    <text x="170" y="122" textAnchor="middle" fill="currentColor" fontSize="10">逐跳链路安全与路由验证</text>
  </svg>
  <caption>中继可以读取完成转发所需的必要网络信息，但不必拥有业务负载的解密权限。</caption>
</box>

安全机制必须支持：

- 消息原始来源身份不可被中继替换。
- 目标设备本地检查具体能力操作权限。
- 云端权限不能绕过设备资源保护及硬件安全边界。
- 消息认证与网络路由信息分别保护。
- 防重放状态能够处理设备重启及序列号回绕。
- 未知消息 Schema 只能作为有界数据进行解析，不直接执行其中的代码。

建议采用成熟的密码库、认证加密方案和标准安全协议，不自行设计密码算法。

具体设备身份、密钥体系、信任建立、设备入网认证将在 UIM-SPEC-008 安全与信任模型规范中进一步定义。

---

## 19. 标准通信接口契约

继续采用 C ABI，以支持 Linux、MCU、RTOS 及仿真运行环境。

### 19.1 Message Runtime 接口

```c
typedef struct uim_message_runtime uim_message_runtime_t;
typedef struct uim_message uim_message_t;
typedef struct uim_send_options uim_send_options_t;
typedef struct uim_delivery_handle uim_delivery_handle_t;
typedef struct uim_delivery_status uim_delivery_status_t;

int uim_message_send(
    uim_message_runtime_t *runtime,
    const uim_message_t *message,
    const uim_send_options_t *options,
    uim_delivery_handle_t *out
);

int uim_message_receive(
    uim_message_runtime_t *runtime,
    const uint8_t *data,
    size_t length
);

int uim_message_get_status(
    uim_message_runtime_t *runtime,
    const uim_delivery_handle_t *handle,
    uim_delivery_status_t *out
);

int uim_message_cancel(
    uim_message_runtime_t *runtime,
    const uim_delivery_handle_t *handle
);

int uim_message_poll(
    uim_message_runtime_t *runtime,
    uint64_t now_ns
);
```

`uim_message_send()` 返回成功表示消息已被本地运行时接受，不表示已经送达目标设备。

`uim_message_cancel()` 只能取消仍受本地运行时控制的投递，不能撤销已经发生的远端物理操作。

### 19.2 消息类型及处理器注册接口

```c
typedef struct uim_message_descriptor
    uim_message_descriptor_t;

typedef struct uim_message_context
    uim_message_context_t;

typedef int (*uim_message_handler_t)(
    void *ctx,
    const uim_message_t *message,
    const uim_message_context_t *context
);

int uim_message_register_type(
    uim_message_runtime_t *runtime,
    const uim_message_descriptor_t *descriptor
);

int uim_message_register_handler(
    uim_message_runtime_t *runtime,
    uint32_t message_type,
    uim_message_handler_t handler,
    void *context
);
```

能力提供者可以在自动发现及注册过程中，同时注册相应消息处理器。

因此增加一个新的能力，不需要修改 Message Runtime 的核心消息分发代码。

### 19.3 发布订阅接口

```c
typedef struct uim_subscription uim_subscription_t;
typedef struct uim_subscription_handle
    uim_subscription_handle_t;

typedef struct uim_topic uim_topic_t;

int uim_message_publish(
    uim_message_runtime_t *runtime,
    const uim_topic_t *topic,
    const uim_message_t *message
);

int uim_message_subscribe(
    uim_message_runtime_t *runtime,
    const uim_subscription_t *subscription,
    uim_subscription_handle_t *out
);

int uim_message_unsubscribe(
    uim_message_runtime_t *runtime,
    const uim_subscription_handle_t *handle
);
```

订阅注册成功与远端订阅传播完成是不同状态，需要通过异步事件反馈。

### 19.4 网络传输适配接口

```c
typedef struct uim_network_address
    uim_network_address_t;

typedef struct uim_network_packet
    uim_network_packet_t;

typedef struct uim_transport_info
    uim_transport_info_t;

typedef struct {
    uint32_t abi_version;
    size_t struct_size;

    int (*initialize)(void *ctx);

    int (*send_packet)(
        void *ctx,
        const uim_network_address_t *destination,
        const uim_network_packet_t *packet
    );

    int (*get_transport_info)(
        void *ctx,
        uim_transport_info_t *out
    );

    int (*set_power_mode)(
        void *ctx,
        uint32_t mode
    );

    int (*deinitialize)(void *ctx);

} uim_transport_ops_t;
```

Transport Info 至少应包含：

| 属性 | 说明 |
|---|---|
| `max_payload_bytes` | 最大有效载荷 |
| `supported_address_types` | 支持的网络地址类型 |
| `supports_multicast` | 是否支持组播 |
| `supports_link_ack` | 是否提供链路确认 |
| `supports_sleep` | 是否支持休眠 |
| `estimated_bitrate` | 估计传输速率 |
| `energy_profile_id` | 对应能耗模型 |
| `max_tx_queue` | 最大传输队列容量 |

### 19.5 强制接口约束

| 编号 | 接口要求 |
|---|---|
| MSG-API-001 | 每个设备具有独立消息运行时上下文 |
| MSG-API-002 | 发送及接收支持异步处理 |
| MSG-API-003 | 不使用宿主机时间作为仿真时间 |
| MSG-API-004 | 所有队列及缓冲区具有明确上限 |
| MSG-API-005 | 消息类型支持独立版本管理 |
| MSG-API-006 | 网络接口支持运行时能力查询 |
| MSG-API-007 | 重复消息必须按照幂等策略处理 |
| MSG-API-008 | 接收回调的内存所有权必须明确 |
| MSG-API-009 | 网络资源申请纳入 Resource Manager |
| MSG-API-010 | 发送结果与业务执行结果独立 |
| MSG-API-011 | 未知消息不得造成运行时异常退出 |
| MSG-API-012 | 设备核心代码不得直接调用具体无线驱动 |

以上是初步 ABI 语义设计，正式实现时还需要补充结构体定义、回调接口、生命周期、并发模型及内存所有权约束。

### 19.6 标准错误码

| 错误码 | 说明 |
|---|---|
| `UIM_ERR_MESSAGE_INVALID` | 消息格式无效 |
| `UIM_ERR_MESSAGE_EXPIRED` | 消息已经过期 |
| `UIM_ERR_MESSAGE_TOO_LARGE` | 超出支持的消息长度 |
| `UIM_ERR_UNKNOWN_MESSAGE_TYPE` | 不支持的消息类型 |
| `UIM_ERR_SCHEMA_MISMATCH` | 数据契约不兼容 |
| `UIM_ERR_QUEUE_FULL` | 消息队列已满 |
| `UIM_ERR_ADDRESS_UNRESOLVED` | 无法解析逻辑地址 |
| `UIM_ERR_NO_ROUTE` | 网络无可用路由 |
| `UIM_ERR_DELIVERY_TIMEOUT` | 投递超时 |
| `UIM_ERR_REASSEMBLY_TIMEOUT` | 分片重组超时 |
| `UIM_ERR_AUTHENTICATION` | 消息认证失败 |
| `UIM_ERR_REPLAY_DETECTED` | 检测到重放消息 |
| `UIM_ERR_RATE_LIMITED` | 超出流量限制 |
| `UIM_ERR_ENERGY_BUDGET` | 超出能源预算 |
| `UIM_ERR_OUTCOME_UNKNOWN` | 无法确认远端业务执行结果 |

---

## 20. 仿真通信与真实通信统一适配

UIM 仿真平台不能通过直接调用其他虚拟设备的方法来替代真实消息通信。

否则设备之间的时延、丢包、休眠、路由变化和通信能耗都无法得到有效验证。

### 20.1 统一通信架构

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center">
    **UIM Device Runtime**
    <text size="xs">Capability · Resource · Local World · Message</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <box border radius="md" padding={2} align="center">
    **Network / Transport API**
  </box>
  <grid columns={2} gap={2}>
    <grid-item>
      <box border radius="lg" padding={2} gap={2}>
        <box background="#167c80" theme="dark" radius="md" padding={2} align="center">Simulation Adapter</box>
        {#each ["虚拟无线信道","虚拟数据包队列","传输延迟与丢包","虚拟休眠接收窗口","通信能耗事件","虚拟时钟"] as c}
          <box background="surface-secondary" radius="sm" padding={2} align="center"><text size="xs">{c}</text></box>
        {/each}
      </box>
    </grid-item>
    <grid-item>
      <box border radius="lg" padding={2} gap={2}>
        <box background="#946b3c" theme="dark" radius="md" padding={2} align="center">Hardware Adapter</box>
        {#each ["真实无线驱动","硬件发送队列","真实接收及链路状态","实际电源管理","电流测量及能耗估计","系统单调时钟"] as c}
          <box background="surface-secondary" radius="sm" padding={2} align="center"><text size="xs">{c}</text></box>
        {/each}
      </box>
    </grid-item>
  </grid>
  <caption textAlign="center">两个适配层提供相同的通信语义，设备核心运行时保持一致。</caption>
</box>

### 20.2 分级通信仿真

| 等级 | 仿真内容 | 应用场景 |
|---|---|---|
| COM0 | 理想消息投递 | 单元测试及业务逻辑 |
| COM1 | 延迟、丢包、队列、带宽限制 | 第一版网络仿真 |
| COM2 | 多跳、休眠、竞争、分片及能耗 | 完整 Mesh 行为验证 |
| COM3 | 专业无线协议及物理传播 | 高精度网络性能分析 |
| COM4 | 真实硬件通信与虚拟网络互联 | HIL 及虚实混合测试 |

第一版应优先实现 COM0、COM1 和 COM2 的必要子集，不急于集成全部无线协议。

### 20.3 消息仿真事件

仿真引擎应支持以下离散事件：

| 事件 | 含义 |
|---|---|
| `MESSAGE_CREATED` | 创建业务消息 |
| `MESSAGE_QUEUED` | 消息进入发送队列 |
| `PACKET_TX_START` | 开始发送数据包 |
| `PACKET_TX_END` | 发送结束 |
| `PACKET_RX_START` | 接收开始 |
| `PACKET_RX_END` | 接收结束 |
| `PACKET_DROPPED` | 数据包丢失 |
| `MESSAGE_REASSEMBLED` | 分片重组完成 |
| `ACK_RECEIVED` | 收到确认 |
| `RETRY_SCHEDULED` | 安排重试 |
| `MESSAGE_EXPIRED` | 消息过期 |
| `DEVICE_WAKEUP` | 设备唤醒 |
| `DEVICE_SLEEP` | 设备进入休眠 |
| `MESSAGE_DELIVERED` | 消息完成投递 |
| `HANDLER_COMPLETED` | 业务处理完成 |

发送和接收事件应同时驱动 UIM-SPEC-003 的无线模块功耗状态机，避免网络模型和能源模型各自计算一套相互矛盾的通信能耗。

### 20.4 可交互多跳消息仿真原型

以下模拟一个包含源设备、多个中继节点和目标设备的小型网络。可以关闭中继节点、改变通信半径，观察可用消息路径。

{@body const meshNodes=[{id:"A",x:35,y:155},{id:"B",x:105,y:70},{id:"C",x:210,y:70},{id:"D",x:105,y:240},{id:"E",x:210,y:240},{id:"F",x:300,y:155},{id:"G",x:410,y:155}]}
{@body const [disabledNodes,setDisabledNodes]=DIL.useState([])}
{@body const [radioRange,setRadioRange]=DIL.useState(130)}
{@body const [hopLatency,setHopLatency]=DIL.useState(20)}
{@body const [packetLoss,setPacketLoss]=DIL.useState(5)}
{@body const [maxTries,setMaxTries]=DIL.useState("1")}
{@body const meshLinks=meshNodes.flatMap((a,i)=>meshNodes.slice(i+1).filter(b=>!disabledNodes.includes(a.id)&&!disabledNodes.includes(b.id)&&Math.hypot(a.x-b.x,a.y-b.y)<=radioRange).map(b=>[a.id,b.id]))}
{@body const path=(()=>{let q=[["A"]];let seen=new Set(["A"]);while(q.length){const p=q.shift();const a=p[p.length-1];if(a==="G")return p;for(const l of meshLinks){const b=l[0]===a?l[1]:l[1]===a?l[0]:null;if(b&&!seen.has(b)){seen.add(b);q.push([...p,b])}}}return []})()}
{@body const hops=Math.max(0,path.length-1)}
{@body const pLoss=packetLoss/100}
{@body const pathReliability=hops?Math.pow(1-Math.pow(pLoss,Number(maxTries)),hops):0}
{@body const linkInPath=(a,b)=>path.some((n,i)=>i>0&&((n===a&&path[i-1]===b)||(n===b&&path[i-1]===a)))}
<card gap={3}>
  <row align="center">
    <icon name="network" size="lg"/>
    **UIM Multi-hop Message Simulator**
  </row>
  <grid columns={3} gap={2}>
    <grid-item>
      <caption>路径跳数</caption>
      <title size="xl">{path.length?hops:"—"}</title>
    </grid-item>
    <grid-item>
      <caption>无重试基础时延</caption>
      <title size="xl">{path.length?`${hops*hopLatency} ms`:"—"}</title>
    </grid-item>
    <grid-item>
      <caption>模型送达概率</caption>
      <title size="xl" color={path.length?"success":"danger"}>{(pathReliability*100).toFixed(1)}%</title>
    </grid-item>
  </grid>
  <box background="#122333" theme="dark" radius="lg" padding={1}>
    <svg viewBox="0 0 445 300" width="100%">
      <defs><pattern id="meshgrid005" width="25" height="25" patternUnits="userSpaceOnUse"><path d="M25 0H0V25" fill="none" stroke="#638199" opacity=".15" strokeWidth=".7"/></pattern></defs>
      <rect width="445" height="300" fill="url(#meshgrid005)"/>
      {#each meshLinks as l}
        <line x1={meshNodes.find(n=>n.id===l[0]).x} y1={meshNodes.find(n=>n.id===l[0]).y} x2={meshNodes.find(n=>n.id===l[1]).x} y2={meshNodes.find(n=>n.id===l[1]).y} stroke={linkInPath(l[0],l[1])?"#59d2a5":"#68879b"} strokeWidth={linkInPath(l[0],l[1])?3:1} strokeDasharray={linkInPath(l[0],l[1])?"none":"5 4"}/>
      {/each}
      {#each meshNodes as n}
        <circle cx={n.x} cy={n.y} r="17" fill={disabledNodes.includes(n.id)?"#ba6264":n.id==="A"?"#568fc9":n.id==="G"?"#987cc7":path.includes(n.id)?"#329b81":"#657a8b"}/>
        <text x={n.x} y={n.y+4} textAnchor="middle" fontSize="12" fontWeight="600" fill="white">{n.id}</text>
        {#if disabledNodes.includes(n.id)}<path d={`M${n.x-10} ${n.y-10}l20 20m-20 0l20 -20`} stroke="white" strokeWidth="1.4"/>{/if}
        <text x={n.x} y={n.y+33} fontSize="9" textAnchor="middle" fill="#c4d4df">{n.id==="A"?"发送端":n.id==="G"?"接收端":disabledNodes.includes(n.id)?"离线":"路由节点"}</text>
      {/each}
    </svg>
  </box>
  <row align="center" wrap="wrap">
    <caption>当前路径：</caption>
    {#if path.length}
      {#each path as n,i}
        <box background="surface-secondary" radius="sm" padding={1}><text size="sm" weight="medium">{n}</text></box>
        {#if i<path.length-1}<icon name="arrow-right" color="secondary" size="xs"/>{/if}
      {/each}
    {:else}
      <text color="danger" weight="medium">目标不可达</text>
    {/if}
  </row>
  <label>中继节点状态（取消勾选模拟故障）</label>
  <grid columns={5} gap={1}>
    {#each ["B","C","D","E","F"] as n}
      <grid-item>
        <checkbox checked={!disabledNodes.includes(n)} onChange={v=>setDisabledNodes(old=>v?old.filter(x=>x!==n):[...old,n])}>{n}</checkbox>
      </grid-item>
    {/each}
  </grid>
  <row align="center">
    <label>抽象通信半径</label><spacer/> **{radioRange} m**
  </row>
  <slider value={radioRange} onChange={setRadioRange} min={80} max={220} step={5}/>
  <row align="center">
    <label>每跳基础时延</label><spacer/> **{hopLatency} ms**
  </row>
  <slider value={hopLatency} onChange={setHopLatency} min={5} max={100} step={5}/>
  <row align="center">
    <label>单次传输丢包概率</label><spacer/> **{packetLoss}%**
  </row>
  <slider value={packetLoss} onChange={setPacketLoss} min={0} max={50} step={1}/>
  <label>每跳最多发送次数（含首次）</label>
  <segmented-control value={maxTries} onChange={setMaxTries} options={[{"label":"1 次","value":"1"},{"label":"2 次","value":"2"},{"label":"3 次","value":"3"}]}/>
  <button block color="secondary" variant="outline" onClick={()=>{setDisabledNodes([]);setRadioRange(130);setHopLatency(20);setPacketLoss(5);setMaxTries("1")}}>重置网络场景</button>
  <caption>采用距离连通图和最少跳数路径，假设单包传输独立丢失。未实际运行分布式路由协议，也未计算路由收敛、ACK 丢失、重试时延及信道竞争。</caption>
</card>

这个原型主要用于验证消息语义与网络拓扑分离的设计思想。正式网络仿真中，每个节点必须依据自己掌握的邻居及路由信息进行转发，而不是通过仿真引擎直接获取全局最短路径。

---

## 21. 云端管理平台消息接入

云端平台应当作为 UIM 网络中的授权服务端点，而不是设备之间所有通信的必经节点。

### 21.1 云端功能

| 模块 | 职责 |
|---|---|
| Message Gateway | UIM 与云端消息协议桥接 |
| Schema Registry | 消息类型及 Schema 管理 |
| Message Broker | 云端发布订阅 |
| Device Registry | 设备身份及端点注册 |
| Capability Directory | 能力查询及逻辑寻址解析 |
| Command Manager | 命令投递状态及结果跟踪 |
| Offline Mailbox | 离线设备消息缓存 |
| Message Trace | 消息链路追踪及诊断 |
| Traffic Monitor | 消息速率、丢包和拥塞监控 |

云端可采用 MQTT、HTTPS 等成熟通信机制，但设备内部不应强制依赖云端使用的协议。

### 21.2 管理台消息状态可视化

例如云端向休眠设备发送温度采样周期配置：

<box border radius="lg" padding={3} gap={2}>
  <row align="center">
    **Command：config-op-001**
    <spacer/>
    <badge color="warning">等待设备唤醒</badge>
  </row>
  <caption>目标：node-001 / temperature.01</caption>
  <caption>采样周期：1000ms → 5000ms</caption>
  <divider/>
  {#each [
    ["check-circle","命令创建","Schema 与权限检查通过","success"],
    ["check-circle","网关接收","已进入代理缓存","success"],
    ["clock","目标设备接收","等待下一次唤醒","warning"],
    ["circle","配置应用","尚未执行","tertiary"],
    ["circle","状态反馈","尚未收到结果","tertiary"]
  ] as s}
    <row align="start" gap={2}>
      <icon name={s[0]} color={s[3]} size="lg"/>
      <box flex="1" gap={1}>
        **{s[1]}**
        <caption>{s[2]}</caption>
      </box>
    </row>
  {/each}
  <caption>管理台状态设计示例，并非实际设备运行结果。</caption>
</box>

管理台不得把“网关已接收”直接显示为“设备配置成功”。

---

## 22. 软件工程目录规划

```text
uim/
├── core/
│   ├── device/
│   ├── capability/
│   ├── resource/
│   ├── energy/
│   ├── spatial/
│   ├── observation/
│   ├── local_world/
│   │
│   ├── messaging/
│   │   ├── envelope/
│   │   ├── registry/
│   │   ├── addressing/
│   │   ├── resolution/
│   │   ├── codec/
│   │   ├── dispatcher/
│   │   ├── request_response/
│   │   ├── pubsub/
│   │   ├── delivery/
│   │   ├── reliability/
│   │   ├── deduplication/
│   │   ├── idempotency/
│   │   ├── queue/
│   │   ├── scheduler/
│   │   ├── fragmentation/
│   │   ├── aggregation/
│   │   ├── mailbox/
│   │   ├── flow_control/
│   │   └── security/
│   │
│   └── network/
│       ├── interface/
│       └── transport/
│
├── providers/
│   ├── simulation/
│   │   └── transport/
│   └── hardware/
│       └── transport/
│
├── simulator/
│   ├── engine/
│   ├── world/
│   ├── environment/
│   ├── energy/
│   └── communication/
│       ├── channel/
│       ├── packet/
│       ├── latency/
│       ├── packet_loss/
│       ├── sleep/
│       ├── queue/
│       └── metrics/
│
├── specifications/
│   ├── schemas/
│   │   ├── message.schema.json
│   │   ├── address.schema.json
│   │   ├── delivery_policy.schema.json
│   │   ├── subscription.schema.json
│   │   ├── fragment.schema.json
│   │   └── transport_info.schema.json
│   └── registry/
│       └── messages/
│           ├── device/
│           ├── capability/
│           ├── resource/
│           ├── environment/
│           └── system/
│
├── cloud/
│   ├── message_gateway/
│   ├── message_broker/
│   ├── command_manager/
│   └── message_trace/
│
└── tests/
    ├── messaging/
    ├── codec/
    ├── addressing/
    ├── reliability/
    ├── fragmentation/
    ├── security/
    └── communication_simulation/
```

以上为逻辑模块规划，第一版可以将多个相关模块合并实现，不需要将每个目录都建设成独立软件库。

必须建立以下代码依赖约束：

```text
Capability → Message API
Message Runtime → Network API
Network Runtime → Transport API
Transport Adapter → Hardware / Simulator
```

禁止能力模块直接依赖真实无线驱动，也禁止虚拟设备通过仿真世界对象直接向其他设备注入业务数据。

---

## 23. 第一阶段仿真验证场景

延续之前的 UIM-SCENARIO-001 区域环境感知网络。

| 场景编号 | 测试场景 | 验证内容 |
|---|---|---|
| MSG-SIM-001 | 设备直接通信 | 基础消息编解码及投递 |
| MSG-SIM-002 | 多跳消息传输 | 消息语义不受路由跳数影响 |
| MSG-SIM-003 | 温湿度采集请求 | 请求响应及能力调用 |
| MSG-SIM-004 | 环境事件订阅 | 发布订阅及事件过滤 |
| MSG-SIM-005 | 能力自动上报 | Manifest 和 Delta 消息 |
| MSG-SIM-006 | 资源状态同步 | Snapshot 版本及有效期 |
| MSG-SIM-007 | 设备周期休眠 | 异步缓存及唤醒投递 |
| MSG-SIM-008 | 消息随机丢失 | 重试及超时处理 |
| MSG-SIM-009 | 重复消息 | 去重和业务幂等 |
| MSG-SIM-010 | 消息乱序 | 版本及顺序控制 |
| MSG-SIM-011 | 大消息传输 | 分片、乱序重组及缺片处理 |
| MSG-SIM-012 | 网络拥塞 | 队列限制及背压 |
| MSG-SIM-013 | 中继节点失效 | 网络层恢复后的消息投递 |
| MSG-SIM-014 | 消息过期 | 禁止执行过期业务命令 |
| MSG-SIM-015 | 低电量节点 | 消息能源预算检查 |
| MSG-SIM-016 | 云端离线 | 区域内消息正常交换 |
| MSG-SIM-017 | 非授权能力调用 | 身份及权限检查 |
| MSG-SIM-018 | 恶意消息输入 | 防止解析异常及内存耗尽 |
| MSG-SIM-019 | 大规模同时上报 | 流量限制及消息调度 |
| MSG-SIM-020 | 虚实混合通信 | 统一通信接口适配 |

---

## 24. 正式验收标准

### 24.1 功能验收

| 编号 | 验收要求 |
|---|---|
| MSG-AC-001 | 支持统一消息信封及版本化 Schema |
| MSG-AC-002 | 新增业务消息无需修改通信核心 |
| MSG-AC-003 | 设备身份与网络地址独立 |
| MSG-AC-004 | 支持设备、能力、分组、区域及主题寻址 |
| MSG-AC-005 | 支持单向、请求响应及发布订阅 |
| MSG-AC-006 | 支持异步消息发送和接收 |
| MSG-AC-007 | 支持可配置的消息可靠性 |
| MSG-AC-008 | 区分发送、送达、受理及执行结果 |
| MSG-AC-009 | 支持消息去重和业务幂等 |
| MSG-AC-010 | 支持消息过期、重试及取消 |
| MSG-AC-011 | 支持休眠设备有界消息缓存 |
| MSG-AC-012 | 支持消息分片、重组及聚合 |
| MSG-AC-013 | 支持紧凑二进制编码 |
| MSG-AC-014 | 支持队列优先级及流量限制 |
| MSG-AC-015 | 通信活动纳入设备能耗账本 |
| MSG-AC-016 | 支持能力及资源清单同步 |
| MSG-AC-017 | 云端离线不影响本地通信 |
| MSG-AC-018 | 支持消息认证、授权及防重放 |
| MSG-AC-019 | 支持消息链路追踪及结果诊断 |
| MSG-AC-020 | 支持仿真与真实通信适配 |
| MSG-AC-021 | 不同仿真节点消息状态独立 |
| MSG-AC-022 | 支持确定性消息事件回放 |
| MSG-AC-023 | 未知及非法消息不会导致设备崩溃 |

### 24.2 量化验收目标

| 指标 | 初步目标 |
|---|---|
| 消息身份冲突 | 指定测试集中 0 次 |
| 幂等操作重复提交 | 0 次 |
| 非授权消息成功执行 | 0 次 |
| 过期命令开始执行 | 0 次 |
| 消息缓存超额分配 | 0 次 |
| 消息资源泄漏 | 0 |
| 跨设备消息状态污染 | 0 次 |
| 无故障理想模型送达率 | 100% |
| 编解码往返一致性 | 核心测试通过率 100% |
| 分片乱序重组正确率 | 完整有效分片测试通过率 100% |
| 消息仿真确定性 | 相同场景、种子及版本下通过 |
| 第一版逻辑仿真规模 | ≥100 个设备 |
| 扩展版逻辑仿真规模 | ≥10,000 个设备 |
| 核心自动化验收通过率 | 100% |
| 真实网络送达率及 P95 时延 | 按具体协议和工作负载定义 |
| MCU 消息运行时内存占用 | 待目标硬件及配置确定 |

这些是候选验收目标，不代表已经实现或实测的结果。

其中真实网络的送达率不能脱离设备密度、通信频率、无线环境、跳数及功耗预算单独定义。

---

## 25. 第一阶段研发优先级

{@body const msgTasks=[
["统一消息信封及 Schema","P0"],
["消息类型注册及处理器","P0"],
["消息 ID 与逻辑地址","P0"],
["基础消息编码与解码","P0"],
["异步发送及接收接口","P0"],
["请求响应及关联机制","P0"],
["基础发布订阅","P0"],
["消息队列及优先级","P0"],
["超时及有效期管理","P0"],
["消息去重及业务幂等","P0"],
["能力及资源清单消息","P0"],
["虚拟通信适配器","P0"],
["通信能耗计量","P0"],
["消息解析安全及资源限制","P0"],
["消息日志与链路追踪","P0"],
["休眠设备消息缓存","P1"],
["消息分片及重组","P1"],
["能力及区域逻辑寻址","P1"],
["消息聚合与增量同步","P1"],
["可靠性及重试优化","P1"],
["背压及拥塞控制","P1"],
["端到端安全协议集成","P1"],
["跨区域消息通信","P2"],
["间歇网络存储转发","P2"],
["数据流传输机制","P2"],
["真实无线网络适配","P2"],
["大规模分布式消息优化","P2"]]}
{@body const [msgFilter,setMsgFilter]=DIL.useState("all")}
{@body const [msgDone,setMsgDone]=DIL.useState([])}
<card gap={3}>
  <row align="center">
    **UIM-SPEC-005 研发任务清单**
    <spacer/>
    <caption>{msgDone.length} / {msgTasks.length}</caption>
  </row>
  <grid columns={3} gap={2}>
    {#each ["P0","P1","P2"] as p}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2}>
          <caption>{p} {p==="P0"?"基础":p==="P1"?"扩展":"高级"}</caption>
          <title size="2xl">{msgTasks.filter(x=>x[1]===p).length}</title>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box background="surface-tertiary" height="7px" radius="full" clip={true}>
    <box background="#329b81" height="7px" width={`${msgDone.length/msgTasks.length*100}%`}/>
  </box>
  <segmented-control value={msgFilter} onChange={setMsgFilter} options={[{"label":"全部","value":"all"},{"label":"P0","value":"P0"},{"label":"P1","value":"P1"},{"label":"P2","value":"P2"}]}/>
  {#each msgTasks.filter(t=>msgFilter==="all"||t[1]===msgFilter) as t}
    <row align="center">
      <checkbox checked={msgDone.includes(t[0])} onChange={v=>setMsgDone(old=>v?[...old,t[0]]:old.filter(x=>x!==t[0]))}>{t[0]}</checkbox>
      <spacer/>
      <caption>{t[1]}</caption>
    </row>
    <divider color="subtle"/>
  {/each}
  <button block color="secondary" variant="outline" onClick={()=>GenUI.copy(msgTasks.map(t=>`- [${msgDone.includes(t[0])?"x":" "}] ${t[1]} ${t[0]}`).join("\n"))}><icon name="copy" size="sm"/> 复制研发清单</button>
  <caption>当前为研发规划，尚未实现。端到端安全协议集成虽然列为 P1，但真实网络控制功能启用前必须完成必要的安全验证。</caption>
</card>

---

## 26. 子规范及架构决策

### 26.1 子规范划分

| 编号 | 规范名称 |
|---|---|
| UIM-SPEC-005-01 | 统一消息信封及领域模型规范 |
| UIM-SPEC-005-02 | 消息类型与注册机制规范 |
| UIM-SPEC-005-03 | 逻辑寻址与能力寻址规范 |
| UIM-SPEC-005-04 | 请求响应与发布订阅规范 |
| UIM-SPEC-005-05 | 消息可靠性与生命周期规范 |
| UIM-SPEC-005-06 | 消息去重、幂等及顺序规范 |
| UIM-SPEC-005-07 | 低功耗消息调度规范 |
| UIM-SPEC-005-08 | 休眠设备及离线消息规范 |
| UIM-SPEC-005-09 | 消息编码、分片与聚合规范 |
| UIM-SPEC-005-10 | 消息流量及拥塞控制规范 |
| UIM-SPEC-005-11 | 消息安全及接口契约 |
| UIM-SPEC-005-12 | 消息仿真及验收规范 |

### 26.2 核心架构决策 ADR

| ADR 编号 | 决策 |
|---|---|
| ADR-MSG-001 | 消息语义与网络路由、物理传输分离 |
| ADR-MSG-002 | Device ID 与网络地址分离 |
| ADR-MSG-003 | 消息类型支持自动注册及版本化 |
| ADR-MSG-004 | 能力寻址先解析候选设备再投递 |
| ADR-MSG-005 | 通信采用异步消息模型 |
| ADR-MSG-006 | 可靠性根据业务需求配置 |
| ADR-MSG-007 | 消息投递与业务执行结果分离 |
| ADR-MSG-008 | 使用业务操作 ID 实现幂等保护 |
| ADR-MSG-009 | 不提供默认的全网全局消息顺序 |
| ADR-MSG-010 | 休眠设备采用有界异步缓存 |
| ADR-MSG-011 | 消息收发及转发纳入能耗账本 |
| ADR-MSG-012 | 消息采用逻辑 Schema 与线上编码分离 |
| ADR-MSG-013 | 消息传播范围及目标数量必须受限 |
| ADR-MSG-014 | 端到端消息安全与逐跳安全分离 |
| ADR-MSG-015 | 仿真通信和真实通信共用核心运行时 |
| ADR-MSG-016 | 禁止仿真设备绕过消息层直接访问其他设备 |

上述 ADR 均属于本次提出的候选设计决策，尚未正式冻结。特别是可靠性等级、CBOR 编码配置、分片机制、缓存策略及安全封装需要在后续详细设计中进一步评审。

---

## 27. UIM 核心模型设计进度

<card gap={3}>
  <grid columns={3} gap={2}>
    <grid-item>
      <caption>核心领域模型</caption>
      <title size="2xl">10</title>
    </grid-item>
    <grid-item>
      <caption>已有专项草案</caption>
      <title size="2xl" color="success">5</title>
    </grid-item>
    <grid-item>
      <caption>正式冻结</caption>
      <title size="2xl">0</title>
    </grid-item>
  </grid>
  <box background="surface-tertiary" height="8px" radius="full" clip={true}>
    <box background="#329b81" height="8px" width="50%"/>
  </box>
  {#each [
    ["Device","设备模型","V0.2 草案",true],
    ["Capability","能力模型","V0.2 草案",true],
    ["Resource","资源与能耗模型","V0.1 草案",true],
    ["Environment","环境与空间模型","V0.1 草案",true],
    ["Message","统一消息模型","V0.1 草案",true],
    ["Network","网络与路由模型","下一步",false],
    ["Task","任务模型","待设计",false],
    ["Collaboration","分布式协作模型","待设计",false],
    ["Security","安全与信任模型","待设计",false],
    ["Simulation","仿真模型","待详细设计",false]
  ] as s}
    <row align="center" gap={2}>
      <icon name={s[3]?"check-circle":s[2]==="下一步"?"circle-dot":"circle"} color={s[3]?"success":s[2]==="下一步"?"info":"tertiary"} size="sm"/>
      <box flex="1" gap="1px">
        <text weight="medium" size="sm">{s[1]}</text>
        <caption>{s[0]}</caption>
      </box>
      <text size="xs" color={s[3]?"success":s[2]==="下一步"?"info":"secondary"}>{s[2]}</text>
    </row>
    <divider color="subtle"/>
  {/each}
  <caption>50% 表示已有专项设计草案的模型占比，不代表整体工程完成率。</caption>
</card>

目前已经形成五个相互关联的核心领域模型，但尚未生成完整的机器可校验 Schema、可编译接口及实际测试工程。

后续应当统一整理这些规范中的身份类型、时间戳、版本号、资源单位、事件信封及错误码，形成一套共享的基础数据契约，避免不同规范之间重复定义或产生冲突。

---

## 28. 下一步：UIM-SPEC-006 网络与路由模型规范

接下来将进入整个项目最关键的基础设施设计之一：**如何让大量低功耗、不断移动、能力不同、资源不同的设备自主形成一个持续扩展的网络。**

<box border radius="xl" padding={3} gap={2}>
  <svg viewBox="0 0 360 265" width="100%">
    <ellipse cx="85" cy="85" rx="80" ry="76" fill="#329b81" fillOpacity=".05" stroke="#329b81" strokeDasharray="5 4" strokeOpacity=".6"/>
    <ellipse cx="275" cy="85" rx="80" ry="76" fill="#6688b2" fillOpacity=".05" stroke="#6688b2" strokeDasharray="5 4" strokeOpacity=".6"/>
    <ellipse cx="180" cy="205" rx="85" ry="55" fill="#bca06a" fillOpacity=".05" stroke="#bca06a" strokeDasharray="5 4" strokeOpacity=".7"/>
    {#each [[45,45,85,75],[45,110,85,75],[85,75,125,42],[85,75,125,115],[45,110,125,115],[235,45,275,75],[235,110,275,75],[275,75,315,45],[275,75,315,110],[235,110,315,110],[130,180,180,195],[180,195,230,180],[130,225,180,195],[180,195,230,225]] as l}
      <line x1={l[0]} y1={l[1]} x2={l[2]} y2={l[3]} stroke="#829ba3" strokeWidth="1.4" opacity=".65"/>
    {/each}
    <path d="M125 42Q180 9 235 45 M125 115L130 180 M235 110L230 180" fill="none" stroke="#329b81" strokeWidth="2.5" strokeDasharray="5 4"/>
    {#each [[45,45],[45,110],[125,42],[125,115],[235,45],[235,110],[315,45],[315,110],[130,180],[230,180],[130,225],[230,225]] as n}
      <circle cx={n[0]} cy={n[1]} r="6" fill="#329b81"/>
    {/each}
    {#each [[85,75],[275,75],[180,195]] as n}
      <rect x={n[0]-9} y={n[1]-9} width="18" height="18" rx="4" fill="#6688b2"/>
    {/each}
    <path d="M145 145Q180 115 215 145" fill="none" stroke="#9b7ec1" strokeWidth="1.5" strokeDasharray="4 4"/>
    <path d="M180 124L190 141H170Z" fill="#9b7ec1"/>
    <g fill="currentColor" fontSize="11" textAnchor="middle">
      <text x="85" y="18">局部网络 A</text>
      <text x="275" y="18">局部网络 B</text>
      <text x="180" y="253">局部网络 C</text>
      <text x="180" y="157" fontSize="10">移动节点</text>
    </g>
  </svg>
  <caption>分层、自组织、动态拓扑网络设计构想。</caption>
</box>

下一份规范重点解决：

| 技术领域 | 核心问题 |
|---|---|
| 网络自组织 | 设备如何自动发现邻居并加入网络 |
| 网络身份 | 如何管理网络、区域、节点及临时地址 |
| 动态路由 | 如何在不断变化的拓扑中寻找可用路径 |
| 能量感知路由 | 如何避免低电量设备被过度使用 |
| 节点角色 | 如何动态承担路由、终端及网关职责 |
| 休眠协调 | 如何让低功耗节点参与网络通信 |
| 移动设备 | 如何处理高速移动带来的链路变化 |
| 网络分区 | 网络断开后如何继续局部自治 |
| 网络融合 | 不同局部网络相遇后如何安全互联 |
| 多通信介质 | 如何统一支持各种无线及有线网络 |
| 无限扩展 | 如何通过分层路由限制局部状态规模 |
| 网络仿真 | 如何验证连通性、收敛速度、吞吐及能耗 |

<card gap={3}>
  <title size="lg">UIM-SPEC-006 网络与路由模型规范</title>
  重点建立一个支持移动节点、低功耗终端、动态路由、网络分区与融合、无中心自治、多通信介质适配及海量设备扩展的网络模型。

  <button block onClick={()=>GenUI.issueNewTurn("开始设计 UIM-SPEC-006 网络与路由模型规范，继承 UIM-SPEC-002 至 UIM-SPEC-005，重点设计设备自动组网、邻居发现、动态网络拓扑、节点角色、自适应路由、能量感知路由、休眠通信、移动设备、网络分区与融合、间歇连接网络、多通信介质、分层扩展、虚实统一网络适配、路由算法接口、状态机及验收标准。要求优先考虑低功耗、分布式自治、无固定中心及可持续扩展，避免锁定特定无线协议。")}>开始设计网络与路由模型</button>
</card>

至此，UIM 的基础运行体系已经逐渐形成：

**设备承载能力，资源支撑能力，环境提供感知对象，消息连接不同设备的能力，而网络负责让这些能力在不断变化的物理世界中持续保持连接。**