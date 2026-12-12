# CORE-004 私有有界事件队列：交付与恢复证据

来源：PR32已批准 §3/5/6及维护者本轮“合并迁移、恢复CORE003再CORE004”指令。CORE003已由PR34普通Merge Commit合入main 072174fd8062cd11a82b001c515d66410fb801f3，主线CI成功；本批基于该main，产品源e5dfa76bc43aa153c46adf9f406fe8c36a54adb1。PR35为本批交付及实时集成状态入口。阶段M1 L-A截止2026-12-16T16:00:00Z或六产品PR孰先，当前交付3/6，不续期。

产品仅五路径：event_queue_internal.h、event_queue.c、core/CMakeLists.txt、tests/core/test_event_queue.c、tests/core/CMakeLists.txt。Queue为外部串行FIFO，固定capacity/max_payload、字节值拷贝，不保留调用方buffer指针，不接入Runtime/Poll/Timer/Operation/DES/HAL。checked控制块/slot/对齐和实际pool元数据计入既有owner统一预算；push/pop不分配；索引条件回环避免head+count溢出。sequence初始1，最大值只接受一次，其后有效push返回EXHAUSTED（即使该队列仍满），所有失败不消耗sequence。too-small描述并保留队首；EMPTY允许可选输出，若存在则清零且不写buffer。非空pop要求metadata和required输出，不合法不消费。非空close BUSY；空但未关闭的queue仍持有pool对象，阻止Core销毁。Core停止不自动清空，STOPPED可排空/close再destroy。

verification.json记录主Agent实际命令/源SHA/退出码/日志摘要；严格C11 Debug、ASan+LeakSanitizer、UBSan根CTest各8/8，包含已有Core生命周期/内存池/句柄及C/C++ ABI。结构检查通过；生产archive无任何handle/queue测试注入符号。测试逐项覆盖批准8类：Q/Q+1与多轮环形FIFO；成功sequence连续、invalid/full/超长不耗号；0/P/P+1与NULL组合；push后修改/释放输入副本；too-small多次重试保留事件及EMPTY输出；close BUSY/无每事件分配；乘加/对齐/底层pool元数据溢出、精确/少1预算、失败/错位分配及deallocate配对；共享pool预算/关闭只还自身bytes、双实例、MAX-1/MAX/EXHAUSTED；RUNNING destroy INVALID_STATE及STOPPED destroy BUSY后排空关闭、预算恢复。

独立早期审查发现两个契约偏差（MAX耗尽仍满时返回FULL、EMPTY未允许空输出），作者先补断言对旧未提交实现运行，真实exit8日志保存在author-attempts/review-regression-failure.log，再修复并重跑三种构建各8/8；失败未覆盖为成功。作者源文件SHA、命令与每次log摘要见author-attempts/verification.json及final-runs.json。首次/失败运行属于提交前工作树，不能冒称其使用修复后的产品源提交。主verification绑定最终e5dfa76，独立Reviewer与远端最终Head CI以PR35评论/Checks为权威；不预填未来评审、合并或验收。

正式REQ/TC、任务YAML/DAG、GATE-M0/M1/L-C、公共ABI及未验收状态不变；只交付可运行私有原语。原任务仍CREATED/proposed/BLOCKED_PENDING_DEFINITION，局部L-B不删GATE-M0依赖、不伪造lease/revision/fencing，不将组件测试/合并标ACCEPTED。后续CORE005 Timer与CORE006 Operation虽可复用本原语，具体契约、路径及实施范围尚需独立批准；本次授权不自动扩大到它们。

迁移PR33已进入主线a2d25cf，CORE003 PR34已进入072174f，均普通合并且未使用admin/force/bypass。保留MAEF0.3.25固定源码5d1192fa与111兼容限制：旧14引用清单变更仍用e752f34原生reference-review桥接；不在UIM重复通用能力。已有新宿主probe及真实CLI证据复用core-003/host-recovery，不重复全量迁移测试：新宿主只读文件系统初始化失败，自动发现/加载UNKNOWN；独立Agent显式读取成功，CLI/锁0.3.25，正式Runner/adapter未验证。旧progress检查点合并前状态由live GitHub对账，源码提交与证据提交分开，不伪造未来head/merge SHA。最终合并后的恢复结果保存在PR35评论，避免仅为复制GitHub状态新增管理PR。
