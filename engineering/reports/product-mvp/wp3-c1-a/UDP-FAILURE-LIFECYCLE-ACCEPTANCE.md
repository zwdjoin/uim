# WP3-C1-A.1 UDP 故障注入与生命周期补充验收

日期：2026-12-24
基线：UIM `main` / `21680e70fe8c43efff1f285bb1944f427aac45e6`
Worktree：`/workspace/uim-wp3-c1-a1`，分支 `fix/wp3-c1-a1-udp-failure-lifecycle`
授权：Issue #128（一个产品 PR；改动限 Zephyr UDP Adapter、测试和直接相关证据）

## 结论

本地补充验收通过。实际 Zephyr 固件在 Renode 中完成以下确定性循环：30 次 `sendto` 失败后 Runtime Stop/Join/Adapter Close；30 次 RX 成功接收后并发 Close/Join；30 次 Join 超时后保留 socket/线程所有权、释放 RX 屏障并重试 Close。之后运行代际隔离及原有双向 Core/UDP loopback。所有测试均使用真实编译的 UIM Core 和 Zephyr UDP Adapter。

本轮没有修改 Core、`include/uim/**`、wire format、Nordic 驱动或 Renode 模型。产品构建（测试钩子关闭）与测试构建（测试钩子开启）均 clean build/link 成功。产品验收仍需独立 Review、PR 精确 Head CI 和正常合并；本地结果不等同于 GitHub 门禁完成。

## 已核实的 UDP 契约

- Core 消息 API 的成功表示有界本地 outbox 接收；不是远端成功。
- Adapter 将 frame 拷贝进有界 TX queue 后由 Owner/Adapter 处理；`sendto` 返回成功只表示本地 socket 接受。
- `sent_to_socket`、Peer RX、Peer TX、Adapter RX 与 Core `DeliverAt` 分别观测；本轮 send failure 测试只确认错误计数，不报告远端成功。
- RX 接收线程只向有界队列提交数据并唤醒 Owner；Core `DeliverAt` 由 Owner transport service 执行。
- Close 先清空 generation、标记 stopping 并 Join RX；Join timeout 会保留 fd、active 标记及底层 RX stack 所有权，成功重试 Join 后才关闭 socket 并释放 stack gate。
- 本轮没有改变重试、ACK、广播或远端交付语义。

## 故障注入与重复结果

测试专用 CMake 开关 `UIM_WP3_C1_A1_TEST_HOOKS` 默认 OFF。开启后，仅在 `udp.c` 的真实 `zsock_sendto`/`zsock_recvfrom` 调用边界委派测试 hook；没有全局 linker wrapping，也没有新增生产 API。RX 屏障在 `recvfrom` 成功后暂停，测试线程观察到屏障后并发调用 Close。

| 路径 | 实际重复 | 结果与证据 |
|---|---:|---|
| 指定一次 `sendto` 返回 `-1/EIO`，确认 `send_errors=1`、`sent_to_socket=0`、发送队列排空及 outbox 消费，然后 Stop/Join/Close | 30 | PASS；最大 Stop→Join 2 ms |
| RX 成功接收后，Close 与 RX 屏障并发，确认 socket 未提前关闭、RX Join、释放及重新初始化 | 30 | PASS；最大 Close 1 ms |
| RX 保持在屏障；Close Join 超时，确认返回 `-EAGAIN`、fd/active/stack gate 保留；释放屏障后重试 Close 并重新初始化 | 30 | PASS；30 次超时均观察到，重试成功；最大最终 Close 1 ms |
| 旧 generation 关闭期间接收的旧 datagram 不进入新 Runtime；重开后 inbox 为空 | 1 | PASS；generation 35 → 36 |
| 正常真实 Core UDP loopback：Core TX → Peer RX → Peer TX → Adapter RX → Owner dispatch → Core DeliverAt | 1 | PASS；TX/Peer RX/Peer TX/RX/DeliverAt/Core RX 各 1 |

每条异常测试均核对 socket fd、active/generation、队列状态和重新打开结果。RX queue 满路径另外通过：容量 4，峰值 4，`receive_queue_full=3`。

## 资源测量

测量来自 nRF52840 DK 最终 clean build/link 的 ELF/map 与 Zephyr thread analyzer。Renode 不是实体板；运行时峰值 RAM、真实设备外设及网络介质负载不据此推断。

| 项目 | 实测/配置 | 解释 |
|---|---:|---|
| 产品 ELF Flash / linker 静态 RAM | 205,240 B / 104,544 B | `zephyr.map` 与 clean build 输出；不是运行时峰值 RAM |
| 测试 ELF Flash / linker 静态 RAM | 211,068 B / 107,104 B | 包含 test hooks、stack 初始化与 analyzer，仅供测量测试 |
| Owner stack | 8,192 B；使用 4,368 B；剩余 3,824 B | 实际 Zephyr `k_thread_stack_space_get` |
| UDP RX stack | 6,144 B；使用 3,968 B；剩余 2,176 B | Zephyr thread analyzer |
| 其余可见线程 stack | 8,192/5,280；1,536/320；1,024/576；320/48；4,096/1,776 B（容量/使用） | analyzer 报告为未命名地址；未猜测映射到网络角色 |
| ISR stack | 2,048 B；使用 216 B | analyzer 输出 |
| Core 静态池 | 容量 16,384 B；峰值 7,488 B；退出后 live 0 B；分配峰值 9 | 项目 allocator 运行统计 |
| RX/TX queue | capacity 4/4；峰值 4/1 | Adapter 实际统计 |
| Zephyr net buffer pool | RX/TX 16/16；fixed data 128 B；启用 pool usage tracking | 当前可查配置；没有历史最小 available/峰值采样证据 |
| Runtime peak RAM、net buffer 历史峰值及未命名线程的网络角色 | UNKNOWN | 不把 ELF 静态 RAM、当前池状态或线程地址冒充全运行时峰值/归属 |

## 构建与测试证据

工具链：Zephyr `v3.7.0`，Zephyr SDK `0.17.4` / `arm-zephyr-eabi-gcc 12.2.0`，west `1.3.0`，Renode `v1.17.1`（源码 `e91f8232b77f0b73d8f0804da6d2b231be4af046`），Robot Framework `6.1`。Renode 使用本地临时 .NET 10 SDK 运行；`RENODE_CI_MODE=YES` 避免共享用户配置缓存锁。

- Host Debug CTest：72/72 PASS，`evidence/failure-lifecycle-20261224/host-ctest.log`。
- Zephyr 测试构建 clean build/link：PASS；测试 ELF SHA-256 `95f008b0adecb0175de6773a14a6474ae8576742ea9d3509dce7bb8ef6cb4e53`。
- Zephyr 产品配置 clean build/link（hooks OFF）：PASS；产品 ELF SHA-256 `cbe9a2c0eeeb9ac253cb949b61944219f73d3c97b09a12b2c70176d572cedefc`。
- Renode Robot 最终运行：PASS，约 66.3 秒；原始 Robot XML 与 Renode log 随报告归档。
- 产品 ELF map SHA-256：`8dcf2e96698bb6720db8b73573ba9262747bad83efdc22317317bce1b2bc0912`；测试 ELF map SHA-256：`58ea17c4c88efd2232082b54a4e9849a3ad546d25aa42a307a21e4363202cc14`。
- `git diff --check`：PASS（提交前再次执行）。

完整命令、UART 断言、测试输出和 SHA-256 见 `evidence/failure-lifecycle-20261224/` 及其中的 `RUN-MANIFEST.json`。实际 Zephyr HEAD `36940db938a8f4a1e919496793ed439850a221c2`；Renode HEAD 与上述 tag 对应 commit 一致。

## 验收状态

| 要求 | 状态 |
|---|---|
| 确定性 UDP send failure、错误计数和队列行为 | PASS |
| Send failure 后 Runtime Stop/Join/Close/reopen | PASS，30/30 |
| RX 活跃屏障期间 Close/Join/reopen | PASS，30/30 |
| Join timeout 保留资源、重试关闭成功 | PASS，30/30 |
| Generation 隔离 | PASS |
| Owner/RX/可见其他线程 stack 高水位 | PASS；线程归属不明确项保留 UNKNOWN |
| 总运行时 RAM peak / 网络 buffer 历史峰值 | UNKNOWN，Renode 当前证据不支持可信结论 |
| Host CTest、Zephyr clean build、Renode E2E | PASS |
| 独立 Review、精确 Head CI、PR 合并 | PENDING |
| WP3-C1-A 最终产品验收 | 尚未完成；保持 PARTIAL 直至门禁完成 |

没有发现需要产品生命周期修复的失败；本轮生产行为只在测试宏开启时调用故障注入/观测 seam。正式 REQ/TC/DAG/Gate/M0/M1 状态未变。Issue #124 预算不在本轮重算；Issue #128 单 PR 预算预留给本变更。

## 可复现命令

从 UIM 仓库根目录执行测试构建：

```bash
export ZEPHYR_BASE=/workspace/wp3a1-zephyrproject/zephyr
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr
export ZEPHYR_SDK_INSTALL_DIR=/workspace/.tooling/zephyr-sdk
export PATH=/workspace/.tooling/cmake-venv/bin:/workspace/.tooling/zephyr-sdk/arm-zephyr-eabi/bin:/workspace/.tooling/west-venv/bin:$PATH
west build -p always \
  -s /workspace/uim-wp3-c1-a1/platforms/zephyr/samples/core_boot \
  -d /workspace/uim-wp3-c1-a1-test-build-final3 \
  -b nrf52840dk/nrf52840 -- \
  -DUIM_ROOT=/workspace/uim-wp3-c1-a1 \
  -DUIM_WP3_C1_A1_TEST_HOOKS=ON \
  -DOVERLAY_CONFIG=/workspace/uim-wp3-c1-a1/tests/platforms/zephyr/wp3_c1_a1.conf
```

最终 Robot E2E 命令：

```bash
RENODE_CI_MODE=YES DOTNET_ROOT=/tmp/uim-dotnet \
PATH=/tmp/uim-dotnet:/workspace/.venv-wp3a3-robot/bin:/workspace/.tooling/cmake-venv/bin:/workspace/.tooling/zephyr-sdk/arm-zephyr-eabi/bin:/workspace/.tooling/west-venv/bin:$PATH \
/workspace/renode-wp3-a1/renode-test --skip-building --save-logs always \
  --keep-temporary-files --test-timeout 300 \
  --renode-config /workspace/uim-wp3-c1-a1-evidence/renode-config.json \
  -r /workspace/uim-wp3-c1-a1-evidence/renode-final-05 \
  --variable RENODE_ROOT:/workspace/renode-wp3-a1 \
  --variable UIM_ZEPHYR_ELF:/workspace/uim-wp3-c1-a1-test-build-final3/zephyr/zephyr.elf \
  /workspace/uim-wp3-c1-a1/tests/platforms/zephyr/wp3_b4_lifecycle.robot
```
