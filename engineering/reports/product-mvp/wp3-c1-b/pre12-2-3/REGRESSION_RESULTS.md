# 回归结果

实际 Zephyr L2 重试及接收测试，在配置 0、2、7 次重传下各 10/10 通过。上游 L2、安全和 socket 套件合计 23/23 通过。上游安全测试包含加密及认证，未覆盖加密重复帧端到端。

最终 Zephyr HEAD 下，在新构建目录完成 12 个 nRF52840 实验固件构建，覆盖三种尺寸、A/B 及顺序/同时发送。SDK 0.17.4，west 依赖复用已有本地来源。ELF 大小及哈希见 build-artifacts.json，ELF 保留在本地 build/pre12-2-3/accepted-v2，不纳入 Git。

TEMP 工作队列历史专项固件在同一隔离模型重跑通过，fetch=0、sentinel=1、submit=1,1。该固件未链接本轮 L2 修改。48/48 外设结果继承 PRE12.2.2，模型未改，本轮未重跑。

真实 nRF52840 双节点 RF 为 BLOCKED_EXTERNAL_DEPENDENCY。Renode 的整帧传递和状态检查不能证明真实 RF 通信。
