# Trace Schema

每个事件包含 `run_id`、节点、单节点递增序号、事件类型和字段；本地 cycle 仅用于展示先后，不用于跨节点猜测身份。父子 ID 显式链接：Core Message ID → UDP Datagram ID（frame hash）→ 6LoWPAN Datagram ID → Fragment ID（src/dst/size/tag/offset）→ MAC Frame ID（src/dst/DSN/FCF）→ TX Attempt ID（run/node/attempt）→ ACK ID（run/peer/DSN）。ACK 只有在该 DSN 唯一对应一个 TX 和 peer ACK 时才赋关联 ID；重试不能仅按时间戳合并。

JSONL sidecar 保留发送、接收、边界和验证结果。无线原始 UART 保留每个 hook 的 raw frame、HAL/RADIO 值、回调结果。FRAG1 IPHC 扩展后的字节范围不可由当前 hook 得知，因此不伪造 payload range；FRAGN 实际接收长度/偏移可记录，但完整 UDP datagram 覆盖还需要终态重组观测。

校验输出拆分 Trace 完整性、ACK、fragment 接收完整性、重组及 Core/UDP 交付状态，各自为 PASS/FAIL/INCOMPLETE/UNKNOWN。日志完整不代表通信成功。
