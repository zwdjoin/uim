# CORE-003 私有安全句柄：实现与恢复证据

批准来源：PR32已合并候选 §2/5/6，当前维护者“合并PR33、恢复研发先CORE003再CORE004”指令。阶段M1 L-A局部例外截至2026-12-16T16:00:00Z或六个产品PR孰先，本PR34交付计2/6。五产品路径为handle_internal.h、handle.c、core/CMakeLists.txt、test_handle.c、tests/core/CMakeLists.txt；正式REQ/TC/YAML/DAG/公共ABI/冻结门禁不改。原任务仍CREATED/proposed/BLOCKED_PENDING_DEFINITION，不伪造调度凭据或正式验收。

源提交fa10bf68e52e8f1ac19429113fb9bcd1a055eebb，基线a2d25cf786136247695536bd5ee0959ead22f350。存储为owner池的一个有界对象，控制块/所有slot计入同一budget；句柄无对象地址，借用对象由调用方保活并外部串行。domain为唯一单调C11 atomic identity allocator，不是设备可变全局状态、认证/持久token。generation MAX退休，所有slot退休EXHAUSTED，否则满FULL；close活动时BUSY；open失败逆序释放。测试注入仅独立编译目标，生产库无hook。

verification.json逐条记录实际命令、源SHA、exit与日志摘要；Debug strict C11/ASan+LeakSanitizer/UBSan根CTest各7/7，含旧生命周期/池及C/C++ ABI。测试覆盖全部批准九项：跨registry、陈旧/复用、非法/重复释放输出清空、generation MAX退休与FULL/EXHAUSTED、domain MAX末值及无泄漏、容量/溢出/精确与少1预算/分配失败和deallocate配对、close BUSY、共享pool预算、CREATED owner destroy BUSY及重建域不同。结构检查通过。独立Reviewer实际复跑三套各7/7并核对日志摘要及生产符号；最终精确Head评审/CI以PR34为权威，不预填结果。实验层代码未改，既有实验测试按输入未受影响复用，远端现有CI仍运行全部规定检查，不重跑全量迁移测试。

PR33已通过普通Merge Commit进入主线a2d25cf（迁移Head为祖先），未使用admin或绕过保护。真实主线/保护基础信息：protected=true，分支接口所见required contexts为空、rules接口[]；详细保护管理接口403，普通合并交由服务器执行门禁，不能声称已读取全部管理配置。

独立新宿主probe仅一次codex exec，exit1：in-process app-server初始化时Read-only file system；模型请求未开始，JSONL为空。项目配置untrusted提示也保留，未改trust或全局目录。自动发现/自动加载仍UNKNOWN，不能把文件存在或独立Agent读取冒充宿主加载。独立Agent显式读取新版Skill成功，实际CLI=0.3.25；deployment-audit CLEAN，progress check VALID/rev4；remote recover exit1/NEEDS_REVALIDATION，识别PR33已合并并对账陈旧摘要；正式门禁/Runner/adapter未获验证。原始stdout/stderr/退出码/摘要在host-recovery/。本批按获批原生执行方式推进，不依赖正式Runner。此记录同步更新必要产品检查点，不扩大工程框架建设。

MAEF111仍开放：14项legacy引用后续变化使用固定e752f34原生reference-review桥接，之后新版0.3.25审计；没有在UIM复制框架能力或维护框架分支。Skill/CLI/工程与部署锁固定0.3.25，正式required_capabilities状态仍unverified。

完成本产品PR的最终评审/CI与普通集成后，下一批仅PR32已批准CORE004的五路径和契约。不可因本组件测试或合并宣布M0/M1/ACCEPTED。当前无产品契约扩大或新增决策。
