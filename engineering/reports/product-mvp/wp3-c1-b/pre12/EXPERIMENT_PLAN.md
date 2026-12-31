# PRE12 最小判别实验计划

本计划不包含产品修复或额外 retry。PRE11 已有重复实验足以定位 Renode 插桩运行的 proximate failure；以下实验只用于区分尚未排除的解释。最多四组，先执行前两组；真实硬件组在可用硬件前保持 BLOCKED。

## E1：同一 Renode 模型下 trace ON/OFF 对照

- **验证**：H7 插桩时序是否导致 ACK arm 失效。
- **唯一变量**：C1B_TRACE ON 与 OFF。固定 A/B 地址/PAN/channel、目标帧 56 B、固件产品配置、Renode 模型/Host、脚本及运行顺序。复用已保存 ON/OFF ELF，运行前核对 ELF SHA。
- **观测**：使用 Renode 外部 peripheral/event watch 记录 `NRF_RADIO` TXEN/STATE/TXREADY/END/DISABLED 与相关 TIMER/PPI 事件；不加 guest-side wrapper，不写模型寄存器。先验证 watch 不推进 virtual time、不改变 peripheral 状态。
- **结果 A**：OFF 的 ACK 成功而 ON arm false：支持 instrumentation 时序影响；不能据此验证实体硬件。
- **结果 B**：ON/OFF 都在同一 PPI/TIMER 状态失败：降低 H7 可能性，支持 Renode/HAL 时序组合问题。
- **结果 C**：都成功：PRE11 failure 无法稳定复现；需保持 root cause 未确认。
- **当前状态**：56 B OFF 已有应用 `done=1`，但缺 ACK 观测；该历史运行不能判定 A/B。需要补充无 guest 插桩外部 ACK 观测。

## E2：Renode 外部观察 ACK arm 的 Timer/PPI 判据

- **验证**：H1 具体 false branch 与 H4 模型事件顺序。
- **唯一变量**：目标运行的观测方式（不变更 ELF、HAL、网络参数或模型行为）。固定一个 56 B unicast ACK-request frame；使用无 guest 写入的 trace/watch，记录 ACK arm 前后的 TIMER CC0/CC1/CC3、PPI ACK channel enable/event/task、RADIO STATE/TXREADY 及虚拟时间。
- **观测点**：HAL `nrf_802154_trx_transmit_ack()` 入/出与 `TXRU/TXREADY`；不能用打断式 GDB breakpoint 代替无暂停观测，因为暂停会改 turnaround timing。
- **结果 A**：Timer compare 已过期、PPI task 未触发，确认 missed deadline 表象；用 E1 判断是 ON-only 还是 ON/OFF 都发生。
- **结果 B**：PPI 已触发/READY 已出现但 HAL 仍返回 false，需继续查 RADIO model register state mapping；不得据此改生产 HAL。
- **结果 C**：观测工具需暂停或改变虚拟时序：实验无效，保留 UNKNOWN，不升级为 root cause。

## E3：隔离验证 FRAGN 编码与 offset（非无线）

- **验证**：H5 是否存在独立的 FRAGN construction bug。
- **唯一变量**：test-only fragment harness 中首片 radio-send completion 返回值：success 与 failure。固定同一 Zephyr v3.7.0 `net_pkt` 输入（size 560/1128）、ll header length、authtag length、fragment buffer capacity。
- **观测点**：每次 `ieee802154_6lo_fragment()` 的调用次数、dispatch、size、tag、offset、payload range；测试 radio callback 记录首片返回。
- **结果 A**：首片成功后第二次调用生成 FRAGN，offset/size/tag 合规，首片失败时无第二次调用：支持当前控制流结论，降低独立算法问题优先级；不证明真实无线重组。
- **结果 B**：首片成功仍不生成 FRAGN 或字段不连续：支持独立 fragment defect，单独形成文件级修复申请。
- **约束**：只在临时测试 harness 中 mock completion，不修改 Zephyr 产品源码或 ACK/CSMA/6LoWPAN 行为；单测结果不记为无线通过。

## E4：真实 nRF52840 双节点 RF 对照（当前 BLOCKED）

- **验证**：H4/H7 与真实硬件实现问题之间的边界。
- **唯一变量**：保持两节点固件、channel/PAN/address/ACK/CSMA 参数不变，只使用已确认的可重复固件配置；优先用 trace-off firmware，并通过外部逻辑分析/GPIOTE/Radio event trace 观察，不改 HAL 流程。
- **观测点**：RX END 到 ACK PPI/TXEN、TXREADY、PHYEND、发送端 ACK RX/DSN match；记录原始硬件事件与固件 SHA。
- **结果 A**：trace-off 硬件 ACK 成功：Renode/插桩路径问题优先；仍需重跑大包验证 FRAGN。
- **结果 B**：硬件也未 ACK，且观测到相同 PPI deadline failure：支持硬件 HAL timing 根因，方可另行请求最小修复授权。
- **当前限制**：此前无实体 nRF52840 双节点 RF 证据；未发现本轮可用硬件依据。不得以 Renode 结果替代此实验。
