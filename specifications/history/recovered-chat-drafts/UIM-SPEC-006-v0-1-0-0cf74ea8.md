# UIM-SPEC-006 网络与路由模型规范

| 文档属性 | 内容 |
|---|---|
| 文档编号 | UIM-SPEC-006 |
| 文档版本 | V0.1.0 |
| 文档状态 | 初始设计，待评审 |
| 所属项目 | UIM 万物互联 |
| 前置规范 | UIM-SPEC-002 统一设备与能力模型 |
| 前置规范 | UIM-SPEC-003 统一资源与能耗模型 |
| 前置规范 | UIM-SPEC-004 统一环境与空间模型 |
| 前置规范 | UIM-SPEC-005 统一消息通信规范 |
| 适用范围 | 固定设备、移动设备、无人设备集群、虚拟设备、真实设备 |
| 核心目标 | 低功耗、自组织、自适应路由、分布式自治、持续横向扩展 |

## 1. 设计背景与目标

之前已经建立了 UIM 的五个基础领域模型。

| 模型 | 核心问题 |
|---|---|
| Device | 设备是谁？ |
| Capability | 设备能够做什么？ |
| Resource | 设备能够承担多少工作？ |
| Environment | 设备处于什么样的世界？ |
| Message | 设备之间如何交换信息？ |
| **Network** | **设备如何在不断变化的世界中建立并维持连接？** |

网络是整个 UIM 系统的基础设施，但不能成为系统能力扩展的限制。

传统物联网通常采用设备连接网关、网关连接云端的中心化结构。UIM 则需要支持更加灵活的网络形态：

- 设备可以独立建立网络，不依赖云端。
- 设备可以发现附近节点，并动态形成多跳连接。
- 设备可以根据自身能源和资源状态承担网络职责。
- 网络能够适应设备移动、休眠、退出和故障。
- 多个独立网络可以在满足信任条件时互联。
- 网络暂时断开时，设备仍然能够维持局部自治。
- 不同通信介质可以共同组成一个逻辑网络。
- 不需要重新设计整个系统，就可以不断增加新的设备和网络区域。

**UIM 的目标不是建立一个无限大的单一 Mesh 网络，而是建立一个能够持续生长、分裂、融合和扩展的网络体系。**

## 2. 网络总体形态

<box border radius="xl" padding={3} gap={2}>
  <svg viewBox="0 0 360 350" width="100%">
    <rect x="104" y="5" width="152" height="42" rx="9" fill="#244a73"/>
    <text x="180" y="23" fontSize="11" textAnchor="middle" fill="white" fontWeight="600">云端管理平台</text>
    <text x="180" y="37" fontSize="9" textAnchor="middle" fill="#c2d7ec">可选连接 · 非网络中心</text>
    <path d="M150 47L85 89 M210 47L275 89" stroke="#6688b2" strokeDasharray="5 4" strokeWidth="1.4" fill="none"/>
    {#each [[85,155,79,77,"区域 A","#329b81"],[275,155,79,77,"区域 B","#6688b2"],[180,287,103,55,"独立自治网络 C","#b69a65"]] as r}
      <ellipse cx={r[0]} cy={r[1]} rx={r[2]} ry={r[3]} stroke={r[5]} strokeDasharray="5 4" fill={r[5]} fillOpacity=".06" strokeOpacity=".7"/>
      <text x={r[0]} y={r[1]+r[3]-9} textAnchor="middle" fontSize="10" fill="currentColor">{r[4]}</text>
    {/each}
    {#each [[35,140,85,105],[85,105,135,140],[35,140,45,192],[45,192,125,192],[125,192,135,140],[85,105,125,192],[225,140,275,105],[275,105,325,140],[225,140,235,192],[235,192,315,192],[315,192,325,140],[275,105,315,192],[110,278,180,253],[180,253,250,278],[110,278,150,312],[150,312,210,312],[210,312,250,278],[180,253,210,312]] as l}
      <line x1={l[0]} y1={l[1]} x2={l[2]} y2={l[3]} stroke="#789b9e" strokeWidth="1.5"/>
    {/each}
    <path d="M135 140L225 140" stroke="#329b81" strokeWidth="2.5" strokeDasharray="6 4"/>
    <text x="180" y="130" textAnchor="middle" fill="currentColor" fontSize="9">跨网互联</text>
    <path d="M125 192Q150 215 180 253 M235 192Q210 215 180 253" stroke="#967abf" strokeWidth="1.8" strokeDasharray="4 5" fill="none"/>
    <path d="M180 202L190 220H170Z" fill="#967abf"/>
    <text x="180" y="232" textAnchor="middle" fill="currentColor" fontSize="9">移动节点 / 间歇连接</text>
    {#each [[85,105],[275,105]] as p}
      <rect x={p[0]-10} y={p[1]-10} width="20" height="20" rx="4" fill="#4e8abd"/>
    {/each}
    {#each [[135,140],[125,192],[225,140],[235,192],[180,253],[110,278],[250,278]] as p}
      <circle cx={p[0]} cy={p[1]} r="8" fill="#d2a354"/>
      <circle cx={p[0]} cy={p[1]} r="2.5" fill="white"/>
    {/each}
    {#each [[35,140],[45,192],[325,140],[315,192],[150,312],[210,312]] as p}
      <circle cx={p[0]} cy={p[1]} r="6" fill="#329b81"/>
    {/each}
  </svg>
  <row wrap="wrap" justify="center" gap={3}>
    {#each [["#329b81","低功耗终端"],["#d2a354","动态路由节点"],["#4e8abd","网关节点"],["#967abf","移动节点"]] as l}
      <row align="center" gap={1}>
        <box size="9px" radius="sm" background={l[0]}/>
        <caption>{l[1]}</caption>
      </row>
    {/each}
  </row>
  <caption textAlign="center">UIM 分布式网络总体架构示意</caption>
</box>

这种网络形态具有三个重要特征：

**第一，无固定中心。** 网关可以提供额外的跨网通信能力，但网关离线不应导致区域内所有设备停止通信。

**第二，动态角色。** 路由节点、终端节点、网关节点不是永久固定的设备类型，而是由设备能力、资源和本地策略共同决定的网络职责。

**第三，分层自治。** 每个局部网络能够独立运行，不需要任何一台普通设备维护全网所有节点的路由信息。

---

## 3. 核心设计原则

| 编号 | 原则 | 规范要求 |
|---|---|---|
| NP-001 | 自组织 | 设备能够自主发现邻居及建立网络 |
| NP-002 | 无固定中心 | 区域内部通信不得强制依赖云端或固定主节点 |
| NP-003 | 硬件无关 | 网络核心不直接依赖特定无线芯片 |
| NP-004 | 协议可替换 | 支持不同路由协议及通信介质 |
| NP-005 | 能量感知 | 路由、发现和网络角色必须考虑能源预算 |
| NP-006 | 动态拓扑 | 支持设备移动、休眠、故障及恢复 |
| NP-007 | 局部知识 | 普通节点只使用自身能够合法获取的网络信息 |
| NP-008 | 自适应 | 根据网络状态动态调整通信和路由策略 |
| NP-009 | 分层扩展 | 路由状态、控制消息和缓存规模必须有界 |
| NP-010 | 分区自治 | 网络断开时允许各分区独立运行 |
| NP-011 | 安全融合 | 网络互联必须经过身份及信任检查 |
| NP-012 | 间歇通信 | 支持非持续连接环境中的存储转发 |
| NP-013 | 虚实统一 | 仿真和真实网络共用核心网络运行时 |
| NP-014 | 资源约束 | 网络活动必须纳入资源及能耗管理 |
| NP-015 | 故障隔离 | 单个节点故障不得导致无关网络整体失效 |
| NP-016 | 可观测性 | 网络状态、路由决策和异常原因可追踪 |
| NP-017 | 有限收敛 | 路由控制开销和恢复过程必须受到限制 |

其中 NP-007 特别重要。

仿真引擎可以知道所有设备的真实位置、全网拓扑和理论最优路径，但普通虚拟设备必须通过邻居发现、消息交换及本地路由算法获取路径。

**禁止将仿真引擎计算出的全局最短路径直接作为每个节点的实际路由结果。**

全局最短路径只能作为测试基准，用于评估真实分布式路由算法的性能。

---

## 4. 网络领域模型

### 4.1 核心实体

| 实体 | 英文名称 | 定义 |
|---|---|---|
| 网络 | Network | 具有独立身份、协议配置及管理策略的逻辑网络 |
| 网络节点 | Network Node | 参与网络通信的设备运行实例 |
| 网络接口 | Network Interface | 设备使用的通信接口 |
| 链路 | Link | 两个网络接口之间的通信关系 |
| 邻居 | Neighbor | 通过本地探测获得的直接通信节点 |
| 网络拓扑 | Topology | 节点及链路构成的动态连接关系 |
| 网络角色 | Network Role | 节点承担的网络职责 |
| 路由 | Route | 到达目标节点或网络的转发信息 |
| 路由表 | Routing Table | 路由协议学习及计算出的路径集合 |
| 转发表 | Forwarding Table | 数据包实际使用的下一跳信息 |
| 网络分区 | Partition | 当前可以互相通信的逻辑连接分量 |
| 路由域 | Routing Domain | 使用兼容路由协议和路由策略的节点集合 |
| 边界节点 | Border Node | 负责不同网络或路由域之间的互联 |
| 地址绑定 | Address Binding | 设备逻辑身份与网络地址的映射 |
| 接触关系 | Contact | 间歇网络中的临时通信机会 |
| 网络策略 | Network Policy | 发现、转发、功耗及信任约束 |
| 路由提供者 | Routing Provider | 具体路由算法及协议实现 |
| 链路提供者 | Link Provider | 具体物理或虚拟通信介质实现 |

### 4.2 网络实体关系

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center">
    **Network / Routing Domain**
    <text size="xs">网络身份 · 信任域 · 路由协议 · 网络策略</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <grid columns={2} gap={3}>
    {#each ["Device A","Device B"] as n}
      <grid-item>
        <box border radius="lg" padding={2} gap={2}>
          <box background="surface-secondary" radius="md" padding={2} align="center">
            **{n}**
          </box>
          <box background="#167c80" theme="dark" radius="sm" padding={2} align="center">
            <text weight="medium" size="sm">Network Node</text>
          </box>
          <grid columns={2} gap={1}>
            {#each ["Neighbor Table","Routing Table","Role Manager","Power Policy"] as m}
              <grid-item>
                <box background="surface-secondary" radius="sm" padding={1} align="center"><text size="2xs">{m}</text></box>
              </grid-item>
            {/each}
          </grid>
          <box border radius="sm" padding={2} align="center">
            <text size="sm">Network Interfaces</text>
            <caption>Radio 0 / Radio 1 / IP</caption>
          </box>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box align="center">
    <icon name="arrow-left-right" color="secondary"/>
    **Link / Contact**
    <caption>链路质量 · 可用性 · 能耗 · 时间窗口</caption>
  </box>
</box>

同一设备可以拥有多个网络接口，并同时加入多个网络。

例如一个网关节点可以同时具有 Sub-GHz、BLE、Wi-Fi 和以太网接口，但在 UIM 中仍然拥有唯一的 Device ID。

---

## 5. 网络身份与地址体系

### 5.1 网络标识

| 标识 | 生命周期 | 用途 |
|---|---|---|
| `device_id` | 长期稳定 | 设备全局身份 |
| `network_id` | 网络生命周期 | 逻辑网络身份 |
| `domain_id` | 管理域生命周期 | 路由管理范围 |
| `partition_id` | 动态变化 | 当前局部网络分区 |
| `interface_id` | 接口生命周期 | 设备通信接口 |
| `network_address` | 动态分配 | 当前网络中的转发地址 |
| `link_address` | 介质相关 | 底层链路地址 |
| `boot_epoch` | 每次启动 | 防止旧状态污染新运行实例 |
| `topology_revision` | 拓扑变化 | 局部拓扑视图版本 |

其中 `partition_id` 是局部网络形成的标识或提示，不应被理解为所有节点能够实时一致地获知的全网分区编号。

分布式网络不存在天然的全局拓扑版本号。

### 5.2 身份与地址绑定

```yaml
address_binding:
  device_id: node-0001
  network_id: network-001
  interface_id: radio.01

  locator:
    type: local_short_address
    value: 1024

  generation: 12
  validity_ms: 300000
  authority: network-001
```

设备切换通信接口、移动到其他区域或者更换短地址时，不应导致设备身份及能力实例身份变化。

对于短地址冲突，需要在对应网络作用域内解决，不能通过修改全局 Device ID 规避冲突。

### 5.3 网络描述清单

继承设备自描述机制，每个设备应能够声明自己支持的网络功能。

```yaml
network_manifest:
  device_id: node-0001
  revision: 1

  interfaces:
    - id: radio.01
      provider: provider.sim.radio
      medium: simulated_radio

      features:
        unicast: true
        broadcast: true
        link_ack: true
        sleep: true

      limits:
        max_payload_bytes: 128
        max_neighbors: 32

  supported_roles:
    - endpoint
    - router
    - sleepy_endpoint

  supported_routing_profiles:
    - uim.sim.reactive.v1

  energy_model_ref: radio.generic.low_power
```

云端通过网络能力清单了解设备的网络能力，但具体是否能够承担路由职责，应由设备根据实际资源及安全策略决定。

---

## 6. 设备自动组网机制

### 6.1 组网不应依赖云端

设备启动时，必须能够执行本地网络初始化。

```mermaid
flowchart TD
    A[设备启动] --> B[发现通信接口]
    B --> C[加载网络凭据与策略]
    C --> D[扫描附近网络]
    D --> E{发现兼容且可信的网络}
    E -->|是| F[认证与参数协商]
    E -->|否| G{允许自主创建网络}
    G -->|是| H[建立局部网络]
    G -->|否| I[低功耗等待]
    F --> J[建立邻居关系]
    H --> J
    J --> K[选择网络角色]
    K --> L[启动路由与消息服务]
    L --> M[能力与资源上报]
    I --> D
```

设备能够自主创建网络，不代表任何设备都可以无条件加入其他设备的网络。

网络创建、发现、认证和授权应当是独立过程。

### 6.2 网络发现消息

建议建立以下网络控制消息：

| 消息 | 功能 |
|---|---|
| `NET_HELLO` | 邻居存在宣告 |
| `NET_ADVERTISEMENT` | 发布网络身份及接入摘要 |
| `NET_PROBE` | 主动查询附近网络 |
| `NET_JOIN_REQUEST` | 申请加入网络 |
| `NET_JOIN_ACCEPT` | 接受已授权设备 |
| `NET_JOIN_REJECT` | 拒绝入网 |
| `NET_LINK_CONFIRM` | 确认有效链路 |
| `NET_ROLE_ADVERTISEMENT` | 发布网络角色及服务额度 |
| `NET_LEAVE` | 主动离开网络 |
| `NET_RECONNECT` | 恢复已有网络关系 |

这些消息属于网络控制面，不应要求完整经过应用层业务消息分发。其身份、安全和数据编码仍应与 UIM-SPEC-005、后续安全规范保持一致。

### 6.3 网络加入条件

设备自动选择网络时，应依次检查协议兼容性、身份信任、链路可用性、本地网络策略以及能源预算。

同一个设备可以保留多个网络接入关系，但不应该因为发现更多网络就无条件维持全部连接。

每增加一个活跃网络接口，都会带来监听、路由状态维护和安全会话的资源开销。

---

## 7. 邻居发现与链路管理

邻居发现是所有分布式路由算法的基础。

### 7.1 邻居数据模型

```yaml
neighbor:
  device_id: node-0002
  boot_epoch: boot-002

  local_interface_id: radio.01
  remote_locator: 1025

  state: confirmed

  link:
    rssi_dbm: -75
    snr_db: 12
    forward_delivery_ratio: 0.95
    reverse_delivery_ratio: 0.90
    estimated_latency_ms: 20

  roles:
    - router

  resources:
    forwarding_available: true
    energy_level: normal
    queue_load_ratio: 0.15

  freshness:
    last_seen_monotonic_ms: 120000
    validity_ms: 60000
```

邻居状态只能来自实际通信、链路适配器测量或可信协议通告，不能直接根据仿真世界中的物理距离生成真实设备可见的邻居表。

### 7.2 链路不一定是双向的

<box border radius="lg" padding={3} gap={2}>
  <svg viewBox="0 0 340 135" width="100%">
    <defs><marker id="dirlink006" markerWidth="7" markerHeight="7" refX="6" refY="3" orient="auto"><path d="M0 0L6 3L0 6" stroke="#8294a5" fill="none"/></marker></defs>
    <circle cx="48" cy="65" r="25" fill="#6688b2"/>
    <circle cx="292" cy="65" r="25" fill="#329b81"/>
    <text x="48" y="69" textAnchor="middle" fill="white" fontSize="13">A</text>
    <text x="292" y="69" textAnchor="middle" fill="white" fontSize="13">B</text>
    <path d="M74 51H265" stroke="#329b81" strokeWidth="2.5" markerEnd="url(#dirlink006)"/>
    <path d="M266 80H75" stroke="#d0a04e" strokeWidth="1.6" strokeDasharray="5 4" markerEnd="url(#dirlink006)"/>
    <text x="170" y="40" textAnchor="middle" fontSize="10" fill="currentColor">A → B：较好</text>
    <text x="170" y="100" textAnchor="middle" fontSize="10" fill="currentColor">B → A：较差</text>
    <text x="170" y="125" textAnchor="middle" fontSize="9" fill="currentColor">双向链路质量需要分别评估</text>
  </svg>
</box>

听到某个设备的广播，并不代表能够成功向该设备发送消息。

链路管理应当支持非对称链路。对于要求双向确认的路由协议，只有满足双向验证条件的邻居才能被选为下一跳。

### 7.3 邻居状态机

```mermaid
stateDiagram-v2
    [*] --> DISCOVERED
    DISCOVERED --> PROBING
    PROBING --> CONFIRMED
    PROBING --> LOST
    CONFIRMED --> DEGRADED
    DEGRADED --> CONFIRMED
    CONFIRMED --> SLEEP_EXPECTED
    SLEEP_EXPECTED --> CONFIRMED
    SLEEP_EXPECTED --> SUSPECT
    CONFIRMED --> SUSPECT
    DEGRADED --> SUSPECT
    SUSPECT --> CONFIRMED
    SUSPECT --> LOST
    LOST --> DISCOVERED
    LOST --> REMOVED
    REMOVED --> [*]
```

| 状态 | 含义 |
|---|---|
| DISCOVERED | 收到邻居存在信息 |
| PROBING | 正在验证链路 |
| CONFIRMED | 满足当前协议的可用链路条件 |
| DEGRADED | 链路质量下降 |
| SLEEP_EXPECTED | 对方处于已知休眠窗口 |
| SUSPECT | 超出预期通信窗口，正在确认 |
| LOST | 当前无法维持邻居关系 |
| REMOVED | 从本地邻居表移除 |

已知设备正在正常休眠时，不应该立即认为该设备离线。

### 7.4 自适应邻居发现周期

| 网络状态 | 发现策略 |
|---|---|
| 初始组网 | 有限时间快速发现 |
| 稳定运行 | 降低探测频率 |
| 节点移动 | 根据链路变化适度提高频率 |
| 邻居异常 | 局部快速确认 |
| 电量不足 | 减少非关键探测 |
| 深度休眠 | 按计划唤醒发现 |
| 网络拥塞 | 限制控制消息频率 |

应当使用随机抖动、退避和控制消息预算，避免大量设备在相同时间启动扫描或发送 HELLO。

---

## 8. 动态网络角色模型

UIM 的网络角色应当是设备能力、资源、协议和策略共同产生的结果，而不是设备出厂时永久固定的类型。

### 8.1 标准角色

| 角色 | 标识 | 职责 |
|---|---|---|
| 普通终端 | `endpoint` | 收发自身业务消息 |
| 休眠终端 | `sleepy_endpoint` | 按周期或事件唤醒通信 |
| 路由节点 | `router` | 转发其他节点的数据 |
| 代理节点 | `proxy` | 为休眠设备提供消息缓存 |
| 边界节点 | `border` | 连接不同路由域 |
| 云端网关 | `cloud_gateway` | 提供云端接入 |
| 目录节点 | `directory` | 提供区域能力及地址索引 |
| 间歇中继 | `data_relay` | 存储、携带及转发消息 |
| 时间服务 | `time_service` | 提供可选的时间同步服务 |

网络角色允许组合。例如一台设备可以同时是 Router、Proxy 和 Cloud Gateway。

### 8.2 角色动态调整

<box border radius="lg" padding={3} gap={2}>
  <grid columns={2} gap={2}>
    {#each [["blocks","设备能力","支持消息路由"],["battery","能源状态","电量及供电条件"],["network","网络需求","邻居与转发负载"],["shield-check","本地策略","权限及安全约束"]] as c}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2} gap={1}>
          <row align="center"><icon name={c[0]}/><text size="sm" weight="medium">{c[1]}</text></row>
          <caption>{c[2]}</caption>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **Network Role Manager**
    <text size="xs">角色准入 · 状态检查 · 能耗评估 · 退出协调</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <grid columns={3} gap={2}>
    {#each ["承担角色","维持角色","退出角色"] as r}
      <grid-item><box border radius="md" padding={2} align="center"><text size="sm">{r}</text></box></grid-item>
    {/each}
  </grid>
</box>

动态角色不能仅凭电量阈值进行切换，还需要考虑：

- 是否存在依赖本节点的休眠终端。
- 是否有尚未完成的消息转发。
- 是否有其他节点能够接替其网络职责。
- 底层通信协议是否支持运行时角色切换。
- 是否受到最低角色保持时间限制。

如果一个路由节点需要进入休眠，应先尝试完成路由撤销、子节点迁移以及缓存交接。

但如果设备达到紧急能源保护条件，则本地安全策略必须具有更高优先级，不应为了保持网络连通而损坏设备。

### 8.3 角色生命周期

`INACTIVE → CANDIDATE → ACTIVE → DRAINING → INACTIVE`

角色激活前需要获得相应资源预算；正常退出时进入 DRAINING 状态，停止接受新的职责并处理已有业务；发生紧急故障时允许直接进入 FAILED 状态。

不同网络角色分别管理自己的生命周期，退出 Router 角色不意味着设备必须退出整个网络。

---

## 9. 动态网络拓扑模型

### 9.1 区分三种拓扑视图

| 拓扑视图 | 内容 | 使用者 |
|---|---|---|
| Physical Topology | 真实或仿真环境中的潜在物理链路 | 仿真引擎、测试工具 |
| Observed Topology | 节点通过实际通信获得的链路信息 | 网络运行时 |
| Routing Topology | 当前协议选择的有效转发关系 | 路由及转发模块 |

物理上可以通信的两个设备，不一定已经建立邻居关系；已经建立邻居关系的两个设备，也不一定能够承担路由转发职责。

### 9.2 时变网络图

网络可抽象为随时间变化的有向图：

\[
G(t)=(V(t),E(t))
\]

其中 \(V(t)\) 表示当前节点集合，\(E(t)\) 表示当前可能使用的有向链路集合。

链路还应携带质量、能源成本、有效时间窗口等属性。

在实际设备中，每个节点只持有这个网络图的一部分局部知识。

### 9.3 拓扑变化事件

| 事件 | 含义 |
|---|---|
| `NODE_JOINED` | 节点完成入网 |
| `NODE_LEFT` | 节点离开 |
| `NEIGHBOR_ADDED` | 新增有效邻居 |
| `NEIGHBOR_LOST` | 邻居失效 |
| `LINK_DEGRADED` | 链路质量下降 |
| `LINK_RECOVERED` | 链路恢复 |
| `ROLE_CHANGED` | 网络角色变化 |
| `ROUTE_UPDATED` | 路由更新 |
| `ROUTE_INVALIDATED` | 路由失效 |
| `PARTITION_SUSPECTED` | 疑似网络分区 |
| `PARTITION_RECONCILED` | 分区状态完成协调 |
| `CONTACT_AVAILABLE` | 出现临时通信机会 |

网络分区往往无法被某个设备立即、准确地判断。节点只能依据邻居失联、路由失败和局部协议状态逐步形成判断。

---

## 10. 可插拔路由架构

不建议将某一种路由算法直接写入 UIM Device Core。

应该建立 Routing Provider 接口，使不同路由算法可以在相同的设备、环境、资源及通信模型下运行，并通过仿真进行比较。

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **UIM Message Runtime**
    <text size="xs">业务消息与逻辑地址</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="lg" padding={3} gap={2}>
    <text weight="medium" textAlign="center">UIM Network Runtime</text>
    <grid columns={3} gap={1}>
      {#each ["邻居管理","地址解析","网络角色","转发管理","资源准入","网络策略"] as n}
        <grid-item><box background="#286f76" radius="sm" padding={2} align="center"><text size="xs">{n}</text></box></grid-item>
      {/each}
    </grid>
  </box>
  <box align="center" gap={1}>
    <icon name="arrow-up-down" color="secondary"/>
    <caption>Routing Provider API</caption>
  </box>
  <grid columns={2} gap={2}>
    {#each [["Reactive","按需路由"],["Proactive","主动维护路由"],["Hierarchical","分层路由"],["DTN","间歇存储转发"],["Native Network","复用底层网络路由"],["Experimental","实验性算法"]] as r}
      <grid-item>
        <box border radius="md" padding={2} align="center">
          **{r[0]}**
          <caption>{r[1]}</caption>
        </box>
      </grid-item>
    {/each}
  </grid>
</box>

### 10.1 路由算法分类

| 算法类型 | 特点 | 局限 | UIM 用途 |
|---|---|---|---|
| 主动路由 | 提前维护可用路径 | 周期控制开销 | 稳定且通信频繁的区域 |
| 按需路由 | 需要通信时建立路径 | 首次投递存在发现延迟 | 稀疏业务及动态网络 |
| 距离向量路由 | 基于邻居交换路径代价 | 需要防环及收敛机制 | 分布式区域网络 |
| 链路状态路由 | 根据拓扑信息计算路径 | 拓扑存储和同步成本较高 | 资源充足的骨干节点 |
| 分层路由 | 按区域聚合路由状态 | 区域边界管理较复杂 | 海量设备网络 |
| 地理辅助路由 | 使用可获得的位置辅助决策 | 依赖位置质量及环境 | 具备定位能力的网络 |
| 间歇网络路由 | 无须持续存在完整端到端路径 | 延迟及缓存开销 | 周期连接网络 |

### 10.2 现有协议参考

| 协议 | 可以借鉴的内容 |
|---|---|
| AODV | 按需发现路径、路由有效期 |
| Babel | 距离向量路由、可行性条件、防环机制 |
| RPL | 低功耗有损网络、基于根节点的路由组织 |
| Thread | 休眠终端、父节点、动态网络角色 |
| BPv7 | 延迟容忍网络中的消息存储及转发 |

Babel 的标准规范提供了路由环路规避机制；RPL 面向低功耗有损网络；Thread 的休眠终端可以通过父节点接收消息；BPv7 则定义了适用于延迟容忍网络的通信体系。<Cite refs={["turn485572search0","turn485572search4","turn485572search7","turn485572search6"]}/>

这些协议值得复用或借鉴，但没有必要要求其中任意一个协议覆盖 UIM 的所有网络形态。

### 10.3 第一版建议实现的路由 Provider

| Provider | 职责 |
|---|---|
| `routing.direct` | 仅支持直接邻居通信，用于基础验证 |
| `routing.sim.reactive.v1` | 基于本地邻居信息的简化按需路由 |
| `routing.sim.reference` | 仿真全局最优路径基准，仅用于测试 |
| `routing.native` | 复用外部网络已经提供的路由服务 |

第一版建议优先开发简化按需路由，而不是同时开发多种完整协议。

正式硬件适配时，如果底层已经使用 Thread、Wi-SUN 或其他成熟网络协议，则可以通过 `routing.native` 适配，而不是在底层 Mesh 之上无条件再叠加一套无线多跳路由。

---

## 11. 自适应路由与路径生命周期

### 11.1 参考按需路由流程

对于第一版仿真网络，建议使用以下通用语义作为实验性按需路由 Provider 的基础。

```mermaid
flowchart TD
    A[收到消息投递请求] --> B{存在有效路由}
    B -->|是| C[检查下一跳与资源]
    B -->|否| D[启动有界路由发现]
    D --> E{发现可用路径}
    E -->|是| F[验证并安装路由]
    E -->|否| G[返回不可达或等待]
    F --> C
    C --> H{允许转发}
    H -->|是| I[提交网络数据包]
    H -->|否| J[使失效路由退出选择]
    J --> D
    I --> K{收到链路结果}
    K -->|成功| L[更新链路观测]
    K -->|失败| M[记录失败并触发恢复]
```

路由发现必须限制查询范围、控制流量、待处理请求数量和最大尝试次数。发现失败后返回明确结果，不能无限扩大搜索范围。

### 11.2 路由数据契约

```yaml
route:
  destination:
    type: device
    device_id: node-0020

  next_hop:
    device_id: node-0005
    interface_id: radio.01

  routing_domain_id: domain-001
  provider_id: routing.sim.reactive.v1

  metric:
    type: provider_defined
    value: 4.2

  freshness:
    generation: 12
    validity_ms: 60000

  state: valid
```

通用 Route 对象只保存各类路由协议共用的字段。协议专用的序列号、可行性距离或路径信息应保存在其独立扩展中。

不能假定所有 Routing Provider 都采用相同的序列号规则或收敛算法。

### 11.3 路由生命周期

```mermaid
stateDiagram-v2
    [*] --> UNKNOWN
    UNKNOWN --> DISCOVERING
    DISCOVERING --> VALID
    DISCOVERING --> UNREACHABLE
    VALID --> DEGRADED
    DEGRADED --> VALID
    VALID --> INVALID
    DEGRADED --> INVALID
    INVALID --> REPAIRING
    REPAIRING --> VALID
    REPAIRING --> UNREACHABLE
    UNREACHABLE --> DISCOVERING
    VALID --> EXPIRED
    EXPIRED --> DISCOVERING
```

每条路由必须具有有效期。过期或失效路由不得继续作为正常转发依据。

如果某个 Provider 支持备用路径，应在切换时重新检查协议有效性、下一跳状态、授权条件及资源限制。

### 11.4 路由防环

防环属于路由算法的强制职责，不能仅依靠消息去重解决。

| 机制 | 用途 |
|---|---|
| 协议特定防环规则 | 防止安装可能产生环路的路由 |
| 路由新鲜度校验 | 防止过期通告覆盖有效状态 |
| 路由撤销 | 传播已经失效的路径 |
| Hop Limit | 限制异常数据包传播范围 |
| 数据包去重 | 避免重复处理及重复传播 |
| 控制消息速率限制 | 防止故障产生无界控制流量 |

Hop Limit 能限制单个数据包在环路中的传播次数，但它本身不能证明路由协议无环。

正式的实验性路由协议需要单独编写算法规范，并验证其在链路变化、乱序、丢包和节点重启情况下的行为。

---

## 12. 能量感知路由

传统路由通常关注路径长度、链路质量和传输时延，但 UIM 必须进一步考虑网络运行的能源成本。

### 12.1 路由决策约束

路由候选首先需要通过硬约束检查。

| 硬约束 | 说明 |
|---|---|
| 链路有效 | 当前存在可使用的通信关系 |
| 协议有效 | 满足路由协议自身的防环及新鲜度规则 |
| 角色允许 | 下一跳具有相应转发能力 |
| 资源满足 | 通信队列及能源预算允许 |
| 安全授权 | 允许在相应管理域内转发 |
| 时间满足 | 消息仍具有可用的投递时间窗口 |

只有通过硬约束的路径，才可以参与代价比较。

### 12.2 路由代价模型

建议将以下指标作为可配置的路由评价输入：

| 指标 | 含义 |
|---|---|
| Hop Count | 传输跳数 |
| ETX | 预期发送次数 |
| Energy Cost | 预计通信能源消耗 |
| Queue Load | 转发队列负载 |
| Remaining Energy | 节点可分配能源状态 |
| Latency | 预计传输延迟 |
| Availability | 节点接收及转发可用性 |
| Stability | 链路及角色稳定性 |

路径能耗的基本评价为：

\[
E_{\text{path}}=\sum_{i=1}^{H}
\left(E_{\text{tx},i}+E_{\text{rx},i}+E_{\text{processing},i}\right)
\]

其中通信重传、确认及协议控制开销应根据对应模型计入，不能只计算业务数据的发送能耗。

候选路径的综合代价可以定义为：

\[
C=w_1C_{\text{link}}+
w_2C_{\text{energy}}+
w_3C_{\text{load}}+
w_4C_{\text{delay}}
\]

需要特别注意，具体路由协议可能要求代价满足单调性、可加性或其他数学性质。

**不能直接将任意综合评分公式塞入路由算法，而不验证是否破坏其防环和收敛条件。**

### 12.3 能源公平性

系统不应该始终使用电量最多或者链路最好的某个节点。

长期集中转发可能导致关键中继节点提前耗尽电量，使整个网络失去连通性。

建议资源模型向网络层提供：

- 可分配转发能源预算。
- 当前转发负载。
- 可维持转发服务的时间估计。
- 是否即将进入节能或保护状态。
- 可接受的新增网络职责。

网络层根据实际需求进行有限的负载调整，而不是频繁追逐瞬时电量变化。

### 12.4 交互式能源感知路由评估

下面展示三条假设已经由路由 Provider 发现并验证的候选路径。可以调整能源保护阈值及路由策略，观察路径评价结果。

{@body const paths006=[{id:"A",hops:2,energy:4.8,battery:14,latency:40,etx:2.2,load:80},{id:"B",hops:3,energy:3.6,battery:65,latency:70,etx:3.4,load:25},{id:"C",hops:4,energy:2.8,battery:85,latency:115,etx:4.8,load:15}]}
{@body const [minSoc006,setMinSoc006]=DIL.useState(15)}
{@body const [deadline006,setDeadline006]=DIL.useState(150)}
{@body const [mode006,setMode006]=DIL.useState("balanced")}
{@body const score006=p=>mode006==="energy"?.65*p.energy/5+.25*(1-p.battery/100)+.1*p.load/100:mode006==="latency"?.8*p.latency/150+.1*p.energy/5+.1*p.load/100:.3*p.energy/5+.25*p.latency/150+.25*(1-p.battery/100)+.2*p.load/100}
{@body const valid006=paths006.filter(p=>p.battery>=minSoc006&&p.latency<=deadline006).sort((a,b)=>score006(a)-score006(b))}
{@body const best006=valid006[0]?.id}
<card gap={3}>
  **UIM Energy-aware Route Evaluator**
  <box background="surface-secondary" radius="lg" padding={2}>
    <svg viewBox="0 0 340 215" width="100%">
      {#each [{id:"A",p:[[30,105],[170,30],[310,105]]},{id:"B",p:[[30,105],[115,100],[225,100],[310,105]]},{id:"C",p:[[30,105],[95,182],[170,182],[245,182],[310,105]]}] as r}
        <polyline points={r.p.map(p=>p.join(",")).join(" ")} stroke={best006===r.id?"#329b81":"#8899a6"} strokeWidth={best006===r.id?3:1.5} strokeDasharray={best006===r.id?"none":"5 4"} fill="none" opacity={valid006.some(p=>p.id===r.id)?1:.4}/>
        {#each r.p.slice(1,-1) as p,i}
          <circle cx={p[0]} cy={p[1]} r="13" fill={best006===r.id?"#329b81":"#8395a5"}/>
          <text x={p[0]} y={p[1]+3} textAnchor="middle" fontSize="9" fill="white">{r.id}{i+1}</text>
        {/each}
      {/each}
      <circle cx="30" cy="105" r="17" fill="#6688b2"/>
      <circle cx="310" cy="105" r="17" fill="#6688b2"/>
      <text x="30" y="109" fontSize="12" textAnchor="middle" fill="white">S</text>
      <text x="310" y="109" fontSize="12" textAnchor="middle" fill="white">D</text>
      <text x="170" y="13" textAnchor="middle" fontSize="10" fill="currentColor">路径 A：跳数少</text>
      <text x="170" y="80" textAnchor="middle" fontSize="10" fill="currentColor">路径 B：综合均衡</text>
      <text x="170" y="208" textAnchor="middle" fontSize="10" fill="currentColor">路径 C：能耗较低</text>
    </svg>
  </box>
  <label>路由评价策略</label>
  <segmented-control value={mode006} onChange={setMode006} options={[{"label":"综合均衡","value":"balanced"},{"label":"能源优先","value":"energy"},{"label":"时延优先","value":"latency"}]}/>
  <row align="center"><label>候选中继最低电量要求</label><spacer/>**{minSoc006}%**</row>
  <slider min={5} max={90} step={5} value={minSoc006} onChange={setMinSoc006}/>
  <row align="center"><label>允许的预计路径时延</label><spacer/>**{deadline006} ms**</row>
  <slider min={20} max={200} step={5} value={deadline006} onChange={setDeadline006}/>
  <table>
    <table-row>
      {#each ["路径","预计能耗","最低电量","评价结果"] as h}<table-cell><caption>{h}</caption></table-cell>{/each}
    </table-row>
    {#each paths006 as p}
      <table-row>
        <table-cell>路径 {p.id}</table-cell>
        <table-cell>{p.energy} mJ</table-cell>
        <table-cell>{p.battery}%</table-cell>
        <table-cell>
          <text color={best006===p.id?"success":valid006.some(v=>v.id===p.id)?"secondary":"danger"} size="sm">{best006===p.id?"选中":valid006.some(v=>v.id===p.id)?"候选":"不满足约束"}</text>
        </table-cell>
      </table-row>
    {/each}
  </table>
  {#if !best006}
    <text color="danger" size="sm">不存在满足当前约束的候选路径。</text>
  {/if}
  <caption>本原型仅评价预设候选路径，未实现实际分布式路由算法。能耗、时延、电量及评分权重均为演示假设。</caption>
</card>

---

## 13. 低功耗网络与休眠协调

这是 UIM 网络最重要的设计问题之一。

如果每个设备都持续监听无线信道，那么即使业务消息很少，网络仍然可能消耗大量能源。

### 13.1 网络功耗等级

| 模式 | 无线接收方式 | 路由能力 |
|---|---|---|
| N0：Disconnected | 接口关闭 | 不参与 |
| N1：Deep Sleep | 定时或外部事件唤醒 | 不提供实时转发 |
| N2：Periodic Endpoint | 周期轮询消息 | 普通终端 |
| N3：Scheduled Router | 按协商窗口接收及转发 | 有条件提供 |
| N4：Always-on Router | 持续监听 | 持续路由 |
| N5：Gateway | 多接口及跨网通信 | 根据资源及策略提供 |

其中 N3 是未来可重点研究的低功耗网络模式，但必须依赖底层协议支持相应的时间协调及通信调度。

不是所有通信技术都能够支持休眠路由节点。

### 13.2 低功耗通信方式

<box border radius="lg" padding={3} gap={3}>
  {#each [
    ["持续监听","常供电路由节点",[1,1,1,1,1,1,1,1,1,1,1,1]],
    ["周期唤醒","低功耗终端",[1,0,0,0,1,0,0,0,1,0,0,0]],
    ["协商通信窗口","可调度节点",[0,1,1,0,0,0,1,1,0,0,0,0]]
  ] as r}
    <box gap={1}>
      <row justify="between">
        <text weight="medium" size="sm">{r[0]}</text>
        <caption>{r[1]}</caption>
      </row>
      <box direction="row" gap={1} height="23px">
        {#each r[2] as v}
          <box flex="1" background={v?"#329b81":"surface-tertiary"} radius="sm"/>
        {/each}
      </box>
    </box>
  {/each}
  <row justify="between">
    <caption>时间开始</caption>
    <caption>时间推进</caption>
  </row>
  <row gap={3}>
    <row align="center" gap={1}><box background="#329b81" size="9px" radius="sm"/><caption>接收窗口</caption></row>
    <row align="center" gap={1}><box background="surface-tertiary" size="9px" radius="sm"/><caption>休眠</caption></row>
  </row>
  <caption>逻辑通信窗口示意，不代表实际协议时序。</caption>
</box>

### 13.3 休眠计划与代理服务

设备可以声明自己的通信可用时间及缓存需求。

```yaml
network_availability:
  device_id: node-0001
  mode: periodic_poll

  schedule:
    wake_interval_ms: 60000
    receive_window_ms: 200
    clock_uncertainty_ms: 20

  proxy_service:
    required: true
    requested_buffer_bytes: 2048

  routing:
    continuous_forwarding: false
```

代理节点必须在获得资源预算之后，才能承诺为休眠设备提供缓存服务。

休眠计划、缓存额度和父节点关系均应具有有效期，并支持异常恢复。

### 13.4 所有设备均为电池供电时的网络限制

如果整个网络没有任何常供电节点，那么系统需要在以下目标之间权衡：

| 优先目标 | 对网络设计的影响 |
|---|---|
| 极低功耗 | 更长休眠周期、更低可达性 |
| 低通信延迟 | 更频繁的接收窗口 |
| 持续多跳连接 | 更高的监听及协调开销 |
| 大规模设备数量 | 更严格的通信时间与资源分配 |

不能同时无条件保证所有设备长期深度休眠、任意时刻可达、实时多跳通信以及极低能源消耗。

UIM 应将这种权衡显式建模，而不是由某种路由算法隐式决定。

---

## 14. 移动设备与动态网络连接

移动节点是 UIM 与普通固定物联网的重要区别。

### 14.1 移动状态来源

设备可能通过以下方式感知自身及邻居的移动：

| 来源 | 可用条件 |
|---|---|
| GNSS 位置观测 | 设备具有定位能力 |
| 速度及姿态观测 | 设备具有对应运动感知能力 |
| 邻居历史位置 | 对方主动授权共享 |
| 链路质量趋势 | 本地无线接口可测量 |
| 连接持续时间 | 网络运行时记录 |
| 外部环境估计 | 通过授权环境服务获得 |

移动感知属于可选增强能力，而不是所有设备入网的强制前提。

没有 GPS 的设备仍应能够通过普通邻居及链路机制完成通信。

### 14.2 移动与网络运行关系

<box border radius="lg" padding={3} gap={2}>
  <svg viewBox="0 0 340 180" width="100%">
    {#each [[60,100],[170,100],[280,100]] as n}
      <circle cx={n[0]} cy={n[1]} r="70" fill="#6688b2" fillOpacity=".055" stroke="#6688b2" strokeDasharray="4 4" strokeOpacity=".6"/>
      <rect x={n[0]-8} y={n[1]-8} width="16" height="16" rx="3" fill="#6688b2"/>
    {/each}
    <path d="M18 60Q170 10 322 60" stroke="#967abf" strokeWidth="2" strokeDasharray="5 4" fill="none"/>
    {#each [[60,46],[170,30],[280,46]] as n,i}
      <path d={`M${n[0]} ${n[1]-8}l9 16h-18Z`} fill="#967abf" opacity={i===1?1:.35}/>
    {/each}
    <path d="M170 45V88" stroke="#329b81" strokeWidth="1.8" strokeDasharray="5 3"/>
    <text x="60" y="122" fontSize="10" textAnchor="middle" fill="currentColor">区域 A</text>
    <text x="170" y="122" fontSize="10" textAnchor="middle" fill="currentColor">区域 B</text>
    <text x="280" y="122" fontSize="10" textAnchor="middle" fill="currentColor">区域 C</text>
    <text x="170" y="170" fontSize="10" textAnchor="middle" fill="currentColor">设备移动时，网络接入关系动态变化</text>
  </svg>
</box>

网络应支持移动导致的邻居变化、网络地址更新及通信关系恢复，同时保持设备身份、能力身份和业务操作身份稳定。

对于移动设备，环境模型 UIM-SPEC-004 可以提供实际的虚拟物理移动及链路变化；网络核心仍然只能读取自身通信接口和授权观测结果。

### 14.3 移动网络策略

系统应优先保证基本通信机制正确，再根据仿真实验决定是否引入位置辅助的路由评价、链路可用时间估计或其他移动网络优化算法。

UIM Core 不直接负责真实设备的运动控制，也不应为了维持网络连接而绕过设备自身的安全控制系统。

---

## 15. 网络分区与独立自治

对于大规模移动设备网络，网络分区不应该被视为一种必须立即消除的异常，而应该被视为正常运行过程中可能出现的网络状态。

### 15.1 网络分区模型

<box border radius="xl" padding={3} gap={3}>
  {#each ["正常连接","网络分裂","独立自治","恢复互联"] as stage,i}
    <box gap={1}>
      <text weight="medium" size="sm">{i+1}. {stage}</text>
      <svg viewBox="0 0 340 105" width="100%" height="100px">
        {#each [[43,27,85,52],[43,78,85,52],[85,52,125,28],[85,52,125,78],[215,28,255,52],[215,78,255,52],[255,52,297,28],[255,52,297,78]] as l}
          <line x1={l[0]} y1={l[1]} x2={l[2]} y2={l[3]} stroke="#819ba2" strokeWidth="1.5"/>
        {/each}
        {#if i===0||i===3}
          <path d="M125 28L215 28 M125 78L215 78" stroke="#329b81" strokeWidth="2" strokeDasharray={i===3?"5 4":"none"}/>
        {:else}
          <path d="M125 28H152 M188 28H215 M125 78H152 M188 78H215" stroke="#c46c64" strokeWidth="1.6" strokeDasharray="4 3"/>
          <path d="M162 43L178 59M162 59L178 43" stroke="#c46c64" strokeWidth="2"/>
        {/if}
        {#each [[43,27],[43,78],[85,52],[125,28],[125,78],[215,28],[215,78],[255,52],[297,28],[297,78]] as n,j}
          <circle cx={n[0]} cy={n[1]} r="7" fill={i===0?"#329b81":j<5?"#329b81":"#6688b2"}/>
        {/each}
        {#if i>=2}
          <ellipse cx="85" cy="52" rx="80" ry="48" fill="none" stroke="#329b81" strokeDasharray="4 4"/>
          <ellipse cx="255" cy="52" rx="80" ry="48" fill="none" stroke="#6688b2" strokeDasharray="4 4"/>
        {/if}
      </svg>
    </box>
    {#if i<3}<divider color="subtle"/>{/if}
  {/each}
  <caption>网络分裂后，各分区继续维持本地通信；重新连接后执行必要的状态协调。</caption>
</box>

### 15.2 分区后的系统行为

| 系统模块 | 分区后的行为 |
|---|---|
| 设备管理 | 继续本地运行 |
| 能力发现 | 使用当前分区内有效的能力目录 |
| 资源管理 | 继续本地资源准入 |
| 环境感知 | 继续采集和处理局部环境信息 |
| 消息通信 | 优先投递当前可达目标 |
| 云端同步 | 暂停或有界缓存 |
| 本地任务 | 在允许的资源及权限范围内继续 |
| 跨区任务 | 等待、暂停或按任务策略重新协调 |

需要特别区分两类状态：

**局部自治状态**可以在网络断开时独立变化；**需要全局唯一授权的状态**不能在多个分区中无条件同时修改。

例如，不同分区可以分别采集温度，但不能在没有协调机制的情况下同时取得同一个不可重复任务的唯一执行权。

这个问题将在 UIM-SPEC-007 任务与协作模型规范中进一步解决。

### 15.3 网络可达性与设备状态分离

| 状态 | 含义 |
|---|---|
| Online | 当前能够通过指定路径通信 |
| Temporarily Unreachable | 暂时无法通信 |
| Sleeping | 已知处于休眠 |
| Disconnected | 接入关系失效 |
| Unknown | 缺少足够的新鲜信息 |
| Removed | 已从对应管理范围明确移除 |

网络不可达不等于设备故障，也不等于设备已经永久退出系统。

云端平台不能因为一个区域网关失联，就将该区域所有设备的能力立即标记为不存在。

---

## 16. 网络融合与跨域互联

UIM 允许独立网络在满足条件时互联，但网络融合不能简单理解为把两张路由表直接合并。

### 16.1 网络互联的三个等级

| 等级 | 模式 | 说明 |
|---|---|---|
| F0 | Isolation | 保持独立，不交换业务信息 |
| F1 | Federation | 通过授权边界交换特定服务及消息 |
| F2 | Merge | 兼容的同类网络协调后形成统一接入域 |

建议默认采用 F1 网络联邦模式，而不是自动将所有发现的网络合并为一个网络。

不同无线协议、不同组织或不同信任域可以在保持独立的前提下进行受控互联。

### 16.2 网络融合需要协调的内容

| 协调对象 | 处理要求 |
|---|---|
| 网络身份 | 保留可追溯的原始网络身份 |
| 设备身份 | 不允许生成重复身份 |
| 短地址 | 按作用域解决冲突 |
| 路由状态 | 清理或重新验证过期路径 |
| 能力目录 | 根据设备权威清单及版本同步 |
| 资源目录 | 重新验证资源状态及租约 |
| 消息缓存 | 检查身份、有效期及去重状态 |
| 安全凭据 | 根据互信关系进行授权 |
| 任务状态 | 由任务协调协议处理冲突 |

### 16.3 重新连接流程

```mermaid
flowchart TD
    A[发现其他网络或原有分区] --> B[验证网络身份及信任]
    B --> C{允许互联}
    C -->|否| D[保持隔离]
    C -->|是| E[协商协议与边界策略]
    E --> F[建立受限互联]
    F --> G[重新验证地址及路由]
    G --> H[同步能力与资源摘要]
    H --> I[协调待投递消息]
    I --> J[恢复授权范围内的业务通信]
```

网络融合应逐步进行，避免两大区域重新连接时同时交换全部设备状态，造成瞬时流量激增。

---

## 17. 间歇连接网络与延迟容忍通信

传统实时 Mesh 网络通常假定发送者与接收者之间在某个时刻存在一条完整路径。

但在 UIM 中，还需要考虑这种情况：

设备 A 所在区域和设备 C 所在区域没有持续连接，而设备 B 在不同时间能够分别与两个区域通信。

此时 A 与 C 之间不存在同时有效的端到端路径，但仍然可以完成异步信息交换。

### 17.1 Store-Carry-Forward 模型

<box border radius="xl" padding={3} gap={2}>
  {#each [
    {t:"T1",name:"消息进入中间节点缓存",x:110,left:true,right:false,owner:"B"},
    {t:"T2",name:"网络暂时没有完整连接",x:170,left:false,right:false,owner:"B"},
    {t:"T3",name:"建立新的接触关系后完成投递",x:230,left:false,right:true,owner:"C"}
  ] as s}
    <box gap={1}>
      <row><text weight="medium" size="sm">{s.t}</text><caption>{s.name}</caption></row>
      <svg viewBox="0 0 340 74" width="100%" height="74px">
        <circle cx="34" cy="38" r="20" fill="#6688b2"/>
        <circle cx="306" cy="38" r="20" fill="#329b81"/>
        {#if s.left}<line x1="54" y1="38" x2={s.x-19} y2="38" stroke="#329b81" strokeWidth="2.5"/>{/if}
        {#if s.right}<line x1={s.x+19} y1="38" x2="286" y2="38" stroke="#329b81" strokeWidth="2.5"/>{/if}
        <rect x={s.x-19} y="19" width="38" height="38" rx="7" fill="#967abf"/>
        <text x="34" y="42" textAnchor="middle" fontSize="12" fill="white">A</text>
        <text x="306" y="42" textAnchor="middle" fontSize="12" fill="white">C</text>
        <text x={s.x} y="42" textAnchor="middle" fontSize="12" fill="white">B</text>
        <rect x={(s.owner==="B"?s.x:306)-8} y="3" width="16" height="12" rx="2" fill="#d5a04e"/>
      </svg>
    </box>
    <divider color="subtle"/>
  {/each}
  <caption>间歇网络通过有界存储转发提供异步消息交换，不保证即时送达。</caption>
</box>

这种设计适用于周期联网的环境传感器、交通设备及其他非持续连接的物联网场景。

### 17.2 接触关系模型

```yaml
contact:
  id: contact-001

  peer_device_id: node-002
  interface_id: radio.01

  state: available

  limits:
    transferable_bytes: 4096

  policy:
    store_and_forward_allowed: true
```

Contact 表示当前已经建立或根据授权信息预计能够建立的通信机会。

预测接触与实际接触必须明确区分，不能将预计连接当作已经建立的有效链路。

### 17.3 间歇通信的强制约束

缓存必须具有容量上限、消息有效期、复制限制和资源预算。收到新消息前，需要检查本地是否有能力承担后续存储及转发责任。

间歇网络不应被用于要求确定性实时响应的业务，管理平台必须能够明确区分等待连接、等待投递和已经完成投递的状态。

---

## 18. 多通信介质统一适配

UIM 不应依赖某种特定无线通信方式。

一个设备可以同时通过不同的网络接口接入系统。

### 18.1 多介质架构

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center">
    **UIM Network Runtime**
    <text size="xs">统一网络身份 · 网络角色 · 消息转发</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **Network Interface Manager**
    <text size="xs">接口发现 · 能力协商 · 资源管理</text>
  </box>
  <grid columns={3} gap={2}>
    {#each [["radio","802.15.4"],["bluetooth","BLE"],["radio-tower","Sub-GHz"],["wifi","Wi-Fi"],["cable","Ethernet"],["monitor","Virtual Link"]] as c}
      <grid-item>
        <box border radius="md" padding={2} align="center" gap={1}>
          <icon name={c[0]} size="xl"/>
          <text size="xs" weight="medium">{c[1]}</text>
        </box>
      </grid-item>
    {/each}
  </grid>
</box>

### 18.2 通信介质能力描述

每个 Link Provider 应声明以下属性：

| 属性 | 说明 |
|---|---|
| `medium_type` | 通信介质类型 |
| `max_payload_bytes` | 最大有效载荷 |
| `nominal_bitrate_bps` | 标称传输速率 |
| `supports_unicast` | 是否支持单播 |
| `supports_broadcast` | 是否支持广播 |
| `supports_multicast` | 是否支持组播 |
| `supports_link_ack` | 是否支持链路确认 |
| `supports_sleep` | 是否支持电源休眠 |
| `supports_native_routing` | 是否由底层提供路由 |
| `supports_link_metrics` | 是否能够获取链路观测 |
| `energy_model_ref` | 对应能源模型 |
| `regulatory_constraints` | 无线频段及使用限制 |

所有接口不必支持全部功能。

网络核心应根据接口能力进行适配，不能假定 BLE、以太网和低速无线网络具有相同的通信语义。

### 18.3 网络运行模式

| 模式 | 路由责任 |
|---|---|
| Native | 底层通信协议负责多跳路由 |
| UIM Managed | UIM Routing Provider 负责网络层路由 |
| Overlay | UIM 在既有网络之上提供逻辑网络互联 |
| Hybrid | 不同路由域采用不同模式 |

对于同一个路由域，应明确实际负责数据包下一跳选择的模块，防止底层路由和 UIM 路由相互叠加造成重复转发或语义冲突。

---

## 19. 海量设备与分层扩展模型

这是整个万物互联项目能否持续扩展的关键。

### 19.1 单层 Mesh 的局限

假设网络中有 \(N\) 个节点。

如果每个节点都维护全网所有节点的路由信息，那么单节点路由状态可能达到 \(O(N)\)，全网路由状态总量可能达到 \(O(N^2)\)。

例如：

<box border radius="lg" padding={3} gap={2}>
  <text weight="medium">全量路由表规模示例</text>
  {#each [[100,9900],[1000,999000],[10000,99990000],[100000,9999900000]] as d}
    <row align="center">
      <text size="sm">{d[0].toLocaleString()} 个节点</text>
      <spacer/>
      <text weight="medium" size="sm" tabularNums={true}>{d[1].toLocaleString()} 条</text>
    </row>
  {/each}
  <caption>假设每个节点为其他所有节点维护一条记录，仅用于展示全量状态的理论增长，不代表所有 Mesh 协议都具有这种开销。</caption>
</box>

因此 UIM 不应该要求所有设备掌握全网拓扑。

### 19.2 分层网络架构

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **L3 全局互联层**
    <text size="xs">跨区域路由 · 分布式目录 · 网络联邦</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/><caption>聚合路由及按需解析</caption></box>
  <grid columns={2} gap={2}>
    {#each ["区域 A","区域 B"] as r}
      <grid-item>
        <box border radius="lg" padding={2} gap={2}>
          <box background="#167c80" theme="dark" radius="md" padding={2} align="center">
            **L2 {r}**
            <caption color="#d1e7e5">区域边界及目录服务</caption>
          </box>
          <grid columns={2} gap={1}>
            {#each ["Mesh 1","Mesh 2"] as m}
              <grid-item>
                <box background="surface-secondary" radius="md" padding={1} gap={1}>
                  <text weight="medium" size="xs" textAlign="center">L1 {m}</text>
                  <svg viewBox="0 0 100 65" width="100%">
                    <path d="M50 9L18 32L28 56L72 56L82 32L50 9M18 32L82 32M50 9L50 48L28 56M50 48L72 56" stroke="#829ba3" strokeWidth="1.1" fill="none"/>
                    {#each [[50,9],[18,32],[28,56],[72,56],[82,32],[50,48]] as n}
                      <circle cx={n[0]} cy={n[1]} r="4.5" fill="#329b81"/>
                    {/each}
                  </svg>
                </box>
              </grid-item>
            {/each}
          </grid>
        </box>
      </grid-item>
    {/each}
  </grid>
</box>

| 层级 | 维护的信息 |
|---|---|
| L1 局部网络 | 邻居、局部路径、活跃目的地址 |
| L2 区域网络 | 区域接入位置、边界节点、聚合路由 |
| L3 全局网络 | 区域级可达性及分布式身份解析 |

区域可以根据实际部署及网络负载划分，不应直接绑定行政区、经纬度范围或某一个固定网关。

### 19.3 网络分层必须保持灵活性

UIM 应允许：

- 小型网络没有任何区域管理服务。
- 一个局部网络拥有多个可用边界节点。
- 网络区域具有独立的地址作用域。
- 节点跨区域移动时保持 Device ID 不变。
- 区域间路由只传播必要的可达性信息。
- 全局目录按需解析具体设备的当前位置。
- 局部网络能够在上层网络失联后继续运行。

对于移动设备，身份目录中保存的网络接入位置可能过期，因此跨区域通信仍然需要处理绑定更新、旧地址失效及目标不可达。

### 19.4 路由状态规模仿真

下面对比全量平面路由与简化分层路由的状态量。

{@body const [size006,setSize006]=DIL.useState("100000")}
{@body const [cluster006,setCluster006]=DIL.useState(100)}
{@body const n006=Number(size006)}
{@body const k006=Math.ceil(n006/cluster006)}
{@body const flat006=n006-1}
{@body const local006=Math.min(cluster006,n006)-1+1}
{@body const border006=local006+Math.max(0,k006-1)}
<card gap={3}>
  **UIM Routing State Estimator**
  <label>网络设备规模</label>
  <segmented-control value={size006} onChange={setSize006} options={[{"label":"1千","value":"1000"},{"label":"1万","value":"10000"},{"label":"10万","value":"100000"},{"label":"100万","value":"1000000"}]}/>
  <row align="center">
    <label>每个局部网络的目标节点数</label><spacer/>**{cluster006}**
  </row>
  <slider min={25} max={500} step={25} value={cluster006} onChange={setCluster006}/>
  <grid columns={2} gap={2}>
    <grid-item><caption>局部网络数量</caption><title size="2xl">{k006.toLocaleString()}</title></grid-item>
    <grid-item><caption>普通节点状态减少比例</caption><title size="2xl" color="success">{Math.max(0,100*(1-local006/flat006)).toFixed(2)}%</title></grid-item>
  </grid>
  {#each [["平面全量路由",flat006,"#8899a9"],["分层普通节点",local006,"#329b81"],["简化区域边界节点",border006,"#6688b2"]] as r}
    <box gap={1}>
      <row justify="between">
        <text size="sm">{r[0]}</text>
        <text weight="medium" size="sm" tabularNums={true}>{r[1].toLocaleString()} 条</text>
      </row>
      <box background="surface-tertiary" height="12px" radius="sm" clip={true}>
        <box background={r[2]} height="12px" width={`${Math.min(100,Math.log10(r[1]+1)/Math.log10(flat006+1)*100)}%`}/>
      </box>
    </box>
  {/each}
  <caption>条形长度采用对数比例。模型假设普通节点保存局部路由及一条默认出口，边界节点保存全部区域摘要；未包含邻居、备用路径、身份目录和协议额外状态。实际需要进一步进行多级区域聚合。</caption>
</card>

随着区域数量增加，区域边界节点也不能无限维护所有区域路由。因此最终还需要支持多级路由聚合、目录分片及有界缓存。

**持续扩展的本质是让局部节点的资源开销尽可能由局部规模决定，而不是由整个系统的规模决定。**

---

## 20. 网络资源与拥塞管理

网络资源管理必须继承 UIM-SPEC-003，而不是在网络模块内部重新建立独立的资源分配体系。

### 20.1 网络资源预算

| 资源 | 管理内容 |
|---|---|
| Neighbor Table | 最大邻居数量 |
| Route Table | 最大路由记录数 |
| Forwarding Queue | 转发缓存大小 |
| Control Budget | 网络控制消息发送额度 |
| Radio Airtime | 无线信道使用时间 |
| RX Duty Cycle | 无线接收占空比 |
| TX Energy Budget | 发送及重传能量 |
| Proxy Capacity | 休眠设备代理容量 |
| DTN Storage | 延迟容忍消息存储额度 |

每个网络角色获得的资源额度应当受 Resource Manager 管理。

### 20.2 网络拥塞响应

当网络资源不足时，可以采取降低非关键控制消息频率、限制新增流量、应用背压、减少允许缓存的消息数量等措施。

高优先级通信需要受到保护，但也必须设置额度。

网络控制面与业务数据面应当具有相互隔离的最低资源预算，避免业务队列占满后连必要的网络恢复消息都无法处理。

### 20.3 控制面与数据面分离

<grid columns={2} gap={2}>
  <grid-item>
    <box border radius="lg" padding={3} gap={1}>
      **Control Plane**
      <caption>发现邻居、更新路由、维护角色、处理网络状态</caption>
    </box>
  </grid-item>
  <grid-item>
    <box border radius="lg" padding={3} gap={1}>
      **Data Plane**
      <caption>根据有效转发表处理业务数据包</caption>
    </box>
  </grid-item>
</grid>

控制面负责生成路由状态，数据面只能依据已验证且未过期的转发信息进行处理。

两者应独立统计资源开销，便于评估某种路由算法究竟消耗了多少网络容量来维护自身。

---

## 21. 网络协议状态机与接口契约

### 21.1 网络接入状态机

每个设备可以具有多个独立的 Network Attachment，每个接入关系分别维护状态。

```mermaid
stateDiagram-v2
    [*] --> DETACHED
    DETACHED --> DISCOVERING
    DISCOVERING --> AUTHENTICATING
    DISCOVERING --> FORMING
    AUTHENTICATING --> ATTACHED
    AUTHENTICATING --> BACKOFF
    FORMING --> ATTACHED
    FORMING --> BACKOFF
    ATTACHED --> DEGRADED
    DEGRADED --> ATTACHED
    DEGRADED --> DISCONNECTED
    ATTACHED --> DISCONNECTED
    DISCONNECTED --> RECOVERING
    RECOVERING --> ATTACHED
    RECOVERING --> BACKOFF
    BACKOFF --> DISCOVERING
    ATTACHED --> LEAVING
    LEAVING --> DETACHED
```

| 状态 | 含义 |
|---|---|
| DETACHED | 未建立网络接入 |
| DISCOVERING | 正在发现附近网络 |
| AUTHENTICATING | 执行身份认证 |
| FORMING | 创建授权的局部网络 |
| ATTACHED | 已建立网络接入 |
| DEGRADED | 网络连接质量下降 |
| DISCONNECTED | 当前接入失效 |
| RECOVERING | 正在恢复接入 |
| BACKOFF | 等待下一次允许的尝试 |
| LEAVING | 正在释放网络关系 |

接入状态、邻居状态、网络角色状态、物理电源状态及消息投递状态必须分别管理，不能用一个全局 `connected` 字段表达所有情况。

### 21.2 Network Runtime 接口

继续沿用之前确定的 C ABI 设计。

```c
typedef struct uim_network uim_network_t;
typedef struct uim_network_config uim_network_config_t;
typedef struct uim_network_packet uim_network_packet_t;
typedef struct uim_network_target uim_network_target_t;
typedef struct uim_network_status uim_network_status_t;
typedef struct uim_network_tx_handle uim_network_tx_handle_t;

int uim_network_initialize(
    uim_network_t *network,
    const uim_network_config_t *config
);

int uim_network_start(
    uim_network_t *network
);

int uim_network_stop(
    uim_network_t *network
);

int uim_network_send(
    uim_network_t *network,
    const uim_network_target_t *target,
    const uim_network_packet_t *packet,
    uim_network_tx_handle_t *out
);

int uim_network_get_status(
    uim_network_t *network,
    uim_network_status_t *out
);

int uim_network_poll(
    uim_network_t *network,
    uint64_t now_ns
);
```

`uim_network_send()` 返回成功仅表示网络运行时受理了数据包，实际发送结果需要通过异步事件通知消息层。

### 21.3 Routing Provider 接口

```c
typedef struct uim_route_query uim_route_query_t;
typedef struct uim_route_result uim_route_result_t;
typedef struct uim_neighbor_event uim_neighbor_event_t;
typedef struct uim_routing_event uim_routing_event_t;
typedef struct uim_routing_context uim_routing_context_t;

typedef struct {
    uint32_t abi_version;
    size_t struct_size;

    int (*initialize)(
        void *ctx,
        const uim_routing_context_t *runtime
    );

    int (*on_neighbor_event)(
        void *ctx,
        const uim_neighbor_event_t *event
    );

    int (*on_control_message)(
        void *ctx,
        const uint8_t *data,
        size_t length
    );

    int (*resolve_route)(
        void *ctx,
        const uim_route_query_t *query,
        uim_route_result_t *out
    );

    int (*on_route_event)(
        void *ctx,
        const uim_routing_event_t *event
    );

    int (*poll)(
        void *ctx,
        uint64_t now_ns
    );

    int (*deinitialize)(
        void *ctx
    );

} uim_routing_provider_ops_t;
```

Routing Provider 可以通过运行时提供的受限上下文访问：

| 服务 | 用途 |
|---|---|
| Neighbor Service | 获取本地邻居信息 |
| Resource Service | 获取本地资源及转发预算 |
| Clock Service | 获取统一时间 |
| Control Message Service | 发送网络控制信息 |
| Route Storage | 管理有界路由状态 |
| Event Service | 发布路由变化事件 |
| Policy Service | 获取网络及安全策略 |

Routing Provider 不得访问仿真引擎的全局拓扑对象，也不得直接访问真实无线驱动。

### 21.4 Link Provider 接口

```c
typedef struct uim_link_info uim_link_info_t;
typedef struct uim_link_address uim_link_address_t;
typedef struct uim_link_frame uim_link_frame_t;
typedef struct uim_link_metrics uim_link_metrics_t;

typedef struct {
    uint32_t abi_version;
    size_t struct_size;

    int (*probe)(void *ctx);

    int (*initialize)(void *ctx);

    int (*get_info)(
        void *ctx,
        uim_link_info_t *out
    );

    int (*send_frame)(
        void *ctx,
        const uim_link_address_t *destination,
        const uim_link_frame_t *frame
    );

    int (*get_metrics)(
        void *ctx,
        const uim_link_address_t *peer,
        uim_link_metrics_t *out
    );

    int (*set_power_state)(
        void *ctx,
        uint32_t power_state
    );

    int (*deinitialize)(void *ctx);

} uim_link_provider_ops_t;
```

对于已经提供完整网络服务的协议，应通过 Network Provider 适配，不强制暴露其内部物理帧。

### 21.5 强制接口约束

| 编号 | 约束 |
|---|---|
| NET-API-001 | 每个设备具有独立网络上下文 |
| NET-API-002 | 支持多网络接口及多接入关系 |
| NET-API-003 | 路由算法可注册及替换 |
| NET-API-004 | 不允许直接访问仿真全局拓扑 |
| NET-API-005 | 网络活动通过资源管理器准入 |
| NET-API-006 | 所有路由表及邻居表具有上限 |
| NET-API-007 | 发送及路由发现支持异步完成 |
| NET-API-008 | 时间来自平台注入的统一时钟 |
| NET-API-009 | 路由状态具有有效期 |
| NET-API-010 | 真实与虚拟网络共用核心契约 |
| NET-API-011 | 支持明确的错误状态及诊断事件 |
| NET-API-012 | ABI 版本与协议版本独立管理 |

### 21.6 标准错误码

| 错误码 | 说明 |
|---|---|
| `UIM_ERR_NETWORK_UNAVAILABLE` | 网络不可用 |
| `UIM_ERR_INTERFACE_UNAVAILABLE` | 网络接口不可用 |
| `UIM_ERR_NEIGHBOR_LIMIT` | 邻居表容量不足 |
| `UIM_ERR_ROUTE_TABLE_FULL` | 路由表容量不足 |
| `UIM_ERR_NO_ROUTE` | 当前没有可用路由 |
| `UIM_ERR_ROUTE_PENDING` | 路由正在发现 |
| `UIM_ERR_ROUTE_EXPIRED` | 路由已经过期 |
| `UIM_ERR_LINK_DOWN` | 链路失效 |
| `UIM_ERR_LINK_ASYMMETRIC` | 链路不满足双向要求 |
| `UIM_ERR_HOP_LIMIT` | 达到最大转发跳数 |
| `UIM_ERR_FORWARDING_DENIED` | 本地策略不允许转发 |
| `UIM_ERR_ENERGY_BUDGET` | 能源预算不足 |
| `UIM_ERR_PROTOCOL_MISMATCH` | 网络协议不兼容 |
| `UIM_ERR_NETWORK_TRUST` | 网络信任验证失败 |
| `UIM_ERR_CONTACT_UNAVAILABLE` | 当前没有有效通信机会 |

以上属于候选 ABI 契约。正式实现前需要补充完整结构体、实例创建销毁、异步回调、内存所有权、并发机制以及接口一致性测试。

---

## 22. 虚拟网络与真实网络统一适配

UIM 的首要目标是仿真平台，因此网络仿真必须做到真正的软件复用，而不是重新编写一套只用于演示的组网算法。

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center">
    **同一套 UIM Device Core**
    <text size="xs">Capability · Resource · Message · Network</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <box background="surface-secondary" radius="md" padding={3} align="center">
    **Routing Provider / Link Provider API**
  </box>
  <grid columns={2} gap={3}>
    <grid-item>
      <box border radius="lg" padding={2} gap={2}>
        <box background="#167c80" theme="dark" radius="md" padding={2} align="center">虚拟网络适配</box>
        {#each ["虚拟通信接口","虚拟无线信道","动态物理链路","传播延迟与丢包","虚拟电源状态","故障注入"] as s}
          <box background="surface-secondary" radius="sm" padding={2} align="center"><text size="xs">{s}</text></box>
        {/each}
      </box>
    </grid-item>
    <grid-item>
      <box border radius="lg" padding={2} gap={2}>
        <box background="#946b3c" theme="dark" radius="md" padding={2} align="center">真实网络适配</box>
        {#each ["真实无线驱动","成熟协议栈","实际链路状态","硬件发送接收","系统电源管理","设备故障状态"] as s}
          <box background="surface-secondary" radius="sm" padding={2} align="center"><text size="xs">{s}</text></box>
        {/each}
      </box>
    </grid-item>
  </grid>
  <caption>相同 Routing Provider 可以在符合其通信要求的不同适配层上运行；成熟网络协议也可以作为独立的 Native Provider 接入。</caption>
</box>

### 22.1 分级网络仿真模型

| 等级 | 仿真内容 | 初步用途 |
|---|---|---|
| NET-S0 | 理想直接通信 | 消息及能力单元测试 |
| NET-S1 | 距离连通、延迟及丢包 | 基础自动组网 |
| NET-S2 | 分布式路由、带宽、队列及休眠 | 第一版完整网络仿真 |
| NET-S3 | 无线竞争、干扰及传播模型 | 网络性能研究 |
| NET-S4 | 外部专业网络仿真器 | 真实协议评估 |
| NET-S5 | 真实硬件与仿真网络结合 | 硬件在环测试 |

NET-S1 和 NET-S2 是第一阶段重点。

需要注意，这里的 NET-S 系列表示网络仿真精度，而之前的 N0–N5 表示网络功耗运行模式，二者不是同一个分类。

### 22.2 仿真引擎与路由模块的边界

| 仿真引擎负责 | 设备网络运行时负责 |
|---|---|
| 计算物理传播条件 | 执行邻居发现 |
| 注入链路丢包 | 测量及更新链路质量 |
| 模拟设备移动 | 维护本地邻居表 |
| 模拟无线收发事件 | 学习及选择有效路由 |
| 模拟通信能耗 | 执行资源准入 |
| 注入节点及网络故障 | 执行故障恢复 |
| 计算参考最优路径 | 根据局部知识独立运行 |

**仿真平台应能够验证路由算法，而不是替代路由算法。**

---

## 23. 网络安全与信任边界

虽然完整安全模型将在 UIM-SPEC-008 中设计，但网络规范必须提前明确安全约束。

| 编号 | 安全要求 |
|---|---|
| NET-SEC-001 | 未授权设备不得加入受保护网络 |
| NET-SEC-002 | 邻居存在不代表具有业务访问权限 |
| NET-SEC-003 | 路由控制消息应具备适当的认证及完整性保护 |
| NET-SEC-004 | 网络角色不得由不可信通告直接激活 |
| NET-SEC-005 | 跨网络互联必须符合双方安全策略 |
| NET-SEC-006 | 转发节点不得篡改业务消息来源 |
| NET-SEC-007 | 网络控制及缓存资源应防止恶意耗尽 |
| NET-SEC-008 | 设备重启后不得无条件接受旧控制状态 |
| NET-SEC-009 | 撤销信任的设备不得继续获得新的授权网络服务 |
| NET-SEC-010 | 虚拟网络与真实控制网络默认隔离 |

安全状态也具有分布式系统固有的限制。例如网络分区中的节点可能暂时无法获得最新凭据撤销信息。

因此系统需要明确离线授权的有效期限、权限限制以及无法确认信任状态时的处理策略。

---

## 24. 网络监控与仿真可视化

未来 UIM Simulator 的网络管理界面，应允许研发人员实时查看网络状态，并能够区分设备真实拥有的信息和仿真引擎掌握的全局信息。

### 24.1 网络可视化图层

| 图层 | 展示内容 |
|---|---|
| Physical Layer | 节点位置及潜在物理链路 |
| Neighbor Layer | 实际发现的邻居关系 |
| Routing Layer | 当前有效路由及下一跳 |
| Traffic Layer | 消息传输量与队列负载 |
| Energy Layer | 电池状态及转发能耗 |
| Role Layer | 终端、路由、代理、网关等角色 |
| Partition Layer | 仿真观测到的网络分区 |
| Event Layer | 入网、离线、故障及恢复事件 |
| Capability Layer | 节点具备的能力及服务 |

### 24.2 动态拓扑交互原型

下面是一个简化的多区域网络模型。可以调整节点数量、通信范围、移动节点比例，并模拟网络分区及恢复。

{@body const [nodesN,setNodesN]=DIL.useState("60")}
{@body const [radiusN,setRadiusN]=DIL.useState(85)}
{@body const [movingN,setMovingN]=DIL.useState(20)}
{@body const [timeN,setTimeN]=DIL.useState(0)}
{@body const [partitionN,setPartitionN]=DIL.useState(false)}
{@body const [showLinksN,setShowLinksN]=DIL.useState(true)}
{@body const [selectedN,setSelectedN]=DIL.useState("0")}
{@body const ns006=DIL.useMemo(()=>Array.from({length:Number(nodesN)},(_,i)=>{const a=Math.sin(i*123.71+3)*43758.5453;const b=Math.sin(i*311.19+6)*24634.6345;const mobile=i%100<movingN;const baseX=15+(a-Math.floor(a))*570;const baseY=15+(b-Math.floor(b))*290;return {id:i,x:Math.max(12,Math.min(588,baseX+(mobile?Math.sin(i+timeN*.13)*50:0))),y:Math.max(12,Math.min(308,baseY+(mobile?Math.cos(i+timeN*.1)*30:0))),kind:i%17===0?"gateway":mobile?"mobile":i%3===0?"router":"endpoint",energy:30+Math.floor((a-Math.floor(a))*70)}}),[nodesN,movingN,timeN])}
{@body const es006=DIL.useMemo(()=>ns006.flatMap((a,i)=>ns006.slice(i+1).filter(b=>Math.hypot(a.x-b.x,a.y-b.y)<=radiusN&&(!partitionN||(a.x<300)===(b.x<300))).map(b=>[a.id,b.id])),[ns006,radiusN,partitionN])}
{@body const comps006=DIL.useMemo(()=>{const adj=ns006.map(()=>[]);for(const [a,b] of es006){adj[a].push(b);adj[b].push(a)}const labels=ns006.map(()=>-1);let k=0;for(const n of ns006){if(labels[n.id]>=0)continue;const q=[n.id];labels[n.id]=k;while(q.length){const a=q.pop();for(const b of adj[a])if(labels[b]<0){labels[b]=k;q.push(b)}}k++}return {labels,count:k,adj}},[ns006,es006])}
{@body const activeN=ns006[Number(selectedN)]||ns006[0]}
{@body const largest006=Math.max(...ns006.map(n=>comps006.labels.filter(c=>c===comps006.labels[n.id]).length))}
<card gap={3}>
  <row align="center">
    <icon name="network" size="lg"/>
    **UIM Network Laboratory**
    <spacer/>
    <caption>拓扑模型原型</caption>
  </row>
  <grid columns={4} gap={1}>
    <grid-item><caption>设备</caption><title size="xl">{ns006.length}</title></grid-item>
    <grid-item><caption>潜在链路</caption><title size="xl">{es006.length}</title></grid-item>
    <grid-item><caption>连通分量</caption><title size="xl">{comps006.count}</title></grid-item>
    <grid-item><caption>最大连通占比</caption><title size="xl">{Math.round(largest006/ns006.length*100)}%</title></grid-item>
  </grid>
  <box background="#112332" theme="dark" radius="lg" padding={1}>
    <svg viewBox="0 0 600 325" width="100%">
      <defs><pattern id="net006grid" width="25" height="25" patternUnits="userSpaceOnUse"><path d="M25 0H0V25" stroke="#4e6b7e" strokeWidth=".6" opacity=".23" fill="none"/></pattern></defs>
      <rect width="600" height="325" fill="url(#net006grid)"/>
      {#if partitionN}
        <rect x="293" y="0" width="14" height="325" fill="#ca6863" opacity=".22"/>
        <line x1="300" y1="0" x2="300" y2="325" stroke="#e08077" strokeDasharray="6 5" strokeWidth="2"/>
        <text x="310" y="18" fill="#e5a8a2" fontSize="10">网络隔离</text>
      {/if}
      {#if showLinksN}
        {#each es006 as e}
          <line x1={ns006[e[0]].x} y1={ns006[e[0]].y} x2={ns006[e[1]].x} y2={ns006[e[1]].y} stroke={e.includes(activeN.id)?"#f1cb82":"#4d938e"} strokeWidth={e.includes(activeN.id)?1.5:.75} opacity={e.includes(activeN.id)?.9:.32}/>
        {/each}
      {/if}
      <circle cx={activeN.x} cy={activeN.y} r={radiusN} fill="#e9c27b" fillOpacity=".025" stroke="#e9c27b" strokeDasharray="5 4" strokeOpacity=".5"/>
      {#each ns006 as n}
        {#if n.kind==="gateway"}
          <rect x={n.x-6} y={n.y-6} width="12" height="12" rx="2" fill="#6aace4"/>
        {:else if n.kind==="mobile"}
          <path d={`M${n.x} ${n.y-7}l6 12h-12Z`} fill="#b79ce8"/>
        {:else}
          <circle cx={n.x} cy={n.y} r={n.kind==="router"?5:3.5} fill={n.kind==="router"?"#e0b56b":"#54cba6"}/>
        {/if}
        {#if n.id===activeN.id}
          <circle cx={n.x} cy={n.y} r="11" fill="none" stroke="#ffffff" strokeWidth="1.5"/>
          <text x={Math.min(n.x+12,555)} y={Math.max(12,n.y-10)} fill="white" fontSize="10">N-{n.id}</text>
        {/if}
      {/each}
    </svg>
    <row wrap="wrap" justify="center" gap={3}>
      {#each [["#54cba6","终端"],["#e0b56b","路由"],["#6aace4","网关"],["#b79ce8","移动节点"]] as c}
        <row align="center" gap={1}><box background={c[0]} size="9px" radius="sm"/><text size="2xs" color="#d2dee8">{c[1]}</text></row>
      {/each}
    </row>
  </box>
  <label>设备数量</label>
  <segmented-control value={nodesN} onChange={v=>{setNodesN(v);setSelectedN("0")}} options={[{"label":"30","value":"30"},{"label":"60","value":"60"},{"label":"100","value":"100"},{"label":"200","value":"200"}]}/>
  {#each [{l:"抽象通信半径",v:radiusN,s:setRadiusN,min:30,max:150,step:5,u:"m"},{l:"移动节点候选比例",v:movingN,s:setMovingN,min:0,max:100,step:5,u:"%"},{l:"移动场景步进",v:timeN,s:setTimeN,min:0,max:100,step:1,u:""}] as c}
    <row align="center"><label>{c.l}</label><spacer/>**{c.v} {c.u}**</row>
    <slider value={c.v} onChange={c.s} min={c.min} max={c.max} step={c.step}/>
  {/each}
  <checkbox checked={partitionN} onChange={setPartitionN}>模拟左右区域之间的通信中断</checkbox>
  <checkbox checked={showLinksN} onChange={setShowLinksN}>显示潜在物理链路</checkbox>
  <divider/>
  <label>查看节点</label>
  <select value={selectedN} onChange={setSelectedN} options={ns006.map(n=>({label:`Node-${n.id}`,value:String(n.id)}))}/>
  <grid columns={3} gap={2}>
    <grid-item><caption>物理邻接节点</caption><title size="lg">{comps006.adj[activeN.id].length}</title></grid-item>
    <grid-item><caption>示例电量</caption><title size="lg">{activeN.energy}%</title></grid-item>
    <grid-item><caption>连通分量</caption><title size="lg">{comps006.labels[activeN.id]+1}</title></grid-item>
  </grid>
  <button block color="secondary" variant="outline" onClick={()=>{setNodesN("60");setRadiusN(85);setMovingN(20);setTimeN(0);setPartitionN(false);setShowLinksN(true);setSelectedN("0")}}>重置网络实验</button>
  <caption>本原型根据距离计算无向物理连通图，移动候选比例由节点编号简化确定，节点角色仅用于展示。未实现分布式路由、实际邻居发现、无线竞争、能源调度或网络协议栈，因此物理连通率不等于实际消息可达率。</caption>
</card>

正式的 UIM Simulator 应支持对任意节点查看其真实运行时的 Neighbor Table、Routing Table、Forwarding Table、资源租约、消息缓存及网络事件日志。

这些数据不应通过全局仿真结果反向生成，否则无法用于验证核心软件。

---

## 25. 网络性能与评价指标

后续 UIM 可能同时研究多种路由算法，因此需要从第一阶段建立统一的测试评价体系。

| 指标 | 定义 |
|---|---|
| PDR | 有效送达业务消息数 / 有效发送消息数 |
| P50 / P95 / P99 Latency | 业务消息投递时延分布 |
| Route Discovery Time | 从发起发现到获得有效路径的时间 |
| Recovery Time | 故障发生后恢复指定通信条件的时间 |
| Routing Overhead | 网络控制消息产生的字节数及无线占用 |
| Goodput | 单位时间成功送达的业务负载 |
| Energy per Delivered Byte | 单位有效送达字节的能源成本 |
| Energy per Delivered Message | 每条有效送达消息的能源成本 |
| Node Lifetime | 节点达到预定义能源保护条件的时间 |
| Network Lifetime | 网络无法维持指定服务质量的时间 |
| Routing Table Size | 每节点路由状态占用 |
| Neighbor Table Size | 每节点邻居状态占用 |
| Queue Drop Rate | 因队列及资源限制产生的丢弃比例 |
| Role Churn | 单位时间网络角色变化次数 |
| Fairness | 转发负载及能源消耗的公平程度 |
| Availability | 指定业务在给定时间窗口内的可用程度 |

特别是 Network Lifetime，不应该简单定义为第一台设备耗尽电量。

对于 UIM，网络寿命更适合定义为：**在给定任务、覆盖范围、服务质量和能源预算约束下，网络能够继续提供所需能力的时间。**

这可以使网络性能评价与整个能力驱动系统的最终目标保持一致。

---

## 26. 软件工程目录规划

```text
uim/
├── core/
│   ├── device/
│   ├── capability/
│   ├── resource/
│   ├── energy/
│   ├── spatial/
│   ├── local_world/
│   ├── messaging/
│   │
│   └── network/
│       ├── identity/
│       ├── addressing/
│       ├── interface/
│       ├── attachment/
│       ├── discovery/
│       ├── neighbor/
│       ├── link/
│       ├── role/
│       ├── topology/
│       ├── routing/
│       │   ├── provider/
│       │   ├── table/
│       │   ├── metric/
│       │   └── policy/
│       ├── forwarding/
│       ├── partition/
│       ├── federation/
│       ├── sleep/
│       ├── proxy/
│       ├── contact/
│       ├── congestion/
│       └── diagnostics/
│
├── providers/
│   ├── routing/
│   │   ├── direct/
│   │   ├── reactive/
│   │   └── native/
│   ├── simulation/
│   │   └── network/
│   └── hardware/
│       └── network/
│
├── simulator/
│   ├── world/
│   ├── environment/
│   ├── mobility/
│   ├── energy/
│   └── network/
│       ├── channel/
│       ├── propagation/
│       ├── interference/
│       ├── topology_truth/
│       ├── reference_routing/
│       ├── fault/
│       └── metrics/
│
├── integrations/
│   ├── openthread/
│   ├── ns3/
│   └── native_ip/
│
├── specifications/
│   ├── schemas/
│   │   ├── network.schema.json
│   │   ├── interface.schema.json
│   │   ├── neighbor.schema.json
│   │   ├── route.schema.json
│   │   ├── role.schema.json
│   │   ├── contact.schema.json
│   │   └── network_policy.schema.json
│   └── registry/
│       ├── network_profiles/
│       ├── routing_profiles/
│       └── link_profiles/
│
└── tests/
    ├── network/
    ├── routing/
    ├── partition/
    ├── federation/
    ├── sleep/
    ├── mobility/
    ├── security/
    └── scalability/
```

必须在 CI 中检查以下依赖关系：

```text
Message Runtime
       ↓
Network API
       ↓
Network Runtime
       ↓
Routing / Link Provider API
       ↓
Platform Adapter

Device Core ──禁止依赖──> Simulator Truth
Routing Provider ──禁止依赖──> Global Topology
```

以上是逻辑模块划分，不要求每个目录都成为独立的库。实际 MCU 版本应支持按编译配置裁剪。

---

## 27. 仿真验证场景

建议针对网络模型建立独立的仿真测试套件。

| 编号 | 验证场景 | 验证目标 |
|---|---|---|
| NET-SIM-001 | 单节点启动 | 自动初始化网络接口 |
| NET-SIM-002 | 两节点相遇 | 自动发现及建立邻居关系 |
| NET-SIM-003 | 多节点启动 | 自主组网 |
| NET-SIM-004 | 无云端网络 | 局部通信不依赖云端 |
| NET-SIM-005 | 多跳通信 | 分布式路由及转发 |
| NET-SIM-006 | 非对称链路 | 不错误使用不满足条件的链路 |
| NET-SIM-007 | 路由节点退出 | 有界路由恢复 |
| NET-SIM-008 | 路由节点低电量 | 能源保护及职责释放 |
| NET-SIM-009 | 休眠设备接入 | 周期唤醒及代理缓存 |
| NET-SIM-010 | 节点移动 | 邻居及可达性更新 |
| NET-SIM-011 | 网络分区 | 各分区独立运行 |
| NET-SIM-012 | 网络重新连接 | 路由及目录恢复协调 |
| NET-SIM-013 | 不可信网络接入 | 保持安全隔离 |
| NET-SIM-014 | 间歇连接 | 有界异步消息转发 |
| NET-SIM-015 | 多网络接口 | 网络身份一致性 |
| NET-SIM-016 | 网络拥塞 | 流量限制及背压 |
| NET-SIM-017 | 控制消息丢失 | 路由状态合理失效 |
| NET-SIM-018 | 旧路由乱序到达 | 不覆盖更新状态 |
| NET-SIM-019 | 大量节点同时入网 | 控制消息开销可控 |
| NET-SIM-020 | 多区域网络 | 分层路由及地址解析 |
| NET-SIM-021 | 路由算法替换 | Provider 接口兼容 |
| NET-SIM-022 | 确定性场景回放 | 相同输入产生可重复结果 |
| NET-SIM-023 | 虚实网络混合 | 核心运行时复用 |
| NET-SIM-024 | 网络资源耗尽 | 有界拒绝，不发生运行时崩溃 |

---

## 28. 正式验收标准

### 28.1 功能验收

| 编号 | 验收要求 |
|---|---|
| NET-AC-001 | 设备能够自动发现通信接口 |
| NET-AC-002 | 无云端情况下能够自主建立授权网络 |
| NET-AC-003 | 支持邻居自动发现、验证及失效 |
| NET-AC-004 | 支持设备身份与网络地址分离 |
| NET-AC-005 | 支持多跳设备通信 |
| NET-AC-006 | 支持可替换的路由 Provider |
| NET-AC-007 | 路由状态符合对应协议的防环约束 |
| NET-AC-008 | 支持动态拓扑及节点移动 |
| NET-AC-009 | 支持动态网络角色 |
| NET-AC-010 | 支持基于能源及资源的转发准入 |
| NET-AC-011 | 支持休眠终端通信 |
| NET-AC-012 | 支持网络分区后的局部自治 |
| NET-AC-013 | 支持授权网络之间的互联 |
| NET-AC-014 | 支持间歇连接网络 |
| NET-AC-015 | 支持多通信介质适配 |
| NET-AC-016 | 支持分层网络状态管理 |
| NET-AC-017 | 网络控制及转发开销纳入能耗账本 |
| NET-AC-018 | 支持网络拥塞及资源保护 |
| NET-AC-019 | 仿真与真实网络共享核心接口 |
| NET-AC-020 | 设备无法访问未授权仿真全局拓扑 |
| NET-AC-021 | 支持网络事件、状态和路由诊断 |
| NET-AC-022 | 支持确定性仿真及回放 |
| NET-AC-023 | 网络异常不影响无关设备能力运行 |
| NET-AC-024 | 所有网络状态和缓存具备明确容量上限 |

### 28.2 量化验收指标

| 指标 | 候选目标 |
|---|---|
| 非授权网络接入成功次数 | 0 |
| 跨设备网络状态污染 | 0 |
| 非授权全局拓扑访问 | 0 |
| 超过 Hop Limit 的转发次数 | 0 |
| 超出资源预算的正常转发准入 | 0 |
| 无故障理想网络消息送达率 | 100% |
| 正常测试后的路由资源泄漏 | 0 |
| 基础网络自动化用例通过率 | 100% |
| 首版逻辑仿真节点规模 | ≥100 |
| 扩展版逻辑仿真节点规模 | ≥10,000 |
| 相同场景确定性回放 | 通过 |
| 路由发现及恢复时延 | 根据具体协议、场景及配置冻结 |
| 节点平均功耗 | 根据硬件模型及网络负载冻结 |
| 网络控制消息占比 | 根据工作负载冻结 |
| 单节点网络运行时内存 | 根据目标硬件冻结 |

这些量化值属于建议的研发验收目标，不是已经获得的测试结果。

尤其需要注意，100% 的理想模型送达率仅适用于没有故障、没有过期、资源充足、目标可达的测试条件，不应被理解为真实无线网络的可靠性承诺。

---

## 29. 第一阶段研发优先级

第一阶段的目标是验证真正的分布式网络运行时，而不是立即实现所有复杂组网技术。

{@body const netTasks006=[
["网络身份及接口模型","P0"],
["网络 Provider 注册及发现","P0"],
["本地邻居表","P0"],
["邻居发现及链路验证","P0"],
["网络接入状态机","P0"],
["直接通信 Provider","P0"],
["基础按需路由 Provider","P0"],
["路由状态及有界转发表","P0"],
["基础防环及过期处理","P0"],
["虚拟通信介质","P0"],
["网络资源及能耗关联","P0"],
["网络诊断及二维拓扑","P0"],
["故障注入及确定性测试","P0"],
["动态网络角色","P1"],
["能量感知路由评价","P1"],
["休眠通信及父节点代理","P1"],
["移动网络接入恢复","P1"],
["网络分区及局部自治","P1"],
["网络融合及目录协调","P1"],
["多网络接口适配","P1"],
["网络拥塞控制","P1"],
["分层路由及地址解析","P2"],
["间歇连接及存储转发","P2"],
["成熟无线协议集成","P2"],
["专业网络仿真器集成","P2"],
["万级及更大规模仿真","P2"],
["真实硬件及虚实混合","P2"]]}
{@body const [filter006,setFilter006]=DIL.useState("all")}
{@body const [done006,setDone006]=DIL.useState([])}
<card gap={3}>
  <row align="center">
    **UIM-SPEC-006 研发任务清单**
    <spacer/>
    <caption>{done006.length} / {netTasks006.length}</caption>
  </row>
  <grid columns={3} gap={2}>
    {#each ["P0","P1","P2"] as p}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2}>
          <caption>{p} {p==="P0"?"基础":p==="P1"?"扩展":"高级"}</caption>
          <title size="2xl">{netTasks006.filter(t=>t[1]===p).length}</title>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box background="surface-tertiary" height="8px" radius="full" clip={true}>
    <box background="#329b81" height="8px" width={`${done006.length/netTasks006.length*100}%`}/>
  </box>
  <segmented-control value={filter006} onChange={setFilter006} options={[{"label":"全部","value":"all"},{"label":"P0","value":"P0"},{"label":"P1","value":"P1"},{"label":"P2","value":"P2"}]}/>
  {#each netTasks006.filter(t=>filter006==="all"||t[1]===filter006) as t}
    <row align="center">
      <checkbox checked={done006.includes(t[0])} onChange={v=>setDone006(old=>v?[...old,t[0]]:old.filter(x=>x!==t[0]))}>{t[0]}</checkbox>
      <spacer/>
      <caption>{t[1]}</caption>
    </row>
    <divider color="subtle"/>
  {/each}
  <button block color="secondary" variant="outline" onClick={()=>GenUI.copy(netTasks006.map(t=>`- [${done006.includes(t[0])?"x":" "}] ${t[1]} ${t[0]}`).join("\n"))}><icon name="copy" size="sm"/> 复制研发清单</button>
  <caption>当前所有项目均处于设计阶段。真实网络部署前必须完成相应安全机制验证，不受上述研发排序限制。</caption>
</card>

---

## 30. 子规范与架构决策

### 30.1 子规范划分

| 编号 | 名称 |
|---|---|
| UIM-SPEC-006-01 | 网络领域模型与身份规范 |
| UIM-SPEC-006-02 | 网络发现与自动组网规范 |
| UIM-SPEC-006-03 | 邻居与链路管理规范 |
| UIM-SPEC-006-04 | 网络角色及生命周期规范 |
| UIM-SPEC-006-05 | 路由 Provider 与转发规范 |
| UIM-SPEC-006-06 | 能源感知网络规范 |
| UIM-SPEC-006-07 | 休眠设备与网络代理规范 |
| UIM-SPEC-006-08 | 移动设备网络接入规范 |
| UIM-SPEC-006-09 | 网络分区及网络融合规范 |
| UIM-SPEC-006-10 | 间歇连接网络规范 |
| UIM-SPEC-006-11 | 多通信介质适配规范 |
| UIM-SPEC-006-12 | 分层网络及规模扩展规范 |
| UIM-SPEC-006-13 | 网络安全与资源保护规范 |
| UIM-SPEC-006-14 | 网络接口及数据契约 |
| UIM-SPEC-006-15 | 网络仿真及验收规范 |

### 30.2 核心架构决策 ADR

| 决策编号 | 设计决策 |
|---|---|
| ADR-NET-001 | 网络不依赖固定中心及云端 |
| ADR-NET-002 | 网络身份与设备身份分离 |
| ADR-NET-003 | 设备支持多个网络接口及接入关系 |
| ADR-NET-004 | 链路采用有向关系建模 |
| ADR-NET-005 | 路由节点依据局部网络知识运行 |
| ADR-NET-006 | 网络角色支持动态调整 |
| ADR-NET-007 | 路由算法采用可插拔 Provider |
| ADR-NET-008 | 路由协议自身负责防环 |
| ADR-NET-009 | 能源预算作为转发准入条件 |
| ADR-NET-010 | 休眠终端与持续路由角色分离 |
| ADR-NET-011 | 网络分区视为可处理的正常运行状态 |
| ADR-NET-012 | 跨网络默认采用授权联邦互联 |
| ADR-NET-013 | 支持有界间歇消息转发 |
| ADR-NET-014 | 分层路由限制局部状态规模 |
| ADR-NET-015 | 网络控制面与数据面分离 |
| ADR-NET-016 | 仿真和硬件共用核心网络运行时 |
| ADR-NET-017 | 仿真全局拓扑仅用于物理模型和测试基准 |
| ADR-NET-018 | 优先复用成熟底层网络协议 |

这些 ADR 都是本次提出的候选架构决策，尚未正式冻结。

---

## 31. 当前需要保留的技术开放问题

为了避免后续开发 Agent 擅自做出影响整个项目的技术选择，建议将以下问题纳入正式的架构待决事项。

| 编号 | 开放问题 | 建议处理阶段 |
|---|---|---|
| NET-OPEN-001 | 第一版按需路由协议的精确算法及防环条件 | 核心数据契约阶段 |
| NET-OPEN-002 | 普通 MCU 节点的网络内存预算 | 硬件目标确定后 |
| NET-OPEN-003 | 全电池网络的休眠协调模式 | 低功耗专项仿真 |
| NET-OPEN-004 | 区域划分及动态边界管理机制 | 大规模仿真阶段 |
| NET-OPEN-005 | 不同协议之间的统一路由代价表达 | 多协议适配阶段 |
| NET-OPEN-006 | 分区重新连接后的任务一致性 | UIM-SPEC-007 |
| NET-OPEN-007 | 网络身份凭据及离线认证机制 | UIM-SPEC-008 |
| NET-OPEN-008 | 分布式仿真与真实时间映射 | 仿真平台详细设计 |
| NET-OPEN-009 | 间歇网络协议复用及缓存责任语义 | 专项协议设计 |
| NET-OPEN-010 | 网络规模、延迟、功耗的实际性能边界 | 仿真及硬件验证 |

目前的规范已经定义了网络领域模型和主要机制，但尚未形成完整可执行的路由协议，也没有生成实际 Schema、可编译接口及仿真测试工程。

这是后续详细设计必须补齐的部分。

---

## 32. UIM 核心模型设计进度

<card gap={3}>
  <grid columns={3} gap={2}>
    <grid-item>
      <caption>核心领域模型</caption>
      <title size="2xl">10</title>
    </grid-item>
    <grid-item>
      <caption>已有专项草案</caption>
      <title size="2xl" color="success">6</title>
    </grid-item>
    <grid-item>
      <caption>正式冻结</caption>
      <title size="2xl">0</title>
    </grid-item>
  </grid>
  <box background="surface-tertiary" height="8px" radius="full" clip={true}>
    <box background="#329b81" width="60%" height="8px"/>
  </box>
  {#each [
    ["Device","设备模型","V0.2 草案",true],
    ["Capability","能力模型","V0.2 草案",true],
    ["Resource","资源与能耗模型","V0.1 草案",true],
    ["Environment","环境与空间模型","V0.1 草案",true],
    ["Message","统一消息模型","V0.1 草案",true],
    ["Network","网络与路由模型","V0.1 草案",true],
    ["Task","任务模型","下一步",false],
    ["Collaboration","分布式协作模型","下一步",false],
    ["Security","安全与信任模型","待设计",false],
    ["Simulation","仿真模型","待详细设计",false]
  ] as s}
    <row align="center" gap={2}>
      <icon name={s[3]?"check-circle":s[2]==="下一步"?"circle-dot":"circle"} color={s[3]?"success":s[2]==="下一步"?"info":"tertiary"} size="sm"/>
      <box flex="1" gap={1}>
        <text size="sm" weight="medium">{s[1]}</text>
        <caption>{s[0]}</caption>
      </box>
      <text size="xs" color={s[3]?"success":s[2]==="下一步"?"info":"secondary"}>{s[2]}</text>
    </row>
    <divider color="subtle"/>
  {/each}
  <caption>60% 为已有专项设计草案的模型占比，不代表整体工程完成率。</caption>
</card>

---

# 33. 下一步：UIM-SPEC-007 任务与分布式协作模型规范

到目前为止，UIM 已经建立了六个基础模型。

但是这些模型解决的主要还是设备存在、感知、资源和互联的问题。接下来才真正进入 UIM 的核心价值层：**让网络中的设备根据任务目标主动组织能力，而不是等待人为指定每台设备的行为。**

<box border radius="xl" padding={3} gap={2}>
  <box background="#6556a0" theme="dark" radius="lg" padding={3} align="center">
    **Task & Collaboration**
    <text size="xs">目标描述 · 能力匹配 · 任务分解 · 协作执行</text>
  </box>
  <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
  <grid columns={2} gap={2}>
    {#each [["Device","执行主体"],["Capability","可用能力"],["Resource","资源约束"],["Environment","环境约束"],["Message","信息交互"],["Network","连接与可达性"]] as s}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={3} align="center">
          **{s[0]}**
          <caption>{s[1]}</caption>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box border radius="lg" padding={3} align="center">
    **分布式自治能力网络**
    <caption>从单个设备功能转变为整个网络提供服务</caption>
  </box>
</box>

下一份规范需要重点解决：

| 技术领域 | 核心问题 |
|---|---|
| 统一任务模型 | 如何描述目标而不是固定操作步骤 |
| 能力需求模型 | 如何声明任务需要的能力 |
| 任务自动分解 | 如何将复杂任务拆分为基础能力操作 |
| 设备匹配 | 如何找到能够执行任务的设备 |
| 资源预算 | 如何控制任务整体能源及资源消耗 |
| 协作关系 | 多个设备如何交换数据及依赖结果 |
| 分布式调度 | 无中心情况下如何协调任务 |
| 执行权 | 如何防止同一任务被非预期地重复执行 |
| 任务生命周期 | 如何管理任务创建、接受、执行及完成 |
| 故障恢复 | 设备失效后如何恢复可迁移任务 |
| 局部自治 | 网络分区后任务如何继续或安全暂停 |
| 结果验证 | 如何判断任务真正完成 |
| 规则与智能 | 如何逐步从固定规则演进到智能决策 |
| 仿真验证 | 如何测试多设备协作与资源消耗 |

<card gap={3}>
  <title size="lg">UIM-SPEC-007 任务与分布式协作模型规范</title>
  将前面六个领域模型连接起来，建立基于能力发现、资源约束、环境感知及网络状态的分布式任务执行体系。

  <button block onClick={()=>GenUI.issueNewTurn("开始设计 UIM-SPEC-007 任务与分布式协作模型规范，继承 UIM-SPEC-002 至 UIM-SPEC-006，重点设计目标驱动任务、能力需求、任务自动分解、设备匹配、资源预算、分布式协商、任务执行权、任务生命周期、任务依赖、数据流、故障恢复、网络分区一致性、本地自治、结果验证、规则引擎与智能决策扩展、统一接口契约、仿真验证及验收标准。要求硬件无关、低功耗、无固定中心、能力驱动及可持续扩展。")}>开始设计任务与分布式协作模型</button>
</card>

整个 UIM 系统正在逐步形成三个层次：

| 层次 | 核心模型 | 目标 |
|---|---|---|
| 基础存在层 | Device、Capability、Resource、Environment | 让设备能够独立存在、感知和运行 |
| 分布式互联层 | Message、Network | 让设备的能力及知识能够互联 |
| 自治协作层 | Task、Collaboration | 让整个网络能够共同完成任务 |

安全模型贯穿所有层次，仿真模型则负责验证所有层次。

**最终，UIM 网络本身将成为一个由大量异构设备共同提供能力的分布式运行平台，而不是一组需要人工逐台控制的联网设备。**