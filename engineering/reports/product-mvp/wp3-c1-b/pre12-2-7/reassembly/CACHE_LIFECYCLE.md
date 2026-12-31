# 重组超时与缓存复用交错

测试通过同步点阻塞真实 timeout 回调，在它运行期间完成旧数据报、复用缓存，再释放回调。未加锁对照在重初始化运行中的 work 后发生 MPU fault，保留 UART。该实验通过测试专用 hook 强制交错，未证明 mixed 历史失败由此引起。

cache-lifecycle.patch 使用互斥保护缓存访问和超时回调，定时器每槽仅初始化一次，并检查当前条目的截止时间，避免旧回调清理新条目。cache-test-seam.patch 仅在 CONFIG_ZTEST 启用测试同步点。缓存容量 1 与 4 的 Renode 专项均为 4/4 PASS，未加锁对照失败。证据见 mac-followup/lifecycle-and-cca-evidence.zip。

锁要求 RX 在可睡眠线程上下文执行。本实验路径经 TC RX 工作线程。需继续验证其他调用场景及 RAM、延迟影响。混合负载隔离补丁实验 1006、1012、1019 均未全交付，不能据此宣称竞态修复解决通信问题。
