## 最新持续验证与交付状态

L2 从 NB=0 开始，遇 EBUSY 递增并限制 BE，达到原有次数上限返回失败。失败样本 NB 0..4，BE 7、8、8、8、8。nRF5 驱动在 CCA 请求返回 false 和完成回调报告忙时均返回 EBUSY。仅凭 L2 错误无法区分这两类情况。cca-only-failure101-8 和 -9 中五次请求均返回 false，随后 L2 耗尽；事后采样均为 RECEIVE 和 PSDU=true。见 HYPOTHESES.md、failure-timelines.json 和 observation-event-counts.json。当前候选未增加退避次数或 ACK 重试。

---

## 历史记录

# CSMA-CA 分析

基线 Zephyr subsys/net/l2/ieee802154/ieee802154_radio_csma_ca.c 在 NB=0 开始，BE 从 3 增至 5，MAX_BO=4 时最多进行五轮访问。CCA 返回 EBUSY 才递增 BE，其他错误直接退出。发送层的 ACK 重试独立于 CSMA 访问预算，只有 ENOMSG 走已有 ACK 重试路径。

nRF5 软件 CCA 请求拒绝和完成后信道忙均可映射到 EBUSY。观察 kind 8、9、10 区分请求返回、完成和失败。采样中存在请求未被接受和 CCA 完成后信道忙。不能将两者都称为已测得的无线能量忙。

候选将 CCA 合并到 TX 模式，实验中出现调度拒绝和已完成 TX 的 ENOMSG。重试预算没有上调，拒绝统一映射仍缺乏充分依据。候选仅供实验。
