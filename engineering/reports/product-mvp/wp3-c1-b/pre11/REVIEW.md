# Independent Review

## Initial review

Reviewer 在 `8b34420609f0345dfe432cd417a6695cf72376fa` 上给出 FAIL，发现三项：重复 PSDU/DSN 的重试可能把接收分片伪关联到最后一个 attempt；重复 ring marker 的缺陷输入抛 `UnboundLocalError`；ACK RX complete 被重命名为 DSN match，schema 同时要求两者导致事件模型矛盾。初始审查的证据哈希 81/81 通过，但这些 findings 阻止通过。

## 修复与复审

本分支新增了重试关联歧义测试、缺失/重复 ring marker 测试，以及从真实规范化结构验证 `ACK_RX_COMPLETE` + `ACK_DSN_MATCH` 成功链的测试。最终精确提交 SHA 的独立复审：PENDING。

在最终复审 PASS 前，PRE11 不得标记完成或合并。


## 二次复审记录

Reviewer 对提交 `f9cd835541f10873f6a4ef7f660abb526fc9c7e4` 仍给出 FAIL：前三项已确认修复，但发现 ACK 状态受全局 fragment/Core incompleteness 影响（P2）。在成功 ACK 同时存在重组不完整时，ACK rate=1.0 却返回 `ack_status=INCOMPLETE`。该项已在后续提交修复并补充独立交叉测试；最终提交复审待完成。


## 第三次复审记录

Reviewer 对 `adff8a4f1227aefcef0bb49c0fe1397ec442f817` 给出 FAIL：ACK 状态与其他层不完整项解耦已通过，但错误 frame/DSN 关联仍只令整体 status=FAIL，ack_status 错误显示 PASS。此误报已在后续提交纳入 ACK 专属身份/顺序错误判定，并新增 wrong-frame 反例测试。最终精确 SHA 复审待完成。


## 第四次复审记录

Reviewer 对 `8344f7d8049300c7304beffc9a6c1fed18fabf36` 给出 FAIL：错误 frame 身份已修复；仍可复制 `ACK_GENERATED` 并使用新 event ID，使 ACK 阶段链重复但 status/ack_status 仍 PASS。当前实现要求各 ACK phase 恰好一次，并新增 duplicate-phase 反例。最终精确 SHA 复审待完成。
