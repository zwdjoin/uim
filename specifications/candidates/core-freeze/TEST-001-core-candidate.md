# TEST-001 候选：CORE-001/002 可执行验收定义

状态：设计候选，维护者已认可继续细化；未批准为正式 TC、未实现测试代码、未执行、未验收。现有 `TC-CAND-*` 仍是静态追溯引用。历史映射与范围见本文件末尾。除非后续实际实现并运行，否则本文中的命令是**拟议入口**，不得标记 `executable=true` 或 PASS。

## 公共拟议执行入口

当前根 CMake 仅有 `bootstrap` 头文件探针，没有 Core target 或本文件所列测试（`CMakeLists.txt`、`CMakePresets.json`）。建议 CORE-001 批次在批准写集中添加 `core` 与 `tests/core` target 后，使用隔离构建目录：

```sh
cmake -S . -B <build-dir> -DCMAKE_BUILD_TYPE=Debug -DUIM_BUILD_CORE_TESTS=ON
cmake --build <build-dir> --target test_core_lifecycle test_core_abi_c test_core_abi_cpp
ctest --test-dir <build-dir> --output-on-failure -R '^core_(lifecycle|abi_c|abi_cpp)$'
```

以上参数、target 和测试名当前不存在，属于需要随任务实现的**精确计划命令**，当前不可执行。实现后须先由独立 reviewer 核实入口与断言，再在实现提交上运行。`<build-dir>` 必须是本批新建隔离目录，不复用他人构建目录。
本轮环境未安装 CMake，故不能执行 configure/build/CTest；已从 ABI 草案提取声明片段并用 GCC 14.2.0 运行 C11/C++17 `-Wall -Wextra -Werror -fsyntax-only`，两项语法检查通过。这只验证声明可被两种语言解析，不证明链接、Core 行为或任何产品测试通过。获批批次在有 CMake 的构建环境按以上命令执行并保存原始日志。

## CORE-001 用例

|ID|输入和步骤|必须断言/可观察证据|失败条件|
|---|---|---|---|
|C1 两实例生命周期|独立测试 allocator/context 创建 A、B；分别 init；start A、B；按 A/B 交错 get_state；stop A、B；销毁|两者依序观察 CREATED→READY→RUNNING→STOPPED；A 销毁后 B 仍为 STOPPED 且可安全查询；allocator 日志按实例隔离，恰好配对释放|状态交叉污染、跨实例释放、顺序/状态不符、任一资源泄漏或重复释放|
|C2 init 失败回收|可注入 allocator 对第 k 次申请失败；对每个 init 分配点 k 单独运行；随后 get_state、destroy|返回明确失败；句柄仍有效且为 FAILED；仅已成功申请资源逆序 deallocate，各一次；destroy 将句柄置空；另一个实例可继续生命周期|失败后可 start、悬挂/泄漏、双释放、out handle 错误、其他实例受影响|
|C3 create 失败输出|非法结构版本/尺寸、空回调、预算小于最小控制块、预算足够控制块但不足以满足初始化总额、首个 allocate 失败；每次调用先将 out 置 sentinel|每个失败返回对应 ABI/参数/预算/内存错误且 out=NULL；无未配对分配；累计账本不超过预算；成功 create 只输出一个 CREATED 句柄|失败留下非空句柄/泄漏，或无效配置被接受|
|C4 单实例合法/非法状态|只通过串行公共 API 顺序调用：CREATED destroy；CREATED init；READY destroy；READY start 两次；RUNNING destroy；RUNNING request_stop；STOPPED stop 两次；STOPPED start；stop 前后 get_state|每个函数返回后只观察稳定状态：成功路径 CREATED→READY→RUNNING→STOPPED；非法调用不改变状态；READY 可直接安全销毁；RUNNING destroy 被拒绝且不释放；STOPPED stop 幂等|非法转换被静默执行、READY 不能销毁、活动状态资源被释放、状态与返回语义不一致|
|C5 FAILED 销毁与新实例|触发 init 失败并确认同步回收完整，销毁 FAILED；使用同一外部 arena 重新 create/init 新实例|旧实例资源释放一次；新实例初始状态 CREATED 且运行成功；不得依赖旧实例内存|无法安全销毁、残留旧状态、二次释放或重建失败|
|C6 一个实例失败/销毁不影响另一实例|B 完整 init/start；A 注入 init 或 start 失败后 destroy；继续查询及 stop B|B 状态/allocator 计数与自身对照一致，仍能 stop/destroy；A 失败无共享可变状态副作用|B 被改变、阻塞或资源计数受 A 污染|
|C7 C/C++ ABI 编译探针|C11 源及 C++17 源独立 include 头文件并编译/链接同一静态 Core 库；验证 ABI/version 及生命周期符号 C linkage，检查依赖符号不引入 C++ runtime/OS API；静态断言固定批准的结构尺寸/对齐及公开版本|C11、C++17 编译链接通过；符号为 C linkage；尺寸/偏移与批准 ABI 常量吻合；纯 C Core target 仅依赖获批边界|C++ 名字改编、头文件不兼容、未定义 ABI 尺寸/符号或平台依赖泄漏|

CORE-001 不测完整池 N+1、池回收复用、异步取消或迟到完成。公共 API 串行且同步完成时，STARTING/QUIESCING 不会在调用间可观察；本批不要求以公共接口伪造中间态 destroy。若内部状态转换需单测，必须使用独立批准的测试缝，并与公共行为验收分开报告。

## CORE-002 后续用例，不属于本次 CORE-001 批次

|ID|输入和步骤|断言|失败条件|
|---|---|---|---|
|P1 有界池 N+1|池容量 N，成功申请 N 个，再申请第 N+1 个，然后释放一个并重试|前 N 个稳定；N+1 明确容量错误且不破坏已有对象；释放槽可复用；计数不超过预算|超额、损坏、不可复用或计数越界|
|P2 算术/对齐|边界尺寸、尺寸乘加溢出值、每种获批对齐值|溢出在写内存前拒绝；合法结果满足对齐且预算统计正确|回绕、错位、越界或误报成功|
|P3 分配/释放配对和隔离|每种申请点故障注入，多实例并行账本（实际并行仅当外部依赖声明线程安全）|同 allocator/context 配对释放，各实例预算不串扰|跨表释放、重复释放、预算相互污染|

## 测试证据格式与判定

实现后每个运行结果需记录：测试 ID、准确 Git 提交 SHA、工作树状态、CMake/编译器版本、构建类型与选项、命令逐字串、退出码、CTest 原始输出路径及 SHA-256、分配器故障点/seed、平台、运行时间、重跑结果。测试失败则保留日志和提交，不能仅重跑绿后丢弃失败证据。历史 S1–S4 仅可用于设计参考或实验回归，不作为上述 CORE 断言的正式产品通过证据。

## 追溯边界

现有 CORE-001 静态引用 MVP-REQ-001/003/078 与 TC-CAND-001/003/078；本轮任务定义候选建议把现有 MVP-REQ-002（统一C ABI）加入直接闭包，并用 C7 覆盖其局部 C/C++ 边界；该映射仍待维护者批准，不改正式任务 YAML；候选 C1–C7 是将首批验收细化到状态/资源行为的场景，不自动成为已登记 TC。REQ-001 的独立 C 构建仍需 C7；REQ-003 的隔离/生命周期以 C1/C4/C6 为候选覆盖；REQ-078 在本批只覆盖同一 Core 源/C ABI 可替换边界的局部条件，不能声称完整真实硬件复用或完成整个 REQ-078。

CORE-001 对 MVP-REQ-006 仅直接依赖“每实例总预算、申请/释放配对、溢出安全”部分，因为维护者决议要求首批 minimum bounded allocator。固定容量对象池和 N+1 仍由 CORE-002/TC-CAND-006 负责。此处追溯拆分须纳入审批的批次依赖闭包，不改正式 REQ、TC 或任务 YAML。

历史 TEST-001 的 REQ006→TC-MEM-001…006、REQ-001→TC-ARCH-001、REQ-003→TC-CORE-001…004、REQ-078→TC-ARCH-003、INV-001/002 映射保留；新场景不覆盖历史 TC，也不宣称完成完整 REQ-006 验收。异步销毁/迟到回调属 CORE-006/003 后续，不在本批。
