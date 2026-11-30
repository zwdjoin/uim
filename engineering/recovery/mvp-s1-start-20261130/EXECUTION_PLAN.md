# S1 首批执行计划候选 v0.2

PROPOSED，所有目标/命令/测试尚待实现，当前NOT_RUN。准确输入为approval_manifest列明原稿、新补充、变更、任务及本计划；批准后执行前核对文件摘要、Git基线、有效期和许可。新基线变化必须先复核兼容，不自动套用旧批准。

## 分工与独占写集

CT作者拥有include/uim_s1.h、根独立CMakeLists.txt及cmake/；Core作者仅core/；SIM作者仅sim/；独立测试作者仅tests/；CLI作者仅cli/。完整相对路径见tasks.json。tests/fixtures黄金数据由独立测试作者维护，不从被测输出生成。共享CMake由CT作者单点集成目标，其他Agent提出接口变更，不争写。每角色只在专属独立worktree改自己范围，主Agent集成；不得复制全目录覆盖。

共同输入为已批准的候选头与02/03语义。CT完成标准：头声明与契约逐项一致，C11/C++17语法探针、目标依赖方向可检查。Core/SIM编码可在CT稳定提交后并行；TEST可据CT先写独立用例，但完整组件执行必须等待Core和SIM实际提交。tasks中的coding_dependencies与validation_dependencies分别表达这一点；旧dependencies用于交付拓扑，不用于绕过测试前提。

## 目标、命令与精确验收

所有命令使用获批专用临时根RUN_ROOT=/tmp/uim-s1-<run-id>，不得指向已有他人目录。拟统一配置命令：cmake -S experiments/mvp-s1 -B "$RUN_ROOT/debug" -DCMAKE_BUILD_TYPE=Debug。目标尚未创建，不把以下命令当成功证据。

|任务|拟build / ctest -R|拟用例及预期|单用例超时|
|---|---|---|---|
|CT|cmake --build "$RUN_ROOT/debug" --target s1_header_c s1_header_cpp；ctest --test-dir "$RUN_ROOT/debug" -R '^s1_header_' --output-on-failure|s1_header_c_compile、s1_header_cpp_compile均退出0，声明一致；不验证产品行为|10秒|
|CORE|--target uim_s1_core s1_component_tests；-R '^s1_core_'|s1_core_discovery(TC02–04/15)原子排序和失败不提交；s1_core_sample(TC05–08)状态/错误/HAL高水位；s1_core_lifecycle(TC09/10/16)借用/隔离/重建；s1_core_no_heap(TC13)依赖及分配拦截。预期均按契约状态和字段断言|10秒|
|SIM|--target uim_s1_sim s1_component_tests；-R '^s1_sim_'|s1_sim_clock_provider验证虚拟时刻/分段取值；s1_sim_event_order(TC17)独立记录(time,index)及预期序列；同刻交换可被检出。TC07 HAL失败序列作为测试替身输入给Core，SIM不重做Core高水位逻辑|10秒|
|TEST组件|--target s1_component_tests；-R '^s1_(core|sim)_'|独立覆盖TC02–10、13、15–17；TC01/11/12/14等CLI范围不得提前PASS；测试作者与实现作者分开|10秒|
|CLI后批|--target uim-s1-cli；-R '^s1_cli_'|s1_cli_golden(TC01/11)、s1_cli_invalid(TC12)、s1_cli_edges(TC14)；三次独立运行逐字黄金值一致，输入错退出3且无stdout，操作错退出2，成功0|10秒|
|最终REVIEW|ctest --test-dir "$RUN_ROOT/debug" -R '^s1_' --output-on-failure|每个TC01–17映射实际测试名、准确实现SHA、真实退出码和日志；缺测试/NOT_RUN不算通过|整体10分钟|

表中build为同一命令前缀cmake --build，ctest为同一命令前缀ctest --test-dir；执行记录必须保存展开后的完整命令，不能只写简称。CMake链接方向：core不链接sim/CLI/JSON；sim可以依赖候选头；CLI组合core与sim。CT作者只根据稳定接口注册测试目标，不修改独立测试预期。

Sanitizer在RUN_ROOT/asan和RUN_ROOT/ubsan分别配置、构建、运行同一组件/CLI测试，不混对象；平台不支持时记录NOT_RUN并阻塞要求该证据的完成判断，不能自动豁免。macOS为首批目标，Linux未执行明确NOT_RUN，不声称双平台验收。

## 集成、评审、证据和停止

主Agent依次集成CT稳定SHA→Core/SIM/独立组件tests→组件回归→CLI依赖许可批准→CLI与独立黄金测试→Sanitizer→独立Reviewer。首批只批准组件时，S1-COMP-REVIEW-06A仅依赖CORE/SIM/TEST，独立Reviewer评审后交付组件PR及剩余CLI阻塞，不称S1最终完成。

每次测试绑定准确实现SHA及干净实现工作树；证据随后单独提交。每任务报告在engineering/reports/mvp-s1-start-20261130/runs/<run-id>/<task-id>/，角色单写自身子目录。保存base/实现SHA、输入/黄金摘要、工具链版本、命令、退出码、stdout/stderr、失败复现、变更路径、未运行项、下一步。旧失败不覆盖，复跑新run-id。

独立Reviewer不得是该任务代码作者，审核稳定base/head和测试预期；发现阻断回原作者修复，再以新SHA重验。没有评审意见不等PASS，只有显式覆盖结论才可标记评审完成；不签ACCEPTED。

采用现有development.yaml候选上限作为本批提案：同一问题最多5轮修复或单任务60分钟孰先，超限停止相关任务保留证据，其他无依赖工作可继续。测试超时本轮计FAIL，不伪装Core错误。批准过期、用户撤销、范围/契约/许可变化、未知外部结果、不能满足独立评审均停止，不自动扩围或降低阈值。

## 依赖收据语义澄清

任务dependencies是完成关系DAG；coding_dependencies只要求指定任务提供稳定接口/源码产物SHA，不等待该任务的整体验收；validation_dependencies仅要求指定实现产物SHA可用。产物收据含task_id、路径、commit、提供者、接口版本和未完成项，不授予DONE。CT无自依赖；Core/SIM不以TEST任务完成作前置；TEST先编码，拿到Core/SIM准确实现SHA后统一构建/运行组件测试。COMP-REVIEW须等待Core/SIM实现交付和TEST实际运行收据，故不存在Core→TEST→Core的任务完成等待环。所有运行结果仍绑定被测实现SHA。
