# 回归结果

| 项目 | 本轮结果 |
|---|---|
| Host CTest | 73/73 PASS |
| nRF52840 clean build | PASS |
| Renode IPv6 Core/UDP | PASS |
| Renode IPv6 Ancillary | PASS |
| Renode RADIO | 18/18 PASS |

使用锁定 Zephyr v3.7.0、SDK 0.17.4、west 1.3.0。IPv6 资源测试使用已有 A3 测量补丁的独立源码副本，socket 补丁保持启用。其他目标使用仅应用 socket 补丁的源码。所有命令退出码 0，日志和命令见 evidence/。依赖均来自现有本地工具链，构建设置 FETCHCONTENT_FULLY_DISCONNECTED=ON。Renode 结果不证明真实射频验收或双节点 ACK 成功。
