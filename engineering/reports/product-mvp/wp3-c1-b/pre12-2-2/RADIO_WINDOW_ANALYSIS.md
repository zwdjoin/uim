# RADIO 接收窗口

依据 [nRF52840 RADIO](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/radio.html)，IEEE 802.15.4 的 SFD 在四字节前导码后，FRAMESTART 在接收 SFD 后，CRCOK/CRCERROR 在完整 FCS 校验后，END 对应末字节。候选修正事件时间、零长度丢弃和 16 位 FCS 校验，并对短 FCS 和接收配置变化加边界保护。增加 159/160 µs、合法/损坏/缺失 FCS 和半双工测试。

接收必须处于 RX，RXIDLE、TXRU、TX 均不能被强行当作接收。失败样本 B 已在 TXRU，A 后续处于 TX，故两个方向均拒绝。正常 CCA 到发送之间存在竞争窗口。模型不模拟射频干扰、传播和完整流式 DMA，不能证明真实 RF 碰撞结果或所有接收窗口行为。

CRC 检查采用配置的多项式、初值与小端 FCS。FRAMESTART 的 RX 断言来自规范，发送侧事件及物理前导同步仍需进一步硬件对照。
