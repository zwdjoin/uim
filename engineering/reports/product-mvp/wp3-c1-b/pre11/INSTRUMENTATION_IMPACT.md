# Instrumentation Impact

诊断开关通过 `-DC1B_TRACE=ON/OFF` 控制。对同一 56 B A-node 固件配置的静态 RAM：trace ON 111,496 B，OFF 81,544 B，增量 29,952 B；FLASH ON 233,516 B，OFF 229,280 B，增量 4,236 B。ON 静态 RAM 占 256 KiB 的 42.53%，OFF 为 31.11%。主要 RAM 来自三个固定容量 ring，非堆分配。

56 B Renode ON 与 OFF 都出现应用 `done=1`，但此事实不证明时序等价。Renode 虚拟周期/宿主墙钟不是硬件实时测量；无真实射频 timing comparison。trace instrumentation 可能改变调度和总线占用，影响量无法由本轮数据定量排除。不得据此宣称“无时序影响”。
