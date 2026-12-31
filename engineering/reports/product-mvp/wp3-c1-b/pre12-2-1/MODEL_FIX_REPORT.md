# 候选模型与复现

Infrastructure 基线 `902f64c335b78f3b6369d99ea79cf08047ce1009`，隔离候选 HEAD `e2c5427dc24271ec3e3538dbb90652d8ce0f2848`。分支 experiment/pre12-2-1-ppi-timing。各提交可从 patches/verified 按 Git 提交关系检查，测试等待时间修订不改变运行模型。该候选仍为实验性，禁止直接集成。

候选包含时钟边界回调、TIMER 计数、PPI 传播、EGU 同步、RADIO 接收窗口与状态转换。单项和组合实验见 EXPERIMENT_RESULTS。完整候选 DLL SHA256 `5e3da5e028e0384a1f29d8da7307d08521e6c30c16d59e2e543e17c4e878f322`；带过滤追踪的 DLL 为 `d3e9747204b3796e36ade071284f1c1430b21bf949e9b2f33f4ce6a679f6ec2a`。插桩仅用于观测，相关补丁与生成脚本单独保存。

复现时从锁定 Infrastructure 提交创建隔离目录，按提交顺序检查补丁，以 .NET 10 构建 Infrastructure。使用原 PRE12.2 Host `02d3260b11c3ee686d1cf71d1e1879f9ca38e9d3`，将实验 DLL 放入独立 Renode 运行目录。固件复用 PRE12.2 正常 HAL、ACK/CSMA/CCA 开启、ALOHA 关闭的 OFF 构建。运行命令、固件与运行库哈希保存在每个 results.json。reproduction/control.robot 和 run-long.py 提供双节点运行入口，需替换本机路径及配置中的 history-path。

clock-contention-observation.patch 为额外诊断变体，使用 100 ms 门锁等待探针。三次 512 B 交付成功且未产生争用日志；未捕获死锁，也无法排除低频锁顺序问题。探针改变时序，不作为修复或基线。
