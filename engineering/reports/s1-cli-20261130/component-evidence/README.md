# S1首批组件真实开发交付

批准：APPROVAL-S1-20261130-001，来源用户明确“批准合入并开始G1-G5任务”；PR4已合入ad2fd7c。限定首批CT/CORE/SIM/TEST/COMP-REVIEW，原生Codex文件协作例外，无正式lease/fencing、状态DB或ACCEPTED。

## 真实协作与稳定实现

主集成Agent /root/s1_components_delivery负责CT和SIM；独立Core作者/root/s1_components_delivery/core在专属worktree，仅core/；独立测试作者/root/s1_components_delivery/tests在另worktree，仅tests/；root非代码作者负责最终稳定SHA审查。CT51ebae5先稳定头，Core76a537a、SIMafbbb3c、独立测试9acc6ad/8e6d8a2/507d6da/ad6b640按独占写集集成。最终被测实现7b44b24（完整SHA见verification JSON）。测试预期按契约设计，不从被测输出生成。

## 验证结果

准确7b44b24的干净实现工作树，debug、ASan、UBSan各11/11 CTest通过，configure/build/ctest均exit0。11是CTest执行项数量，不等17项S1场景已全部完成。环境与完整命令见environment.json、verification-command.txt及verification-7b44b24.json。ASan启用stack-use-after-return；UBSan halt_on_error=1。macOS LeakSanitizer不支持，未宣称泄漏检测通过。Linux本轮NOT_RUN。

组件覆盖：TC02空发现、TC03枚举无效/容量、TC04失败原子与重试、TC05读错误、TC06状态/参数、TC07/08时钟高水位、TC09双实例隔离、TC10初始化边界、TC13Core无OS/heap依赖等价审计、TC15排序容量/归零/副本、TC16回调表及生命周期、TC17可观察事件索引顺序。真实Runtime与Core组合采样另有独立组件用例。TC01/11/12/14涉及CLI仍NOT_RUN；CLI及JSON依赖未批准，不称完整S1验收。

TC13采用C11Core固定上下文/有界栈源码检查和完整静态链接未定义符号白名单（memcpy/memset/memmove/stack保护/编译器sanitizer hooks）；不声称动态分配拦截或安全沙盒。宿主测试允许malloc作为契约规定的未定类型存储，Core自身不分配。

现有bootstrap validate/context及M0八项单元测试exit0，见bootstrap-checks.json和原始输出；不因此关闭现有规范/冻结/产品验收阻塞。

## 原始失败与修复证据

1. 首轮构建/tmp别名与worktree同名导致根debug产物，已确认归属后完整移至获批debug子目录保留，最终输出真实路径在worktree外。见OUTPUT_PATH_INCIDENT.md；未修改.gitignore掩盖。
2. 独立测试作者批量编辑误伤析构导致构建失败，修正后通过；first-build-error与fixed日志保存，不把构建失败后的NOT_RUN当产品结果。
3. 首轮ASan显式detect_leaks=1在macOS不支持，启动abort。保留967a82c三配置原件；按平台移除不支持选项后对最终7b44b24全套通过，未减弱ASan/UBSan要求或删除断言。

## 交接与边界

源码仅experiments/mvp-s1的include/core/sim/tests和独立CMake；原公共头、根构建、CI、AGENTS/config、任务、工程锁/adapter、源规范与M0/M1状态保持。scope.json记录Git差异。批准原稿/候选摘要清单未改，授权另记录。

当前下一步独立评审及组件PR供用户审查，不自动合并。若评审有阻断，回原作者限定修复，重新绑定SHA验证；CLI下一阶段须先明确依赖许可/版本/离线方案再获批准。组件通过不等M0/M1或百节点MVP通过。
