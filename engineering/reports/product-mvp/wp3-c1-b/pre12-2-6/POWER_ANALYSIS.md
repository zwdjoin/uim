# 功耗分析

本轮没有真实板级功耗测量。k_sleep 允许调度器运行其他线程或进入 idle，不能证明 nRF52840 实际进入指定睡眠状态。RADIO 可能继续 RX。先前 PRE12.2.5 的睡眠与忙等待对照也未证明睡眠是通信成功的必要条件。

可复用的估算假设来自 PRE12.2.5，3 V、DC/DC、0 dBm。CPU 活跃取 3.3 mA，802.15.4 TX 取 6.40 mA，RX 取 6.53 mA，System ON RTC 取 3.16 微安。参考 [Nordic CPU 规格](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/_tmp/nrf52840/autodita/current/parameters.i_cpu.html)、[RADIO 规格](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/radio.html)和 [睡眠规格](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/_tmp/nrf52840/autodita/current/parameters.i_sleep.html)。

情景模型使用 E = V × Σ(I × t)，电流以 mA、时间以秒计时得到 mJ。以无线关闭和持续 RX 分别估算非 TX 时间，CPU 活跃增量近似为 3.3 − 0.00316 mA。整芯片典型值的时钟开销可能重叠，模型不是严格上下界。不能从仿真 idle 时间推导真实射频占空比。ACK、CCA、时钟启动、外设与板级损耗尚未独立测量。

本轮阶段探针无法完整配对 CCA 和全部射频事件，因而不能得到可信的候选总能量或每字节能量。可用时间和直方图保存在测量数据中。应使用真实双板与电流仪测量电源轨、射频占空比和睡眠唤醒，再比较每成功交付字节的能耗。

示例估算以 3 V、10 ms TX、90 ms 其余时间计算。TX 项约 0.192 mJ。其余时间若持续 RX，约 1.763 mJ，若按 System ON RTC 典型电流，则约 0.00085 mJ。CPU 100 ms 全活跃的增量近似 0.990 mJ。实际状态可能重叠，不能简单将这些情景值相加作为实测总能耗。未测量真实 MCU 睡眠驻留、电流或每字节能耗。

## 本轮情景估算结果

POWER_ESTIMATE.json 按每个成功会话的单节点调度统计计算情景均值，数值不代表板级测量。CPU 情景不含无线电，持续 RX 项单独列出。每接收 Core 字节估算使用实际接收数量。

| 配置 | 1080 B 正常 CPU 情景 mJ | 持续 RX 无线电项 mJ | CPU 加持续 RX mJ/接收字节 |
|---|---:|---:|---:|
| 3/5 | 0.8304 | 60.71 | 0.00285 |
| 6/8 | 0.7658 | 82.34 | 0.00385 |
| 7/8 | 0.7765 | 128.52 | 0.00599 |
| 8/8 | 0.8132 | 222.76 | 0.01035 |
| 6/8 + pacing | 0.8200 | 200.12 | 0.00930 |
