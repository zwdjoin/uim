# CCA 错误语义

| 来源 | 含义 | 实验处理 | 消耗 BUSY 预算 |
|---|---|---|---|
| nRF5 同步拒绝 TX/CCA 请求 | 未受理，具体原因未知 | EAGAIN，独立最多 4 次随机恢复 | 否 |
| TX 回调 BUSY_CHANNEL | 实际 CCA 判忙 | EBUSY，增加 NB/BE | 是 |
| TX 回调 NO_ACK/INVALID_ACK | 已发送但 ACK 失败 | ENOMSG，沿用原 MAC 有界重试并重新竞争 | 否 |
| NO_MEM | 内存不足 | ENOBUFS，向上报告 | 否 |
| ABORTED/TIMESLOT/未知 | 操作失败，原因不充分 | EIO，向上报告 | 否 |

组合路径要求驱动显式声明 HW_CCA_TX 和硬件 ACK 能力。其他驱动继续原路径。能力位仅在实验开关启用时扩展，默认布局保持不变。同步拒绝不证明 RX 或 TX_ACK 是每次的原因。驱动没有提供足够信息进一步区分调度器、时隙和状态拒绝。
