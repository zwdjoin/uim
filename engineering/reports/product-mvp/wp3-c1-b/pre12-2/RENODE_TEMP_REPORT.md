# Renode TEMP 修复

原 nRF52840 平台没有映射 TEMP。Zephyr temp_nrf5_sample_fetch 启动测量后等待 DATARDY 中断，导致系统工作线程挂起。独立工作队列测试在原模型输出 fetch=-999、sentinel=0。仅替换 TEMP 与平台映射后输出 fetch=0、sentinel=1，Robot 断言通过。原模型的 Robot 断言按预期失败。

规范依据为 [nRF52840 TEMP](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/temp.html)。START 启动一次测量，完成后设置 DATARDY 并更新 TEMP。STOP 和复位使未完成事件失效。模型以典型 36 µs 调度完成，使用 0.25°C 单位，独立维护事件和中断掩码，并通过 PPI 事件接口发布完成。平台在 0x4000C000 映射 TEMP，连接 NVIC 12。

模型模拟已补偿温度，默认 25°C。模拟校准系数未实现，繁忙时重复 START 被忽略属于模型假设。实际温度误差和硬件时序未测量。源文件为 Infrastructure 的 NRF52840_TEMP.cs、NRF52840_TempTests.cs，Host 修改 nrf52840.repl 和 Infrastructure gitlink。

TEMP 单测 6/6，RADIO 与 TEMP 合计 24/24。独立静态复核通过。构建 DLL SHA256 为 fd95cc74906c1e42a99f9f00bbd2c9e26cc761ccf60d42199f9761f9dc8be814。首次构造测试失败的日志也保留，修正后通过。补丁见 patches/renode-infrastructure-temp.patch 和 patches/renode-host-mapping.patch。
