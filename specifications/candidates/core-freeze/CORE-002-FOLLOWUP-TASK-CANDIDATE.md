# CORE-002 后续任务定义候选

状态：后续任务准备稿；不是本轮可启动任务，不改变现有 `UIM-ENG-CORE-002` 的 CREATED / proposed / BLOCKED_PENDING_DEFINITION 状态。

目标：在 CORE-001 已验收生命周期和 allocator ABI 的基础上，实现每实例固定容量对象池，容量 N 时允许 N 个对象，第 N+1 次明确失败、不破坏现存对象，释放后可复用；将全部内部资源计入 per-instance 总预算，校验尺寸乘加溢出和对齐。

输入依赖：CORE-001 已批准并验收的 ABI/Allocator 版本；MVP-REQ-006 完整内存约束；CONTRACT-001 对象池/资源耗尽条款；TEST-001 P1–P3；具体容量 N 由产品 profile/任务定义提供，不在通用规范任意定值。未完成依赖时保持 BLOCKED。

验收规划：容量 N/N+1、释放复用、溢出拒绝、对齐、分配失败、跨实例预算隔离、释放配对；运行入口须在后续任务中据最终 CMake 定义，不在本文件声称 executable 或 PASS。任务写集、执行时间与 CR-M0-006 授权须另批；不与 CORE-001 合并。
