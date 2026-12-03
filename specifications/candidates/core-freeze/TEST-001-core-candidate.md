# TEST-001 候选：CORE-001/002 可执行验收定义

状态：C1–C7 测试定义已获 CORE-001 单批批准，可作为本批开发验收设计；测试代码尚未实现、不可执行、NOT_RUN，未构成正式 TC 全量覆盖或正式 M0/M1 验收。现有 `TC-CAND-*` 仍是静态追溯引用。历史映射与范围见本文件末尾。本文中的命令是**拟议入口**，在 harness 实现并验证前不得标记 `executable=true` 或 PASS。

## 公共拟议执行入口

当前根 CMake 仅有 `bootstrap` 头文件探针，没有 Core target 或本文件所列测试（`CMakeLists.txt`、`CMakePresets.json`）。建议 CORE-001 批次在批准写集中添加 `core` 与 `tests/core` target 后，使用隔离构建目录：

```sh
cmake -S . -B <build-dir> -DCMAKE_BUILD_TYPE=Debug -DUIM_BUILD_CORE_TESTS=ON
cmake --build <build-dir> --target test_core_lifecycle test_core_abi_c test_core_abi_cpp
ctest --test-dir <build-dir> --output-on-failure -R '^core_(lifecycle|abi_c|abi_cpp)$'
```

以上参数、target 和测试名当前不存在，属于需要随任务实现的**精确计划命令**，当前不可执行。实现后须先由独立 reviewer 核实入口与断言，再在实现提交上运行。`<build-dir>` 必须是本批新建隔离目录，不复用他人构建目录。
准备阶段曾有环境未安装 CMake 的记录；本批先重新检查实际构建工具，再按上述命令执行。此前对 ABI 声明所做的 C11/C++17 语法检查只验证声明可被两种语言解析，不证明链接、Core 行为或产品测试通过。

## CORE-001 用例

|ID|输入和步骤|必须断言/可观察证据|失败条件|
|---|---|---|---|
|C1 两实例生命周期|独立测试 allocator/context 创建 A、B；分别 init；start A、B；按 A/B 交错 get_state；stop A、B；销毁|两者依序观察 CREATED→READY→RUNNING→STOPPED；A 销毁后 B 仍为 STOPPED 且可安全查询；allocator 日志按实例隔离，恰好配对释放；每次真实分配均记录 size/alignment，并断言返回地址满足请求对齐|状态交叉污染、跨实例释放、顺序/状态不符、返回地址错位、任一资源泄漏或重复释放|
|C2 init 失败回收|使用本批真实初始化运行上下文分配点；配置预算恰好不足该上下文，及 allocator 对该真实请求返回 NULL，分别执行 init 后 get_state/destroy|init 分别返回 BUDGET_EXCEEDED/OUT_OF_MEMORY；句柄仍有效且为 FAILED；只释放此前成功取得的实际资源各一次，且逆序；失败申请本身不释放；destroy 将句柄置空；另一个实例可继续生命周期|超预算仍分配、FAILED 可 start、悬挂/泄漏、双释放、句柄错误或其他实例受影响；若最终实现无该实际资源，此失败子场景标记 N/A，不添加无用途分配|
|C3 create 失败输出|非法结构版本/尺寸、空回调、预算小于控制块、控制块 allocate 返回 NULL；空槽先由调用方初始化为 NULL。另把有效活动实例句柄放入输出槽再调用 create|空槽时每个失败保持 NULL 并返回明确 ABI/参数/预算/内存错误；非空槽返回 OUTPUT_NOT_EMPTY，原句柄仍有效且状态不变；无未配对分配；累计账本不超过预算；成功 create 输出 CREATED|失败留下半有效句柄/泄漏、非空槽被覆盖或无效配置被接受|
|C4 单实例合法/非法状态|只通过串行公共 API 顺序调用：CREATED destroy；CREATED init；READY destroy；READY start 两次；RUNNING destroy；RUNNING request_stop；STOPPED stop 两次；STOPPED start；stop 前后 get_state|每个函数返回后只观察稳定状态：成功路径 CREATED→READY→RUNNING→STOPPED；非法调用不改变状态；READY 可直接安全销毁；RUNNING destroy 被拒绝且不释放；STOPPED stop 幂等|非法转换被静默执行、READY 不能销毁、活动状态资源被释放、状态与返回语义不一致|
|C5 FAILED 销毁与新实例|触发 init 失败并确认同步回收完整，销毁 FAILED；使用同一外部 arena 重新 create/init 新实例|旧实例资源释放一次；新实例初始状态 CREATED 且运行成功；不得依赖旧实例内存|无法安全销毁、残留旧状态、二次释放或重建失败|
|C6 一个实例失败/销毁不影响另一实例|B 完整 init/start；A 在真实 init 运行上下文分配点注入预算不足或 allocator 失败后 destroy；继续查询及 stop B|B 状态/allocator 计数与自身对照一致，仍能 stop/destroy；A 失败无共享可变状态副作用|B 被改变、阻塞或资源计数受 A 污染；没有真实 init 分配点时本子场景 N/A，不添加假故障缝|
|C7 C/C++ ABI 编译探针|C11 源及 C++17 源独立 include 头文件并编译/链接同一静态 Core 库；验证 ABI/version 及生命周期符号 C linkage，检查依赖符号不引入 C++ runtime/OS API；C 导出当前实际 target 的 sizeof/alignof/offsetof，C++ 在同一 target 对照；记录系统/处理器、target triple、编译器与版本、指针宽度|C11、C++17 编译链接通过；符号为 C linkage；同一目标平台的 C/C++ 尺寸/偏移/对齐吻合；每个受支持 CI target 分别记录实际自然布局；纯 C Core target 仅依赖获批边界|C++ 名字改编、头文件不兼容、C/C++布局不一致、target证据缺失或平台依赖泄漏|

CORE-001 不测完整池 N+1、池回收复用、异步取消或迟到完成。公共 API 串行且同步完成时，STARTING/QUIESCING 不会在调用间可观察；本批不要求以公共接口伪造中间态 destroy。若内部状态转换需单测，必须使用独立批准的测试缝，并与公共行为验收分开报告。

## CORE-002 后续用例，不属于本次 CORE-001 批次

|ID|输入和步骤|断言|失败条件|
|---|---|---|---|
|P1 有界池 N+1|池容量 N，成功申请 N 个，再申请第 N+1 个，然后释放一个并重试|前 N 个稳定；N+1 明确容量错误且不破坏已有对象；释放槽可复用；计数不超过预算|超额、损坏、不可复用或计数越界|
|P2 算术/对齐|边界尺寸、尺寸乘加溢出值、每种获批对齐值|溢出在写内存前拒绝；合法结果满足对齐且预算统计正确|回绕、错位、越界或误报成功|
|P3 分配/释放配对和隔离|每种申请点故障注入，多实例并行账本（实际并行仅当外部依赖声明线程安全）|同 allocator/context 配对释放，各实例预算不串扰|跨表释放、重复释放、预算相互污染|

## 测试证据格式与判定

实现后每个运行结果需记录：测试 ID、准确 Git 提交 SHA、工作树状态、CMake/编译器版本、构建类型与选项、target triple、命令逐字串、退出码、CTest 原始输出路径及 SHA-256、真实分配器请求及故障点/seed（若适用）、平台、运行时间、重跑结果。测试失败则保留日志和提交，定位并修复普通缺陷后重测；失败本身不撤销整批授权，不得仅重跑绿后丢弃失败证据。历史 S1–S4 仅可用于设计参考或实验回归，不作为上述 CORE 断言的正式产品通过证据。

## 追溯边界

现有 CORE-001 静态引用 MVP-REQ-001/003/078 与 TC-CAND-001/003/078；本批维护者已批准将 MVP-REQ-002（统一C ABI）及 MVP-REQ-006（每实例预算/配对释放/溢出部分）纳入本地依赖闭包。正式任务 YAML/REQ/TC 不改。候选 C1–C7 是本批验收设计，不自动改写正式 TC；REQ-001 的独立 C 构建由 C7 覆盖；REQ-003 的隔离/生命周期由 C1/C4/C6 覆盖；REQ-078 只覆盖同一 Core 源/C ABI 可替换边界局部条件，不代表完成整个 REQ-078。

CORE-001 对 MVP-REQ-006 仅直接依赖“每实例总预算、申请/释放配对、溢出安全”部分，因为维护者决议要求首批 minimum bounded allocator；该拆分已列入本批批准闭包。固定容量对象池和 N+1 仍由 CORE-002/TC-CAND-006 负责，不改正式 REQ、TC 或任务 YAML。

历史 TEST-001 的 REQ006→TC-MEM-001…006、REQ-001→TC-ARCH-001、REQ-003→TC-CORE-001…004、REQ-078→TC-ARCH-003、INV-001/002 映射保留；新场景不覆盖历史 TC，也不宣称完成完整 REQ-006 验收。异步销毁/迟到回调属 CORE-006/003 后续，不在本批。
