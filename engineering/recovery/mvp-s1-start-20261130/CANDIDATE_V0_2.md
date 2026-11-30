# S1 开工依据 v0.2 候选补充

PROPOSED / RECONSTRUCTED / 未批准。四份originals逐字保留；本补充仅在明确批准后与原稿共同构成S1限定依据，冲突时以本补充的具体条款为候选优先版本。不替换公共ABI或完整SPEC-002。

## 来源与范围

原稿中UIM_Requirements_Design_Recovery_v0.1.0.md及REC-REQ映射未在main定位，不作为实现依据，也不猜测MVP-REQ编号。S1-REQ-01至08作为本轮明确提出的新候选需求，追溯到originals/02第2节；总体约束仅参考main CONTEXT.md第8–13行及AGENTS.md，均不作为完整原文。128位既有候选身份与S1非零uint64、同步HAL与未来异步HAL、精简Manifest与六维状态均属G2/G3明确待批偏离。

范围仍为一个真实C11 Core、C++17虚拟运行时、温度Provider和CLI；双实例只验证隔离。无网络、真实硬件、授权执行器、能耗、Studio或百节点验收。首次可批准实施批次仅CT/CORE/SIM/独立组件测试；CLI的JSON依赖尚未选定，因此CLI任务保持依赖决策阻塞。

## CLI精确输入补充

所有顶层字段scenario_version/device_id/capabilities/temperature_points/samples_ns必需且仅此五项。scenario_version须JSON整数1；拒绝bool、浮点和null。所有对象拒绝重复键、未知或缺失字段；输入须有效UTF-8且无BOM，单个JSON对象后只允许JSON空白。候选文件上限1MiB，超限退出3（本轮新增宿主输入资源上限提案）。uint64只接受ASCII规范十进制字符串，ID非零；不接受正号、空白或前导零。类型整数不得用bool/浮点代替。

CLI capabilities恰为[{capability_id:"11",type:1}]，拒绝空数组、多项或其他ID；组件API仍支持0–4项，组件边界测试不扩展CLI。temperature_points必需且1–1024项，首时刻0、严格递增，温度int32；samples_ns必需且0–1024项、非递减，空samples只输出Manifest。同刻事件保持输入index顺序。

无效输入退出3、无stdout、不创建Core或调用Provider。无效输入的具体诊断文本不冻结。合法操作失败退出2且输出原稿03规定error JSONL。成功输出保持原稿03逐字字段顺序和LF。

## 生命周期与验证补充

活实例storage重复init是调用者违约，不要求可检测；deinit后可用同一合法storage重新init，必须验证清空旧Manifest/时间高水位。回调表被复制、user借用到deinit，原稿03内存/对齐/不重叠约束保持。

新增S1-TC-15：组件enumerate返回乱序4项，输出排序且恰4项；另用count=1及count=0场景验证所有未用槽字段为0；修改查询副本后再查询内部不变。S1-TC-16：回调表离开作用域后执行仍成功；销毁重建不继承旧状态。S1-TC-17：运行时以测试专用callback记录(time,index)序列，与独立预期比较，禁止用同刻相同JSONL充当保序证明。trace仅测试接口，不扩公开JSONL。

TC-01至14沿用原稿且受CLI子集补充约束。TC-02/03/04/09/10/15/16为组件用例；CLI无效范围由TC-12覆盖。测试预期不得由实现生成，所有产品测试/编译/ASan/UBSan当前NOT_RUN。

## 依赖与输出

main没有可确认的C++ JSON库。本候选不批准引入新依赖、不要求手写不完整解析器。CLI之前必须单独提交依赖决策，固定版本/来源摘要/许可证/离线获取方式及重复键和数值严格验证方案，经明确批准后才执行CLI；CT/CORE/SIM可独立推进。

Git写集仅experiments/mvp-s1/**、engineering/recovery/mvp-s1-start-20261130/**、engineering/reports/mvp-s1-start-20261130/**。构建输出使用执行前记录的专用外部临时根/tmp/uim-s1-<run-id>/{debug,asan,ubsan}，各配置隔离，不复用他人目录；运行授权须明确覆盖该非Git输出。不使用原稿build/mvp-s1路径。拟命令cmake -S experiments/mvp-s1 -B <run-root>/debug，build/ctest均显式该目录；尚未执行。
