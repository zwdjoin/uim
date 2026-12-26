# Independent Review

## Initial review

Reviewer 在 `8b34420609f0345dfe432cd417a6695cf72376fa` 上给出 FAIL，发现三项：重复 PSDU/DSN 的重试可能把接收分片伪关联到最后一个 attempt；重复 ring marker 的缺陷输入抛 `UnboundLocalError`；ACK RX complete 被重命名为 DSN match，schema 同时要求两者导致事件模型矛盾。初始审查的证据哈希 81/81 通过，但这些 findings 阻止通过。

## 修复与复审

本分支新增了重试关联歧义测试、缺失/重复 ring marker 测试，以及从真实规范化结构验证 `ACK_RX_COMPLETE` + `ACK_DSN_MATCH` 成功链的测试。最终精确提交 SHA 的独立复审：PENDING。

在最终复审 PASS 前，PRE11 不得标记完成或合并。
