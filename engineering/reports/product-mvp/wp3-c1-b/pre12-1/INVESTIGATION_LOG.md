# PRE12.1 调查日志

基线：UIM main `f18458174fe6a67eb1971c1abcc0fe604eb14b92`；PRE12 本地 HEAD `9982e84f4a65dad27c75853fcc003c4144140c25`；Zephyr v3.7.0 `36940db938a8f4a1e919496793ed439850a221c2`；Nordic HAL `ab5cb2e2faeb1edfad7a25286dcb513929ae55da`；Renode Host `cfd6808b2a242d72e7adde457aaf6332ce9190ef`；Infrastructure `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`。

| 轮次 | 假设/唯一主要变量 | 观测与结论 | 证据 |
|---|---|---|---|
| 0 | PRE11 arm false 可能是瞬态 | Trace OFF/ON 各 3 次重复，结果均复现；应用 Core/UDP done 不代表 ACK 成功 | `evidence/baseline-traceoff-r*`, `baseline-traceon-r*` |
| 1 | 精确最终基线可重复 | 恢复最初 Renode/HAL 诊断源后，OFF/ON 再各运行；RADIO DISABLED、TXREADY=0、false 分支，Timer 超过 CC1 目标 | `evidence/baseline-final-exact-traceoff`, `...traceon` |
| 2 | Trace 插桩是故障必要条件 | 同配置 OFF 和 ON 同样失败；必要条件假设被排除。代码大小/RAM有差异，不能断言无时序影响 | 精确 baseline 目录及 BUILD_ARTIFACTS.sha256 |
| 3 | 只需额外 START | 原始 Renode + copied-HAL START 干预仍 false；排除单一 START 足够解释 | `evidence/timer-model-no-start` |
| 4 | 只需 STOP+CLEAR | copied HAL STOP+CLEAR 后计数下降但 arm 仍 false；排除单一清零/暂停足够 | `evidence/timer-pi-lifecycle` |
| 5 | 模型缺 SHUTDOWN/SHORTS/共享计数器语义 | 源码 register map 缺 task/shortcut，基线读 SHORTS=0；共享 CC 与独立 ComparingTimer 差异符合事件复发证据 | `evidence/renode-timer-diagnostic-only.patch`; 原始模型源码在已锁定 Renode checkout |
| 6 | Timer lifecycle 语义干预是否改变预测状态 | 隔离 Timer stand-in 加 copied-HAL START/延迟，两个独立运行双方出现 arm true/TX start/TX complete/peer ACK RX complete。仅 Renode 诊断判别，不是正式模型或产品修复 | `evidence/timer-start-override-success`, `...repeat2` |
| 7 | NO_ACK 是否使后续分片继续 | PRE11 记录 FRAG1 NO_ACK；Zephyr 同步循环返回错误，下一分片生成调用未到达。解释没有 FRAGN；其他 ACK 条件下 FRAGN 尚未验证 | PRE11 报告及日志，见 EVIDENCE_INDEX |

未重复无信息增益的测试。独立 Review 尚待绑定最终报告提交。实板验证由于无双节点射频设备和对应授权不可执行；这是剩余阻塞，不以更多 Renode 重复替代。
