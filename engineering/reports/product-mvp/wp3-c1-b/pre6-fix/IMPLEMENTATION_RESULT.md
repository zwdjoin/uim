# 实施结果

补丁位于 `platforms/zephyr/patches/v3.7.0-socket-ancillary-truncation.patch`，仅修改 Zephyr 的 `subsys/net/lib/sockets/sockets.c` 中的 insert_pktinfo。用剩余空间校验完整头和数据，校验已有头长度及对齐进位。失败返回 -EINVAL，沿用现有调用者设置 CTRUNC 的路径。

`apply-pre6-socket.sh --check <Zephyr git checkout>` 验证锁定 SHA 与目标文件干净状态。`--apply` 在显式指定的 checkout 应用补丁。已有改动或不匹配版本会拒绝执行。项目没有改变 west manifest 的版本锁。CI 在隔离的 checkout 应用补丁后构建固件。开发者在自己的 Zephyr checkout 上应用前应先核查现有改动。

本地使用 git archive 提取的锁定版本进行对照，原工具链 Zephyr checkout 未修改。无 UIM 产品代码改动。未改 ACK、CSMA、HAL 或 6LoWPAN。

PRE10 仍 BLOCKED，成功 ACK 和 FRAGN 重组证据仍缺失。此次未启动无线根因调查。
