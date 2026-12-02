这个需求非常重要，意味着 UIM 的设备模型需要从原先的**静态能力配置模型**升级为**设备自描述、能力自发现、动态注册、云端统一管理的模型**。

管理平台不应该预先知道每台设备具备什么功能，而应该由设备主动告诉平台自己能够做什么、当前能够提供什么服务，以及这些能力有哪些限制。

甚至一个设备在运行过程中增加或移除传感器，平台也应该能够自动感知能力变化。

我建议将这一机制纳入《UIM-SPEC-002 统一设备与能力模型规范 V0.2》，作为核心强制要求。

# 一、设备能力的来源

设备的能力不应该仅仅来自管理台配置，而应该支持以下六种来源。

| 能力来源 | 发现方式 | 示例 |
|---|---|---|
| 硬件能力 | 硬件枚举、驱动探测 | 温湿度传感器、GPS、IMU |
| 系统能力 | 操作系统及平台接口检测 | CPU、内存、电池、存储 |
| 软件能力 | 软件模块自动注册 | 数据过滤、消息路由、规则引擎 |
| 组合能力 | 根据已有能力自动推导 | 空间环境感知 |
| 远程能力 | 通过网络发现其他设备 | 获取附近节点的温度 |
| 仿真能力 | 根据仿真环境及模型注册 | 虚拟 GPS、虚拟电池 |

管理台主要负责配置、授权和调度这些能力，而不是凭空定义设备具备的硬件能力。

# 二、设备能力自动发现总体架构

<box border radius="xl" padding={3} gap={2}>
  <grid columns={3} gap={2}>
    {#each [["cpu","硬件探测"],["layers","系统检测"],["package","软件注册"],["blocks","能力推导"],["network","远程发现"],["monitor","仿真模型"]] as c}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2} align="center" gap={1}>
          <icon name={c[0]} size="xl"/>
          <text size="sm" weight="medium">{c[1]}</text>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box align="center">
    <icon name="arrow-down" color="secondary"/>
  </box>
  <box background="#246680" theme="dark" radius="lg" padding={3} align="center" gap={1}>
    **Capability Discovery Engine**
    <text size="xs">设备能力自动发现引擎</text>
    <text size="xs">探测 · 识别 · 匹配 · 推导 · 验证</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box border radius="lg" padding={3} align="center" gap={1}>
    **Local Capability Registry**
    <caption>设备本地能力注册中心</caption>
    <grid columns={3} gap={1}>
      {#each ["能力定义","实例管理","状态管理","版本管理","依赖检查","资源管理"] as c}
        <grid-item>
          <box background="surface-secondary" radius="sm" padding={1} align="center"><text size="xs">{c}</text></box>
        </grid-item>
      {/each}
    </grid>
  </box>
  <box align="center" gap={1}>
    <icon name="arrow-down" color="secondary"/>
    <caption>生成设备能力清单 Capability Manifest</caption>
  </box>
  <box background="surface-secondary" radius="lg" padding={2} align="center">
    **Capability Reporter**
    <caption>全量上报 · 增量上报 · 状态同步</caption>
  </box>
  <box align="center" gap={1}>
    <icon name="arrow-up-down" color="secondary"/>
    <caption>Mesh / Gateway / MQTT</caption>
  </box>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center" gap={1}>
    <icon name="cloud" size="xl"/>
    **Global Capability Registry**
    <text size="xs">云端全局能力注册中心</text>
    <text size="xs">能力目录 · 设备管理 · 查询 · 配置 · 协同</text>
  </box>
</box>

设备端需要新增三个核心模块：

| 模块 | 职责 |
|---|---|
| Capability Discovery Engine | 自动探测和识别设备能力 |
| Local Capability Registry | 维护设备本地实际拥有的能力 |
| Capability Reporter | 将能力及其变化同步到其他节点和云端 |

# 三、区分四种能力状态模型

为了防止管理台配置与设备实际能力不一致，需要将原来的能力模型进一步拆分。

| 模型 | 含义 | 信息来源 |
|---|---|---|
| Supported Capabilities | 设备软硬件支持的能力 | 驱动、软件及硬件探测 |
| Available Capabilities | 当前实际可用的能力 | 设备实时检测 |
| Desired Capabilities | 期望启用及配置的能力 | 云端或本地策略 |
| Active Capabilities | 当前已经启用并运行的能力 | 设备运行时 |

例如一台无人设备具备 GPS 模块，但目前 GPS 未获得有效定位，同时云端没有启用温湿度采集。

| 设备能力 | 硬件支持 | 当前可用 | 期望启用 | 实际运行 |
|---|---|---|---|---|
| 温度 | 是 | 是 | 否 | 否 |
| 湿度 | 是 | 是 | 否 | 否 |
| GPS 位置 | 是 | 否，未定位 | 是 | 是，正在搜索 |
| 消息路由 | 是 | 是 | 是 | 是 |
| 电池监控 | 是 | 是 | 是 | 是 |
| 激光雷达 | 否 | 否 | 否 | 否 |

这几个状态是不同维度，不能简单合并成一个 `enabled` 字段。

**设备负责报告实际状态，管理平台负责设置期望状态，设备运行时负责协调两者。**

这样即使设备暂时离线，云端仍然可以保存期望配置，在设备重新联网后进行同步。

# 四、硬件能力自动发现机制

## 4.1 基于驱动的能力注册

不建议 UIM Core 直接识别所有硬件，而应该由驱动或者 Provider 声明自己能够提供什么能力。

例如，一个 BME280 传感器可以同时提供：

- `sensor.temperature`
- `sensor.humidity`
- `sensor.pressure`

<box border radius="lg" padding={3} gap={2}>
  <box background="surface-secondary" radius="md" padding={3} align="center">
    <icon name="cpu" size="2xl"/>
    **BME280 硬件**
    <caption>I2C / SPI</caption>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box border radius="md" padding={2} align="center">
    **BME280 Provider**
    <caption>probe() → initialize() → enumerate()</caption>
  </box>
  <svg viewBox="0 0 300 36" width="100%">
    <path d="M150 0V13H50V35 M150 13V35 M150 13H250V35" stroke="currentColor" strokeWidth="1.5" opacity=".5" fill="none"/>
  </svg>
  <grid columns={3} gap={2}>
    {#each [["thermometer","温度"],["droplets","湿度"],["gauge","气压"]] as c}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2} align="center">
          <icon name={c[0]} size="xl"/>
          **{c[1]}**
        </box>
      </grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={2} align="center">
    **自动注册三个能力实例**
  </box>
</box>

Provider 应具备以下接口：

```c
typedef struct {
    int (*probe)(void *context);

    int (*initialize)(void *context);

    int (*enumerate_capabilities)(
        void *context,
        uim_capability_descriptor_t *output,
        size_t capacity,
        size_t *count
    );

    int (*get_health)(void *context);

    int (*deinitialize)(void *context);

} uim_discovery_provider_ops_t;
```

这样未来增加一个新的传感器，只需要开发相应的 Provider，不需要修改 UIM Core。

需要注意，自动发现不是意味着设备能够自动理解任意未知硬件。设备仍然需要对应驱动、硬件描述或者能够识别该硬件的标准协议。

## 4.2 不同平台的能力发现方式

| 平台 | 能力发现机制 |
|---|---|
| Linux | sysfs、udev、IIO、设备驱动接口 |
| Android | HAL、系统服务、Sensor Framework |
| Zephyr | DeviceTree、驱动模型、设备就绪状态 |
| FreeRTOS | 板级描述、驱动注册、外设探测 |
| 无人机 | 飞控接口、传感器状态、设备组件接口 |
| 仿真平台 | 虚拟硬件注册、场景定义、模型探测 |
| 外部模块 | USB、CAN、标准化外设描述协议 |

底层探测方式可以不同，但最终生成的能力定义和能力实例必须一致。

# 五、能力清单 Capability Manifest

每个设备需要维护一份能够描述自身能力的清单。

设备启动、能力变化或者平台主动查询时，可以将清单发送给云端。

```json
{
  "manifest_version": "1.0.0",
  "device_id": "node-0001",
  "boot_id": "boot-0032",
  "revision": 12,
  "device_type": "generic_mobile_node",
  "capabilities": [
    {
      "instance_id": "temperature.01",
      "type": "sensor.temperature",
      "version": "1.0.0",
      "origin": "hardware",
      "provider": "provider.bme280",
      "supported": true,
      "available": true,
      "enabled": true,
      "state": "active",
      "constraints": {
        "min": -40,
        "max": 85,
        "unit": "Cel"
      }
    },
    {
      "instance_id": "gnss.01",
      "type": "location.gnss",
      "version": "1.0.0",
      "origin": "hardware",
      "supported": true,
      "available": false,
      "enabled": true,
      "state": "active",
      "reason": "no_position_fix"
    },
    {
      "instance_id": "routing.01",
      "type": "network.routing",
      "version": "1.0.0",
      "origin": "software",
      "supported": true,
      "available": true,
      "enabled": true,
      "state": "active"
    }
  ]
}
```

这份清单具有几个重要特征：

- 自描述：平台不需要预先配置设备类型。
- 可版本化：能够检测能力定义与清单的变化。
- 可扩展：增加能力不影响原有能力。
- 可追踪：能够知道能力来自硬件、软件还是仿真。
- 可同步：平台能够建立设备能力的数字孪生。

对于低功耗设备，JSON 可以用于调试和管理界面，实际无线传输则可以采用 CBOR、紧凑能力编号和增量消息，降低通信开销。

# 六、设备自动发现与上报流程

<box border radius="lg" padding={2}>
  <svg viewBox="0 0 340 425" width="100%">
    {#each [[42,"设备"],[127,"发现引擎"],[212,"本地注册中心"],[297,"云端平台"]] as p}
      <rect x={p[0]-39} y="8" width="78" height="28" rx="5" fill="#66839b" fillOpacity=".15" stroke="#66839b" strokeOpacity=".6"/>
      <text x={p[0]} y="25" textAnchor="middle" fontSize="10" fontWeight="600" fill="currentColor">{p[1]}</text>
      <line x1={p[0]} y1="36" x2={p[0]} y2="415" stroke="currentColor" opacity=".18" strokeDasharray="4 4"/>
    {/each}
    <defs>
      <marker id="capArrow" markerWidth="6" markerHeight="6" refX="5" refY="3" orient="auto"><path d="M0 0L5 3L0 6" fill="none" stroke="#66839b"/></marker>
    </defs>
    {#each [
      [42,127,66,"1. 启动能力探测"],
      [127,212,106,"2. 注册已发现能力"],
      [212,127,145,"3. 依赖与资源校验"],
      [127,42,182,"4. 生成能力清单"],
      [42,297,222,"5. 上报 Capability Manifest"],
      [297,42,261,"6. 确认版本及下发期望配置"],
      [42,212,300,"7. 应用配置、启动能力"],
      [212,42,338,"8. 返回实际状态"],
      [42,297,378,"9. 上报能力运行结果"],
      [42,297,410,"10. 后续变化增量同步"]
    ] as m}
      <line x1={m[0]} x2={m[1]} y1={m[2]} y2={m[2]} stroke="#66839b" strokeWidth="1.4" markerEnd="url(#capArrow)"/>
      <text x={(m[0]+m[1])/2} y={m[2]-7} fontSize="9" textAnchor="middle" fill="currentColor">{m[3]}</text>
    {/each}
  </svg>
</box>

云端收到设备能力清单后，自动完成设备注册、能力索引建立、设备详情生成以及可配置功能识别。

如果设备暂时无法连接云端，本地能力发现和设备运行不应该受到影响。

# 七、动态能力发现与变化上报

能力发现不能仅仅在设备开机时执行一次，还需要支持运行过程中的变化。

| 触发事件 | 设备处理 |
|---|---|
| 设备首次启动 | 执行完整能力发现 |
| 新硬件接入 | 探测并注册新增能力 |
| 硬件移除 | 标记能力不可用或注销 |
| 传感器故障 | 更新能力健康状态 |
| 传感器恢复 | 恢复能力可用状态 |
| 软件模块安装 | 注册新增软件能力 |
| 软件模块卸载 | 注销相关软件能力 |
| 固件升级 | 重新检查能力及版本 |
| 电池电量不足 | 根据策略暂停部分能力 |
| 网络恢复 | 同步未上报的能力变化 |
| 云端主动查询 | 返回当前能力清单 |

### 交互演示：设备自动发现能力

下面模拟一台通用设备接入不同硬件和软件模块时，设备本地能力目录及云端能力目录的变化。

{@body const modules=[{id:"bme",name:"BME280 环境传感器",icon:"thermometer",caps:["sensor.temperature","sensor.humidity","sensor.pressure"]},{id:"gps",name:"GNSS 定位模块",icon:"map-pin",caps:["location.gnss","location.altitude"]},{id:"imu",name:"IMU 惯性传感器",icon:"compass",caps:["motion.acceleration","motion.angular_velocity"]},{id:"battery",name:"电池管理模块",icon:"battery-charging",caps:["system.battery","system.energy"]},{id:"router",name:"Mesh 路由软件",icon:"network",caps:["network.routing","network.discovery"]},{id:"motor",name:"移动控制模块",icon:"settings",caps:["actuator.movement","motion.velocity"]}]}
{@body const getCaps=(ids)=>{const base=["network.messaging","system.clock",...modules.filter(m=>ids.includes(m.id)).flatMap(m=>m.caps)];return [...base,...(ids.includes("bme")&&ids.includes("gps")?["service.spatial_sensing"]:[])]}}
{@body const [attached,setAttached]=DIL.useState(["bme","battery","router"])}
{@body const [synced,setSynced]=DIL.useState(["bme","battery","router"])}
{@body const [online,setOnline]=DIL.useState(true)}
{@body const [rev,setRev]=DIL.useState(1)}
{@body const [cloudRev,setCloudRev]=DIL.useState(1)}
{@body const localCaps=getCaps(attached)}
{@body const cloudCaps=getCaps(synced)}
{@body const added=localCaps.filter(c=>!cloudCaps.includes(c))}
{@body const removed=cloudCaps.filter(c=>!localCaps.includes(c))}
<card gap={3}>
  <row align="center">
    <icon name="cpu" size="lg"/>
    **UIM Capability Discovery**
    <spacer/>
    <badge color={online?"success":"secondary"}>{online?"云端已连接":"云端离线"}</badge>
  </row>
  <caption>接入或移除模块，观察设备自动生成的能力清单。</caption>
  <grid columns={2} gap={2}>
    {#each modules as m}
      <grid-item>
        <pressable border={{size:1,color:attached.includes(m.id)?"#258e83":"default"}} background={attached.includes(m.id)?"surface-secondary":"surface"} radius="lg" padding={2} onClick={()=>{const next=attached.includes(m.id)?attached.filter(x=>x!==m.id):[...attached,m.id];setAttached(next);setRev(rev+1);if(online){setSynced(next);setCloudRev(rev+1)}}}>
          <row align="center">
            <icon name={m.icon} size="lg" color={attached.includes(m.id)?"success":"secondary"}/>
            <spacer/>
            <icon name={attached.includes(m.id)?"check-circle-filled":"plus-circle"} color={attached.includes(m.id)?"success":"secondary"}/>
          </row>
          <text weight="medium" size="sm">{m.name}</text>
          <caption>{attached.includes(m.id)?"已接入":"未接入"}</caption>
        </pressable>
      </grid-item>
    {/each}
  </grid>
  <divider/>
  <grid columns={2} gap={2}>
    <grid-item>
      <box background="surface-secondary" radius="md" padding={2}>
        <caption>设备本地能力</caption>
        <title size="2xl" tabularNums={true}>{localCaps.length}</title>
        <caption>Manifest Rev. {rev}</caption>
      </box>
    </grid-item>
    <grid-item>
      <box background="surface-secondary" radius="md" padding={2}>
        <caption>云端已注册能力</caption>
        <title size="2xl" tabularNums={true}>{cloudCaps.length}</title>
        <caption>Manifest Rev. {cloudRev}</caption>
      </box>
    </grid-item>
  </grid>
  <row align="center">
    **本地能力发现结果**
    <spacer/>
    <caption>{localCaps.length} 项</caption>
  </row>
  <box maxHeight="240px" scrollable={true} gap={2}>
    {#each localCaps as c}
      <row align="center" gap={2}>
        <icon name={c.startsWith("service.")?"blocks":"check-circle"} size="sm" color="success"/>
        <text size="xs">{c}</text>
        <spacer/>
        <caption>{c.startsWith("service.")?"自动推导":added.includes(c)?"待同步":"已发现"}</caption>
      </row>
    {/each}
  </box>
  {#if added.length+removed.length>0}
    <box border radius="md" padding={2} gap={1}>
      **待同步变化**
      {#each added as c}
        <text color="success" size="xs">+ {c}</text>
      {/each}
      {#each removed as c}
        <text color="danger" size="xs">− {c}</text>
      {/each}
    </box>
  {/if}
  <checkbox checked={online} onChange={v=>{setOnline(v);if(v){setSynced([...attached]);setCloudRev(rev)}}}>保持云端连接</checkbox>
  <row>
    <button block color="secondary" variant="outline" onClick={()=>{setAttached(["bme","battery","router"]);setSynced(["bme","battery","router"]);setOnline(true);setRev(1);setCloudRev(1)}}>重置设备</button>
    <button block disabled={!online} onClick={()=>{setSynced([...attached]);setCloudRev(rev)}}>全量同步</button>
  </row>
  <caption>交互逻辑原型：接入温湿度模块和 GNSS 模块后会自动生成空间环境感知能力；断开云端连接可以观察离线能力变化。尚未实现实际硬件探测和网络通信。</caption>
</card>

# 八、设备自动推导高级能力

我认为自动发现还可以进一步发展，不仅发现硬件能力，还能够根据已有能力自动推导高级能力。

例如：

| 已发现的基础能力 | 自动推导的高级能力 |
|---|---|
| 温度 + 湿度 | 环境温湿度监测 |
| 温度 + 湿度 + GPS + 海拔 | 空间环境感知 |
| GPS + 加速度 + 角速度 | 运动状态融合 |
| 消息收发 + 路由实现 | 网络中继 |
| 消息路由 + 外部网络连接 | 网关服务 |
| 电池监控 + 能耗统计 | 剩余续航估算 |
| 温度监控 + 规则引擎 + 告警输出 | 温度告警服务 |

<box border radius="lg" padding={3} gap={2}>
  <grid columns={4} gap={1}>
    {#each [["thermometer","温度"],["droplets","湿度"],["map-pin","GPS"],["mountain","海拔"]] as c}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2} align="center">
          <icon name={c[0]} size="lg"/>
          <text size="xs">{c[1]}</text>
        </box>
      </grid-item>
    {/each}
  </grid>
  <svg viewBox="0 0 320 35" width="100%">
    <path d="M40 0V12H160V33 M120 0V12 M200 0V12H160 M280 0V12H160" stroke="currentColor" opacity=".5" fill="none" strokeWidth="1.5"/>
  </svg>
  <box background="surface-secondary" radius="md" padding={2} align="center">
    **Capability Reasoning Engine**
    <caption>依赖匹配 · 数据兼容性 · 实现检查 · 资源检查</caption>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **自动注册空间环境感知服务**
    <text size="xs">service.spatial_sensing</text>
  </box>
</box>

高级能力的推导可以通过声明式规则完成。

```yaml
id: service.spatial_sensing
version: 1.0.0

discovery:
  mode: automatic
  implementation: provider.spatial_sensing

  requires:
    all:
      - sensor.temperature
      - sensor.humidity
      - location.gnss
      - location.altitude

  scope: local

  constraints:
    max_time_skew_ms: 500

  auto_register: true
  auto_activate: false
  invalidate_on_dependency_loss: true
```

当设备发现满足依赖要求，并且对应的组合能力实现已经安装时，就可以自动注册高级能力。

当依赖能力丢失时，高级能力也需要更新为不可用状态。

这里必须区分**自动注册与自动启用**。对于高功耗或涉及实际执行器的能力，不应该仅仅因为发现硬件就自动开始运行。

# 九、未知能力的自动注册

为了实现长期无限扩展，云端也不能只识别预先定义好的能力。

假设某个设备新增了一种 UIM 平台从来没有见过的传感器。

例如：

```text
vendor.example.sensor.ultraviolet
```

此时设备可以同时提供：

| 信息 | 内容 |
|---|---|
| 能力 ID | `vendor.example.sensor.ultraviolet` |
| 能力版本 | `1.0.0` |
| 能力描述 | 紫外线强度检测 |
| 属性定义 | 紫外线强度、UV Index |
| 配置定义 | 采样周期、上报周期 |
| 操作定义 | 开始采集、停止采集 |
| 事件定义 | 紫外线强度超限 |
| Schema | 机器可解析的数据契约 |
| 权限要求 | 读取、配置、控制权限 |

云端可以根据这份描述：

- 自动创建能力目录条目。
- 自动生成设备数据展示界面。
- 自动生成可配置参数表单。
- 自动校验能力数据。
- 自动将能力加入可查询的能力索引。
- 在完成信任和权限校验后允许其他设备调用。

这意味着管理平台不需要为每种新的传感器进行专门的前端开发。

但未知能力的注册必须具有独立的命名空间、版本校验、资源限制和信任机制，不能允许未经验证的设备覆盖已有标准能力定义，也不能直接执行设备上传的代码。

# 十、设备之间也能够自动发现能力

能力发现不应只发生在设备与云端之间。

整个 UIM 网络应该包含三级能力目录。

<box border radius="xl" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="lg" padding={3} align="center">
    <icon name="cloud" size="xl"/>
    **全局能力目录**
    <text size="xs">跨区域查询、全局设备索引、管理策略</text>
  </box>
  <box align="center">
    <icon name="arrow-up-down" color="secondary"/>
    <caption>区域能力摘要同步</caption>
  </box>
  <grid columns={2} gap={2}>
    {#each ["区域 A","区域 B"] as r}
      <grid-item>
        <box border radius="lg" padding={2} gap={2}>
          <box background="surface-secondary" radius="md" padding={2} align="center">
            <icon name="router" size="lg"/>
            **{r}能力目录**
            <caption>区域内能力索引</caption>
          </box>
          <box align="center"><icon name="arrow-up-down" color="secondary"/></box>
          <grid columns={3} gap={1}>
            {#each ["A","B","C"] as n}
              <grid-item>
                <box border radius="md" padding={2} align="center">
                  <icon name="cpu" size="lg"/>
                  <text size="2xs">节点 {n}</text>
                  <text size="2xs" color="secondary">本地目录</text>
                </box>
              </grid-item>
            {/each}
          </grid>
        </box>
      </grid-item>
    {/each}
  </grid>
</box>

| 目录层级 | 保存内容 |
|---|---|
| L1 本地能力目录 | 本设备实际具备的完整能力 |
| L2 区域能力目录 | 区域内设备能力索引及可用状态 |
| L3 全局能力目录 | 全网设备能力的分布式索引 |

这样设备就可以发起类似的查询：

```yaml
query:
  capability: sensor.temperature
  scope: local_region
  constraints:
    max_distance_m: 500
    max_data_age_ms: 10000
    min_battery_percent: 30
  limit: 3
```

即使云端不可用，只要区域网络正常，设备依然可以发现附近其他设备的能力并进行协作。

远程发现的能力必须标注真正的提供设备，不应被误认为本设备具备的物理能力。

# 十一、低功耗能力同步协议

如果每个节点频繁上报所有能力，随着设备数量增加，会产生大量无意义的网络流量。

因此需要将能力描述、运行状态和业务数据分开同步。

| 消息类型 | 用途 | 触发时机 |
|---|---|---|
| `CAPABILITY_ANNOUNCE` | 宣告设备能力版本及摘要 | 入网、重新连接 |
| `CAPABILITY_MANIFEST` | 完整能力清单 | 首次注册、完整同步 |
| `CAPABILITY_DELTA` | 能力增加、删除、变更 | 能力发生变化 |
| `CAPABILITY_STATUS` | 能力运行及健康状态 | 状态变化 |
| `CAPABILITY_SCHEMA` | 能力详细定义 | 平台遇到未知能力 |
| `CAPABILITY_QUERY` | 查询指定能力 | 按需发送 |
| `CAPABILITY_CONFIG` | 下发期望配置 | 管理台或授权策略修改 |
| `CAPABILITY_ACK` | 确认配置或同步结果 | 操作完成 |

建议采用以下优化机制：

- 能力定义只在平台未知或版本变化时传输。
- 每个设备维护能力清单版本和内容摘要。
- 正常心跳只携带摘要及必要状态。
- 能力变化采用增量同步，而不是完整清单同步。
- 休眠节点由父节点或网关缓存待下发配置。
- 能力发现限定查询范围，禁止无约束全网广播。
- 增量消息丢失或版本不连续时，触发完整同步。
- 能力目录使用有效期机制，避免长期保留失效节点状态。

# 十二、仿真平台也使用相同的能力发现机制

这一点对当前项目的首要目标尤其重要。

仿真平台不应该绕过设备运行时，直接向管理台写入设备能力，而应该模拟真实硬件接入，再由虚拟设备执行相同的能力发现流程。

<grid columns={2} gap={3}>
  {#each [{name:"仿真设备",icon:"monitor",steps:["虚拟传感器接入","Sim Provider 探测","能力自动注册","生成能力清单","上报管理平台"]},{name:"真实设备",icon:"cpu",steps:["真实传感器接入","HAL Provider 探测","能力自动注册","生成能力清单","上报管理平台"]}] as p}
    <grid-item>
      <box border radius="lg" padding={2} gap={1}>
        <box align="center" padding={2}>
          <icon name={p.icon} size="2xl"/>
          **{p.name}**
        </box>
        {#each p.steps as s,i}
          <box background={i>=2?"#167c80":"surface-secondary"} theme={i>=2?"dark":undefined} radius="md" padding={2} align="center">
            <text size="xs">{s}</text>
          </box>
          {#if i<4}<box align="center"><icon name="arrow-down" color="secondary" size="sm"/></box>{/if}
        {/each}
      </box>
    </grid-item>
  {/each}
</grid>

这样仿真平台能够真实验证：

| 仿真场景 | 验证目标 |
|---|---|
| 接入虚拟温湿度传感器 | 自动发现并注册多个能力 |
| 移除 GPS 模块 | 能力注销及组合能力失效 |
| 传感器间歇性故障 | 可用状态变化及恢复 |
| 设备离线 | 本地能力正常运行 |
| 设备重新上线 | 清单版本及增量同步 |
| 软件模块动态加载 | 自动增加软件能力 |
| 未知能力接入 | 云端自动识别 Schema |
| 万级节点同时启动 | 能力上报流量及平台承载能力 |
| 虚实混合部署 | 虚拟设备与真实设备能力互相发现 |

# 十三、更新软件模块架构

在之前的 UIM Core 基础上，新增以下模块：

```text
core/
├── device/
├── capability/
│   ├── definition/
│   ├── instance/
│   ├── lifecycle/
│   ├── discovery/
│   │   ├── hardware_probe/
│   │   ├── system_probe/
│   │   ├── software_discovery/
│   │   └── provider_registry/
│   ├── reasoning/
│   ├── registry/
│   ├── manifest/
│   ├── reporter/
│   ├── reconciliation/
│   └── remote_discovery/
├── resource/
├── messaging/
├── routing/
└── energy/

cloud/
├── device_registry/
├── capability_registry/
├── schema_registry/
├── capability_index/
├── desired_state/
├── reported_state/
└── dynamic_ui/

simulator/
├── virtual_hardware/
├── hotplug/
├── fault_injection/
└── capability_scenarios/
```

# 十四、更新核心规范与验收要求

建议新增以下子规范：

| 规范编号 | 名称 |
|---|---|
| UIM-SPEC-002-11 | 设备能力自动发现规范 |
| UIM-SPEC-002-12 | 设备自描述与能力清单规范 |
| UIM-SPEC-002-13 | 能力动态注册与注销规范 |
| UIM-SPEC-002-14 | 能力推导与自动组合规范 |
| UIM-SPEC-002-15 | 能力状态同步与一致性规范 |
| UIM-SPEC-002-16 | 未知能力注册与扩展规范 |

以下要求应当纳入第一阶段的强制验收范围：

| 编号 | 验收要求 |
|---|---|
| AC-018 | 设备无需在云端预先配置能力即可完成注册 |
| AC-019 | Provider 能够自动注册一个或多个能力 |
| AC-020 | 设备运行过程中能够动态增加及移除能力 |
| AC-021 | 设备能够自动生成及更新能力清单 |
| AC-022 | 云端能够自动解析并展示设备能力 |
| AC-023 | 支持能力增量同步及离线恢复 |
| AC-024 | 能够根据依赖自动推导组合能力 |
| AC-025 | 仿真与真实设备共用能力发现运行时 |
| AC-026 | 云端期望状态与设备实际状态独立管理 |
| AC-027 | 未知能力支持安全的动态注册 |
| AC-028 | 能力发现和同步具有明确的通信资源限制 |
| AC-029 | 依赖能力失效时，组合能力自动更新状态 |

目前这些属于 V0.2 设计增量，尚未实际实现。自动推导规则、能力信任模型、同步协议及分层目录算法仍需要进一步细化。

# 十五、进一步演进：能力驱动的自治网络

在具备自动发现能力之后，整个网络的设计理念可以进一步升级。

| 演进阶段 | 网络特征 |
|---|---|
| 第一阶段 | 设备之间能够通信 |
| 第二阶段 | 设备之间能够路由消息 |
| 第三阶段 | 设备能够描述自身能力 |
| 第四阶段 | 设备能够发现其他设备的能力 |
| 第五阶段 | 设备能够自动组合已有能力 |
| 第六阶段 | 设备能够根据任务寻找所需能力 |
| 第七阶段 | 网络能够根据资源、环境和能耗自主组织服务 |

最终，用户不需要指定某个具体设备执行任务，而可以描述需要什么服务，由网络选择满足条件的设备。

例如，用户只需要提出一个需求：

> 每隔五分钟采集指定区域的温度、湿度和海拔数据，在保证设备续航的前提下完成数据汇总。

网络根据设备已注册的能力、位置、电量、通信状态和授权范围，选择合适的节点提供服务。

**我建议将 UIM 的核心设计理念正式确定为：**

> 设备是能力的载体，网络是能力的连接器，平台是能力的管理者，任务是能力的组合与调度。

这样 UIM 就不仅仅是一个低功耗物联网网络，而是一个支持自发现、自描述、自组织、动态扩展的**分布式能力网络（Distributed Capability Network）**。