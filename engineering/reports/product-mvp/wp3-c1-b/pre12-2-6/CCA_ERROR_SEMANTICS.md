# CCA 错误语义

| 来源 | 实际含义 | 实验处理 | 消耗 NB |
|---|---|---|---|
| 组合 TX 请求立即返回 false | 尚未获得 CCA 结果，具体调度拒绝原因仍需底层证据 | nrf5_tx 返回 EAGAIN，L2 最多额外恢复 4 次 | 否 |
| 异步 BUSY_CHANNEL | HAL 报告信道忙 | 返回 EBUSY，按标准更新 NB、BE | 是 |
| NO_ACK 或 INVALID_ACK | 已完成发送，未收到有效 ACK | 返回 ENOMSG，有界地重新进入信道访问 | 不作为 CCA BUSY |
| NO_MEM | 资源不足 | 保留 ENOBUFS，向上返回 | 否 |
| ABORTED、TIMESLOT_DENIED、TIMESLOT_ENDED | 异步操作未正常完成 | 保留 EIO，向上返回 | 否 |
| 独立旧式 CCA | 未启用组合能力时走原路径 | 兼容原行为，旧路径可将立即拒绝映射为 EBUSY | 依旧路径 |

代码位于 drivers/ieee802154/ieee802154_nrf5.c 和 subsys/net/l2/ieee802154/ieee802154_radio_csma_ca.c。组合路径要求驱动明确报告 CCA_TX 和 TX_RX_ACK 能力，避免对其他驱动假定支持。CCA 和 TX 的最后切换由已有 HAL 请求完成，未修改 HAL。

真实 BUSY 与立即拒绝分别计数。4 次请求恢复上限独立于最多 MAX_BO+1 次真实 BUSY。异步错误仍按驱动现有映射返回。接受请求后的驱动信号量仍使用 K_FOREVER，未证明回调丢失时可以恢复。未在未建立取消协议的情况下强行超时释放正在使用的缓冲区。
