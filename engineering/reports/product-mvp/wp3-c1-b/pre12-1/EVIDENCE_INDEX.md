# PRE12.1 证据索引

全部相对本目录。原始文件在 `evidence/`，`SHA256SUMS` 覆盖本目录内报告和证据；本地 ELF、map、CMakeCache 另由 `BUILD_ARTIFACTS.sha256` 列明是构建产物。

| 证据 | 内容与用途 |
|---|---|
| `evidence/baseline-traceoff-r1..r3/` | 原始 A/B UART、runner、Robot XML；Trace OFF 复现 |
| `evidence/baseline-traceon-r1..r3/` | 同配置 Trace ON 复现 |
| `evidence/baseline-final-exact-traceoff/` | 恢复精确基线工具源后的 OFF 原始最终 run |
| `evidence/baseline-final-exact-traceon/` | 同一精确基线的 ON 原始最终 run |
| `evidence/timer-shutdown-standin/`, `timer-model-no-start/`, `timer-model-delay-only/`, `timer-model-state/`, `timer-pi-lifecycle/`, `timer-pi-events/`, `timer-restart-count-diagnostic/` | Timer/PPI/HAL 假设拆分实验原始日志；均非正式基线 |
| `evidence/timer-start-override-success/` 与 `...repeat2/` | 两个独立 diagnostic-only Timer stand-in + copied HAL START/延迟正向运行；不是产品修复/硬件验收 |
| `evidence/factor-baseline-timer-delay-only/`, `factor-baseline-timer-start-delay/`, `factor-baseline-timer-start-only/` | baseline Timer + copied HAL delay-only、START+delay、START-only 三个有效 A/B 反向对照；Robot 6.1 XML/UART/runner、ELF/map/config/cache、HAL patch 都保存 |
| `evidence/factor-timer-standin-start-only/` | 临时 Timer stand-in + copied HAL START/no-delay A/B 反向对照、Renode build log、Robot 6.1/XML、ELF/map/config/cache、Timer patch；用于补齐 stand-in 下 START/delay 对照 |
| `evidence/renode-timer-diagnostic-only.patch` | 临时 Timer model diagnostic patch。已反向应用；其用途是记录判别条件，不代表修改后模拟器是基线 |
| `evidence/nordic-hal-diagnostic-only.patch` | copied HAL probe 差异。仅 copied build HAL；官方 HAL checkout 未改 |
| `evidence/build-artifacts/` | 四个 OFF/ON A/B ELF、map、CMakeCache 与 Zephyr config。适用性及哈希见 `BUILD_ARTIFACTS.sha256` |
| `../pre12/ROOT_CAUSE_REPORT.md`, `../pre12/EXPERIMENT_PLAN.md` | 历史 PRE12 结论/计划；PRE12.1 增量追踪，不覆盖历史 |
| `../pre11/MAC_ACK_DIAGNOSTICS.md` 与其日志 | FRAG1 NO_ACK、Trace 完整性及原始分片行为来源 |

环境锁定：UIM main baseline `f18458174fe6a67eb1971c1abcc0fe604eb14b92`；PRE12 HEAD `9982e84f4a65dad27c75853fcc003c4144140c25`；Zephyr `36940db938a8f4a1e919496793ed439850a221c2`；HAL `ab5cb2e2faeb1edfad7a25286dcb513929ae55da`；Renode Host `cfd6808b2a242d72e7adde457aaf6332ce9190ef`；Infrastructure `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`。

所有临时 Renode source changes 在试验后恢复；原始 source SHA `e901e097dc640cb2f746b43226af9e09373c56ec43d5ce6bcbc28eb3e51c41f8`，Infrastructure.dll SHA `193994a2402e25fe7dd744b9a97fce261fa5d0e7c15fea805a897decb5161f42`。主仓库原工作树未修改。


## 外部工具树来源状态

Renode Host checkout `cfd6808b2a242d72e7adde457aaf6332ce9190ef` 的 `src/Infrastructure` gitlink 是 `43995ff3c32267466c893e41aabc492bfed0600b`，实验实际子模块 HEAD 为 `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`，因此 Host 父工作树 `git status` 显示 `M src/Infrastructure`；子模块本身 clean。使用的 Timer.cs 与 DLL 字节 SHA 分别为 `e901e097dc640cb2f746b43226af9e09373c56ec43d5ce6bcbc28eb3e51c41f8` 和 `193994a2402e25fe7dd744b9a97fce261fa5d0e7c15fea805a897decb5161f42`。源码临时 patch 已反向应用。该工具树并非 clean parent checkout，报告没有将其冒充 clean。
