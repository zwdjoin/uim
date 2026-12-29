# 功耗估算与限制

本轮没有功耗仪实测。调度器统计是 Renode 虚拟时间下的运行与 idle 线程时间，不能证明芯片进入了何种物理睡眠。Zephyr tickless 和 RTC 可唤醒空闲 CPU，RADIO 接收仍可能持续耗电。观察到的 timer announcement 次数只覆盖内核计时通知，不等同于全部硬件中断或 CPU 唤醒次数。

估算参考 Nordic nRF52840 规格的典型值，均依赖实际供电和时钟条件。

| 状态 | 典型电流 |
|---|---:|
| CPU 从 Flash 运行 CoreMark，HFXO，DC/DC | 3.3 mA |
| 802.15.4 TX，0 dBm，HFXO，DC/DC | 6.40 mA |
| 802.15.4 RX，HFXO，DC/DC | 6.53 mA |
| System ON，RAM 保留，RTC LFRC | 3.16 µA |

来源 [CPU](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/_tmp/nrf52840/autodita/current/parameters.i_cpu.html)、[RADIO](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/_tmp/nrf52840/autodita/current/parameters.i_radio.html)、[Sleep](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/_tmp/nrf52840/autodita/current/parameters.i_sleep.html)。

模型按电压 V、各状态持续时间秒和电流 mA 计算 mJ。以 TX/RX 互斥的无线状态为基底，CPU 活跃采用额外电流近似。由于数据表数值是不同整芯片场景，叠加 CPU 增量可能重复计算时钟功耗。分别计算非 TX 时无线持续 RX 和无线关闭两种情景，并列出时间假设。CCA、ACK、启动、外设、调压器效率与板级损耗没有独立实测，结果仅用于敏感性分析。能量除以成功交付的 Core 字节数，失败运行不作为成功单包能耗样本。

长退避可能减少 CPU 忙等和重试，也可能延长 RX 开启时间。无法根据名义退避或仿真 idle 比例确认真实能量变化。硬件测量方案见 HANDOVER.md 和 [Nordic 测量说明](https://docs.nordicsemi.com/r/bundle/nwp_039/page/wp/nwp_039/measuring_current.html)。

## 测量数据与情景估算

种子 12345 的阶段观测中，8/8 睡眠的调度器活跃比例约 0.58%，不睡眠约 72–73%。两者各通过一次。8/8 睡眠的内核时钟通知为 A/B 653/747 次，不睡眠为 326/347 次。计数覆盖启动到输出，不能当作精确的测量区间 IRQ 数或物理唤醒次数。睡眠让出 CPU 的价值在该仿真中可见，真实低功耗状态和实际中断数仍需板级验证。

以 3 V 和两节点合计 40 个成功交付的 1080 B Core 帧计算。非 TX 时间全部视为无线关闭或全部视为 RX，分别得到以下情景值。

| 配置 | 无线关闭情景 mJ | 持续 RX 情景 mJ | 每 Core 字节 mJ，关闭 / RX |
|---|---:|---:|---:|
| 8/8 睡眠 | 34.63 | 498.57 | 0.000802 / 0.01154 |
| 8/8 忙等待 | 131.50 | 364.64 | 0.003044 / 0.008441 |
| 7/8 睡眠 | 35.07 | 326.11 | 0.000812 / 0.007549 |

按观测 TX 数据帧时间、调度器活跃时间与剩余时间估算。CPU 增量为 3.3 mA 减 0.00316 mA，TX 为 6.40 mA。非 TX 使用 0.00316 或 6.53 mA。ACK 与 CCA 未独立分离，时钟重叠可能导致重复计入。场景不构成严格上下界。每成功包的能量为两节点总能量除以 40。估算的不确定性主要来自无线接收占空比、CPU 与无线并发和仿真计时误差。
