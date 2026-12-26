# 最小修复设计

在 Zephyr sockets.c 的 insert_pktinfo 中按已使用偏移计算剩余空间。仅在剩余空间可容纳 CMSG_LEN(payload) 时写入。遍历已有控制头时校验长度、对齐进位及剩余空间，拒绝无效头，返回 -EINVAL，由现有调用者设置 MSG_CTRUNC。

同一辅助函数服务 IPv4 pktinfo、IPv6 pktinfo 和时间戳。风险包括多控制消息布局、既有调用者依赖错误截断写入、控制头对齐和长度溢出。通过精确长度、短缓冲、多消息、异常头以及 IPv4/IPv6 回归验证。补丁以基线限定的可检查文件保存，工具链原始 Zephyr 工作区保持不变。
