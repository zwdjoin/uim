# 实验结果

每次运行要求两节点均完成且各接收一次。runner 返回 0 不代表通信成功。数字为通过次数 / 运行次数。各系列的实际命令、固件和配置哈希见 results.json。

| 系列 | Core 字节与通过数 | Zephyr HEAD |
|---|---|---|
| baseline-series | 512 B 0/3, 1080 B 0/3 | `7665c3ca0f634696a723883eab7368a2f2ff61e6` |
| candidate-series | 56 B 3/3, 512 B 0/3, 1080 B 0/3 | `ad844220962fc7ab304417d869555f18cb7ebb99` |
| cca-defer-series | 512 B 2/3 | `0743cb3752ccb0b01b341ca55accfafe7bc4c071` |
| cca-schedule-series | 512 B 0/3 | `09829e5bdb423ba6a21dd8724358ce33c214bc1b` |
| cca-state-series | 512 B 0/2 | `04c15bf929c3dbb38b852dd317d64f0bdcdd6895` |
| cca-timed-series | 512 B 0/3 | `466f7a3e18c248fd19c05f00d8cf7811a3919fde` |
| cca-tx-series | 512 B 0/3 | `04c15bf929c3dbb38b852dd317d64f0bdcdd6895` |
| cca-window-series | 512 B 2/3 | `0743cb3752ccb0b01b341ca55accfafe7bc4c071` |
| combined-series | 512 B 0/3 | `ae67ef3077d771b6ec3488c250ae0700ab452970` |
| detail-busy-series | 512 B 0/2 | `20778577eab3e9893a0dbea74cdc2a3e754a323d` |
| detail-sleep-series | 512 B 0/2 | `20778577eab3e9893a0dbea74cdc2a3e754a323d` |
| ifs-observe-series | 512 B 0/2 | `16bcc866543c570855638c7ea839b4b51b4f1eb7` |
| ifs-observe-v2-series | 512 B 0/2 | `16bcc866543c570855638c7ea839b4b51b4f1eb7` |
| observe-series | 512 B 0/3, 1080 B 0/3 | `e286ecd265d16a090b1f637ddb6f1f0fd2058d84` |
| linked-series | 512 B 2/3 | `0743cb3752ccb0b01b341ca55accfafe7bc4c071` |
| pacing-series | 512 B 0/3 | `1a8c125dd4cc3d02a23c836c094d0e984100ff56` |
| quantum-1us-series | 512 B 0/3 | `e286ecd265d16a090b1f637ddb6f1f0fd2058d84` |
| sleep-series | 512 B 0/3, 1080 B 0/3 | `8b9eefa4f45e349eaf13ad80d3ad8bcebad9deac` |

candidate-series 为 IFS 实验，sleep-series 为睡眠实验。两种开关仅在对应配置启用。detail-busy 和 detail-sleep 共用 Zephyr 提交，配置不同。cca-window 使用 MIN_BE=5、MAX_BE=5，其余 CCA 实验默认 3/5。quantum-1us 为 1 µs，其他系列为 10 µs。

计数包含启动期间其他网络帧，不能直接当作应用数据帧数。未记录事件的实验不能由空计数推断 ACK 成功率。完整的 30 次稳定性、去重、故障恢复和硬件验收尚未执行。
