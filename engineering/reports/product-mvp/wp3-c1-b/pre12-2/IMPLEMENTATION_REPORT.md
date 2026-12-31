# PRE12.2 实施报告

## 当前结论

软件修复阶段 **PARTIAL**。HAL 源码生命周期检查通过，TEMP 专项与工作队列测试通过。仅使用两项修复及其正常配置时，512 B 和 1080 B 双节点交付仍失败。原始 HAL 的大包 ACK 闭环尚未通过。真实 nRF52840 为 BLOCKED_EXTERNAL_DEPENDENCY，UIM 产品通信验收为 PARTIAL。PRE10 未启动。

## 基线与隔离

UIM 远端 main 为 f18458174fe6a67eb1971c1abcc0fe604eb14b92。PRE12.1 HEAD 31784df91cc6967eb2a8ae325e9c9cc3b80f0bbd 未进入 main。原调查工作树保留未跟踪的 model-causality 证据。主工作区原有修改和所有已有工作树均保留。验证分支 test/wp3-c1-b-pre12-2-validation 从 PRE12.1 HEAD 创建，仅新增报告与测试工具。

两个修复工作包分别保存在项目内独立工作树。HAL 分支 fix/wp3-c1-b-pre12-2-nordic-hal 的 HEAD 为 8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa。TEMP Infrastructure 分支 fix/wp3-c1-b-pre12-2-renode-temp 的 HEAD 为 902f64c335b78f3b6369d99ea79cf08047ce1009。Host 映射分支 fix/wp3-c1-b-pre12-2-renode-temp-host 的 HEAD 为 02d3260b11c3ee686d1cf71d1e1879f9ca38e9d3。Host 的 gitlink 指向本地 Infrastructure 提交，尚未发布。

Zephyr 36940db938a8f4a1e919496793ed439850a221c2，原 Nordic HAL ab5cb2e2faeb1edfad7a25286dcb513929ae55da，原 Renode Host cfd6808b2a242d72e7adde457aaf6332ce9190ef，Infrastructure cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9。原 Host gitlink 为 43995ff3c32267466c893e41aabc492bfed0600b，与实际 Infrastructure 不同。正式工具链未覆盖。使用 Zephyr 3.7.0、SDK 0.17.4、west 1.3.0，未升级依赖。

## 交付边界

HAL 和 TEMP 是可分别回滚的本地提交。验证使用隔离构建和运行目录。额外的 S34 模型与 ACK 观察补丁只用于解释失败，未进入两个正式工作包。UIM 产品、Core API、Wire Format、Zephyr 和 Nordic HAL 原工作区均未修改。未推送、创建 PR 或合并 main。
