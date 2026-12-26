# PRE6 专项测试

修复前原始 12 项 11/12，扩展套件 17/20。修复后原始 12/12，扩展套件 20/20。结果取自固件 ztest UART。Robot 采集退出码 0 不代表固件通过。验证脚本另外检查固件结果和每项数据。

| 类别 | 输入及结果 |
|---|---|
| 完整有效 pktinfo | enabled_exact、exact_length，14 B 数据，控制区 40/36 B，flags=0，接受 |
| 短控制缓冲区 | short_payload，35 B，recv=14，CTRUNC=1，保护区未变，拒绝 |
| MSG_CTRUNC | one_byte_control、short_header、header_only 均置位并拒绝 |
| 缺失 pktinfo | disabled、no_control 返回无 pktinfo，解析拒绝。Zephyr 在 NULL 控制区未置 CTRUNC，不能仅依赖该标志 |
| 重复 pktinfo | 预填一个头后接收第二个，flags=0，解析拒绝重复 |
| 截断 ancillary header | 实际短缓冲区拒绝写入，另有合成短头解析断言 |
| 不合法 cmsg_len | 预填过大、过小长度，CTRUNC=1；合成解析亦拒绝 |
| 不足 pktinfo 数据 | short_payload 以及合成短 payload 均拒绝 |
| 多个 ancillary message | occupied_short_control 验证剩余空间不足时 CTRUNC；预填完整头及后续头验证空间充足 |
| 无关 ancillary message | 合成无关头后接有效 pktinfo，解析接受 |
| IPv4 | 实际 UDP 正常 pktinfo 接受；27 B 短区 CTRUNC=1、保护区未变 |
| 正常 IPv6 | 完整、空数据报、peek 后重读均通过；pktinfo 地址和接口索引断言保留 |

每次实际 socket 调用的返回值、控制长度、flags、errno、保护区和解析结果见 evidence/after.uart.log。合成头只证明测试侧解析器行为，未证明内核同时生成多种消息。数据截断的 MSG_TRUNC 与控制截断独立，short_data 和 zero_data 的 pktinfo 仍有效。

运行 `python3 tests/platforms/zephyr/pre6_socket/verify_uart.py <after.uart.log>` 检查采集。修复前加 `--before`，验证预期失败。
