# 时钟与锁

PPI 同步到共享 16 MHz 时钟边沿。旧实现相对触发时间取整，部分相位多等待一个 tick。最小测试修复前 2/5，修复后 5/5。采用虚拟时间零点作为共享相位原点，边沿在整数纳秒格点量化。规范依据 [nRF52840 PPI](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/ppi.html)。

总线访问在锁内同步时钟，时钟回调可能再访问总线，构成潜在锁逆序。候选在获取总线锁前执行外设同步，并保持原有写入完成通知。交叉线程回归通过。没有捕获实际死锁，不能把它列为已证实的无线根因。嵌套锁和 CPU 重入仍需长期压力验证。

[TIMER 规范](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/timer.html) 和专项触发链测试用于检查计数、比较及 PPI 传播。TEMP 和工作队列回归结果见 REGRESSION_RESULTS。
