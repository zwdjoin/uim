# 同一接收端的跨源重组

在 Zephyr 0ee5518b3fb944d250c513f3bf4851f807583d57 的 ieee802154_6lo_fragment.c 中，查找和清除条目只比较 size 与 tag。两个发送端可以独立选取相同 tag，导致一个发送端的 FRAGN 接续另一个发送端的 FRAG1。旧清除逻辑还会清掉所有同 size/tag 的条目。

在 nRF52840 Renode 专项固件中注入两个不同短地址、size 48、tag 42 的 IPv6 数据报。先送 A 头再送 B 尾。未修复的 control 容量 4 返回 NET_CONTINUE（1），错误结束重组，专项 1/2。该失败由 UART 断言直接记录，Robot 等待通过标记超时。

最终补丁在插入时保存接口及链路层源、目的地址的定长快照，完成时仅清理匹配条目。不新增缓存或修改定时器周期。上游 swap_and_set_pkt_ll_addr 在移除链路头前将短地址指向帧头。初版 fixed 与 fixed1 在查询时读取已缓存包，可能与超时释放并发。最终 snapshot4、snapshot1 在入缓存时复制地址，查询不再解引用缓存包或其头部。地址均缺失时仍按原行为匹配，无法区分匿名端点。未验证跨 PAN、定时器并发撤销或真实无线时序。

- snapshot4 容量 4 返回 NET_OK（0），随后送 A 尾和 B 头，各自完成并校验源标记与载荷，四个 RX 描述符全部可用。2/2 PASS，0 skipped。
- snapshot1 容量 1 对 B 尾返回 NET_DROP（2），A 正常完成，四个 RX 描述符全部可用。2/2 PASS，0 skipped。
- control 与 snapshot4 使用同一专项源码，RAM 由 32184 B 增至 32248 B，Flash 从 112220 B 增至 112396 B。nm 显示 cache 符号从 256 B 增至 352 B，每条快照增加 24 B。链接后总 RAM 增量 64 B 与符号增量 96 B 受布局对齐影响，容量预算应保留完整 96 B。增量限于此测试镜像。
- 初版 before、after、after1 用例未模拟 RX 的 overwrite 模式，after 读取载荷断言失败。修正测试输入后重跑对照及修复组，保留初版日志排障。

本专项绕过真实 MAC 和 UDP。逻辑环中每接收端只有一个应用发送源，不能将历史 mixed 缺失归因于该缺陷。

## 复现

使用 PRE12.2.6 工具链，设置 Z 和 ZEPHYR_BASE 指向独立 0ee5518b 树，S 指向 tests/platforms/zephyr/c1b_diagnostics 的绝对路径，B 指向独立构建目录。导出 PYTHON、ZEPHYR_MODULES、ZEPHYR_SDK_INSTALL_DIR、ZEPHYR_TOOLCHAIN_VARIANT、RENODE 和 RENODE_CONFIG。先运行 `zsh run.zsh 4 control`，在 Zephyr 树执行 `git apply --unidiff-zero <补丁绝对路径>`，再运行 `zsh run.zsh 4 snapshot4` 和 `zsh run.zsh 1 snapshot1`。证据包内包含各组 UART、编译记录、配置和本地 ELF 摘要，未提交 ELF 本体。
