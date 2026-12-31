# PRE12 调查交接

## 状态

联合根因调查和实验计划已整理，产品源代码未修改。**Renode 插桩运行的 proximate failure 已定位为 Nordic HAL ACK arm 的 late PPI/TIMER/RADIO-ready 返回 false 路径；真实硬件与未插桩固件根因仍 `ROOT_CAUSE_UNCONFIRMED`。**

## 已确认

- PRE11 九组 trace-on 运行完整；目标 ACK arms 均 false，发送端报 NO_ACK。ACK generation 与提交成功，但无 ACK TX start/completion/peer DSN match。
- 56 B 仍可完成 Core/UDP 双向数据交付，因为接收端在 ACK arm failure 时仍上送收到帧。
- 512/1080 B 的 FRAG1 先到无线并被接收；首片 MAC 错误沿 Zephyr 同步 `ieee802154_send()` 返回，下一轮 FRAGN 构造调用未执行。当前证据不是 FRAGN 已发射后重组失败。
- 真实 FRAGN 的 offset/重复/乱序/重组路径尚未测试。也未证明硬件 ACK failure。
- instrumentation latency 与 Renode PPI/TIMER/RADIO abstraction 尚不能区分。Renode Host/Infrastructure 运行制品绑定有 gitlink/runtime hash 缺口。

## 下一步

先做 `EXPERIMENT_PLAN.md` 的 E1/E2：用现有 ON/OFF ELF 和不会暂停/写 guest 状态的 Renode 外部 peripheral trace，观察 PPI/TIMER/RADIO-ready 时序。若观察器会改变虚拟时序，则停止并保留 UNKNOWN。之后用 test-only fragment harness 验证 FRAGN 纯编码控制流。真实双节点 nRF52840 E4 当前 BLOCKED。

若确认需要改 UIM/Zephyr/Nordic HAL/Renode 产品行为，必须另立精确修改范围与风险申请；本调查未授权任何产品修复。

PRE11 保持 PARTIAL/BLOCKED，PRE10 保持 BLOCKED；不改变正式 REQ/TC/DAG/Gate/M0/M1。
