# 隔离模型修订

模型分支 experiment/pre12-2-2-clock-event，HEAD `e2a842b37e159e07b2d80b8844ef46a066f3f3a6`。基线 `e2c5427dc24271ec3e3538dbb90652d8ce0f2848` 保留。逐提交补丁见 patches/model-series.patch.gz。

- PPI 按共享时钟边沿传播。
- 总线生成代码与模板增加可选的访问前同步，应用于 Nordic TIMER、PPI、EGU、RADIO。
- RADIO 根据 IEEE 帧长度调度事件，修正 FRAMESTART、CRC 和边界检查。
- 增加总线、PPI、RADIO、触发链及半双工专项测试。

观测分支 HEAD `911cb19f74114fca24d59fcd3ed8d9e77814f1db`，与模型实现的差异见 patches/trace-overlay.patch.gz。固定容量环形缓冲区 262144 条，Trace ON/FILTERED 时启用。测试专用丢 ACK 仅在显式设置 UIM_PRE12_DROP_ACK_ONCE=1 时触发。正常验收不启用。

未修改正式 UIM 通信代码、Nordic HAL、Zephyr 或原始 Renode 安装。未推送、未合并。

模型补丁解压后可用 `git am` 应用到基线，观测补丁解压后可用 `git apply` 应用到对应模型代码。最终测试提交只增加测试，不改变运行时实现。
