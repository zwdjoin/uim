# 首批S1组件独立实现评审

评审者/root，非CT/Core/SIM/组件测试实现作者；原生实例分离不等权限/凭据隔离。准确稳定实现7b44b24792d755e838dd2e6ce07bde19fec4f697，比较用户批准后的main ad2fd7c061f1aa3066adac126c83b3769320da9d。批准源为用户明确“批准合入并开始G1-G5任务”，范围依APPROVAL_RECORD，不给CLI或正式M0验收扩权。

## 审查结论

未发现阻断首批组件PR交付的实现问题。仅支持批准范围内组件实现与验证报告交付；不是完整S1、M0/M1、公共ABI或生产验收，不签ACCEPTED，不授权自动合并本产品PR。

## 实际审阅与证据

- 逐项对照批准原稿03的头文件声明与v0.2：uim_s1_命名空间、uint64测试域、同步借用回调、固定容量4、调用者存储；未替换公共include/uim或Schema。
- core/core.c:17–37：init先验证参数/容量/版本/回调，失败句柄NULL，复制回调表，固定上下文无堆分配。
- core/core.c:40–80：枚举count→ID/重复→type检查，临时数组排序后一次提交Manifest；失败不提交，再次发现拒绝。零项及未使用槽按字段置零，不把padding当语义。
- core/core.c:83–102：参数/状态/能力顺序；HAL成功时间先更新高水位，即使Provider失败也拒绝回退；错误不写公开sample对象。
- sim/runtime.cpp：首点0和严格时序、分段常量、按(time,index)稳定排序；Host可用vector，不被称为Core堆依赖；真实Core只经HAL/Provider读取局部事实。
- tests/component.cpp及boundaries.cpp：独立测试预期含精确能力ID集合[2,3,4,11]、count0/1/4、错误回调计数、字段级样本/清单不变、HAL失败与回退、销毁重建/双实例、真实Core/SIM组合和事件index序列。
- tests/no_heap.cmake以Core库未定义符号白名单审计memcpy/memset/memmove、编译器stack guard及sanitizer hooks，结合单文件源码/链接依赖检查，是本范围的结构等价审计，不是对任意恶意回调/OS的运行沙盒证明。
- 已独立读取verification-7b44b24.json和debug/asan/ubsan ctest原始输出：各11/11通过、命令退出0。直接核对三配置生成flags.make含C11及对应-fsanitize=address/undefined，不把普通debug输出冒充sanitizer。此Reviewer没有重跑测试，运行事实由独立测试作者/集成执行者的准确SHA原始证据支持。
- Git保护路径差异检查exit0：根AGENTS/.codex、正式tasks、framework.lock/adapter、规范/公共头/Schema、根CMake/CI没有被本批修改。

## 审查过程改进

初读建议强化全字段保持、精确能力ID、真实Core/SIM组合及依赖白名单；测试作者在独立分支补齐。重复边界binary被拆为独立errors/sim/integrated入口，避免把重复运行计成独立场景。最终11个CTest不等于17个S1场景全通过。

## 限制与未关闭范围

CLI相关TC01/11/12/14以及JSON依赖仍未执行，S1最终验收未完成。Linux本批NOT_RUN。macOS LeakSanitizer不支持，不能声称泄漏检测通过；ASan地址检查和UBSan分别按其配置记录。首轮错误启用detect_leaks导致工具启动失败、以及/tmp别名输出路径偏离均须保留原始日志与处置，不算产品缺陷修复或隐藏输出。下一步仅依本批组件PR审核；后续CLI需精确依赖许可决定后另推进。
