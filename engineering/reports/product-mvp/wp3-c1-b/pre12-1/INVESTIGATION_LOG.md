# PRE12.1 调查日志

基线：UIM main `f18458174fe6a67eb1971c1abcc0fe604eb14b92`；PRE12 本地 HEAD `9982e84f4a65dad27c75853fcc003c4144140c25`；Zephyr v3.7.0 `36940db938a8f4a1e919496793ed439850a221c2`；Nordic HAL `ab5cb2e2faeb1edfad7a25286dcb513929ae55da`；Renode Host `cfd6808b2a242d72e7adde457aaf6332ce9190ef`；Infrastructure `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`。

| 轮次 | 假设/唯一主要变量 | 观测与结论 | 证据 |
|---|---|---|---|
| 0 | PRE11 arm false 可能是瞬态 | Trace OFF/ON 各 3 次重复，结果均复现；应用 Core/UDP done 不代表 ACK 成功 | `evidence/baseline-traceoff-r*`, `baseline-traceon-r*` |
| 1 | 精确最终基线可重复 | 恢复最初 Renode/HAL 诊断源后，OFF/ON 再各运行；RADIO DISABLED、TXREADY=0、false 分支，Timer 超过 CC1 目标 | `evidence/baseline-final-exact-traceoff`, `...traceon` |
| 2 | Trace 插桩是故障必要条件 | 同配置 OFF 和 ON 同样失败；必要条件假设被排除。代码大小/RAM有差异，不能断言无时序影响 | 精确 baseline 目录及 BUILD_ARTIFACTS.sha256 |
| 3 | Timer stand-in 是否足够 | baseline Timer 与 Timer stand-in 的对照显示 Timer 单独不充分；组合因素另见轮次 6–7 | `evidence/timer-model-no-start` |
| 4 | 只需 STOP+CLEAR | copied HAL STOP+CLEAR 后计数下降但 arm 仍 false；排除单一清零/暂停足够 | `evidence/timer-pi-lifecycle` |
| 5 | 模型缺 SHUTDOWN/SHORTS/共享计数器语义 | 源码 register map 缺 task/shortcut，基线读 SHORTS=0；共享 CC 与独立 ComparingTimer 差异符合事件复发证据 | `evidence/renode-timer-diagnostic-only.patch`; 原始模型源码在已锁定 Renode checkout |
| 6 | Timer stand-in 是否在固定 HAL START+delay 下改变结果 | baseline Timer + START+delay false；Timer stand-in + START+delay 两次 A/B 正向。支持模型/HAL 交互，不证明模型单独充分 | `evidence/factor-baseline-timer-start-delay`, `evidence/timer-start-override-success`, `...repeat2` |
| 7 | 完成 2×2×2 因素矩阵 | baseline Timer 的 delay-only、START-only、START+delay 全 false；Timer stand-in 的 no-factor、delay-only、START-only false，START+delay 两次正向。Timer 与 HAL 调度有交互，但临时 stand-in 不是完整规范实现 | `evidence/factor-baseline-timer-delay-only`, `factor-baseline-timer-start-only`, `factor-timer-standin-start-only`, `timer-model-delay-only`, `timer-start-override-success` |
| 8 | NO_ACK 是否使后续分片继续 | PRE11 记录 FRAG1 NO_ACK；Zephyr 同步循环返回错误，下一分片生成调用未到达。解释没有 FRAGN；其他 ACK 条件下 FRAGN 尚未验证 | PRE11 报告及日志，见 EVIDENCE_INDEX |

未重复无信息增益的测试。独立 Review PASS，绑定结果见 `REVIEW.md`。实板验证由于无双节点射频设备和对应授权不可执行；这是剩余阻塞，不以更多 Renode 重复替代。
