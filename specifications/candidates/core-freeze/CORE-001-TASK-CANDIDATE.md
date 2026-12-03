# CORE-001 首批任务定义候选

状态：任务定义候选，未登记/替换正式任务 YAML，未批准、未 READY、未执行。对照现有 `engineering/tasks/M1/UIM-ENG-CORE-001.yaml`（CREATED / proposed / BLOCKED_PENDING_DEFINITION）；不得改变其状态。本候选依据 2026-12-03 维护者决议与五份候选规范，待统一评审后作为单批授权输入。

## 目标

交付可独立构建的最小 C11 Device Core 生命周期切片：创建两个相互隔离的 Core 实例；分别初始化、启动、查询、停止并安全销毁；初始化失败时准确回收已取得资源；一个实例失败或销毁不影响另一个实例。允许同步实现。不得包含对象池、Provider Registry、Virtual HAL、网络、异步运行时或 Simulator 产品功能。

## 来源与直接依赖

- 产品需求：候选直接闭包为 MVP-REQ-001、MVP-REQ-002（最小公共C ABI）、MVP-REQ-003、MVP-REQ-078 的“同一 Core 源/C ABI 可替换边界”局部条件（不声明完整满足 REQ-078）；首片最小有界内存直接依赖 MVP-REQ-006 中“每实例总预算、配对释放、溢出安全”部分。REQ-004的时间域语义与REQ-005异步运行时不属于首片，后续分别按适用的HAL/CORE-006任务处理。当前正式 CORE-001 YAML 仅列 REQ-001/003/078；增加 REQ-002 及 REQ-006 局部条件是本批候选映射，须在 L-B 批准；不改正式 REQ 状态。
- 任务锚点：`UIM-ENG-CORE-001`，现为 CREATED/proposed/BLOCKED_PENDING_DEFINITION。
- 决议：完整维护者决议记录于 `engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md` 的 2026-12-03 节；其批准的是方向和 D-01…D-10，不是本任务授权。
- 规范：SPEC-001 RECONSTRUCTED；SPEC-002 能力状态语义仅限本批不误用；ARCH-001 C11/C ABI/实例边界；CONTRACT-001 状态矩阵和 allocator 规则；TEST-001 C1–C7。各文件版本及 SHA 应在维护者批准记录中绑定，见 PR #28 最终 head。
- CORE-002：后续任务，只拥有固定容量对象池/N+1/释放复用/预算统计/溢出对齐细节；CORE-001 不等待其实现，但须使用其基础 allocator 语义。不得把 CORE-002 合并为本批。

## 本批交付物

1. `include/uim/core.h`：待批准的最小 C ABI 定义，含 opaque handle、版本化配置与 allocator 表、固定状态/错误值及 create/init/start/request_stop/get_state/destroy；不得加入 timer/deadline、HAL 完整接口、Provider/网络 API。
2. `core/runtime/device.c` 与 `core/runtime/device_internal.h`：C11 实现；每实例独立状态与总预算账本；同实例外部串行；无可变全局设备状态；失败资源逆序清理。
3. 精确构建入口和 CTest 集成；C11 与 C++17 ABI 编译/链接探针。
4. 故障注入 allocator 测试实现及证据记录；不得把计划定义当成实际测试代码或 PASS。
5. 变更摘要、文件哈希、构建/测试原始日志、差异及恢复检查点。

## 精确候选写入清单

只有 CR-M0-002 对应扩展获批后，下列 git 文件才可写；任一新增路径须停止并另行授权。构建目录必须位于隔离工作区外部临时路径，不提交：

- `include/uim/core.h`
- `core/CMakeLists.txt`
- `core/runtime/device.c`
- `core/runtime/device_internal.h`
- `CMakeLists.txt`
- `tests/core/CMakeLists.txt`
- `tests/core/test_device_lifecycle.c`（含故障注入 allocator）
- `tests/core/test_abi_c.c`
- `tests/core/test_abi_cpp.cpp`

明确排除：`engineering/**` 正式文件、任务/TC/REQ 状态、`source_manifest.yaml`、候选规范、M0/M1 策略、`include/uim/candidate.h`、S1 实验代码、`simulator/**`、`provider/**`、对象池产品实现、任何未列文件。新增头文件/构建文件只能在这份清单批准后进行。所有测试输出放外部授权构建目录。

### CR-M0-002 逐文件路径扩权候选

当前 CR-M0-002 在 main 上仍为 `APPROVAL_REQUIRED`，现行 CORE-001 任务的 `allowed_write_paths` 仍仅是 `core/runtime/**`。本节是针对该批的路径授权候选，不改正式 CR、任务 YAML 或路径权限；须独立批准后才有效。候选 CR 基线引用当前 main `b2dd37a3d66dbc7c9e86e7e636d79d4d805b880d`，不表示旧 CR 的其他 M0 路径已批准。

|CORE-001 精确候选路径|目的|是否当前已获正式写权限|
|---|---|---|
|`include/uim/core.h`|单一公共 C ABI 头文件|否，需逐文件批准|
|`core/CMakeLists.txt`|Core C11 target|否|
|`core/runtime/device.c`|C11 生命周期实现|当前由旧 `core/runtime/**` 覆盖；仍须确认新任务定义授权|
|`core/runtime/device_internal.h`|私有实例结构与内部 helper|当前由旧 `core/runtime/**` 覆盖；仍须确认新任务定义授权|
|`CMakeLists.txt`|登记 Core 与测试子目录|否|
|`tests/core/CMakeLists.txt`|生命周期/ABI测试 targets|否|
|`tests/core/test_device_lifecycle.c`|生命周期及失败注入测试|否|
|`tests/core/test_abi_c.c`|C11 ABI smoke test|否|
|`tests/core/test_abi_cpp.cpp`|C++17 ABI smoke test|否|

授权仅覆盖表内这些文件、CORE-001单批和批准的输入摘要；不包括整个目录通配，不授权CORE-002、产品Provider、HAL、Simulator或其他M0任务。构建入口使用候选命令的 `cmake -S/-B`，不修改 preset；生成目录必须是新建外部临时构建目录，不纳入 Git 写集。任何新增/删除路径须停止并另行申请。

## 拟议命令与断言

TEST-001 中拟议入口当前依赖新增的 CMake target，当前不可运行：

```sh
cmake -S . -B <fresh-build-dir> -DCMAKE_BUILD_TYPE=Debug -DUIM_BUILD_CORE_TESTS=ON
cmake --build <fresh-build-dir> --target test_core_lifecycle test_core_abi_c test_core_abi_cpp
ctest --test-dir <fresh-build-dir> --output-on-failure -R '^core_(lifecycle|abi_c|abi_cpp)$'
```

断言：两个实例各自达到 CREATED/READY/RUNNING/STOPPED；A 销毁后 B 状态不变且可完成销毁；create 每类失败均返回非 OK 且输出句柄为 NULL；每个 init 失败注入点只释放已成功获取资源且恰一次，状态为可销毁 FAILED；READY/CREATED 可销毁，RUNNING 销毁被拒绝且不释放（同步 API 下 STARTING/QUIESCING 不对调用方暴露；不要求公共测试注入中间态）；STOPPED 的重复 stop 幂等，非法状态调用不改变状态；destroy 成功后安全持有句柄变 NULL；C11/C++17 编译、链接及 ABI 尺寸/对齐检查吻合批准值。当前这些仍是验收定义，不代表测试代码已存在。

## 失败条件及停止条件

任何越界文件写入、依赖闭包未批准、候选输入摘要变化、生命周期状态与契约不一致、回收不能证明安全、ASan/UBSan/CTest 失败、独立评审阻断、出现异步回调依赖或请求扩展产品功能时立即停止该批并保存 worktree、命令、日志和差异；不自动重放失败执行。

## 执行、评审与恢复

需独立隔离 Worktree、准确基线和独立构建目录。主 Agent 负责实现集成；独立 Reviewer 不写代码、不自我批准。提交前/PR 前保存 Git 状态、输入 SHA、执行命令、退出码、原始日志 SHA-256 和差异摘要。若会话中断，先核对分支/Worktree、PR 与全部提交/日志，不能仅因 main 缺少文件而重做。该定义只在维护者完成契约/任务/逐文件授权后才能用于开工。
