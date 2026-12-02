# UIM-CONTRACT-001 统一核心数据契约与公开接口规范

| 文档属性 | 内容 |
|---|---|
| 文档编号 | UIM-CONTRACT-001 |
| 文档版本 | V0.1.0 |
| 文档状态 | 工程接口基线候选，待契约测试及冻结 |
| 所属项目 | UIM — Universal Interconnected Mesh |
| 架构基线 | UIM-ARCH-001 V0.2.0 |
| 前置规范 | UIM-SPEC-002 至 UIM-SPEC-009 |
| 核心语言 | C11 |
| 仿真内核 | C++17 |
| 公开接口 | C ABI |
| 数据描述 | JSON Schema Draft 2020-12 |
| 线上编码 | CBOR |
| 首要交付目标 | UIM Simulator 0.1 |
| 研发方式 | 契约驱动、多 Agent 协作、自动化验收 |
| 本次设计边界 | 固化已有架构，不增加新的业务功能 |

---

# 第一部分：契约体系总体设计

## 1. 设计目标

此前已经完成十大领域模型和总体软件架构设计。

UIM-CONTRACT-001 的任务，是将这些设计从自然语言描述转变为具有明确类型、接口、行为和验收规则的工程契约。

后续 Codex Agent 不再自行决定以下事项：

- Device ID、Task ID、Message ID 等公共标识的表示方式。
- 不同设备和仿真器之间如何表达时间。
- 资源、能耗、任务预算采用什么单位及记账规则。
- C 接口由谁分配内存、由谁释放内存。
- 异步操作何时算作受理、完成、超时或取消。
- Provider 如何注册、实例化和销毁。
- 设备重启后哪些状态可以恢复。
- 消息如何编码、认证、转发和去重。
- 仿真设备与真实设备之间如何复用核心软件。

**本规范最终应形成 UIM 工程中唯一的公共接口基线。**

## 2. 契约总体架构

<box border radius="xl" padding={3} gap={2}>
  <box background="#6556a0" theme="dark" radius="md" padding={3} align="center">
    **UIM-SPEC-002 ～ 009**
    <text size="xs">十大领域模型与业务语义</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **UIM-ARCH-001 V0.2.0**
    <text size="xs">模块边界、状态权威与软件架构</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box border radius="lg" padding={3} gap={2}>
    <title size="lg" textAlign="center">UIM-CONTRACT-001</title>
    <grid columns={2} gap={2}>
      {#each [["Common Types","公共数据类型"],["Domain Schema","领域数据模型"],["Public C ABI","公开编程接口"],["Protocol Contract","线上通信契约"],["State Machine","状态转换规则"],["Provider Contract","平台及算法适配"],["Invariants","系统不变量"],["Test Vectors","标准测试向量"]] as s}
        <grid-item>
          <box background="surface-secondary" radius="md" padding={2} gap={1}>
            **{s[0]}**
            <caption>{s[1]}</caption>
          </box>
        </grid-item>
      {/each}
    </grid>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **Contract Validation & Code Generation**
    <text size="xs">Schema 校验 · 类型生成 · 编码检查 · ABI 检查</text>
  </box>
  <grid columns={3} gap={1}>
    {#each ["Device Core","Simulator","Studio / SDK"] as s}
      <grid-item><box border radius="md" padding={2} align="center"><text size="sm">{s}</text></box></grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="surface-secondary" radius="md" padding={3} align="center">
    **CI Contract Gate**
    <caption>不符合统一契约的代码不得合并</caption>
  </box>
</box>

## 3. 契约分层

必须区分四种数据表示，不能将 C 结构体、JSON 数据和无线协议数据直接混用。

| 层次 | 名称 | 主要用途 |
|---|---|---|
| L1 | Semantic Model | 领域对象及业务语义 |
| L2 | In-memory Representation | C/C++ 运行时对象 |
| L3 | Document Representation | JSON、YAML、配置及调试 |
| L4 | Wire Representation | CBOR、消息传输及协议 |

例如一个 Device ID：

| 表示层 | 表示方式 |
|---|---|
| 语义层 | 长期稳定的设备标识 |
| C 内存层 | 16字节固定数组 |
| JSON 层 | 32字符小写十六进制字符串 |
| CBOR 层 | 长度为16的字节串 |

它们表达同一个逻辑对象，但不是同一种底层表示。

禁止将 C 结构体直接通过 `memcpy()` 作为网络数据包发送，因为结构体对齐、字节序、填充及指针宽度可能因平台不同而变化。

## 4. 契约文件管理

建议统一以下目录，消除 ARCH-001 中 `contracts/` 与 `specifications/contracts/` 可能形成的重复定义。

```text
uim/
├── specifications/
│   ├── domain/
│   ├── architecture/
│   ├── contracts/
│   │   └── UIM-CONTRACT-001.md
│   └── decisions/
│
├── contracts/
│   ├── common/
│   ├── runtime/
│   ├── platform/
│   ├── device/
│   ├── capability/
│   ├── resource/
│   ├── environment/
│   ├── messaging/
│   ├── network/
│   ├── task/
│   ├── security/
│   └── simulation/
│
├── schemas/
├── registry/
├── include/uim/
├── generated/
├── test_vectors/
└── tests/contract/
```

| 目录 | 权威内容 |
|---|---|
| `specifications/contracts/` | 人类可读的规范及设计说明 |
| `contracts/` | 机器可读的类型、行为及接口定义 |
| `schemas/` | 生成或受控维护的 JSON Schema |
| `registry/` | 类型编号、事件编号、错误编号 |
| `include/uim/` | 正式公开 C ABI |
| `generated/` | 可重复生成的代码及映射表 |
| `test_vectors/` | 标准输入输出及异常测试数据 |
| `tests/contract/` | 自动化契约验证 |

公共契约需要在各个表示层之间建立明确的生成或一致性检查关系。

Agent 不允许直接修改生成文件来规避源契约。

---

# 第二部分：公共基础数据类型

## 5. 基础类型注册表

### 5.1 标准标量类型

| 逻辑类型 | C 类型 | JSON 表示 |
|---|---|---|
| Boolean | `uint8_t`，仅0或1 | boolean |
| Int8 | `int8_t` | integer |
| UInt8 | `uint8_t` | integer |
| Int16 | `int16_t` | integer |
| UInt16 | `uint16_t` | integer |
| Int32 | `int32_t` | integer |
| UInt32 | `uint32_t` | integer |
| Int64 | `int64_t` | 十进制字符串 |
| UInt64 | `uint64_t` | 十进制字符串 |
| Float32 | `float` | 有限 number |
| Float64 | `double` | 有限 number |
| String | UTF-8 字节序列 | string |
| Bytes | 字节序列 | Base64 字符串 |
| ID128 | 16字节 | 32字符十六进制字符串 |
| Enum | 固定宽度整数 | 注册名称或明确规定的整数 |

这里特意将64位整数的 JSON 表示定义为字符串，以避免 JavaScript 管理台及其他只支持有限整数精度的 JSON 客户端丢失数值精度。

### 5.2 公共 C 类型定义

候选头文件：`include/uim/common/types.h`

```c
#ifndef UIM_COMMON_TYPES_H
#define UIM_COMMON_TYPES_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t  uim_status_t;
typedef uint8_t  uim_bool_t;

typedef uint64_t uim_local_id_t;
typedef uint64_t uim_revision_t;
typedef uint64_t uim_duration_ns_t;

typedef struct {
    uint8_t bytes[16];
} uim_id128_t;

typedef struct {
    uint32_t slot;
    uint32_t generation;
} uim_handle_t;

typedef struct {
    const uint8_t *data;
    size_t length;
} uim_bytes_view_t;

typedef struct {
    const char *data;
    size_t length;
} uim_string_view_t;

typedef struct {
    uint8_t *data;
    size_t capacity;
    size_t length;
} uim_buffer_t;

typedef struct {
    uint16_t major;
    uint16_t minor;
    uint16_t patch;
    uint16_t reserved;
} uim_version_t;

#ifdef __cplusplus
}
#endif

#endif
```

### 5.3 基础数值规则

| 编号 | 强制要求 |
|---|---|
| CT-TYPE-001 | 线上整数类型必须明确宽度及符号 |
| CT-TYPE-002 | 禁止使用 C 的 `long` 作为公开协议类型 |
| CT-TYPE-003 | C 枚举不得作为宽度不明确的 ABI 字段 |
| CT-TYPE-004 | 浮点数不得隐式使用 NaN 表达数据缺失 |
| CT-TYPE-005 | Infinity 和 NaN 不得进入普通业务消息 |
| CT-TYPE-006 | 整数溢出必须检测或采用明确的饱和策略 |
| CT-TYPE-007 | 字符串必须具有明确字节长度 |
| CT-TYPE-008 | 不允许依赖字符串末尾必然存在 `\0` |
| CT-TYPE-009 | 持久化及通信格式不得包含内存指针 |
| CT-TYPE-010 | 所有集合及变长数据具有可配置上限 |

支持浮点数的目标平台需要通过浮点表示及编码测试。不支持相应浮点表示的 MCU 可以使用明确的转换实现。

## 6. 空值与数据有效性

UIM 需要明确区分以下几种情况。

| 表达 | 含义 |
|---|---|
| 字段缺失 | 没有提供这个字段 |
| `null` | 明确不存在有效值 |
| `0` | 实际测量值为零 |
| Invalid | 已获得值，但无法作为有效观测 |
| Stale | 数据已经超过允许的新鲜度 |
| Unavailable | 当前不能提供数据 |
| Unknown | 无法确认真实状态 |

例如：

```json
{
  "capability_type": "location.gnss",
  "value": null,
  "quality": {
    "valid": false,
    "status": "unavailable",
    "reason": "no_position_fix"
  }
}
```

禁止用经纬度 `[0, 0]` 表示 GPS 定位失败，因为 `[0, 0]` 本身是合法的地理坐标。

---

# 第三部分：统一身份与对象引用

## 7. 标识体系

| 标识类型 | 作用域 | 是否跨设备传输 |
|---|---|---|
| DeviceId | 长期设备身份 | 是 |
| PrincipalId | 安全主体 | 是 |
| BootId | 单次设备启动 | 是 |
| EndpointId | 设备通信端点 | 是 |
| CapabilityTypeId | 公共能力类型 | 是 |
| CapabilityInstanceId | 设备本地能力实例 | 组合引用 |
| ProviderId | 实现类型 | 是 |
| ResourceId | 设备本地资源 | 组合引用 |
| LeaseId | 资源租约 | 是 |
| OperationId | 逻辑业务操作 | 是 |
| RequestId | 单次请求 | 是 |
| MessageId | 逻辑消息 | 是 |
| TaskId | 任务实例 | 是 |
| WorkUnitId | 工作单元 | 是 |
| AttemptId | 执行尝试 | 是 |
| EventId | 事件 | 按作用域 |
| RunId | 仿真实验 | 仅仿真 |
| Handle | 设备运行时引用 | 否 |

## 8. ID128 规范

### 8.1 表达方式

```json
{
  "device_id": "00000000000000000000000000000001",
  "boot_id": "00000000000000000000000000000002"
}
```

上述 ID 为标准测试示例，不是生产环境的推荐生成结果。

ID128 采用不透明的128位标识语义，不强制所有标识都采用同一种 UUID 生成方式。

生产身份生成、仿真确定性 ID 生成及本地对象 ID 生成必须具有独立策略。

### 8.2 对象引用

设备本地资源和能力实例不能仅凭本地 ID 在其他设备中寻址。

```c
typedef struct {
    uim_id128_t device_id;
    uim_local_id_t instance_id;
} uim_capability_ref_t;

typedef struct {
    uim_id128_t device_id;
    uim_local_id_t resource_id;
} uim_resource_ref_t;
```

对应 JSON：

```json
{
  "device_id": "00000000000000000000000000000001",
  "instance_id": "12"
}
```

### 8.3 运行时句柄

句柄只用于引用本地运行时对象。

<box border radius="lg" padding={3} gap={2}>
  <grid columns={2} gap={2}>
    <grid-item>
      <box background="surface-secondary" radius="md" padding={3} align="center">
        <caption>Slot</caption>
        <title size="2xl">12</title>
      </box>
    </grid-item>
    <grid-item>
      <box background="surface-secondary" radius="md" padding={3} align="center">
        <caption>Generation</caption>
        <title size="2xl">3</title>
      </box>
    </grid-item>
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box border radius="md" padding={2} align="center">
    对象销毁，Slot 12 被重新使用
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <grid columns={2} gap={2}>
    <grid-item><box border radius="md" padding={3} align="center"><text color="danger" weight="medium">旧句柄 (12, 3)</text><caption>拒绝访问</caption></box></grid-item>
    <grid-item><box border radius="md" padding={3} align="center"><text color="success" weight="medium">新句柄 (12, 4)</text><caption>访问新对象</caption></box></grid-item>
  </grid>
</box>

句柄验证必须同时考虑：

- 所属设备运行时。
- 对象类型或句柄表。
- Slot 是否有效。
- Generation 是否匹配。
- 对象当前生命周期。

当 Generation 达到最大值时，不能静默回绕并重新接受旧句柄。应退役该槽位，或者通过经过验证的运行时代次机制使旧句柄永久失效。

---

# 第四部分：统一时间与物理量契约

## 9. 时间类型

UIM 中的时间必须与其来源及作用域关联。

```c
typedef struct {
    uim_id128_t clock_domain_id;
    uint64_t ticks_ns;
} uim_timepoint_t;

typedef struct {
    int64_t utc_seconds;
    uint32_t nanoseconds;
    uint32_t quality_flags;
    uint64_t uncertainty_ns;
} uim_utc_estimate_t;
```

## 9.1 时间域定义

| Clock Domain | 权威来源 | 使用范围 |
|---|---|---|
| DEVICE_MONOTONIC | Clock HAL | 本地定时器及资源期限 |
| DEVICE_UTC | 时间同步服务 | 日历时间及观测 |
| SECURITY_TIME | 可信时间服务 | 凭据及授权 |
| SIMULATION | Simulation Kernel | 仿真事件调度 |
| HOST_MONOTONIC | 宿主系统 | 仿真性能统计 |
| EXTERNAL_MODEL | 外部仿真器 | 联合仿真 |

`clock_domain_id` 应当标识具体时钟实例或纪元，而不只是上述时间类别。

两个设备即使都使用 DEVICE_MONOTONIC，也不能直接比较各自的时间戳。

## 9.2 UTC 时间契约

第一版建议采用 Unix Epoch 秒及纳秒组合表示普通 UTC 时间。

| 字段 | 约束 |
|---|---|
| `utc_seconds` | 有符号64位整数 |
| `nanoseconds` | 0～999,999,999 |
| `uncertainty_ns` | 时间误差上界 |
| `quality_flags` | 时间同步及可信状态 |

第一版不支持直接编码闰秒 `23:59:60`。平台必须声明时间源及转换策略，对于需要严格时间精度的融合任务，应将转换误差纳入不确定性评估。

普通 UTC 时间估计不能直接作为可信安全时间。

## 9.3 时间比较 API

```c
typedef int32_t uim_time_order_t;

#define UIM_TIME_BEFORE       (-1)
#define UIM_TIME_EQUAL         0
#define UIM_TIME_AFTER         1

uim_status_t uim_time_compare(
    const uim_timepoint_t *a,
    const uim_timepoint_t *b,
    uim_time_order_t *out_order
);

uim_status_t uim_time_add(
    const uim_timepoint_t *base,
    uim_duration_ns_t duration,
    uim_timepoint_t *out
);

uim_status_t uim_time_elapsed(
    const uim_timepoint_t *start,
    const uim_timepoint_t *end,
    uim_duration_ns_t *out
);
```

不同时间域比较应返回 `UIM_ERR_CLOCK_DOMAIN`。

时间加法溢出应返回 `UIM_ERR_OVERFLOW`，禁止发生无符号整数回绕。

## 9.4 跨设备观测时间融合

设两个观测时间分别为 \(t_a,t_b\)，不确定性分别为 \(u_a,u_b\)。

能够保证的最大时间差为：

\[
D_{\max}=|t_a-t_b|+u_a+u_b
\]

只有在两个观测属于可比较的共同时间基准时，该公式才有意义。

{@body const [ta,setTa]=DIL.useState(1000)}
{@body const [tb,setTb]=DIL.useState(1100)}
{@body const [ua,setUa]=DIL.useState(20)}
{@body const [ub,setUb]=DIL.useState(50)}
{@body const [maxSkew,setMaxSkew]=DIL.useState(150)}
{@body const maxDiff=Math.abs(ta-tb)+ua+ub}
<card gap={3}>
  **UIM Time Fusion Contract Lab**
  <grid columns={2} gap={2}>
    <grid-item><caption>标称时间差</caption><title size="2xl">{Math.abs(ta-tb)} ms</title></grid-item>
    <grid-item><caption>最大可能时间差</caption><title size="2xl">{maxDiff} ms</title></grid-item>
  </grid>
  <svg viewBox="0 0 340 115" width="100%">
    <line x1="30" y1="90" x2="320" y2="90" stroke="currentColor" strokeOpacity=".4"/>
    {#each [500,750,1000,1250,1500] as t}
      <line x1={30+(t-500)/1000*290} y1="86" x2={30+(t-500)/1000*290} y2="94" stroke="currentColor" opacity=".4"/>
      <text x={30+(t-500)/1000*290} y="108" fontSize="9" textAnchor="middle" fill="currentColor">{t}</text>
    {/each}
    {#each [[ta,ua,30,"#6688b2","A"],[tb,ub,65,"#329b81","B"]] as t}
      <text x="8" y={t[2]+4} fontSize="11" fill="currentColor">{t[4]}</text>
      <rect x={30+(t[0]-t[1]-500)/1000*290} y={t[2]-8} width={Math.max(1,t[1]*2/1000*290)} height="16" fill={t[3]} opacity=".45" rx="3"/>
      <circle cx={30+(t[0]-500)/1000*290} cy={t[2]} r="4" fill={t[3]}/>
    {/each}
  </svg>
  {#each [{l:"设备 A 时间",v:ta,s:setTa,min:600,max:1400,step:10},{l:"设备 B 时间",v:tb,s:setTb,min:600,max:1400,step:10},{l:"设备 A 时间不确定性",v:ua,s:setUa,min:0,max:100,step:5},{l:"设备 B 时间不确定性",v:ub,s:setUb,min:0,max:100,step:5},{l:"任务允许最大时间差",v:maxSkew,s:setMaxSkew,min:20,max:500,step:10}] as t}
    <row align="center"><label>{t.l}</label><spacer/>**{t.v} ms**</row>
    <slider min={t.min} max={t.max} step={t.step} value={t.v} onChange={t.s}/>
  {/each}
  <text weight="medium" color={maxDiff<=maxSkew?"success":"danger"}>{maxDiff<=maxSkew?"通过时间一致性约束":"无法保证满足任务时间一致性约束"}</text>
  <caption>基于有界时间误差的契约计算演示，不包含实际设备时间同步算法。</caption>
</card>

## 10. 物理单位及数值表示

### 10.1 标准物理量

| 物理量 | 统一语义单位 | 常用内部整数表示 |
|---|---|---|
| 时间 | ns | uint64 ns |
| 距离 | m | mm |
| 速度 | m/s | mm/s |
| 加速度 | m/s² | mm/s² |
| 能量 | J | µJ |
| 功率 | W | µW |
| 电压 | V | µV |
| 电流 | A | µA |
| 温度 | K | mK |
| 气压 | Pa | Pa |
| 相对湿度 | 0～1 | ppm比例 |
| 角度 | rad | 定点数或浮点数 |
| 经纬度 | degree | E7定点数或浮点数 |
| 数据长度 | byte | uint32或uint64 |

统一语义单位不等于强制所有实现使用相同底层存储方式。

### 10.2 能源精确记账

针对 Resource 和 Energy 领域，第一版建议采用整数微焦作为公共账本表示。

```c
typedef uint64_t uim_energy_uj_t;
typedef uint64_t uim_power_uw_t;
```

这样可以避免不同模块使用浮点累加产生微小但持续增长的记账偏差。

对于不足1µJ的连续功耗，能源模型必须保留积分余量，不能在每次仿真事件中直接舍弃。

例如：

\[
E_{\mu J}=\frac{P_{\mu W}\times t_{ns}}{10^9}
\]

计算过程中必须防止中间乘积溢出。

### 10.3 单位转换测试向量

| 输入 | 预期结果 |
|---|---|
| 25°C | 298.15 K |
| 60%RH | 0.60 |
| 1Wh | 3600J |
| 1mJ | 1000µJ |
| 3.7V | 3,700,000µV |
| 20µA | 0.000020A |
| 1013.25hPa | 101325Pa |

需要特别明确：mAh 表示电荷容量，而不是能量。

例如电池的 mAh 不能脱离电压模型直接转换为焦耳并视为精确剩余能源。

---

# 第五部分：错误码、版本与编码契约

## 11. 统一错误模型

### 11.1 返回值语义

| 返回值 | 含义 |
|---|---|
| `UIM_OK` | 同步操作已经成功 |
| `UIM_ACCEPTED` | 异步请求已被受理 |
| `UIM_PENDING` | 请求仍未完成 |
| 负数 | 接口调用失败或明确的操作错误 |

异步提交返回 `UIM_ACCEPTED` 不代表实际业务成功。

### 11.2 公共错误码

以下保留 ARCH-001 中已经提出的基础错误编号，并进行扩展。

```c
#define UIM_OK                     0
#define UIM_ACCEPTED               1
#define UIM_PENDING                2

#define UIM_ERR_INVALID_ARG       -1
#define UIM_ERR_INVALID_STATE     -2
#define UIM_ERR_NOT_SUPPORTED     -3
#define UIM_ERR_NOT_FOUND         -4
#define UIM_ERR_NO_MEMORY         -5
#define UIM_ERR_QUEUE_FULL        -6
#define UIM_ERR_RESOURCE_LIMIT    -7
#define UIM_ERR_TIMEOUT           -8
#define UIM_ERR_PERMISSION        -9
#define UIM_ERR_CONFLICT         -10
#define UIM_ERR_INTERNAL         -11
#define UIM_ERR_OVERFLOW         -12
#define UIM_ERR_CLOCK_DOMAIN     -13
#define UIM_ERR_STALE_HANDLE     -14
#define UIM_ERR_ABI_MISMATCH     -15
#define UIM_ERR_SCHEMA_INVALID   -16
#define UIM_ERR_BUFFER_TOO_SMALL -17
#define UIM_ERR_WOULD_BLOCK      -18
#define UIM_ERR_CANCELLED        -19
#define UIM_ERR_OUTCOME_UNKNOWN  -20
#define UIM_ERR_STORAGE          -21
#define UIM_ERR_INTEGRITY        -22
#define UIM_ERR_EXPIRED          -23
#define UIM_ERR_ALREADY_EXISTS   -24
```

### 11.3 领域编号空间

| 编号范围 | 所属领域 |
|---|---|
| -1 ～ -999 | 公共运行时 |
| -1000 ～ -1999 | Device |
| -2000 ～ -2999 | Capability |
| -3000 ～ -3999 | Resource & Energy |
| -4000 ～ -4999 | Environment |
| -5000 ～ -5999 | Messaging |
| -6000 ～ -6999 | Network & Routing |
| -7000 ～ -7999 | Task & Collaboration |
| -8000 ～ -8999 | Security |
| -9000 ～ -9999 | Simulation |

编号一旦进入正式冻结版本，不得重新分配给其他语义。

错误文本允许本地化，但错误码必须保持稳定。

## 12. ABI 与版本兼容性

### 12.1 公共 ABI 头

```c
typedef struct {
    uint32_t abi_major;
    uint32_t abi_minor;
    uint32_t struct_size;
    uint64_t feature_flags;
} uim_abi_header_t;
```

### 12.2 ABI 兼容规则

| 变化 | 处理要求 |
|---|---|
| Major 不匹配 | 拒绝加载 |
| Minor 更新 | 按接口实际尺寸和特性协商 |
| 新增尾部字段 | 旧调用方不得读取不存在的字段 |
| 调整原字段顺序 | Major 变更 |
| 修改字段语义 | 不兼容变更 |
| 新增可选接口 | 通过特性声明检测 |
| 删除公开接口 | Major 变更 |
| 修复不改变契约的实现 | Patch 更新 |

C ABI 是针对相同目标平台及兼容编译工具链的二进制契约，不意味着 ARM、x86 和不同指针宽度的平台能够直接交换内存结构。

公开 C 结构体禁止使用未经明确规定的位域、编译器专用打包及 C++ 对象布局。

### 12.3 独立版本对象

| 类型 | 候选初始版本 |
|---|---|
| Contract | 1.0.0 |
| Core ABI | 1.0 |
| Wire Protocol | 1.0 |
| Domain Schema | 1.0.0 |
| Provider ABI | 1.0 |
| Storage Format | 1.0 |
| Snapshot Format | 1.0 |

这里的1.0版本表示拟冻结的首个工程契约版本。本文自身仍然是 V0.1.0 设计草案。

## 13. JSON Schema 与 CBOR 编码

### 13.1 第一版编码决策

JSON 和 YAML 用于配置、诊断与管理台。

CBOR 用于设备间通信及结构化二进制数据。

UIM 的确定性 CBOR 编码以 RFC 8949 第4.2节为基础，同时需要额外明确允许的数据类型、浮点表示及扩展规则。<Cite ref="turn930517search0"/>

| 逻辑类型 | JSON | CBOR |
|---|---|---|
| UInt64 | 十进制字符串 | 无符号整数 |
| Int64 | 十进制字符串 | 有符号整数 |
| ID128 | 十六进制字符串 | 16字节字节串 |
| Bytes | Base64 | 字节串 |
| String | UTF-8 | UTF-8文本 |
| Map | JSON object | 文本键 Map |
| Boolean | true/false | true/false |
| Missing | 字段缺失 | 字段缺失 |
| Null | null | null |

第一版 CBOR 使用文本字段名，以减少不同 Agent 维护数字字段映射表所产生的复杂性。

后续可以增加经过版本协商的紧凑数字键配置，但不能直接改变已冻结的第一版协议。

### 13.2 强制编码规则

| 编号 | 要求 |
|---|---|
| CT-WIRE-001 | 采用确定性编码 |
| CT-WIRE-002 | 拒绝重复 Map 键 |
| CT-WIRE-003 | 拒绝非法 UTF-8 |
| CT-WIRE-004 | 限制嵌套深度及集合大小 |
| CT-WIRE-005 | 使用明确长度编码 |
| CT-WIRE-006 | 普通浮点值必须有限 |
| CT-WIRE-007 | 浮点负零规范化为正零 |
| CT-WIRE-008 | 禁止编码内存地址 |
| CT-WIRE-009 | 未知关键字段必须拒绝 |
| CT-WIRE-010 | 签名验证遵守相应标准的字节序列语义 |

普通逻辑整数和浮点类型仍然按照 Schema 区分。确定性浮点编码使用能够精确保持该数值的最短浮点形式。

安全签名的原始受保护字节不能由中继任意重新编码。

### 13.3 基础编码测试向量

| 逻辑值 | CBOR 十六进制编码 |
|---|---|
| 整数0 | `00` |
| 整数23 | `17` |
| 整数24 | `1818` |
| 整数1000 | `1903e8` |
| 整数-1 | `20` |
| 整数-24 | `37` |
| 整数-25 | `3818` |
| true | `f5` |
| false | `f4` |
| null | `f6` |
| 字符串 `"a"` | `6161` |
| 浮点数1.5 | `f93e00` |
| 字节串 `010203` | `43010203` |

这些是可作为编码器测试预期值的标准示例，尚未在 UIM 实际编码器上执行。

---

# 第六部分：机器可校验 JSON Schema

## 14. 公共 Schema

文件：`schemas/common.schema.json`

下面给出首个可以独立保存为 JSON Schema 文件的候选定义。

<CodeBlock language="json" editable>
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$id": "urn:uim:schema:common:1.0.0",
  "$defs": {
    "id128": {
      "type": "string",
      "pattern": "^[0-9a-f]{32}$"
    },
    "uint64": {
      "type": "string",
      "pattern": "^(0|[1-9][0-9]{0,19})$"
    },
    "uint32": {
      "type": "integer",
      "minimum": 0,
      "maximum": 4294967295
    },
    "version": {
      "type": "string",
      "pattern": "^(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)$"
    },
    "type_id": {
      "type": "string",
      "minLength": 3,
      "maxLength": 128,
      "pattern": "^[a-z][a-z0-9_]*(\\.[a-z][a-z0-9_]*)+$"
    },
    "timepoint": {
      "type": "object",
      "required": [
        "clock_domain_id",
        "ticks_ns"
      ],
      "properties": {
        "clock_domain_id": {
          "$ref": "#/$defs/id128"
        },
        "ticks_ns": {
          "$ref": "#/$defs/uint64"
        }
      },
      "additionalProperties": false
    },
    "capability_ref": {
      "type": "object",
      "required": [
        "device_id",
        "instance_id"
      ],
      "properties": {
        "device_id": {
          "$ref": "#/$defs/id128"
        },
        "instance_id": {
          "$ref": "#/$defs/uint64"
        }
      },
      "additionalProperties": false
    }
  }
}
</CodeBlock>

需要补充一个重要限制：上述 `uint64` 正则表达式只完成字符串格式及位数校验，不能完整保证数值不超过 `18446744073709551615`。

因此，必须通过独立的语义验证器检查数值范围。

## 15. Capability Manifest Schema

文件：`schemas/capability_manifest.schema.json`

<CodeBlock language="json" editable>
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$id": "urn:uim:schema:capability_manifest:1.0.0",
  "type": "object",
  "required": [
    "schema_version",
    "device_id",
    "boot_id",
    "revision",
    "capabilities"
  ],
  "properties": {
    "schema_version": {
      "const": "1.0.0"
    },
    "device_id": {
      "$ref": "urn:uim:schema:common:1.0.0#/$defs/id128"
    },
    "boot_id": {
      "$ref": "urn:uim:schema:common:1.0.0#/$defs/id128"
    },
    "revision": {
      "$ref": "urn:uim:schema:common:1.0.0#/$defs/uint64"
    },
    "capabilities": {
      "type": "array",
      "maxItems": 1024,
      "items": {
        "$ref": "#/$defs/capability_instance"
      }
    }
  },
  "additionalProperties": false,
  "$defs": {
    "capability_instance": {
      "type": "object",
      "required": [
        "instance_id",
        "type_id",
        "version",
        "provider_id",
        "supported",
        "present",
        "available",
        "desired",
        "active"
      ],
      "properties": {
        "instance_id": {
          "$ref": "urn:uim:schema:common:1.0.0#/$defs/uint64"
        },
        "type_id": {
          "$ref": "urn:uim:schema:common:1.0.0#/$defs/type_id"
        },
        "version": {
          "$ref": "urn:uim:schema:common:1.0.0#/$defs/version"
        },
        "provider_id": {
          "$ref": "urn:uim:schema:common:1.0.0#/$defs/type_id"
        },
        "supported": {
          "type": "boolean"
        },
        "present": {
          "type": "boolean"
        },
        "available": {
          "type": "boolean"
        },
        "desired": {
          "enum": [
            "enabled",
            "disabled"
          ]
        },
        "active": {
          "type": "boolean"
        }
      },
      "additionalProperties": false
    }
  }
}
</CodeBlock>

### 15.1 能力清单实例

```json
{
  "schema_version": "1.0.0",
  "device_id": "00000000000000000000000000000001",
  "boot_id": "00000000000000000000000000000002",
  "revision": "1",
  "capabilities": [
    {
      "instance_id": "1",
      "type_id": "sensor.temperature",
      "version": "1.0.0",
      "provider_id": "provider.sensor.bme280",
      "supported": true,
      "present": true,
      "available": true,
      "desired": "enabled",
      "active": true
    }
  ]
}
```

### 15.2 Manifest 一致性规则

- 同一设备内 `instance_id` 不得重复。
- 每个实例必须引用存在且兼容的能力定义。
- `active=true` 必须满足对应能力的启动条件。
- `available=true` 必须存在兼容实现及必要的服务条件。
- 同一 Boot ID 内 Revision 必须单调推进。
- Delta 必须包含其依赖的基础 Revision。
- Delta 缺失或者 Boot ID 变化时，应重新获取完整 Manifest。
- Manifest 是设备报告的事实，不自动等于经过独立验证的可信能力。

1024个能力实例只是候选协议级上限，实际设备必须使用更小的构建 Profile 限制。

## 16. 领域 Schema 总目录

| Schema | 必须包含的核心字段 |
|---|---|
| `device.schema.json` | device_id、boot_id、profile_ref、runtime_state |
| `device_profile.schema.json` | profile_id、version、预期硬件及软件组件 |
| `capability_definition.schema.json` | type_id、version、properties、actions、events |
| `capability_manifest.schema.json` | device_id、revision、capabilities |
| `provider.schema.json` | provider_id、version、abi、requirements |
| `resource.schema.json` | resource_ref、kind、capacity、used、reserved |
| `resource_lease.schema.json` | lease_id、owner、amount、state、deadline |
| `energy_transaction.schema.json` | transaction_id、component、amount_uj、source |
| `observation.schema.json` | capability_ref、timestamp、value、unit、quality |
| `message.schema.json` | message_id、source、destination、type、payload |
| `network_packet.schema.json` | packet_id、next_hop、hop_limit、payload |
| `neighbor.schema.json` | peer_id、interface、link_quality、last_seen |
| `route.schema.json` | destination、next_hop、metric、validity |
| `goal.schema.json` | goal_id、requirements、constraints、acceptance |
| `task.schema.json` | task_id、definition、revision、state |
| `work_unit.schema.json` | work_unit_id、dependencies、requirements |
| `execution_grant.schema.json` | grant_id、executor、epoch、scope、validity |
| `task_result.schema.json` | work_unit_id、attempt_id、result、evidence |
| `authorization_grant.schema.json` | issuer、subject、audience、scope、validity |
| `trust_domain.schema.json` | domain_id、trust_anchors、policy |
| `security_event.schema.json` | event_id、subject、type、reason |
| `simulation_event.schema.json` | timestamp、delta_cycle、priority、target |
| `scenario.schema.json` | world、devices、models、faults、assertions |
| `snapshot_manifest.schema.json` | versions、state_hash、time、components |
| `experiment_result.schema.json` | run_id、build_id、seed、metrics、assertions |

### 16.1 四层数据校验

<box border radius="lg" padding={3} gap={2}>
  {#each [["V1","结构校验","JSON Schema、字段类型、必填属性"],["V2","语义校验","整数范围、单位、引用、集合唯一性"],["V3","状态校验","生命周期、Revision、资源不变量"],["V4","安全校验","身份、权限、签名、执行授权"]] as s,i}
    <row align="center" gap={3}>
      <box background="surface-secondary" radius="md" size="38px" align="center" justify="center">**{s[0]}**</box>
      <box flex="1" gap={1}>**{s[1]}**<caption>{s[2]}</caption></box>
    </row>
    {#if i<3}<box align="center"><icon name="arrow-down" size="sm" color="secondary"/></box>{/if}
  {/each}
</box>

仅通过 JSON Schema 校验的数据，不能直接视为可以执行的业务请求。

---

# 第七部分：公开 C ABI 与内存契约

## 17. 公开头文件体系

```text
include/uim/
├── uim.h
├── common/
│   ├── types.h
│   ├── status.h
│   ├── version.h
│   ├── identity.h
│   ├── time.h
│   └── units.h
├── runtime/
│   ├── device.h
│   ├── allocator.h
│   ├── event.h
│   ├── operation.h
│   └── lifecycle.h
├── platform/
│   ├── platform.h
│   ├── clock.h
│   ├── timer.h
│   ├── sensor.h
│   ├── radio.h
│   ├── storage.h
│   ├── power.h
│   └── crypto.h
├── provider/
│   ├── descriptor.h
│   └── registry.h
└── domain/
    ├── capability.h
    ├── resource.h
    ├── energy.h
    ├── observation.h
    ├── message.h
    ├── network.h
    ├── routing.h
    ├── task.h
    ├── collaboration.h
    └── security.h
```

Simulator 的公开接口应独立放置，不要求普通 Device Core 使用方包含仿真头文件。

## 18. 统一内存分配接口

```c
typedef struct {
    uim_abi_header_t abi;
    void *context;

    void *(*allocate)(
        void *context,
        size_t size,
        size_t alignment,
        uint32_t tag
    );

    void (*release)(
        void *context,
        void *ptr
    );

} uim_allocator_t;
```

### 18.1 内存所有权标注

| 标注 | 定义 |
|---|---|
| `BORROW_IN` | 输入数据仅在调用期间借用 |
| `COPY_IN` | 被调用方负责复制必要数据 |
| `BORROW_OUT` | 返回有限生命周期的只读视图 |
| `OWNED_OUT` | 返回对象所有权给调用方 |
| `TRANSFER_IN` | 调用成功后转移所有权 |
| `HANDLE_OUT` | 返回受运行时管理的对象句柄 |
| `CALLER_BUFFER` | 写入调用方提供的缓冲区 |

### 18.2 内存接口强制规则

| 编号 | 规则 |
|---|---|
| MEM-001 | 分配失败必须可处理 |
| MEM-002 | 不得跨不兼容分配器释放对象 |
| MEM-003 | 异步输入必须复制或显式持有 |
| MEM-004 | 禁止释放借用对象 |
| MEM-005 | 释放后的 Handle 必须失效 |
| MEM-006 | 每台设备具有独立内存预算 |
| MEM-007 | 所有变长缓冲区必须检查长度 |
| MEM-008 | 不得返回指向临时栈内存的视图 |
| MEM-009 | 失败的所有权转移不得使双方都释放对象 |
| MEM-010 | 敏感内存按安全策略清理 |

## 19. Device Core 实例接口

```c
typedef struct uim_device uim_device_t;
typedef struct uim_device_config uim_device_config_t;
typedef struct uim_platform uim_platform_t;

typedef struct {
    uint32_t processed_events;
    uint32_t pending_events;
    uint8_t  work_remaining;
    uint8_t  deadline_valid;
    uint16_t reserved;
    uint64_t next_deadline_ns;
} uim_poll_result_t;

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
    uint32_t event_budget,
    uim_poll_result_t *out_result
);

uim_status_t uim_device_request_stop(
    uim_device_t *device
);

uim_status_t uim_device_next_deadline(
    uim_device_t *device,
    uint64_t *out_deadline_ns
);

uim_status_t uim_device_destroy(
    uim_device_t *device
);
```

### 19.1 接口详细语义

| API | 成功语义 | 失败或特殊行为 |
|---|---|---|
| create | 创建独立设备实例 | 失败时不得残留部分对象 |
| start | 接受启动请求 | 实际启动完成由状态确认 |
| poll | 推进最多指定数量的事件 | 不允许并发或递归调用 |
| request_stop | 接受停止请求 | 不代表设备已停止 |
| next_deadline | 返回本地单调时钟期限 | 无期限时返回 NOT_FOUND |
| destroy | 释放已经停止的设备 | 仍有不可安全终止操作时拒绝 |

### 19.2 相比 ARCH-001 的修订

本规范为 `uim_device_poll()` 增加了 `uim_poll_result_t`。

原因是宿主平台除了需要知道运行是否成功，还需要知道是否存在未完成工作，以及设备何时需要下一次唤醒。

如果 `work_remaining=true`，不能仅依据未来定时器期限直接进入休眠。

### 19.3 对象生命周期

调用者负责维持 Platform、Allocator 操作表及 Context 的有效生命周期，直至设备销毁完成。

设备配置中需要跨调用使用的数据必须复制或显式持有。

当 `destroy()` 成功返回后，不允许再向该设备提交任何回调。平台必须通过注销、回调代次或安全完成屏障保证这一点，而不能仅靠检测已经释放的设备指针。

---

# 第八部分：Platform HAL 契约

## 20. HAL 总体描述符

```c
struct uim_platform {
    uim_abi_header_t abi;

    void *context;

    const uim_clock_ops_t *clock;
    const uim_timer_ops_t *timer;
    const uim_radio_ops_t *radio;
    const uim_sensor_ops_t *sensor;
    const uim_storage_ops_t *storage;
    const uim_power_ops_t *power;
    const uim_crypto_ops_t *crypto;
    const uim_entropy_ops_t *entropy;
    const uim_bus_ops_t *bus;
    const uim_discovery_ops_t *discovery;
    const uim_diagnostics_ops_t *diagnostics;
};
```

以上为接口装配定义。每个 `ops_t` 必须在相应头文件中完整定义，不能由平台 Agent 自行补充不一致的签名。

## 21. Clock HAL

```c
typedef struct {
    uim_abi_header_t abi;

    uim_status_t (*monotonic_now)(
        void *ctx,
        uim_timepoint_t *out
    );

    uim_status_t (*utc_estimate)(
        void *ctx,
        uim_utc_estimate_t *out
    );

} uim_clock_ops_t;
```

### 21.1 强制语义

- `monotonic_now()` 为基础运行时必选接口。
- `utc_estimate()` 可以返回 `UIM_ERR_NOT_SUPPORTED`。
- 同一个时钟纪元内单调时间不得倒退。
- 新的设备启动纪元必须具有可区分的 Clock Domain。
- 模拟时钟必须由 Simulation Kernel 驱动。
- Device Core 不得自行调用宿主机系统时钟。

## 22. Timer HAL

为避免 HAL 和 Core 各自维护一套逻辑定时器，统一采用以下机制：

**Core Timer Manager 管理逻辑定时器，Timer HAL 只负责安排下一次运行时唤醒。**

```c
typedef struct {
    uim_abi_header_t abi;

    uim_status_t (*arm_wakeup)(
        void *ctx,
        uint64_t deadline_ns,
        uint64_t generation
    );

    uim_status_t (*cancel_wakeup)(
        void *ctx,
        uint64_t generation
    );

} uim_timer_ops_t;
```

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">Core Timer Manager</box>
  <grid columns={3} gap={1}>
    {#each [["采样","60 s"],["消息超时","25 s"],["状态上报","120 s"]] as t}
      <grid-item><box border radius="md" padding={2} align="center"><caption>{t[0]}</caption>**{t[1]}**</box></grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **下一次唤醒：25 s**
    <text size="xs">只有最早期限需要提交给 Timer HAL</text>
  </box>
  <grid columns={2} gap={2}>
    <grid-item><box border radius="md" padding={2} align="center">虚拟 DES 事件</box></grid-item>
    <grid-item><box border radius="md" padding={2} align="center">真实 RTC / RTOS Timer</box></grid-item>
  </grid>
</box>

这种设计可以减少无意义轮询，并让同一套逻辑定时器适用于仿真、Linux 和 MCU。

## 23. 平台异步完成入口

所有 HAL 异步操作采用统一完成记录。

```c
typedef struct {
    uint64_t registration_id;
    uint64_t request_cookie;

    uint32_t operation_kind;
    uim_status_t status;

    uim_bytes_view_t payload;

} uim_hal_completion_t;

typedef uim_status_t (*uim_hal_complete_fn)(
    void *sink_context,
    const uim_hal_completion_t *completion
);

typedef struct {
    void *context;
    uim_hal_complete_fn complete;
} uim_hal_completion_sink_t;
```

HAL 不得直接修改业务状态。

完成通知进入受控入口后，由 Device Runtime 在下一次事件循环中提交领域状态。

`registration_id` 用于区分平台注册代次；`request_cookie` 用于关联单次底层操作。

普通完成入口不应默认允许直接在硬件中断上下文执行。中断适配需要单独满足中断安全要求，避免在中断中分配内存或调用阻塞接口。

## 24. Sensor HAL

```c
typedef struct {
    uint64_t sensor_id;
    uint32_t channel_id;
    uint32_t flags;
    uint64_t timeout_ns;
} uim_sensor_request_t;

typedef struct {
    uim_abi_header_t abi;

    uim_status_t (*submit_read)(
        void *ctx,
        const uim_sensor_request_t *request,
        uint64_t request_cookie
    );

    uim_status_t (*cancel_read)(
        void *ctx,
        uint64_t request_cookie
    );

} uim_sensor_ops_t;
```

传感器返回数据必须通过明确的通道 Schema 或标准采样记录描述。

真实 BME280 Provider 与虚拟 BME280 Provider 可以复用能力定义及业务逻辑，但分别通过不同 HAL 获取实际观测。

## 25. Radio HAL

```c
typedef struct {
    uint32_t interface_id;
    uint32_t channel_id;

    uim_bytes_view_t link_destination;
    uim_bytes_view_t frame;

    uint32_t flags;
} uim_radio_tx_request_t;

typedef struct {
    uim_abi_header_t abi;

    uim_status_t (*submit_tx)(
        void *ctx,
        const uim_radio_tx_request_t *request,
        uint64_t request_cookie
    );

    uim_status_t (*cancel_tx)(
        void *ctx,
        uint64_t request_cookie
    );

    uim_status_t (*set_rx_enabled)(
        void *ctx,
        uint32_t interface_id,
        uim_bool_t enabled
    );

} uim_radio_ops_t;
```

发送完成和接收事件必须分别表达。

Radio HAL 的发送完成不能直接解释为目标设备收到消息，更不能解释为业务任务执行成功。

链路地址使用与接口类型关联的有界字节序列，避免锁定 MAC、IPv4 或某一种无线短地址。

## 26. 其他 HAL 服务契约

| 服务 | 核心操作 | 必须保证 |
|---|---|---|
| Storage | read、write、commit、abort | 声明原子性及持久化等级 |
| Power | get_state、request_sleep、wake | 唤醒条件及低电量保护 |
| Crypto | submit、get_result、destroy_key | 密钥句柄隔离及标准算法 |
| Entropy | random_bytes | 生产密码随机数不可预测 |
| Bus | submit_transfer、cancel | 有界异步访问 |
| Discovery | enumerate、probe | 实际发现结果及来源 |
| Diagnostics | emit、flush | 有界输出，不阻塞核心执行 |

这些服务目前定义了统一语义和接口族。完整函数签名及类型布局属于后续契约文件的必交付项，不能由各领域实现分别定义。

---

# 第九部分：Provider 统一契约

## 27. Provider 类型与实例

Provider 必须区分两个层次。

| 对象 | 含义 |
|---|---|
| Provider Descriptor | 不可变的实现定义 |
| Provider Instance | 某设备中独立运行的实现实例 |

```c
typedef struct uim_provider_descriptor
    uim_provider_descriptor_t;

typedef struct uim_provider_instance
    uim_provider_instance_t;

typedef struct uim_provider_config
    uim_provider_config_t;
```

### 27.1 生命周期公共接口

```c
typedef struct {
    uim_abi_header_t abi;

    uim_status_t (*probe)(
        void *factory_context,
        const uim_provider_config_t *config
    );

    uim_status_t (*create_instance)(
        void *factory_context,
        uim_device_t *device,
        const uim_provider_config_t *config,
        uim_provider_instance_t **out
    );

    uim_status_t (*request_stop)(
        uim_provider_instance_t *instance
    );

    uim_status_t (*destroy_instance)(
        uim_provider_instance_t *instance
    );

} uim_provider_factory_ops_t;
```

不同 Provider 类别需要额外定义具体业务操作表。

Routing Provider 不应被迫实现 Sensor Provider 的接口，Task Planner 也不应使用一个缺少类型约束的万能 `execute()` 接口。

## 28. Provider 注册接口

```c
uim_status_t uim_provider_register(
    uim_device_t *device,
    const uim_provider_descriptor_t *descriptor,
    const uim_provider_factory_ops_t *factory,
    void *factory_context
);
```

### 28.1 注册验证

| 校验项目 | 拒绝条件 |
|---|---|
| Provider ID | 已存在不兼容定义 |
| ABI | Major 不兼容 |
| Platform Requirements | 缺少必要 HAL |
| Deployment Domain | 当前环境不允许加载 |
| Resource Requirements | 不满足资源约束 |
| Capability Definition | 能力定义缺失或版本不兼容 |
| Dependencies | 存在非法依赖或循环 |

第一版注册已编译的静态 Provider，不增加动态代码加载功能。

---

# 第十部分：本地事件与异步操作契约

## 29. 统一事件头

```c
typedef struct {
    uim_id128_t event_id;
    uim_id128_t device_id;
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

typedef struct {
    uim_event_header_t header;
    uim_bytes_view_t payload;
} uim_event_view_t;
```

`schema_version` 在该紧凑事件头中采用经过注册的32位版本编码，而不是直接存放指向版本字符串的指针。

正式 Registry 必须定义其编码方式及可用范围。

## 30. Event Type Registry

| 事件编号 | 事件名称 |
|---|---|
| `0x010001` | `device.started` |
| `0x010002` | `device.stopped` |
| `0x010003` | `device.failed` |
| `0x020001` | `capability.discovered` |
| `0x020002` | `capability.removed` |
| `0x020003` | `capability.state_changed` |
| `0x020004` | `capability.observation_available` |
| `0x030001` | `resource.lease_reserved` |
| `0x030002` | `resource.lease_released` |
| `0x030003` | `energy.consumed` |
| `0x030004` | `energy.protection_changed` |
| `0x040001` | `environment.observation_updated` |
| `0x050001` | `message.received` |
| `0x050002` | `message.delivery_changed` |
| `0x060001` | `network.neighbor_added` |
| `0x060002` | `network.neighbor_lost` |
| `0x060003` | `network.route_changed` |
| `0x070001` | `task.state_changed` |
| `0x070002` | `task.work_unit_completed` |
| `0x080001` | `security.authorization_denied` |
| `0x080002` | `security.credential_revoked` |
| `0x090001` | `runtime.operation_completed` |
| `0x090002` | `runtime.queue_overflow` |

这些编号是初始注册表候选。正式工程应生成相应 C 常量及反向名称映射。

本地事件编号与线上 Message Type 编号使用独立命名空间。

## 31. 异步操作对象

```c
typedef uint32_t uim_operation_state_t;

#define UIM_OP_ACCEPTED          1u
#define UIM_OP_RUNNING           2u
#define UIM_OP_CANCEL_REQUESTED  3u
#define UIM_OP_COMPLETED         4u
#define UIM_OP_FAILED            5u
#define UIM_OP_CANCELLED         6u
#define UIM_OP_OUTCOME_UNKNOWN   7u

typedef struct {
    uim_id128_t operation_id;
    uim_id128_t request_id;

    uim_operation_state_t state;
    uim_status_t result_status;

    uint8_t wait_timed_out;
    uint8_t result_available;
    uint16_t reserved;

} uim_operation_status_t;
```

### 31.1 操作管理 API

```c
uim_status_t uim_operation_get_status(
    uim_device_t *device,
    uim_handle_t operation,
    uim_operation_status_t *out
);

uim_status_t uim_operation_read_result(
    uim_device_t *device,
    uim_handle_t operation,
    uim_buffer_t *out
);

uim_status_t uim_operation_cancel(
    uim_device_t *device,
    uim_handle_t operation
);

uim_status_t uim_operation_release(
    uim_device_t *device,
    uim_handle_t operation
);
```

### 31.2 异步操作状态转换表

| 当前状态 | 触发事件 | 下一状态 | 守卫条件 |
|---|---|---|---|
| ACCEPTED | start | RUNNING | 授权及资源有效 |
| ACCEPTED | cancel | CANCELLED | 尚未执行 |
| ACCEPTED | admission_failed | FAILED | 无业务副作用 |
| RUNNING | success | COMPLETED | 获得明确成功结果 |
| RUNNING | failure | FAILED | 获得明确失败结果 |
| RUNNING | cancel | CANCEL_REQUESTED | 支持取消请求 |
| RUNNING | wait_timeout | OUTCOME_UNKNOWN | 实际结果无法确认 |
| CANCEL_REQUESTED | stopped | CANCELLED | 已确认停止 |
| CANCEL_REQUESTED | success | COMPLETED | 取消前已完成 |
| CANCEL_REQUESTED | confirmed_failure | FAILED | 明确执行失败 |
| CANCEL_REQUESTED | uncertain | OUTCOME_UNKNOWN | 无法确认停止 |
| OUTCOME_UNKNOWN | verified_success | COMPLETED | 取得有效证据 |
| OUTCOME_UNKNOWN | verified_failure | FAILED | 取得有效证据 |
| OUTCOME_UNKNOWN | verified_cancel | CANCELLED | 确认未执行或已取消 |

等待超时与实际执行状态必须分离。

## 32. 取消操作与结果不确定性

{@body const [operationState,setOperationState]=DIL.useState("ACCEPTED")}
{@body const [operationHistory,setOperationHistory]=DIL.useState(["请求已受理"])}
{@body const transitionOperation=(s,n)=>{setOperationState(s);setOperationHistory(h=>[...h,n])}}
<card gap={3}>
  **UIM Async Operation Contract Lab**
  <caption>当前操作状态</caption>
  <title size="2xl" color={operationState==="COMPLETED"?"success":operationState==="FAILED"?"danger":"default"}>{operationState}</title>
  <grid columns={2} gap={2}>
    <grid-item><button block disabled={operationState!=="ACCEPTED"} onClick={()=>transitionOperation("RUNNING","开始执行")}>开始执行</button></grid-item>
    <grid-item><button block variant="outline" color="secondary" disabled={!["ACCEPTED","RUNNING"].includes(operationState)} onClick={()=>transitionOperation(operationState==="ACCEPTED"?"CANCELLED":"CANCEL_REQUESTED","收到取消请求")}>申请取消</button></grid-item>
    <grid-item><button block variant="outline" color="secondary" disabled={!["RUNNING","CANCEL_REQUESTED"].includes(operationState)} onClick={()=>transitionOperation("OUTCOME_UNKNOWN","等待超时，实际执行结果无法确认")}>注入通信超时</button></grid-item>
    <grid-item><button block variant="outline" color="secondary" disabled={!["RUNNING","CANCEL_REQUESTED","OUTCOME_UNKNOWN"].includes(operationState)} onClick={()=>transitionOperation("COMPLETED","收到有效成功结果")}>确认执行成功</button></grid-item>
    <grid-item><button block variant="outline" color="secondary" disabled={!["RUNNING","CANCEL_REQUESTED","OUTCOME_UNKNOWN"].includes(operationState)} onClick={()=>transitionOperation("FAILED","收到明确失败证据")}>确认执行失败</button></grid-item>
    <grid-item><button block variant="outline" color="secondary" disabled={!["CANCEL_REQUESTED","OUTCOME_UNKNOWN"].includes(operationState)} onClick={()=>transitionOperation("CANCELLED","确认已取消或没有执行")}>确认取消完成</button></grid-item>
  </grid>
  <divider/>
  <text weight="medium" size="sm">状态转换轨迹</text>
  {#each operationHistory as h,i}
    <row align="center" gap={2}><caption>{i+1}.</caption><text size="sm">{h}</text></row>
  {/each}
  <button block variant="outline" color="secondary" onClick={()=>{setOperationState("ACCEPTED");setOperationHistory(["请求已受理"])}}>重置实验</button>
  <caption>状态机逻辑原型，用于展示超时、取消和实际执行结果之间的关系，未运行正式 Core。</caption>
</card>

### 32.1 完成记录规则

每个已经受理的底层异步请求必须具有明确的完成责任。

重复完成通知不能重复改变资源账本或业务状态。

对于上层结果未知的操作，可以后续接收确认结果，但不得创建第二个未受控的执行尝试。

---

# 第十一部分：设备与能力领域契约

## 33. Device 生命周期转换表

| 当前状态 | 操作 | 下一状态 | 条件 |
|---|---|---|---|
| CREATED | initialize | INITIALIZING | 配置与平台有效 |
| INITIALIZING | success | READY | 必选模块初始化成功 |
| INITIALIZING | failure | FAILED | 记录失败阶段 |
| READY | start | STARTING | 启动条件满足 |
| STARTING | success | RUNNING | 必选服务可用 |
| STARTING | failure | FAILED | 启动失败 |
| RUNNING | stop | QUIESCING | 停止受理新任务 |
| QUIESCING | completed | STOPPED | 完成清理 |
| RUNNING | fatal_error | FAILED | 核心不变量异常 |
| FAILED | cleanup | QUIESCING | 安全回收 |
| STOPPED | restart | INITIALIZING | 创建新的启动纪元 |
| STOPPED | destroy | DESTROYED | 无未释放回调 |
| CREATED | destroy | DESTROYED | 尚未启动 |

对于未列出的转换，默认返回 `UIM_ERR_INVALID_STATE`。

## 34. Capability 核心接口

```c
typedef struct uim_capability_definition
    uim_capability_definition_t;

typedef struct uim_capability_request
    uim_capability_request_t;

typedef struct uim_capability_config
    uim_capability_config_t;

typedef struct uim_capability_status
    uim_capability_status_t;

uim_status_t uim_capability_register(
    uim_device_t *device,
    const uim_capability_definition_t *definition
);

uim_status_t uim_capability_get_status(
    uim_device_t *device,
    uim_capability_ref_t capability,
    uim_capability_status_t *out
);

uim_status_t uim_capability_invoke(
    uim_device_t *device,
    const uim_capability_request_t *request,
    uim_handle_t *out_operation
);

uim_status_t uim_capability_configure(
    uim_device_t *device,
    uim_capability_ref_t capability,
    const uim_capability_config_t *config,
    uim_revision_t expected_revision,
    uim_handle_t *out_operation
);
```

Capability API 是能力调用的统一入口。

Task、远程消息处理器和应用代码不得绕过 Capability Manager 直接调用受保护的 Capability Provider。

## 35. 能力生命周期

| 当前状态 | 事件 | 下一状态 |
|---|---|---|
| REGISTERED | discovered | INITIALIZING |
| INITIALIZING | success | READY |
| INITIALIZING | failed | ERROR |
| READY | enable | ACTIVE |
| ACTIVE | suspend | SUSPENDED |
| SUSPENDED | resume | ACTIVE |
| ACTIVE | disable | READY |
| ACTIVE | hardware_removed | UNAVAILABLE |
| READY | hardware_removed | UNAVAILABLE |
| SUSPENDED | hardware_removed | UNAVAILABLE |
| UNAVAILABLE | rediscovered | INITIALIZING |
| ERROR | recovery | INITIALIZING |
| READY | unregister | RELEASED |
| UNAVAILABLE | unregister | RELEASED |

状态转换需要同步协调以下独立字段：

`Supported / Present / Available / Desired / Active / Quality`

例如 Desired 已启用但 Provider 初始化失败，实际 Active 仍然必须为 false。

## 36. 统一 Observation 数据契约

```yaml
schema_version: 1.0.0

observation_id: "00000000000000000000000000000101"

source:
  device_id: "00000000000000000000000000000001"
  capability_instance_id: "1"
  provider_id: provider.sensor.temperature

timestamp:
  clock_domain_id: "00000000000000000000000000000002"
  ticks_ns: "1000000000"

measurement:
  value: 298.15
  unit: K

quality:
  valid: true
  status: normal
  uncertainty:
    value: 0.5
    unit: K

sequence: "1"
```

观测必须包含来源、时间域、数值单位及必要的质量信息。

在仿真环境中，真实世界值由仿真器独立保存。普通 Observation 不应附带供业务代码访问的 `ground_truth` 字段。

---

# 第十二部分：资源租约与能耗账本契约

## 37. 资源类型

```c
typedef uint32_t uim_resource_kind_t;

#define UIM_RESOURCE_CAPACITY    1u
#define UIM_RESOURCE_EXCLUSIVE   2u
#define UIM_RESOURCE_RATE        3u
#define UIM_RESOURCE_CONSUMABLE  4u
#define UIM_RESOURCE_SHARED      5u
```

不同资源类别具有独立的计量语义。

| 类别 | 主要约束 |
|---|---|
| CAPACITY | 占用量及预留量不得超过容量 |
| EXCLUSIVE | 不允许同时存在冲突的有效占用者 |
| RATE | 指定时间窗口内不得超过额度 |
| CONSUMABLE | 不得重复承诺可消耗余额 |
| SHARED | 共享数量、并发及兼容性约束 |

## 38. 资源预留请求

```c
typedef struct {
    uim_resource_ref_t resource;
    uint64_t quantity;
    uint32_t unit_id;
    uint32_t flags;
} uim_resource_demand_t;

typedef struct {
    uim_id128_t operation_id;
    uim_id128_t owner_id;

    const uim_resource_demand_t *demands;
    size_t demand_count;

    uim_duration_ns_t lease_duration_ns;

} uim_resource_request_t;
```

资源请求可以同时包含多个资源。

例如温度采样任务可以同时需要：

```yaml
resource_request:
  operation_id: "00000000000000000000000000000101"

  demands:
    - resource: cpu.time
      quantity: "5000000"
      unit: ns

    - resource: memory.buffer
      quantity: "256"
      unit: byte

    - resource: energy.battery
      quantity: "1000"
      unit: uJ

  lease_duration_ns: "10000000000"
```

对于同一设备上的多资源请求，第一版要求原子预留：全部满足才提交，任一资源失败则全部拒绝，不留下部分承诺。

## 39. 资源管理 API

```c
typedef struct uim_resource_lease
    uim_resource_lease_t;

uim_status_t uim_resource_reserve(
    uim_device_t *device,
    const uim_resource_request_t *request,
    uim_handle_t *out_lease
);

uim_status_t uim_resource_activate(
    uim_device_t *device,
    uim_handle_t lease
);

uim_status_t uim_resource_release(
    uim_device_t *device,
    uim_handle_t lease
);

uim_status_t uim_resource_get_lease(
    uim_device_t *device,
    uim_handle_t lease,
    uim_resource_lease_t *out
);
```

上述同步接口仅允许进行设备本地、有界、事件循环内的资源操作。

跨设备资源申请、持久化等待和分布式协商必须使用异步服务接口，不能阻塞本地事件执行器。

## 40. 资源租约状态机

```mermaid
stateDiagram-v2
    [*] --> REQUESTED
    REQUESTED --> RESERVED
    REQUESTED --> REJECTED
    RESERVED --> ACTIVE
    RESERVED --> RELEASED
    RESERVED --> EXPIRED
    ACTIVE --> RELEASED
    ACTIVE --> REVOKING
    ACTIVE --> EXPIRED
    EXPIRED --> RECONCILING
    REVOKING --> RECONCILING
    RECONCILING --> RELEASED
```

### 40.1 租约状态转换规则

| 当前状态 | 事件 | 下一状态 | 账本动作 |
|---|---|---|---|
| REQUESTED | admit | RESERVED | 增加预留量 |
| REQUESTED | reject | REJECTED | 无账本变化 |
| RESERVED | activate | ACTIVE | 预留转为占用或激活额度 |
| RESERVED | cancel | RELEASED | 释放预留 |
| RESERVED | deadline | EXPIRED | 禁止激活并释放未使用预留 |
| ACTIVE | complete | RELEASED | 确认释放实际资源 |
| ACTIVE | revoke | REVOKING | 禁止新增使用 |
| ACTIVE | deadline | EXPIRED | 禁止继续使用并启动停止流程 |
| EXPIRED | reconcile | RECONCILING | 确认实际占用 |
| REVOKING | reconcile | RECONCILING | 确认实际占用 |
| RECONCILING | verified_release | RELEASED | 完成实际资源释放 |

特别注意：EXPIRED 并不自动表示所有物理资源已经释放。

对于排他硬件、执行器或者无法立即停止的任务，必须确认原使用者已停止。

## 41. 资源不变量

容量型资源：

\[
U+R\leq C
\]

其中：

- \(U\)：当前实际占用。
- \(R\)：尚未激活的预留。
- \(C\)：当前资源容量。

当资源容量因物理故障或电源变化突然下降时，系统可能进入超额承诺状态。

此时必须禁止新增普通资源承诺，并执行保护及协调流程，而不是删除已有记录使账本表面正常。

## 42. 能源事务定义

```c
typedef struct {
    uim_id128_t transaction_id;
    uim_id128_t operation_id;

    uim_resource_ref_t energy_source;

    uint64_t component_id;
    uim_energy_uj_t amount_uj;

    uim_timepoint_t interval_start;
    uim_timepoint_t interval_end;

    uint32_t transaction_kind;
    uint32_t source_kind;

} uim_energy_transaction_t;
```

### 42.1 能源事务分类

| 类型 | 含义 |
|---|---|
| CONSUMPTION | 实际或模型计算的消耗 |
| CHARGE | 能源补充 |
| LOSS | 自放电及转换损耗等 |
| ADJUSTMENT | 经过授权的模型或测量校正 |

### 42.2 数据来源

| Source Kind | 含义 |
|---|---|
| SIMULATED | 仿真模型 |
| ESTIMATED | 估算 |
| MEASURED | 实际测量 |
| CALIBRATED | 基于校准模型的计算 |

能源来源及计量方法必须保留，不允许将估算值直接标记为实际测量结果。

## 43. 能源账本不变量

\[
E_{remaining}=E_{initial}+E_{charged}
-E_{consumed}-E_{loss}+E_{adjustment}
\]

其中校正量可以增加或减少余额，必须记录校正原因及来源。

每个能源事务具有唯一 Transaction ID。

同一 ID 对应完全相同的事务内容时，重复提交不得重复记账；同一 ID 对应不同事务内容时，必须报告冲突。

## 44. 能源事务交互实验

{@body const [initialEnergy,setInitialEnergy]=DIL.useState(1000)}
{@body const [txAmount,setTxAmount]=DIL.useState(100)}
{@body const [transactions,setTransactions]=DIL.useState([])}
{@body const [txIndex,setTxIndex]=DIL.useState("1")}
{@body const [energyResult,setEnergyResult]=DIL.useState("等待能源事务")}
{@body const spentEnergy=transactions.reduce((s,t)=>s+t.amount,0)}
<card gap={3}>
  **UIM Energy Ledger Contract Lab**
  <grid columns={3} gap={2}>
    <grid-item><caption>初始能量</caption><title size="xl">{initialEnergy} µJ</title></grid-item>
    <grid-item><caption>已记账消耗</caption><title size="xl">{spentEnergy} µJ</title></grid-item>
    <grid-item><caption>当前余额</caption><title size="xl">{Math.max(0,initialEnergy-spentEnergy)} µJ</title></grid-item>
  </grid>
  <box height="23px" direction="row" gap={0} background="surface-tertiary" radius="sm" clip={true}>
    <box background="#329b81" width={`${Math.max(0,(initialEnergy-spentEnergy)/initialEnergy*100)}%`}/>
    <box background="#c5a15d" flex="1"/>
  </box>
  <label>事务编号</label>
  <select value={txIndex} onChange={setTxIndex} options={[1,2,3,4,5].map(i=>({label:"TX-"+i,value:String(i)}))}/>
  <row align="center"><label>本次消耗</label><spacer/>**{txAmount} µJ**</row>
  <slider min={50} max={500} step={50} value={txAmount} onChange={setTxAmount}/>
  <button block onClick={()=>{const old=transactions.find(t=>t.id===txIndex);if(old){setEnergyResult(old.amount===txAmount?"幂等成功：重复事务未再次扣账":"拒绝：相同事务ID对应不同内容");return}if(txAmount>initialEnergy-spentEnergy){setEnergyResult("报告能源不足：本演示不提交超额消耗");return}setTransactions(t=>[...t,{id:txIndex,amount:txAmount}]);setEnergyResult("事务提交成功")}}>提交能源事务</button>
  <text weight="medium" size="sm">{energyResult}</text>
  {#each transactions as t}
    <row align="center">
      <icon name="check-circle" color="success" size="sm"/>
      <text size="sm">TX-{t.id}</text>
      <spacer/>
      <text tabularNums={true} size="sm">−{t.amount} µJ</text>
    </row>
  {/each}
  <button block variant="outline" color="secondary" onClick={()=>{setTransactions([]);setTxAmount(100);setTxIndex("1");setEnergyResult("账本已初始化")}}>重置账本</button>
  <caption>演示事务幂等及余额约束。正式系统还必须记录已经实际发生的超额物理消耗及能源耗尽异常，不能因为账本余额不足而丢弃真实计量数据。</caption>
</card>

建议重复提交相同的 TX-1，再修改其消耗值重新提交，可以观察合法重试与事务冲突的区别。

---

# 第十三部分：环境与空间数据契约

## 45. 三维向量与坐标系

```c
typedef struct {
    double x;
    double y;
    double z;
} uim_vector3_t;

typedef struct {
    double x;
    double y;
    double z;
    double w;
} uim_quaternion_t;

typedef struct {
    double latitude_deg;
    double longitude_deg;
    double altitude_m;

    uint32_t vertical_datum;
    uint32_t flags;
} uim_geo_position_t;
```

四元数分量顺序固定为 `x, y, z, w`。

### 45.1 坐标引用

```yaml
position:
  frame_id: world.local_enu
  position_m:
    x: 100.0
    y: 200.0
    z: 30.0
```

局部坐标系必须具有明确的原点、方向、单位和版本。

### 45.2 地理位置约束

| 字段 | 约束 |
|---|---|
| latitude_deg | -90～90 |
| longitude_deg | -180～180，规范化为左闭右开区间 |
| altitude_m | 必须关联高程参考基准 |
| ENU | East、North、Up |
| NED | North、East、Down |
| Quaternion | 必须满足配置的归一化误差范围 |

### 45.3 高程参考基准

| 类型 | 含义 |
|---|---|
| ELLIPSOID | 参考椭球高 |
| MSL | 平均海平面相关高程 |
| AGL | 相对地面高度 |
| RELATIVE | 相对指定参考点高度 |

禁止将无人机的 AGL 高度和 GNSS 椭球高度直接作为同一个物理量相减。

坐标转换属于 Environment Provider 或对应空间服务，不由任务模块各自实现。

## 46. 环境真实值与设备观测隔离

| 对象 | 访问范围 |
|---|---|
| World Ground Truth | 仿真模型及授权测试组件 |
| Sensor Model | 根据真实值生成观测 |
| Observation | 普通 Device Core |
| Local World | 设备通过观测及消息获得的信息 |
| Reference Result | 独立实验评价组件 |

Device Core 的公开头文件中不得出现直接查询 Simulation Ground Truth 的接口。

---

# 第十四部分：消息、网络与路由契约

## 47. 统一消息对象

消息由端到端逻辑信封及业务负载组成。

```yaml
message:
  protocol_version: 1

  message_id: "00000000000000000000000000000201"
  operation_id: "00000000000000000000000000000202"
  request_id: "00000000000000000000000000000203"

  source:
    device_id: "00000000000000000000000000000001"
    endpoint_id: "1"

  destination:
    device_id: "00000000000000000000000000000003"
    endpoint_id: "2"

  message_type: capability.invoke.request
  payload_schema: "uim.capability.invoke.v1"

  delivery:
    reliability: confirmed
    priority: normal
    lifetime_ns: "30000000000"

  payload:
    capability_instance_id: "1"
    action: sample
```

安全保护信息由选定的 Security Protocol Profile 封装。

不能仅通过增加一个 `authenticated=true` 字段表示消息已经完成密码学验证。

## 48. Message Type Registry

| 编号 | 消息类型 |
|---|---|
| `0x0101` | `device.manifest.request` |
| `0x0102` | `device.manifest.response` |
| `0x0103` | `device.manifest.delta` |
| `0x0201` | `capability.query.request` |
| `0x0202` | `capability.query.response` |
| `0x0203` | `capability.invoke.request` |
| `0x0204` | `capability.invoke.response` |
| `0x0205` | `capability.configuration.request` |
| `0x0206` | `capability.observation.report` |
| `0x0301` | `resource.query.request` |
| `0x0302` | `resource.query.response` |
| `0x0501` | `message.receipt` |
| `0x0701` | `task.offer` |
| `0x0702` | `task.bid` |
| `0x0703` | `task.assignment` |
| `0x0704` | `task.execution.result` |
| `0x0705` | `task.status.query` |

认证握手、路由控制和链路控制编号应分别由对应协议注册表管理。

不把成熟安全协议内部的消息编号重新定义为 UIM 自研握手协议。

## 49. 消息身份与重试

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **Operation ID：OP-001**
    <text size="xs">一次逻辑业务操作</text>
  </box>
  <grid columns={2} gap={2}>
    <grid-item>
      <box border radius="md" padding={2} gap={2}>
        **Request REQ-001**
        <box background="surface-secondary" radius="sm" padding={2} align="center">MSG-001</box>
        <box align="center"><icon name="arrow-down" color="secondary" size="sm"/></box>
        <box background="surface-secondary" radius="sm" padding={2} align="center">MSG-001 重传</box>
        <caption>Message ID 不变</caption>
      </box>
    </grid-item>
    <grid-item>
      <box border radius="md" padding={2} gap={2}>
        **Request REQ-002**
        <box background="surface-secondary" radius="sm" padding={2} align="center">MSG-002</box>
        <caption>重新发起业务请求</caption>
        <caption>Operation ID 仍保持不变</caption>
      </box>
    </grid-item>
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **目标设备 Operation Deduplication**
    <text size="xs">根据业务操作身份防止重复副作用</text>
  </box>
</box>

安全层的序列号和 nonce 不得直接等同于 Message ID。

同一个业务消息可以在合法的重新封装或重传过程中使用新的安全序列号，但其业务身份应保持不变。

## 50. Message Lifetime

消息的生存期需要考虑：

- 发送端已经消耗的等待时间。
- 中继节点缓存时间。
- 设备休眠产生的等待。
- DTN 间歇连接产生的存储时间。
- 跨时间域无法精确比较的传输时间。

第一版建议：

| 消息类别 | 时效机制 |
|---|---|
| 普通遥测 | 有界缓存期限及数据时间质量 |
| 普通请求 | 本地超时及消息年龄 |
| 配置更新 | 版本、授权有效期及必要的新鲜度 |
| 任务授权 | 可验证有效期及协调纪元 |
| 高风险操作 | 必须满足可信时间与本地安全策略 |

不能简单地在每个中继节点重新启动原始 TTL，否则消息可能永远不会过期。

对于无法可靠确定全局年龄的消息，应显式记录时效不确定性。需要严格期限保证的操作在无法验证时必须拒绝。

## 51. Message API

```c
typedef struct uim_message uim_message_t;
typedef struct uim_message_filter uim_message_filter_t;

uim_status_t uim_message_send(
    uim_device_t *device,
    const uim_message_t *message,
    uim_handle_t *out_operation
);

uim_status_t uim_message_subscribe(
    uim_device_t *device,
    const uim_message_filter_t *filter,
    uim_handle_t *out_subscription
);

uim_status_t uim_message_unsubscribe(
    uim_device_t *device,
    uim_handle_t subscription
);
```

消息业务负载必须经过相应 Schema、语义和安全检查后才能进入领域处理器。

## 52. Network Packet

Network Packet 与逻辑 Message 是不同对象。

```yaml
network_packet:
  packet_id: "00000000000000000000000000000301"

  network_id: "00000000000000000000000000000302"

  source_node:
    device_id: "00000000000000000000000000000001"

  destination_node:
    device_id: "00000000000000000000000000000003"

  forwarding:
    hop_limit: 8
    traffic_class: normal

  payload:
    encoding: cbor
    data: "..."
```

这里的 `"..."` 是二进制负载占位符，并非有效的正式编码测试数据。

### 52.1 不可变字段与逐跳字段

| 字段 | 修改规则 |
|---|---|
| 原始 Message ID | 禁止中继修改 |
| 业务源及目标 | 受端到端完整性保护 |
| 业务 Payload | 不得未经授权修改 |
| Next Hop | 允许网络层更新 |
| Hop Limit | 允许按协议递减 |
| Link Header | 每一跳重新生成 |
| Link Security | 根据逐跳安全上下文处理 |

对网络包头的任何可变字段都必须有明确的安全保护规则。

## 53. 路由算法 Provider

路由算法只能访问本地邻居、已知路由信息和合法网络控制消息。

```c
typedef struct uim_route_request
    uim_route_request_t;

typedef struct uim_route_result
    uim_route_result_t;

typedef struct uim_neighbor_snapshot
    uim_neighbor_snapshot_t;

typedef struct uim_route_event
    uim_route_event_t;

typedef struct {
    uim_abi_header_t abi;

    uim_status_t (*resolve_route)(
        void *ctx,
        const uim_route_request_t *request,
        uim_route_result_t *out
    );

    uim_status_t (*on_neighbor_changed)(
        void *ctx,
        const uim_neighbor_snapshot_t *neighbor
    );

    uim_status_t (*on_route_event)(
        void *ctx,
        const uim_route_event_t *event
    );

    uim_status_t (*invalidate_route)(
        void *ctx,
        const uim_id128_t *destination
    );

} uim_routing_ops_t;
```

如果当前没有可用路径，需要发起异步路由发现，则 `resolve_route()` 可以返回 `UIM_PENDING`。

实际发现请求、完成记录、缓存期限及取消行为必须由 Routing Runtime 管理，不能阻塞等待远程路由响应。

## 54. 路由状态机

| 当前状态 | 事件 | 下一状态 |
|---|---|---|
| UNKNOWN | route_request | DISCOVERING |
| DISCOVERING | route_found | VALID |
| DISCOVERING | deadline | UNREACHABLE |
| VALID | link_failure | INVALID |
| VALID | route_expired | INVALID |
| INVALID | rediscovery | DISCOVERING |
| UNREACHABLE | retry_allowed | DISCOVERING |
| VALID | eviction | UNKNOWN |

路由表中的 UNREACHABLE 只表示当前无法提供满足要求的路径，不代表目标设备已经关闭或任务已经失败。

## 55. 网络职责不变量

| 编号 | 不变量 |
|---|---|
| NET-INV-001 | 转发不得绕过 Hop Limit |
| NET-INV-002 | 路由算法不得读取仿真全局拓扑 |
| NET-INV-003 | 网络确认不得替代业务确认 |
| NET-INV-004 | 转发及重传产生的能耗必须记账 |
| NET-INV-005 | 路由缓存及邻居表必须有界 |
| NET-INV-006 | 休眠不等同于设备故障 |
| NET-INV-007 | 网络分区不等同于远端任务失败 |
| NET-INV-008 | 原始消息身份在转发中保持稳定 |

---

# 第十五部分：任务与分布式协作契约

## 56. 任务实体关系

```mermaid
flowchart TD
    A[Goal] --> B[Task Definition]
    B --> C[Task Instance]
    C --> D[Task Plan Revision]
    D --> E1[Work Unit 1]
    D --> E2[Work Unit 2]
    D --> E3[Work Unit N]
    E1 --> F[Execution Grant]
    F --> G[Execution Attempt]
    G --> H[Task Result]
    H --> I[Verification Result]
```

任务目标、执行计划、工作单元、执行尝试和最终结果必须具有独立的身份及状态。

## 57. 工作单元数据契约

```yaml
work_unit:
  schema_version: 1.0.0

  work_unit_id: "00000000000000000000000000000401"
  task_id: "00000000000000000000000000000402"

  plan_revision: "1"

  requirements:
    - capability: sensor.temperature
      minimum_version: "1.0.0"
      action: sample

  resource_budget:
    maximum_energy_uj: "10000"

  dependencies: []

  execution:
    effect_class: read_only
    retry_policy: bounded
    maximum_attempts: 3

  acceptance:
    result_schema: uim.observation.v1
    requires_valid_observation: true
```

第一版建议仅启用可安全处理的采样、只读数据查询及结果融合工作单元。

## 58. Task API

```c
typedef struct uim_task_request uim_task_request_t;
typedef struct uim_task_status uim_task_status_t;

uim_status_t uim_task_submit(
    uim_device_t *device,
    const uim_task_request_t *request,
    uim_handle_t *out_task
);

uim_status_t uim_task_get_status(
    uim_device_t *device,
    uim_handle_t task,
    uim_task_status_t *out
);

uim_status_t uim_task_request_cancel(
    uim_device_t *device,
    uim_handle_t task
);
```

具体任务处理必须通过 Capability API 和 Resource API。

Task Runtime 不得直接访问传感器驱动、无线驱动或资源账本私有结构。

## 59. 工作单元状态转换

| 当前状态 | 事件 | 下一状态 | 必要条件 |
|---|---|---|---|
| CREATED | dependency_pending | BLOCKED | 存在未完成依赖 |
| CREATED | dependencies_satisfied | READY | 依赖有效 |
| BLOCKED | dependencies_satisfied | READY | 依赖有效 |
| READY | request_assignment | NEGOTIATING | 允许任务分配 |
| NEGOTIATING | grant_issued | ASSIGNED | 执行权及预留有效 |
| ASSIGNED | start | EXECUTING | 本地授权、资源准入 |
| EXECUTING | result_received | VERIFYING | 获得结果及证据 |
| VERIFYING | verified | SUCCEEDED | 满足验收条件 |
| VERIFYING | rejected | FAILED | 验收明确失败 |
| EXECUTING | confirmed_failure | FAILED | 明确失败 |
| EXECUTING | uncertain_outcome | OUTCOME_UNKNOWN | 无法确认执行结果 |
| OUTCOME_UNKNOWN | result_recovered | VERIFYING | 获得合法证据 |
| FAILED | retry_allowed | READY | 重试安全且额度充足 |
| OUTCOME_UNKNOWN | safe_reassignment | READY | 旧尝试不再造成冲突 |
| READY | cancel | CANCELLED | 未执行 |
| EXECUTING | cancel | CANCELLING | 已提交停止请求 |
| CANCELLING | confirmed_stopped | CANCELLED | 确认停止 |
| CANCELLING | uncertain | OUTCOME_UNKNOWN | 无法确认停止 |

需要重新执行时，必须生成新的 Attempt ID，但保留相同的 Work Unit ID 和适当的 Operation ID。

## 60. Task Budget 与 Resource Lease 关系

| 对象 | 权威模块 |
|---|---|
| Task Budget | Task Authority |
| Resource Lease | Resource Manager |
| Access Grant | Security Authority |
| Execution Grant | Execution Authority |
| Actual Energy Consumption | Energy Accounting |
| Result Verification | Task Verifier |

任务预算是业务额度，不是设备真实资源余额。

分布式任务不能让每个参与设备都独立使用全部任务预算。

对于严格的全局预算，必须先进行有限额度分配，或者由合法预算权威完成一致性控制。

MVP 不要求实现复杂的全局预算转移协议，但必须防止简单重复分配。

---

# 第十六部分：安全与信任接口契约

## 61. 安全主体和授权对象

```c
typedef struct {
    uim_id128_t principal_id;
    uim_id128_t trust_domain_id;

    uint32_t principal_type;
    uint32_t flags;

} uim_principal_t;
```

Principal 与 Device ID 必须通过经过验证的凭据建立绑定。

仅持有某个合法格式的 Device ID，并不能证明调用者具有对应设备身份。

## 62. 三类授权对象

<grid columns={3} gap={2}>
  <grid-item>
    <box border radius="lg" padding={3} align="center" gap={2}>
      <icon name="key-round" size="2xl"/>
      **Access Grant**
      <caption>允许访问的能力及操作</caption>
    </box>
  </grid-item>
  <grid-item>
    <box border radius="lg" padding={3} align="center" gap={2}>
      <icon name="battery" size="2xl"/>
      **Resource Lease**
      <caption>允许占用的本地资源</caption>
    </box>
  </grid-item>
  <grid-item>
    <box border radius="lg" padding={3} align="center" gap={2}>
      <icon name="workflow" size="2xl"/>
      **Execution Grant**
      <caption>允许执行的工作单元</caption>
    </box>
  </grid-item>
</grid>

这三个对象具有独立的签发者、生命周期和验证逻辑，不允许合并为一个简单的授权标志。

## 63. Execution Grant 数据契约

```yaml
execution_grant:
  schema_version: 1.0.0

  grant_id: "00000000000000000000000000000501"
  task_id: "00000000000000000000000000000502"
  work_unit_id: "00000000000000000000000000000503"
  attempt_id: "00000000000000000000000000000504"

  issuer:
    principal_id: "00000000000000000000000000000505"
    trust_domain_id: "00000000000000000000000000000506"

  executor:
    device_id: "00000000000000000000000000000001"

  authority:
    coordination_epoch: "3"
    fencing_token: null

  budget:
    maximum_energy_uj: "10000"

  validity:
    kind: trusted_utc
    not_before_utc: "2026-01-01T00:00:00Z"
    expires_at_utc: "2026-01-01T00:01:00Z"

  effect_class: read_only
  deployment_domain: simulation
```

上面的时间仅用于固定测试场景。

这是待签名的逻辑授权对象，不是已经生成的安全令牌。真实线上签名、密钥持有证明及消息保护由经过验证的安全协议配置负责。

## 64. Security Runtime API

```c
typedef uint32_t uim_auth_decision_code_t;

#define UIM_AUTH_ALLOW          1u
#define UIM_AUTH_DENY           2u
#define UIM_AUTH_INDETERMINATE  3u
#define UIM_AUTH_PENDING        4u

typedef struct {
    uim_auth_decision_code_t decision;
    uim_status_t reason;

    uint64_t policy_revision;

} uim_auth_decision_t;

typedef struct uim_auth_request uim_auth_request_t;
typedef struct uim_execution_grant uim_execution_grant_t;
typedef struct uim_execution_context uim_execution_context_t;

uim_status_t uim_security_authorize(
    uim_device_t *device,
    const uim_auth_request_t *request,
    uim_auth_decision_t *out
);

uim_status_t uim_security_verify_execution_grant(
    uim_device_t *device,
    const uim_execution_grant_t *grant,
    const uim_execution_context_t *context,
    uim_auth_decision_t *out
);
```

接口返回 `UIM_OK` 仅表示成功完成了授权判断，并不表示授权结果为 ALLOW。

业务调用者必须检查 `decision` 字段。

## 65. 安全判定矩阵

| 身份 | 权限 | 执行权 | 资源 | 本地保护 | 结果 |
|---|---|---|---|---|---|
| 有效 | 有效 | 有效 | 充足 | 正常 | ALLOW |
| 无效 | 有效 | 有效 | 充足 | 正常 | DENY |
| 有效 | 无效 | 有效 | 充足 | 正常 | DENY |
| 有效 | 有效 | 过期 | 充足 | 正常 | DENY |
| 有效 | 有效 | 有效 | 不足 | 正常 | DENY |
| 有效 | 有效 | 有效 | 充足 | 保护中 | DENY |
| 有效 | 无法确认 | 有效 | 充足 | 正常 | INDETERMINATE |
| 有效 | 有效 | 等待验证 | 充足 | 正常 | PENDING |

执行权和资源租约的必要性由具体操作策略确定。

以上矩阵针对需要完整授权链的资源消耗型任务。

## 66. 防重放契约

防重放状态必须与以下对象绑定：

| 对象 | 作用 |
|---|---|
| Security Context ID | 区分安全会话 |
| Peer Principal | 区分消息发送者 |
| Key Generation | 区分密钥代次 |
| Sequence | 判断重复及顺序 |
| Replay Window | 有界乱序接收 |
| Boot Epoch | 处理重启及恢复 |

### 66.1 安全不变量

| 编号 | 不变量 |
|---|---|
| SEC-INV-001 | 未通过认证的消息不得更新防重放窗口 |
| SEC-INV-002 | 生产环境不得加载测试随机数 Provider |
| SEC-INV-003 | 私钥不得进入普通业务 Schema |
| SEC-INV-004 | 委托权限不得超过父授权 |
| SEC-INV-005 | 已知撤销凭据不得继续授权新操作 |
| SEC-INV-006 | 无法验证有效期时不得自动放行 |
| SEC-INV-007 | 排他执行令牌必须由实际资源控制端验证 |
| SEC-INV-008 | 仿真凭据默认不得访问生产设备 |
| SEC-INV-009 | AI Planner 不得签发自身执行权限 |
| SEC-INV-010 | 重启后不得重复使用协议要求唯一的 nonce |

第一版应复用 SPEC-008 中定义的成熟安全标准及密码库。具体安全协议组合尚需专项冻结，不能将这里的逻辑授权接口直接视为完整的生产安全协议。

---

# 第十七部分：持久化与事务契约

## 67. 存储能力声明

```c
typedef struct {
    uim_abi_header_t abi;

    uint32_t durability_level;

    uim_bool_t atomic_record_write;
    uim_bool_t multi_record_transaction;
    uim_bool_t secure_storage;
    uim_bool_t power_loss_recovery;

    uint64_t maximum_record_bytes;
    uint64_t maximum_storage_bytes;

} uim_storage_features_t;
```

Provider 必须如实声明实际提供的存储保证。

不能因为某个平台具有 Flash 就自动认为它支持多记录原子事务。

## 68. 事务接口

```c
typedef struct uim_storage_txn uim_storage_txn_t;

uim_status_t uim_storage_txn_begin(
    uim_device_t *device,
    uim_storage_txn_t **out
);

uim_status_t uim_storage_txn_put(
    uim_storage_txn_t *txn,
    uim_string_view_t key,
    uim_bytes_view_t value
);

uim_status_t uim_storage_txn_delete(
    uim_storage_txn_t *txn,
    uim_string_view_t key
);

uim_status_t uim_storage_txn_commit(
    uim_storage_txn_t *txn,
    uim_handle_t *out_operation
);

uim_status_t uim_storage_txn_abort(
    uim_storage_txn_t *txn
);
```

事务提交可能涉及实际 Flash 写入，所以统一采用异步完成契约。

### 68.1 提交规则

- 提交前的状态不能作为已持久化结果对外发布。
- 提交成功后才能触发要求持久化保证的业务完成事件。
- 同一事务不能在提交过程中继续接受修改。
- 已提交事务不能通过普通 abort 撤销。
- 发生提交结果未知时，需要通过持久化事务记录进行恢复判断。
- 事务及其缓冲区必须具有容量上限。

## 69. 持久化记录头

```yaml
persistent_record:
  storage_version: 1

  record_type: task.instance
  record_id: "00000000000000000000000000000601"

  revision: "12"

  transaction_id: "00000000000000000000000000000602"

  payload_schema: uim.task.instance.v1

  integrity:
    type: crc32c
    value: "00000000"
```

示例中的校验值为占位数据。

CRC 可以用于检测意外数据损坏，但不能代替密码学完整性保护或防回滚机制。

安全敏感记录应使用相应的 Secure Store 契约。

## 70. Transactional Outbox

<box border radius="lg" padding={3} gap={2}>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **Local Transaction**
    <text size="xs">业务状态 + 资源承诺 + Outbox 记录</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box border radius="md" padding={3} align="center">
    **Durable Commit**
    <caption>本地持久化提交</caption>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **Message Runtime**
    <text size="xs">发送 · 等待确认 · 有界重试</text>
  </box>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box border radius="md" padding={3} align="center">
    **确认后清理或归档 Outbox**
  </box>
</box>

Transactional Outbox 保证的是本地业务状态与待发送记录的一致性，并不保证跨设备副作用只发生一次。

## 71. 重启恢复矩阵

| 故障发生位置 | 恢复规则 |
|---|---|
| 事务开始前 | 保持旧状态 |
| 事务写入中 | 恢复到最后合法提交 |
| 提交成功、尚未发消息 | 根据 Outbox 重新发送 |
| 发送成功、确认未持久化 | 幂等重发或状态查询 |
| 任务启动后突然断电 | 根据任务副作用语义恢复 |
| 物理操作已生效但未记录结果 | OUTCOME_UNKNOWN |
| 安全序列号丢失 | 安全恢复或重新建立上下文 |
| 存储格式不兼容 | 拒绝正常恢复或执行受控迁移 |
| 敏感状态完整性验证失败 | 进入安全恢复状态 |

---

# 第十八部分：仿真统一接口契约

## 72. Simulation Kernel API

```c
typedef struct uim_simulation uim_simulation_t;
typedef struct uim_sim_config uim_sim_config_t;
typedef struct uim_sim_event uim_sim_event_t;

typedef uint64_t uim_sim_event_handle_t;

uim_status_t uim_sim_create(
    const uim_sim_config_t *config,
    uim_simulation_t **out
);

uim_status_t uim_sim_schedule(
    uim_simulation_t *sim,
    const uim_sim_event_t *event,
    uim_sim_event_handle_t *out
);

uim_status_t uim_sim_cancel(
    uim_simulation_t *sim,
    uim_sim_event_handle_t event
);

uim_status_t uim_sim_step(
    uim_simulation_t *sim
);

uim_status_t uim_sim_run_until(
    uim_simulation_t *sim,
    uint64_t target_time_ns
);

uim_status_t uim_sim_destroy(
    uim_simulation_t *sim
);
```

这些接口属于独立的 Simulator SDK，不进入 MCU 的基础 Device Core 接口集合。

## 73. Simulation Event 数据类型

```c
typedef struct {
    uint64_t timestamp_ns;
    uint32_t delta_cycle;
    uint32_t priority;

    uim_id128_t source_id;
    uint64_t source_sequence;

    uim_id128_t target_id;
    uint64_t target_generation;

    uint32_t event_type;
    uint32_t flags;

} uim_sim_event_header_t;
```

## 74. 确定性事件排序

统一排序键：

```text
(
    timestamp_ns,
    delta_cycle,
    priority,
    source_id,
    source_sequence
)
```

排序要求：

| 字段 | 规则 |
|---|---|
| timestamp_ns | 升序 |
| delta_cycle | 升序 |
| priority | 数值较小者优先 |
| source_id | 按16字节无符号字典序 |
| source_sequence | 升序 |

同一个稳定 Source ID 的 Source Sequence 必须唯一且单调递增。

完全重复的排序键应当作为调度契约错误处理，不能依赖内存地址进行最终排序。

## 75. 同一时间事件生成规则

这是对 SPEC-009 中 Delta Cycle 定义的进一步收敛。

为了避免同一时间点产生的新事件插入已经处理完毕的顺序，第一版建议：

- 如果新事件时间大于当前时间，则 `delta_cycle=0`。
- 如果新事件时间等于当前时间，则进入当前 `delta_cycle+1`。
- 如果新事件时间早于当前时间，则拒绝调度。
- 同一时间点的 Delta Cycle 必须具有最大上限。
- 超过上限时终止当前仿真运行并报告零时间循环。

该方案比允许同一 Delta Cycle 内动态插入任意阶段事件更容易验证和保持确定性。

### 75.1 调度测试向量

| 事件 | 时间(ns) | Delta | Priority | Source | Sequence |
|---|---:|---:|---:|---:|---|---:|
| E1 | 100 | 0 | 30 | A | 1 |
| E2 | 100 | 0 | 20 | B | 1 |
| E3 | 90 | 0 | 40 | C | 1 |
| E4 | 100 | 1 | 10 | A | 2 |
| E5 | 100 | 0 | 30 | A | 3 |

预期执行顺序：

<box border radius="lg" padding={3} gap={2}>
  <row align="center" gap={1}>
    {#each ["E3","E2","E1","E5","E4"] as e,i}
      {#if i>0}<icon name="arrow-right" color="secondary" size="sm"/>{/if}
      <box flex="1" background={i===0?"#244a73":"surface-secondary"} theme={i===0?"dark":undefined} radius="sm" padding={2} align="center">**{e}**</box>
    {/each}
  </row>
  <caption>先比较时间，再比较 Delta Cycle、优先级及稳定来源顺序。</caption>
</box>

## 76. 仿真随机数契约

仿真随机数必须与密码学随机数完全分离。

| 类型 | 用途 |
|---|---|
| Simulation Random | 传感器噪声、丢包、移动及故障 |
| Deterministic Test Entropy | 隔离密码测试向量 |
| Secure Entropy | 生产密钥及认证随机数 |

第一版建议使用明确版本的 PCG32 作为普通仿真随机算法候选。

正式冻结时必须提供：

- 算法版本及参数。
- 种子派生的字节布局。
- 独立随机数流定义。
- 整数到浮点数的转换方式。
- 有界随机整数的采样规则。
- 随机状态序列化格式。
- 标准黄金序列测试向量。

当前尚未冻结具体 PCG32 变体及流派生算法，因此不能声称不同语言实现已经具有确定性兼容性。

## 77. Snapshot Manifest

```yaml
snapshot_manifest:
  schema_version: 1.0.0

  snapshot_id: "00000000000000000000000000000701"
  run_id: "00000000000000000000000000000702"

  simulation_time_ns: "300000000000"

  compatibility:
    core_build_id: build-reference
    contract_version: "1.0.0"
    snapshot_format: "1.0"
    event_ordering_version: "1.0"
    rng_algorithm_version: pending_freeze

  components:
    - simulation_kernel
    - world
    - device_instances
    - event_queue
    - random_streams
    - energy_model
    - virtual_storage

  state_hash:
    algorithm: sha256
    digest: pending_generation
```

快照只能在仿真系统的一致性边界创建。

禁止将正在运行的宿主线程、文件描述符、原始指针或者生产密钥直接视为可移植快照状态。

### 77.1 快照恢复要求

| 对象 | 恢复要求 |
|---|---|
| 仿真时间 | 精确恢复 |
| 事件队列 | 完整恢复顺序和内容 |
| Device Core | 恢复业务状态 |
| Provider | 恢复各实例私有状态 |
| Random Stream | 恢复随机数内部状态 |
| Energy Ledger | 恢复余额及积分余量 |
| Virtual Storage | 恢复对应持久化内容 |
| Security | 仅恢复允许保存的隔离测试状态 |

不支持完整状态保存的外部模型必须声明快照能力缺失。

---

# 第十九部分：全领域数据不变量

## 78. 统一 Invariant Registry

不变量应成为 UIM 自动化验收体系最重要的组成部分。

不同于普通功能测试，不变量描述的是系统在任意合法执行路径中都不应该违反的约束。

| 编号 | 不变量 | 权威模块 |
|---|---|---|
| INV-001 | 不同设备可变状态不得相互污染 | Runtime |
| INV-002 | 对象释放后旧句柄不得重新生效 | Memory |
| INV-003 | 每个设备内部状态串行提交 | Runtime |
| INV-004 | 单调时间不得倒退 | Clock |
| INV-005 | 不同时间域不得非法比较 | Common |
| INV-006 | 正常资源准入不得超额 | Resource |
| INV-007 | 排他资源不得存在冲突占用 | Resource |
| INV-008 | 同一能源事务不得重复扣账 | Energy |
| INV-009 | 已发生的能源消耗不得被静默删除 | Energy |
| INV-010 | 任务预算不得重复授权 | Task |
| INV-011 | 网络不可达不得直接视为执行失败 | Task |
| INV-012 | 任务成功必须具有有效验证结果 | Task |
| INV-013 | 消息转发不得修改原始业务身份 | Messaging |
| INV-014 | 重复业务操作不得产生非预期副作用 | Messaging / Capability |
| INV-015 | 数据接收确认不得替代执行结果 | Messaging |
| INV-016 | 未授权调用不得进入受保护执行器 | Security |
| INV-017 | 委托权限不得扩大 | Security |
| INV-018 | 未认证消息不得改变防重放状态 | Security |
| INV-019 | 测试密钥不得进入生产构建 | Security |
| INV-020 | 普通设备不得读取仿真真实值 | Simulation |
| INV-021 | 仿真器不得直接完成业务任务 | Simulation |
| INV-022 | 路由算法不得读取全局真实拓扑 | Network |
| INV-023 | 所有运行时集合必须有界 | Runtime |
| INV-024 | 持久化恢复不得产生半提交状态 | Storage |
| INV-025 | Profile 不得伪造实际存在的能力 | Capability |
| INV-026 | Desired 与 Reported State 不得混用 | Device |
| INV-027 | 公共接口不存在未批准的重复定义 | Engineering |
| INV-028 | 核心模块不得依赖 Simulator 实现 | Architecture |
| INV-029 | 物理状态只由指定权威模型修改 | Simulation |
| INV-030 | AI 规划不得绕过确定性安全验证 | Task / Security |

### 78.1 不变量检查等级

| 等级 | 检查时机 |
|---|---|
| Compile-time | 编译、类型及依赖检查 |
| Contract-time | Schema、接口及数据校验 |
| Runtime | 业务状态提交前后 |
| Simulation-time | 每个事件或指定检查点 |
| CI-time | 单元、集成及故障测试 |

真实 MCU 不一定需要保留所有调试断言，但必须保留必要的生产安全检查。

不能为了减少 RAM 或 CPU 开销而删除安全、资源和内存边界验证。

---

# 第二十部分：标准测试向量体系

## 79. Test Vector 目录

```text
test_vectors/
├── common/
│   ├── integer_range.json
│   ├── identity.json
│   ├── time.json
│   ├── units.json
│   └── cbor_encoding.json
├── runtime/
│   ├── handles.json
│   ├── event_order.json
│   └── operation_transitions.json
├── capability/
│   ├── manifest_valid.json
│   ├── manifest_duplicate.json
│   └── discovery_lifecycle.json
├── resource/
│   ├── admission.json
│   ├── atomic_reservation.json
│   └── energy_ledger.json
├── messaging/
│   ├── deduplication.json
│   └── operation_retry.json
├── security/
│   ├── authorization.json
│   ├── delegation.json
│   └── replay_window.json
├── storage/
│   └── power_loss_recovery.json
└── simulation/
    ├── event_order.json
    ├── rng_golden.json
    └── snapshot_recovery.json
```

## 80. 基础类型测试

| 测试编号 | 输入 | 预期结果 |
|---|---|---|
| TV-TYPE-001 | UInt64 `"0"` | 合法 |
| TV-TYPE-002 | `"18446744073709551615"` | 合法 |
| TV-TYPE-003 | `"18446744073709551616"` | OVERFLOW |
| TV-TYPE-004 | `"01"` | 拒绝 |
| TV-TYPE-005 | `"-1"` 作为 UInt64 | 拒绝 |
| TV-TYPE-006 | 31字符 ID128 | 拒绝 |
| TV-TYPE-007 | 32字符小写十六进制 ID | 合法 |
| TV-TYPE-008 | 非法 UTF-8 | 拒绝 |
| TV-TYPE-009 | NaN 业务观测 | 拒绝 |
| TV-TYPE-010 | 超长消息集合 | RESOURCE_LIMIT |

## 81. 资源准入测试向量

```json
{
  "suite_id": "resource.admission.v1",
  "cases": [
    {
      "id": "TV-RES-001",
      "input": {
        "capacity": "100",
        "used": "30",
        "reserved": "20",
        "request": "50"
      },
      "expected": {
        "status": 0,
        "reserved_after": "70",
        "available_after": "0"
      }
    },
    {
      "id": "TV-RES-002",
      "input": {
        "capacity": "100",
        "used": "30",
        "reserved": "20",
        "request": "51"
      },
      "expected": {
        "status": -7,
        "reserved_after": "20",
        "available_after": "50"
      }
    }
  ]
}
```

## 82. 能源记账测试向量

初始能源1000µJ。

| 操作 | Transaction ID | 消耗 | 预期余额 |
|---|---|---:|---:|
| 初始 | — | — | 1000µJ |
| 首次记账 | TX-1 | 100µJ | 900µJ |
| 重复提交 | TX-1 | 100µJ | 900µJ |
| 冲突提交 | TX-1 | 200µJ | 900µJ |
| 新事务 | TX-2 | 250µJ | 650µJ |

冲突提交必须返回 `UIM_ERR_CONFLICT`。

## 83. 时间测试向量

| 编号 | 输入 | 预期结果 |
|---|---|---|
| TV-TIME-001 | 同域100ns与200ns | BEFORE |
| TV-TIME-002 | 同域200ns与200ns | EQUAL |
| TV-TIME-003 | 同域300ns与200ns | AFTER |
| TV-TIME-004 | 不同Clock Domain | CLOCK_DOMAIN错误 |
| TV-TIME-005 | UInt64最大值加1ns | OVERFLOW |
| TV-TIME-006 | 结束时间早于开始时间 | INVALID_ARG |
| TV-TIME-007 | 重启后使用旧租约期限 | 不得直接接受 |

## 84. 异步操作测试向量

| 编号 | 输入事件序列 | 预期最终状态 |
|---|---|---|
| TV-OP-001 | accept → start → success | COMPLETED |
| TV-OP-002 | accept → cancel | CANCELLED |
| TV-OP-003 | start → cancel → success | COMPLETED |
| TV-OP-004 | start → timeout | OUTCOME_UNKNOWN |
| TV-OP-005 | timeout → verified_success | COMPLETED |
| TV-OP-006 | start → cancel → confirmed_stop | CANCELLED |
| TV-OP-007 | completed → duplicate_completion | COMPLETED且无重复副作用 |
| TV-OP-008 | destroyed → stale_callback | 安全拒绝或丢弃 |

## 85. 防重放测试向量

假设安全消息已通过认证，接收端使用大小为8的滑动窗口。

初始最高序列号为20，已接收序列号为14、16、18、20。

| 输入序列号 | 预期结果 |
|---:|---|
| 19 | ACCEPT |
| 19再次到达 | REPLAY |
| 12 | TOO_OLD |
| 21 | ACCEPT |
| 13 | TOO_OLD |
| 16 | REPLAY |

必须补充认证失败测试：即使未认证消息具有极大的序列号，也不能改变当前防重放窗口。

## 86. 持久化测试向量

| 编号 | 故障注入点 | 验收要求 |
|---|---|---|
| TV-STO-001 | 事务开始前断电 | 保留原状态 |
| TV-STO-002 | 写入过程中断电 | 无半提交状态 |
| TV-STO-003 | 提交后断电 | 恢复已提交状态 |
| TV-STO-004 | Outbox发送前断电 | 重新发送 |
| TV-STO-005 | 发送后、确认前断电 | 幂等恢复 |
| TV-STO-006 | 校验错误 | 拒绝损坏记录 |
| TV-STO-007 | 版本不兼容 | 明确报告兼容性错误 |

---

# 第二十一部分：跨规范冲突关闭矩阵

## 87. ARCH-001 冲突追踪

本规范必须覆盖 ARCH-001 V0.2.0 中记录的28项一致性问题。

| 架构冲突 | 对应契约 | 关闭证据 |
|---|---|---|
| ARC-C001 身份重复 | Identity Contract | ID及主体绑定测试 |
| ARC-C002 真实值混用 | Observation Contract | 隔离测试 |
| ARC-C003 时间重复 | Time Contract | 时间域测试 |
| ARC-C004 能源重复扣减 | Energy Contract | 幂等账本测试 |
| ARC-C005 确认语义混用 | Message Contract | 多层确认测试 |
| ARC-C006 通信接口重叠 | Network / HAL | Provider合约测试 |
| ARC-C007 执行权混用 | Security / Task | 授权链测试 |
| ARC-C008 预算重复分配 | Resource / Task | 预算不变量测试 |
| ARC-C009 Profile与事实冲突 | Manifest Contract | 自动发现测试 |
| ARC-C010 仿真直接操纵Core | Platform Contract | 架构及负面测试 |
| ARC-C011 生命周期重复 | State Registry | 状态转换测试 |
| ARC-C012 内存所有权 | Memory Contract | 内存及句柄测试 |
| ARC-C013 异步语义 | Operation Contract | 异步状态测试 |
| ARC-C014 随机数混用 | Entropy Contract | 构建隔离测试 |
| ARC-C015 失联即失败 | Task Contract | 结果未知测试 |
| ARC-C016 编号重复 | Registry | 唯一性检查 |
| ARC-C017 持久化不一致 | Storage Contract | 断电恢复测试 |
| ARC-C018 能力与任务边界 | Capability / Task | API依赖检查 |
| ARC-C019 期望与事实混用 | Configuration Contract | 协调测试 |
| ARC-C020 安全能耗遗漏 | Energy / Security | 计量测试 |
| ARC-C021 全局拓扑泄漏 | Routing Contract | 局部知识测试 |
| ARC-C022 版本混用 | Version Contract | 兼容性矩阵 |
| ARC-C023 快照与存储混用 | Snapshot Contract | 独立恢复测试 |
| ARC-C024 无限缓存 | Memory / Runtime | 压力测试 |
| ARC-C025 多状态权威 | State Ownership | 权威模型检查 |
| ARC-C026 双重授权 | Execution Contract | 分区及防护测试 |
| ARC-C027 循环依赖 | Architecture Contract | 编译依赖检查 |
| ARC-C028 仿真与实测混用 | Provenance Contract | 来源标记检查 |

目前这些冲突已在设计层建立对应契约和关闭证据要求，但尚未经过实际契约文件校验及实现测试，因此不能正式关闭。

---

# 第二十二部分：自动化契约验收体系

## 88. Contract Test Runner

建议建立独立于完整 UIM Simulator 的契约测试执行器。

这样在领域模块尚未全部完成前，就可以验证基础类型、编码、ABI、Schema、状态机和 Provider。

<box border radius="xl" padding={3} gap={2}>
  <grid columns={3} gap={2}>
    {#each ["Contract Files","Registry","Test Vectors"] as s}
      <grid-item><box border radius="md" padding={3} align="center"><icon name="file-code" size="lg"/><text size="sm">{s}</text></box></grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#244a73" theme="dark" radius="md" padding={3} align="center">
    **UIM Contract Test Runner**
  </box>
  <grid columns={2} gap={2}>
    {#each [["Schema Validation","结构及类型"],["ABI Validation","布局及版本"],["Codec Validation","编码及解码"],["State Validation","状态机"],["Invariant Validation","不变量"],["Provider Validation","平台适配"]] as s}
      <grid-item><box background="surface-secondary" radius="md" padding={2}>**{s[0]}**<caption>{s[1]}</caption></box></grid-item>
    {/each}
  </grid>
  <box align="center"><icon name="arrow-down" color="secondary"/></box>
  <box background="#167c80" theme="dark" radius="md" padding={3} align="center">
    **Machine-readable Contract Report**
    <text size="xs">失败编号 · 输入数据 · 实际输出 · 预期输出 · 复现方式</text>
  </box>
</box>

## 89. CLI 契约

未来需要实现以下命令。

```bash
# 校验公共契约
uim contract validate

# 校验注册表
uim contract check-registry

# 生成公共数据类型及映射
uim contract generate

# 检查生成文件是否与源契约一致
uim contract check-generated

# 执行公共类型测试
uim contract test --suite common

# 执行状态机测试
uim contract test --suite state

# 执行 HAL 和 Provider 合约测试
uim contract test --suite provider

# 执行所有契约测试
uim contract test --suite all

# 检查架构依赖
uim check architecture
```

这些是未来工程应支持的命令接口，并非目前已经存在的程序。

## 90. 测试结果数据结构

```json
{
  "contract_version": "1.0.0",
  "suite": "resource.admission.v1",
  "build_id": "test-build-001",
  "status": "failed",
  "summary": {
    "total": 2,
    "passed": 1,
    "failed": 1
  },
  "failures": [
    {
      "test_id": "TV-RES-002",
      "invariant_id": "INV-006",
      "expected_status": -7,
      "actual_status": 0,
      "reason": "resource_overcommit"
    }
  ]
}
```

该 JSON 为失败报告格式示例，不是实际测试结果。

## 91. 正式契约验收标准

| 验收编号 | 验收要求 |
|---|---|
| CONTRACT-AC-001 | 公共 C 类型能够独立编译 |
| CONTRACT-AC-002 | 所有公开头文件支持 C11 |
| CONTRACT-AC-003 | 公开 C ABI 可以被 C++17 调用 |
| CONTRACT-AC-004 | 公共类型不重复定义 |
| CONTRACT-AC-005 | 64位整数编码无精度丢失 |
| CONTRACT-AC-006 | JSON Schema 通过结构校验 |
| CONTRACT-AC-007 | 语义验证覆盖数值及引用约束 |
| CONTRACT-AC-008 | CBOR 标准向量全部通过 |
| CONTRACT-AC-009 | 非法编码能够安全拒绝 |
| CONTRACT-AC-010 | 注册表不存在重复编号 |
| CONTRACT-AC-011 | 版本不兼容时明确拒绝 |
| CONTRACT-AC-012 | 时间域及时间溢出测试通过 |
| CONTRACT-AC-013 | 内存所有权测试通过 |
| CONTRACT-AC-014 | 旧句柄及旧回调安全失效 |
| CONTRACT-AC-015 | 异步操作状态转换完整 |
| CONTRACT-AC-016 | 不允许非法状态转换 |
| CONTRACT-AC-017 | 所有必选 HAL 通过合约测试 |
| CONTRACT-AC-018 | Provider 生命周期符合契约 |
| CONTRACT-AC-019 | 能力清单支持完整及增量更新 |
| CONTRACT-AC-020 | 多资源本地原子预留 |
| CONTRACT-AC-021 | 能源账本支持事务幂等 |
| CONTRACT-AC-022 | 消息及业务操作身份分离 |
| CONTRACT-AC-023 | 路由接口不依赖具体无线硬件 |
| CONTRACT-AC-024 | 任务预算及资源租约分离 |
| CONTRACT-AC-025 | 安全授权默认拒绝 |
| CONTRACT-AC-026 | 存储断电恢复满足声明等级 |
| CONTRACT-AC-027 | 仿真事件确定性排序 |
| CONTRACT-AC-028 | 随机数流可复现 |
| CONTRACT-AC-029 | 快照恢复符合兼容性声明 |
| CONTRACT-AC-030 | 生产构建排除测试安全实现 |
| CONTRACT-AC-031 | 不变量具有自动测试覆盖 |
| CONTRACT-AC-032 | ARCH-001 冲突具有完整追踪关系 |

## 92. 量化质量门禁

| 指标 | 冻结验收目标 |
|---|---:|
| 强制公共类型测试通过率 | 100% |
| 已发布 Schema 校验通过率 | 100% |
| 标准编码测试向量通过率 | 100% |
| Registry 重复编号 | 0 |
| 非法状态转换被错误接受 | 0 |
| 指定测试中的内存安全违规 | 0 |
| 指定测试中的资源超额承诺 | 0 |
| 指定测试中的未授权执行 | 0 |
| 指定测试中的重复能源扣账 | 0 |
| 公共接口测试追踪覆盖率 | 100% |
| P0 架构契约冲突关闭率 | 100% |

上述目标针对定义好的测试集合，不等于证明系统不存在任何未知缺陷。

---

# 第二十三部分：Codex 契约工程研发计划

## 93. 契约工程实施顺序

不建议所有 Agent 同时开始实现各自领域接口。

应该先完成公共类型及基础运行时契约，再逐步开放领域实现。

<box border radius="xl" padding={3} gap={2}>
  {#each [
    ["C0","Contract Bootstrap","目录、Registry、规范版本及生成工具"],
    ["C1","Common Foundation","公共类型、ID、时间、单位、错误码"],
    ["C2","Runtime Contract","Device实例、内存、事件、异步操作"],
    ["C3","Platform Contract","Clock、Timer、Sensor、Radio、Storage等HAL"],
    ["C4","Device Domains","设备、能力、观测、资源及能源"],
    ["C5","Communication Contract","消息、网络、路由及协议编号"],
    ["C6","Task & Security","执行权、授权、预算及协作"],
    ["C7","Simulation Contract","事件、场景、随机数、快照及回放"],
    ["C8","Contract Freeze","完整测试向量、独立评审、兼容性及版本冻结"]
  ] as c,i}
    <row align="start" gap={3}>
      <box width="42px" align="center" gap={1}>
        <box background={i===0?"#244a73":"surface-secondary"} theme={i===0?"dark":undefined} radius="md" size="38px" align="center" justify="center">**{c[0]}**</box>
        {#if i<8}<box background="border" width="2px" height="43px"/>{/if}
      </box>
      <box flex="1" gap={1}>
        **{c[1]}**
        <caption>{c[2]}</caption>
      </box>
    </row>
  {/each}
</box>

## 94. Codex Agent 任务依赖

| Agent | 工作范围 | 启动条件 |
|---|---|---|
| Contract Agent | 公共类型、Registry、ABI | 架构候选基线确认 |
| Codegen Agent | 类型、Schema及映射生成 | 公共类型契约确认 |
| Runtime Agent | 事件、内存、操作及设备接口 | C1完成 |
| Platform Agent | HAL及Provider接口 | Runtime基础契约确认 |
| Device Agent | 能力、资源及观测接口 | C1～C3相关契约确认 |
| Network Agent | Message、Network及Routing | 公共时间及消息基础确认 |
| Task Agent | 工作单元、任务状态及预算 | 能力、资源、通信契约确认 |
| Security Agent | 主体、权限及执行权验证 | 公共身份及协议边界确认 |
| Simulation Agent | 仿真事件及模型接口 | Runtime及HAL契约确认 |
| Test Agent | 标准向量及独立验收 | 与各契约任务同步进行 |

公共契约未冻结时，可以通过独立 Worktree 开展技术验证，但不能将临时接口直接合并为正式公共 ABI。

## 95. 公共契约变更流程

```mermaid
flowchart TD
    A[发现契约问题] --> B[提交Contract Change Request]
    B --> C[分析受影响模块]
    C --> D[检查兼容性]
    D --> E[更新契约及ADR]
    E --> F[生成或更新接口和Schema]
    F --> G[更新测试向量]
    G --> H[CI及独立评审]
    H --> I{是否通过}
    I -->|否| E
    I -->|是| J[发布新契约版本]
```

一个 Agent 如果发现 `uim_timepoint_t` 无法满足某个领域需求，不允许在该模块中另外定义一个含义相同但不兼容的时间类型。

必须通过统一变更流程解决。

## 96. 工程任务示例

```yaml
engineering_task:
  id: UIM-CT-COMMON-001
  title: 实现公共基础类型及范围验证

  baseline:
    architecture: UIM-ARCH-001@0.2.0
    contract: UIM-CONTRACT-001@0.1.0

  owner: contract-agent

  allowed_paths:
    - contracts/common/
    - include/uim/common/
    - schemas/common.schema.json
    - test_vectors/common/
    - tests/contract/common/

  requirements:
    - CT-TYPE-001
    - CT-TYPE-002
    - CT-TYPE-006
    - CONTRACT-AC-001
    - CONTRACT-AC-005

  acceptance:
    - c11_header_compile
    - cpp17_header_compile
    - uint64_range_validation
    - id128_validation
    - integer_overflow_detection

  forbidden:
    - modify_domain_requirements
    - introduce_duplicate_types
    - bypass_contract_validation

  evidence:
    - build_log
    - test_report
    - review_report

  state: blocked
```

当前状态为 BLOCKED，等待正式确认公共契约基线。

---

# 第二十四部分：契约冻结检查清单

以下清单可以直接作为后续 Codex 工程任务拆分的基础。

{@body const contractItems=[["基础标量及公共结构体","P0","Common"],["ID及对象引用","P0","Common"],["Clock Domain及时间运算","P0","Common"],["物理单位及数值范围","P0","Common"],["错误码及编号注册表","P0","Registry"],["ABI及版本兼容","P0","ABI"],["JSON Schema公共定义","P0","Schema"],["CBOR编码配置","P0","Codec"],["Device实例及生命周期","P0","Runtime"],["Allocator及内存所有权","P0","Runtime"],["Handle代次及安全失效","P0","Runtime"],["统一事件及调度语义","P0","Runtime"],["异步操作及取消","P0","Runtime"],["Clock与Timer HAL","P0","HAL"],["Sensor及Radio HAL","P0","HAL"],["Storage及Power HAL","P0","HAL"],["Crypto及Entropy HAL","P0","HAL"],["Provider注册及实例","P0","Provider"],["Capability Manifest","P0","Device"],["资源租约及原子预留","P0","Resource"],["能源事务及统一账本","P0","Resource"],["Observation及空间类型","P0","Environment"],["Message及业务幂等","P0","Messaging"],["Network及Routing接口","P0","Network"],["Task及执行权契约","P0","Task"],["安全授权及防重放","P0","Security"],["持久化及Outbox","P0","Storage"],["仿真事件排序","P0","Simulation"],["确定性随机数算法","P0","Simulation"],["基础测试向量及不变量","P0","Test"],["Manifest增量同步","P1","Device"],["高级协作及分区协调","P1","Task"],["快照完整状态契约","P1","Simulation"],["实验及结果Schema","P1","Simulation"],["完整代码生成工具","P1","Engineering"],["跨规范追踪矩阵","P1","Engineering"],["外部仿真器详细适配","P2","Integration"],["HIL详细数据接口","P2","Integration"],["高级紧凑协议编码","P2","Codec"]]}
{@body const [contractDone,setContractDone]=DIL.useState([])}
{@body const [contractFilter,setContractFilter]=DIL.useState("all")}
<card gap={3}>
  <row align="center">
    **UIM Contract Freeze Tracker**
    <spacer/>
    <caption>{contractDone.length} / {contractItems.length}</caption>
  </row>
  <grid columns={3} gap={2}>
    {#each ["P0","P1","P2"] as p}
      <grid-item>
        <box background="surface-secondary" radius="md" padding={2}>
          <caption>{p} {p==="P0"?"核心":p==="P1"?"集成":"扩展"}</caption>
          <title size="2xl">{contractItems.filter(x=>x[1]===p&&contractDone.includes(x[0])).length}/{contractItems.filter(x=>x[1]===p).length}</title>
        </box>
      </grid-item>
    {/each}
  </grid>
  <box background="surface-tertiary" height="8px" radius="full" clip={true}><box background="#329b81" width={`${contractDone.length/contractItems.length*100}%`} height="8px"/></box>
  <segmented-control value={contractFilter} onChange={setContractFilter} options={[{"label":"全部","value":"all"},{"label":"P0","value":"P0"},{"label":"P1","value":"P1"},{"label":"P2","value":"P2"}]}/>
  {#each contractItems.filter(x=>contractFilter==="all"||x[1]===contractFilter) as x}
    <row align="center">
      <checkbox checked={contractDone.includes(x[0])} onChange={v=>setContractDone(old=>v?[...old,x[0]]:old.filter(t=>t!==x[0]))}>{x[0]}</checkbox>
      <spacer/>
      <caption>{x[2]}</caption>
    </row>
    <divider color="subtle"/>
  {/each}
  <text weight="medium" color={contractItems.filter(x=>x[1]==="P0").every(x=>contractDone.includes(x[0]))?"success":"secondary"}>{contractItems.filter(x=>x[1]==="P0").every(x=>contractDone.includes(x[0]))?"P0事项已勾选，仍需验证正式冻结证据。":"P0核心契约尚未全部冻结。"}</text>
  <button block variant="outline" color="secondary" onClick={()=>GenUI.copy(contractItems.map(x=>`- [${contractDone.includes(x[0])?"x":" "}] ${x[1]} [${x[2]}] ${x[0]}`).join("\n"))}><icon name="copy" size="sm"/> 复制完整契约任务清单</button>
  <caption>清单勾选用于辅助评审，不会修改实际 Git 仓库或自动冻结接口。</caption>
</card>

这里的 P0、P1、P2 表示工程契约交付顺序。已经纳入 MVP 强制验收的 P1 功能，仍必须在 MVP 正式发布前完成。

---

# 第二十五部分：核心架构决策 ADR

## 97. 本轮新增和收敛的技术决策

| ADR 编号 | 候选决策 |
|---|---|
| ADR-CT-001 | 语义、内存、文档及线上表示分离 |
| ADR-CT-002 | 公共64位整数采用十进制字符串进行JSON交换 |
| ADR-CT-003 | ID128采用16字节及小写十六进制文档表示 |
| ADR-CT-004 | 运行时Handle使用Slot与Generation |
| ADR-CT-005 | 所有时间点绑定具体Clock Domain |
| ADR-CT-006 | 能源账本采用整数微焦 |
| ADR-CT-007 | 公共错误码分领域注册 |
| ADR-CT-008 | 第一版CBOR采用文本字段键 |
| ADR-CT-009 | Schema校验与语义验证分离 |
| ADR-CT-010 | 公开ABI采用固定宽度标量 |
| ADR-CT-011 | 显式声明内存所有权 |
| ADR-CT-012 | poll返回剩余工作及下一执行期限 |
| ADR-CT-013 | Core管理逻辑定时器，HAL管理唤醒 |
| ADR-CT-014 | HAL异步完成采用统一记录 |
| ADR-CT-015 | Provider定义与实例分离 |
| ADR-CT-016 | 超时不直接表示实际操作失败 |
| ADR-CT-017 | 同设备多资源申请支持原子预留 |
| ADR-CT-018 | 能源账本采用唯一事务ID实现幂等 |
| ADR-CT-019 | 消息、请求及业务操作身份独立 |
| ADR-CT-020 | 任务状态与实际执行尝试分离 |
| ADR-CT-021 | 安全授权结果与API返回值分离 |
| ADR-CT-022 | 持久化事务完成采用异步语义 |
| ADR-CT-023 | 同一虚拟时间新增事件进入下一Delta Cycle |
| ADR-CT-024 | 仿真随机数与密码熵源分离 |
| ADR-CT-025 | 不变量及标准测试向量纳入公共契约 |
| ADR-CT-026 | 契约变更必须同步更新测试及生成文件 |

## 98. 尚未解决的契约问题

| 编号 | 待决事项 | 处理阶段 |
|---|---|---|
| CT-OPEN-001 | 全部公开C结构体的完整字段定义 | Contract实现 |
| CT-OPEN-002 | ABI目标平台布局及对齐测试 | Contract实现 |
| CT-OPEN-003 | 完整线上消息及分片协议 | Network详细设计 |
| CT-OPEN-004 | 资源受限设备安全协议组合 | Security详细设计 |
| CT-OPEN-005 | 分布式排他执行权一致性协议 | Task详细设计 |
| CT-OPEN-006 | 随机数算法具体变体及黄金序列 | ARCH-002 |
| CT-OPEN-007 | 快照序列化及状态哈希格式 | ARCH-002 |
| CT-OPEN-008 | Provider全部操作表及错误语义 | Contract实现 |
| CT-OPEN-009 | JSON、CBOR及C类型生成机制 | Engineering Bootstrap |
| CT-OPEN-010 | 存储介质事务日志及防回滚 | 平台详细设计 |
| CT-OPEN-011 | 实际设备RAM及Flash预算 | 工程基准测试 |
| CT-OPEN-012 | 完整规范需求与测试双向追踪 | TEST-001 |

本轮自主选择了整数微焦账本、JSON 64位整数使用字符串、第一版 CBOR 文本键、HAL 统一完成入口、逻辑定时器集中管理，以及同一时间新增事件进入下一 Delta Cycle 等技术方案。这些都是候选决策，需要正式确认。

**本规范已经建立了完整的契约体系框架，但尚未形成全部可编译的 C 头文件、完整领域 JSON Schema、可执行契约测试器和实际 Git 工程。**

文中的部分结构体仍然使用前置声明，部分领域 Schema 只定义了字段范围，尚不具备完整的独立编译及校验条件。因此当前版本不能直接声明为已通过验收的 CONTRACT-001 V1.0.0。

---

# 第二十六部分：工程总体进度

<card gap={3}>
  <title size="lg">UIM 项目设计基线</title>
  {#each [
    ["UIM-SPEC-001","项目愿景及总体需求","已有设计",1],
    ["UIM-SPEC-002","设备与能力模型","已有草案",1],
    ["UIM-SPEC-003","资源与能耗模型","已有草案",1],
    ["UIM-SPEC-004","环境与空间模型","已有草案",1],
    ["UIM-SPEC-005","消息通信模型","已有草案",1],
    ["UIM-SPEC-006","网络与路由模型","已有草案",1],
    ["UIM-SPEC-007","任务与分布式协作","已有草案",1],
    ["UIM-SPEC-008","安全与信任模型","已有草案",1],
    ["UIM-SPEC-009","统一仿真模型","已有草案",1],
    ["UIM-ARCH-001","总体软件架构","V0.2",1],
    ["UIM-CONTRACT-001","统一核心数据契约","V0.1",1],
    ["UIM-ARCH-002","仿真平台详细设计","下一步",2],
    ["UIM-TEST-001","系统验收规范","待整合",0],
    ["UIM-PLAN-001","MVP研发计划","待制定",0],
    ["UIM-DEV-001","Codex工程规范","待制定",0]
  ] as p}
    <row align="center" gap={2}>
      <icon name={p[3]===1?"check-circle":p[3]===2?"circle-dot":"circle"} color={p[3]===1?"success":p[3]===2?"info":"tertiary"} size="sm"/>
      <box flex="1" gap={1}>
        <text weight="medium" size="sm">{p[1]}</text>
        <caption>{p[0]}</caption>
      </box>
      <caption>{p[2]}</caption>
    </row>
    <divider color="subtle"/>
  {/each}
  <caption>当前状态表示已有设计草案，不代表实际研发完成率。正式冻结与测试仍然是独立的工程步骤。</caption>
</card>

---

# 第二十七部分：下一阶段设计建议

## 99. 后续实施顺序

目前 UIM 已经形成三个层次的设计体系。

| 层次 | 已有成果 |
|---|---|
| 领域层 | 十大领域模型 |
| 架构层 | Device Core 与总体软件边界 |
| 契约层 | 公共类型、数据格式、接口及不变量 |

下一阶段需要进一步明确仿真引擎的具体实现方式，并把当前契约草案落实为真实工程文件。

建议的后续顺序：

| 顺序 | 交付物 | 主要内容 |
|---:|---|---|
| 1 | UIM-ARCH-002 | 仿真内核及平台详细设计 |
| 2 | UIM-TEST-001 | 系统验收、场景及需求追踪 |
| 3 | UIM-PLAN-001 | 可执行的MVP研发任务 |
| 4 | UIM-DEV-001 | Codex多Agent及工程规则 |
| 5 | Contract Bootstrap | 实际Schema、头文件、Registry及测试 |
| 6 | Contract Freeze 1.0 | 通过验收的核心契约基线 |
| 7 | MVP Implementation | 逐步实现1、2、10、100个设备 |

## 100. 下一份规范：UIM-ARCH-002 仿真平台详细设计

这份规范将成为 UIM 仿真平台实际 Coding 的主要设计依据。

<box border radius="lg" padding={3} gap={3}>
  <title size="lg">UIM-ARCH-002 仿真平台详细设计</title>
  <caption>将 SPEC-009 和 CONTRACT-001 转化为具体软件模块、算法及工程实现方案。</caption>
  <divider/>
  {#each [
    ["clock","离散事件内核","事件堆、排序、取消、Delta Cycle"],
    ["cpu","多设备 Runtime Host","设备创建、运行、销毁及隔离"],
    ["blocks","Virtual HAL","虚拟传感器、无线、时间及存储"],
    ["globe","World Engine","三维空间、环境场及空间索引"],
    ["radio","Network Engine","传播、碰撞、休眠及消息传输"],
    ["battery","Energy Engine","状态积分、电池及能源事务"],
    ["shuffle","确定性随机数","具体算法、种子派生及黄金序列"],
    ["database","Snapshot Engine","一致性保存、恢复及回放"],
    ["activity","Experiment Engine","故障注入、指标及断言"],
    ["monitor","UIM Studio","前后端接口、场景及设备检查器"],
    ["terminal","CLI与自动验收","无界面执行及Codex测试闭环"],
    ["network","规模与扩展","百级到万级仿真及外部适配"]
  ] as s}
    <row align="center" gap={3}>
      <icon name={s[0]} size="lg" color="secondary"/>
      <box flex="1" gap={1}>
        **{s[1]}**
        <caption>{s[2]}</caption>
      </box>
    </row>
  {/each}
  <button block onClick={()=>GenUI.issueNewTurn("开始设计 UIM-ARCH-002 仿真平台详细设计，继承 UIM-SPEC-002 至 UIM-SPEC-009、UIM-ARCH-001 V0.2.0 及 UIM-CONTRACT-001 V0.1.0，完整定义 C++17 离散事件内核、事件队列及确定性排序算法、虚拟时钟、Device Runtime Host、Virtual HAL、三维空间及环境场、空间索引、虚拟传感器、无线信道及网络仿真、能源积分及电池模型、随机数算法及标准测试序列、场景加载、故障注入、快照序列化及恢复、输入回放、实验管理、指标及断言、CLI、UIM Studio 前后端接口、百级及万级规模扩展、ns-3及Gazebo适配边界。提供模块详细设计、类及接口关系、关键算法伪代码、数据流、工程目录、研发任务拆分及自动化验收标准，目标是直接指导Codex实现第一版可运行的仿真平台，不增加新的业务功能。")}>开始设计 UIM-ARCH-002</button>
</box>

---

# 最终设计结论

UIM-CONTRACT-001 的价值不是简单地生成一批 C 头文件，而是确保整个系统的每个组成部分都遵循相同的工程语义。

<grid columns={2} gap={2}>
  {#each [
    ["fingerprint","统一身份","任何设备、能力及任务都有明确身份"],
    ["clock","统一时间","所有时间操作具有明确的时间域"],
    ["ruler","统一数据","类型、物理单位及编码一致"],
    ["battery","统一记账","资源和能源不会重复分配或扣减"],
    ["workflow","统一状态","状态转换与执行结果可以验证"],
    ["shield-check","统一安全","所有受保护操作具有合法授权"],
    ["blocks","统一接口","虚拟设备与真实硬件共享核心软件"],
    ["flask-conical","统一验收","所有关键契约能够自动测试"]
  ] as p}
    <grid-item>
      <box border radius="md" padding={3} gap={1} align="center">
        <icon name={p[0]} size="2xl" color="secondary"/>
        **{p[1]}**
        <caption textAlign="center">{p[2]}</caption>
      </box>
    </grid-item>
  {/each}
</grid>

后续 Codex 工程研发应坚持以下闭环：

**需求 → 领域规范 → 总体架构 → 公共契约 → 软件实现 → 自动化验证 → 运行证据。**

任何一个 Agent 都不能通过自己的局部实现，擅自改变整个系统已经建立的公共语义。只有这样，UIM 才能在不断增加设备类型、能力类型、网络协议和自治算法的情况下，仍然保持整个系统可维护、可移植、可测试及可持续扩展。