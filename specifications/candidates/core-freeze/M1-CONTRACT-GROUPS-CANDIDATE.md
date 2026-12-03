# M1 后续契约组候选：Runtime、Simulator、Provider/HAL

状态：**设计与评审准备；待维护者批准具体契约及实施范围**。基线 `f5c046a48bae3d48ef7da9cf5bd72b0b80a8e9d3`。2026-12-03 M1 阶段授权允许本设计工作，不代表以下接口已冻结或产品实现已获授权。本文件不改变正式任务、REQ/TC、source manifest、公共头文件或完整 M0/M1 门禁。CORE-002 首批批准包另见 [内存候选](CORE-002-FOLLOWUP-TASK-CANDIDATE.md)。

本文的接口是跨模块语义草案；名称为候选，不向 `include/uim/core.h` 增加声明。仅细化 M1 单设备闭环所需的近期功能。优先复用当前 Core 的外部串行、每实例状态及 allocator 边界，不引入动态代码加载、网络、安全认证或真实硬件副作用。

## 1. 来源和直接依赖

- 用户确认目标：`PRODUCT_VISION.md` D2/D3/D5（真实能力、仿真优先、C11/C++17）、D6/D7（受限自治及只读/幂等/可合并）。M1 本轮授权 §2/§6/§7/§9 明确目标、决策级别和 L-A/L-B/L-C。
- 已批准局部依据：`CONTRACT-001-lifecycle-candidate.md` §1–3；`SPEC-002-candidate.md` 的四维模型及按操作类别的前置条件。仅适用已批准范围，不据此扩张为整套公共 ABI。
- 历史候选原文：`specifications/history/recovered-chat-drafts/UIM-CONTRACT-001-v0-1-0-46bcd889.md` §9.1、§20–22、§27–28、§31–32、§75；`UIM-SPEC-009-v0-1-0-361d6cb1.md` §5.4–5.5、§6、§17；`UIM-ARCH-002-v0-1-0-6e3e0559.md` §9.1–9.3。这些是保存的历史设计，不是当前批准证据。
- 真实 DAG：`engineering/tasks/M1/UIM-ENG-*.yaml` 的 `dependencies`；全部仍显式依赖 GATE-M0。本文保留这些依赖，阶段 L-A/L-B 例外必须准确绑定受影响任务，不能删除门禁边或自行写 READY。

|链|正式依赖（省略共同 GATE-M0，仅为表格简洁）|
|---|---|
|Core 基础|CORE-001 → CORE-002 → CORE-003、CORE-004；CORE-004 → CORE-005；CORE-003+004 → CORE-006；CORE-005+006 → CORE-007|
|Provider|CORE-001+003 → CORE-008 → CAP-001|
|Simulator|SIM-001+002 → SIM-003 → SIM-004；SIM-005 独立；SIM-003 → SIM-006|
|Host/HAL|CORE-007+SIM-004 → HAL-001/002；CORE-008+HAL-002 → HAL-003|
|发现与报告|CAP-001+HAL-003 → CAP-002 → CAP-004|
|后续采样|CAP-003 等待 CAP-002、CORE-006、HAL-005、RES-002；HAL-005 等待 SENSOR-001+HAL-002。不得把温度采样塞入本组 Registry 或绕过资源/能源前置。|

## 2. 契约组 A：Core Runtime（CORE-003–007）

### 2.1 候选数据和接口

近期优先私有 C11 接口；公共查询/提交/Poll API、字段宽度和版本需本组批准后形成精确头文件清单。

|对象/接口族|输入/输出及状态|所有权、容量和错误|
|---|---|---|
|实例标记与句柄表|运行实例标记、槽索引、generation → 私有对象引用；create/lookup/release|稳定设备 ID 由设备身份域负责；运行实例标记只用于活对象隔离，不是密码身份。句柄表容量固定；跨实例、已释放、generation 不符均拒绝，不返回对象地址。|
|有界事件队列|enqueue(event)/dequeue；事件含类型、目标标记、关联操作、单调序号、有界 payload|成功 enqueue 才转移队列拥有的 payload；拒绝时调用方仍拥有。推荐按固定 schema 复制值，不借用短命栈地址。队列满返回 QUEUE_FULL，不覆盖旧事件；控制完成记录须预留容量，见 §2.3。|
|Timer|schedule(deadline, target)/cancel(timer)/collect_due(now)|Timer 和句柄有界。基于设备单调时间域；溢出/过去期限处理明确拒绝或立即到期，不能静默回绕。取消仅阻止尚未派发的事件；已派发时返回 TOO_LATE，不伪装已停止。|
|Operation|submit/status/cancel/read_result/release|建议沿用历史 ACCEPTED/RUNNING/CANCEL_REQUESTED/COMPLETED/FAILED/CANCELLED/OUTCOME_UNKNOWN。最终结果、完成责任与等待超时分离；结果缓冲区由操作拥有，读取采用调用方缓冲区并报告 required size。|
|Poll|poll(now, max_events) → processed、是否仍有立即工作、next_wake_valid/next_wake|同实例外部串行，不重入；max_events 为非零预算，处理有界事件并返回，不忙等未来事件。无定时器用有效位表达，不占用最大时间值作哨兵。Core 不读取宿主时钟、不 sleep。|

以上 QUEUE_FULL/TOO_LATE 等是内部语义名称，**不新增现有公共错误宏**。具体编码和 ABI 兼容归本组批准。

### 2.2 句柄和回收推荐

- 推荐私有句柄含“运行实例标记 + 槽位 + generation”；宽度在支持平台和最大容量评审后固定，不能把历史 128 位身份与当前裸指针句柄混为一物。当前 `uim_core_t *` 生命周期 ABI 不承诺识别悬空裸指针，CORE-003 不回溯改变该承诺。
- 槽释放后递增 generation；到最大值不回绕，退休该槽并报告容量耗尽。运行实例标记不得在仍可能到达旧完成的生命周期内复用；无法保证唯一性时停止创建，不从地址派生可信身份。
- 句柄查找必须在访问对象之前校验实例、槽范围、allocated 位和 generation；释放先隔离新使用，再等待已受理请求的完成责任静默。内存池只负责存储，generation 表负责陈旧引用安全；CORE-002 不提前实现完整句柄系统。
- 同实例串行只约束 Core API；来自 HAL 的完成必须通过有界入口排入事件，不可在外部线程直接改业务状态。真实并发入口若需要原子/锁，是后续明确的适配契约，首片只接受 Host 串行注入。

### 2.3 Operation、取消和迟到完成

推荐：submit 成功前同时预留操作记录、完成记录及必要 payload 预算。任何预留失败，全部回滚并返回未受理；这避免完成时队列满而丢失唯一释放责任。普通事件满不能覆盖完成槽；完成槽按 in-flight 上限配置，不设无限紧急队列。

|当前状态|输入|候选结果及资源约束|
|---|---|---|
|ACCEPTED|cancel，尚未交付底层|CANCELLED；无底层副作用，归还已预留资源|
|RUNNING|cancel|CANCEL_REQUESTED；底层资源仍由责任方持有，cancel 返回不代表已停止|
|RUNNING/CANCEL_REQUESTED|可证明的成功/失败/停止完成|COMPLETED/FAILED/CANCELLED；唯一完成记录消费恰一次，不重复扣能或释放|
|RUNNING/CANCEL_REQUESTED|等待期限到但无法确认底层状态|OUTCOME_UNKNOWN；保留完成责任，不回收仍可能被使用的 buffer，不自动重试第二次执行|
|OUTCOME_UNKNOWN|有来源/代次匹配的晚到结果|更新为可证明终态；不重复执行，不改变新实例对象|
|任意终态|重复完成|识别并忽略业务重复，记录诊断；不得再次释放|
|未静默/仍有底层引用|release/destroy|BUSY；句柄与资源保留。只有明确静默后释放；取消超时不等于静默。|

需要区分“向消费者发布的最终完成一次”和“等待层可从 UNKNOWN 得到确认结果”；终态通知的具体版本/重读协议需批准，不能同时承诺 UNKNOWN 永久终态和可转已知结果。

### 2.4 验收定义（尚无代码/未运行）

- 同槽释放复用后，旧 generation 查找/晚到完成均拒绝，新对象内容、预算不变；跨实例句柄拒绝；代次最大值退休。
- 队列容量 Q：前 Q 次成功，第 Q+1 次失败且原顺序/payload 不变；拒绝不转移所有权；完成槽已预留，重复完成不重复释放。
- Timer 同期限稳定顺序、取消前后、已派发取消、UINT64_MAX 边界、时间域错误；Poll 每次最多 max_events，持续有工作时返回立即再调度提示。
- cancel/complete 两种串行顺序均只消费一次完成；UNKNOWN 后晚到结果、Provider 移除、stop/destroy 等待责任归零；ASan/UBSan、allocator 计数、C ABI 探针。

## 3. 契约组 B：Simulator（SIM-001–006）

### 3.1 最小数据与控制接口

推荐 C++17 私有内核接口：`schedule(event) → event_handle`、`cancel(handle)`、`step()`、`run_until(t)`、`register_model(descriptor)`、`rng(stream_key)`。不把 C++ 容器/异常或 Simulator 指针暴露为 Core C ABI。

- 时间：推荐仿真内部 `uint64_t` 纳秒，允许完整数值范围；checked add/sub/conversion，负值、过去时间、溢出返回明确错误。设备单调时间带时钟实例/纪元，禁止仅因同为 monotonic 就跨设备比较。Host monotonic 只用于性能统计，仿真时间不当作真实安全时间。
- 事件：不可变键 `(timestamp_ns, delta, priority, stable_source_id, source_sequence)`，目标模型/运行实例代次、类型、因果关联、有界 payload。任何 tie 必须由唯一 source/sequence 解决，不比较地址；sequence/delta 耗尽拒绝，不回绕。
- 事件句柄：内核拥有，取消未派发事件可归还其 payload；派发中取消返回 TOO_LATE。model callback 为运行到完成，不阻塞等待虚拟未来，不递归执行 `step`。
- 模型注册：描述符不可变，模型 context 由 Simulator 拥有；模型停用先阻止新事件、取消待派发事件，派发静默后释放。重复 ID、未知依赖、依赖环及容量不足拒绝；事件不持裸 model 指针跨注销存活。
- 所有上限为配置输入：pending event 数、payload bytes、每时间戳事件数、delta 上限、模型数；validate 后运行，超限 fail-stop 并保存因果轨迹，不悄悄丢事件。历史的 1024/1000000 等仅候选示例，不在本文件变成正式阈值。

### 3.2 历史排序差异及推荐

|事项|历史证据|差异与推荐|
|---|---|---|
|同时间新事件|SPEC-009 §5.5：生成较早 phase 的同时间事件才进入下一 delta；ARCH-002 §9.2 及 CONTRACT §75：派发中生成任何同时间事件均 current_delta+1|不是可静默选择的普通 heap 算法。**推荐统一任何同时间派生产生下一 delta**，因果规则简单且不允许新事件回插当前轮；替代是只在回到更早 phase 时递增，但需完整定义同/后 phase 可见性和公平性。|
|能源阶段|SPEC-009 §5.5 示例没有 priority 25；ARCH-002 §9.1 增加能源保护 25|推荐显式登记能源保护在物理提交后、HAL完成前；是候选顺序，阈值与能源策略尚未获批。|
|run_until 边界|SPEC-009 §5.6 写超过 stop_time 才停止；ARCH-002 §10.4 有边界设计|推荐处理 `timestamp <= t` 的完整 delta 因果闭包，再返回；若零时间上限触发则失败，不能半处理后声称时间点完成。未来事件保留；t 早于 now 拒绝。|

推荐初始化预置事件 delta=0；派发中同时间事件 delta+1；安全控制边界注入同时间事件使用已处理 delta 的后继，不能重进已完成阶段。排序规则需版本标识并写入轨迹。随机化容器/线程调度不可改变规范化轨迹。

### 3.3 随机数与确定性

SIM-005 使用独立 PCG32 流，种子派生键至少含 master seed、scenario/model/device 的稳定 ID、purpose、算法版本；具体散列/编码及 PCG 参数在批准包中固定，不能用实现相关 `std::hash`。保存每流状态与 draw count，新增无关设备或模型不得改现有流。

首期推荐 DET2：同一构建、输入、配置产生相同规范化轨迹；不承诺跨平台浮点逐位一致。DET3 快照续跑须后续额外批准并测试完整状态，不把重新计算当回放。

验收定义：置乱同键输入顺序与重复运行仍得到规定轨迹；同时间派生较早/相同/较晚阶段事件；过去时间、溢出、delta/事件上限、取消/注销晚到事件；固定 PCG 向量与独立流不扰动；日志记录场景哈希、构建、平台、种子、排序版本、实际失败因果链。测试代码尚未存在，本稿未执行。

## 4. 契约组 C：Provider 与 HAL

### 4.1 Registry 和能力记录

推荐首期仅注册已编译的静态 Provider，不加载动态代码。descriptor 不可变，含类型/版本/实例工厂/所需 HAL 与资源；registry 在单个 Core 实例中有界。`register/probe/create/query/request_stop/unregister` 为接口族；业务操作按类型表（例如 sensor），不引入无类型万能 execute。

- 注册验证：ID/类型和版本兼容、必要 HAL、部署域、资源上限及依赖无环；失败不发布半条目。首期精确 ABI version/struct_size，未来扩展另有版本规则，不借尾部未知数据静默兼容。
- 所有权：推荐 descriptor、函数表复制必要标量/回调，字符串/配置使用有界复制或明确长寿命借用，不能隐含借栈；factory context 由适配器持有到所有实例及 completion 静默。Core 拥有实例管理记录和句柄，Provider 只释放其自己取得的资源。
- 生命周期：REGISTERED → PROBED → CREATED → ACTIVE → STOPPING → QUIESCENT → REMOVED；probe/create失败逆序回滚；移除先阻止新操作，等待已受理操作完成责任，未静默返回 BUSY，不释放 context；失败 Provider 不影响另一实例。
- 记录至少关联设备/运行实例、Provider来源、能力类型/版本、四维状态、观测修订号和质量。身份键具体字段与宽度仍 OPEN；单次重复发现应更新同一身份而不增殖条目；碰撞/不兼容定义拒绝。

### 4.2 四维能力、发现与 Manifest

沿用 `SPEC-002-candidate.md`：Supported、Available、Desired、Active 是独立状态；discovered 是来源事件，reported/Manifest 是投影，不是第五个或替代状态。

|操作|候选前置与结果|
|---|---|
|query|有效身份、适用策略允许；available=false 仍可查询真实状态|
|start/control|supported、生命周期/策略满足；不能仅因当前 unavailable 拒绝定位等建立可用性的操作|
|stop|合法目标且符合安全策略；不能仅因 unavailable 禁止安全停止|
|read|实际数据存在、active/数据源条件、质量与新鲜度满足；不可用返回明确结果，不伪造零值|

Virtual Discovery 只能通过实际 Virtual HAL/provider probe 的结果形成设备视图；profile 表示期望，不可预置 Manifest 冒充发现。Manifest 为一次一致的有界快照，带修订号/来源；增量同步、远程认证和线上 Schema 留后续任务，不提前实现网络协议。

### 4.3 HAL 和 Host

- HAL 函数表是硬件无关 C 边界，size/version/context/能力标记须核验；Host 管仿真推进、设备时钟映射和完成事件，不成为 Core 业务决策器。Core 不读世界真值、全局拓扑或宿主系统时钟。
- HAL-001 依赖 A 组时间/Poll 与 B 组 DES；HAL-002 每实例独立 C Core/context/队列/预算，单写者推进；HAL-003 等待 Registry+Host。HAL-005/Sensor 与资源能源链另批。
- 推荐适配器借用 request buffer 到确认完成（或明确复制）；提交成功前明确责任；取消仅请求。完成回调携带运行实例及 operation generation，先校验再入完成槽；重复/晚到不重复释放或触碰新对象。Host destroy 要先 stop、撤销/静默事件、确认无引用，再销毁 Core，失败保留资源并返回 BUSY。
- 不承诺首期真实硬件认证、离线撤销或密码安全；模拟身份/代次不替代 REQ055–060。安全策略和真实不可逆操作另需批准。

验收定义：重复/不兼容注册、缺 HAL、容量满、失败逆序清理、跨实例 context 隔离；真实探测与 Desired 不一致；GPS样例 active=true/available=false；移除有 in-flight 时不释放、旧完成不污染重建；Host 推进真实 Core 状态；C/C++ ABI布局、产品 sanitizer、实际allocator释放证据。无代码/未运行。

## 5. 场景推导与现有需求关系

|场景/缺口|复用需求与来源|候选验收和阶段边界|
|---|---|---|
|环境监测：传感器暂不可用|REQ007–023/028；D2、SPEC-002 操作表|query如实报告；read拒绝无有效数据；资源不足不启动采样、不重复扣能。当前为单设备闭环派生约束，不新建重复 REQ。|
|移动设备：能力或Provider消失|REQ009/014/027；历史 SPEC-004、Registry设计|阻止新操作、旧操作有明确完成责任和安全清理；不实现飞控/执行器，不扩大 D7。|
|断云：重启及晚到结果|REQ052/054–060/069；历史 SPEC-007 §16、SPEC-008 §16–17|代次拒绝旧完成只是本地内存安全；认证/防重放、离线授权期限、持久化恢复仍需独立契约，不能由 generation 推出安全完成。|

新增顶层需求暂无充分必要性；需求数量不限80，但本轮采用现有需求下的候选验收补充。正式 registry/任务的 requirement_refs 为空时，不由本稿自动填入或改状态。

## 6. 集中维护者决策与下一步

本文件不要求立即批准所有未来 ABI；以下在相应切片开工前成组决定，普通容器实现/函数命名由 Agent 自主处理。

|决策|推荐及理由|替代与影响|
|---|---|---|
|运行实例/句柄与时间值的公共表示|实例标记+槽位+generation，耗尽退休；时间值带域/纪元，checked uint64纳秒；保留现有生命周期裸句柄语义|固定单整数句柄或不同宽度需证明重建/晚到安全；改变公共结构需版本批准。|
|异步完成、取消、UNKNOWN与释放|提交前预留完成责任，UNKNOWN保留底层资源，静默后才释放；消除双释放和取消即释放风险|复制buffer可简化借用但增加预算；仍需证明底层已不再使用。|
|DES同时间因果与run_until|统一同时间派生事件 delta+1，处理截止时间完整因果闭包；规则简单可复现|条件式delta需要更复杂的同轮可见性规范；两者轨迹不同，不能静默换。|
|Provider身份及所有权/HAL接口组|静态Provider、按类型表、有界副本/明确借用、移除等静默；保留四维模型|动态加载、远程Registry及安全协议均属后续产品范围，不能由此批准。|

批准对应组前：主 Agent补具体接口头文件草案、精确实施路径、直接条款/摘要和可执行测试计划；独立 Reviewer 核对来源、DAG、容量/所有权及批准边界。获批后进入小切片实现，不重复申请已批准的阶段 L-A 执行方式。完整 M0/M1、A01–A11、G0–G11及严格门禁继续保持；本设计、组件测试或PR不签发 ACCEPTED。
