# 收敛第二轮交付

MAEF代码基线105a7aa，UIM基线PR6 c1f65da；两个原始用户工作区未修改。通用纯函数已在主线，不整体复制旧tools/m0；本轮只补每组256门禁/每项256证据/每文件16MiB预算、根目录检查、只读重算和自述字段非认证测试。正常已有输入语义保留；超预算改为明确BLOCKED。规模预算不是总IO/沙箱/并发快照保障。

准确实现MAEF d362f8b / UIM f5e7d7f；verification.json记录环境/命令/SHA/退出码/原始输出。本轮MAEF完整187项和38 subtests、UIM M0 16项通过；真实候选工具/strict仍BLOCKED。错误任务ID UIM-CT-002的早期检查保留，correct-task-check.json另记录正式ID UIM-ENG-CT-002结果，不冒充有效任务验收。无真实产品测试重跑。

兼容调用：仅在明确选定的Python>=3.11隔离环境安装固定MAEF提交的wheel，再安装UIM现有测试依赖运行原tools/m0/gates.py/check_task.py。试验环境不是正式engineering/framework.lock升级；导入模块成功不认证来源。MAEF源/契约/Skill同步提交，UIM产品契约、任务/权限和真实项目证据留UIM；包卸载或旧版缺能力时BLOCKED。

复用与职责完整映射沿用MAEF docs/research/CONVERGENCE-001.md；UIM具体分层CR见engineering/change_requests/CR-M0-006.yaml（PROPOSED）。该CR补CR001～005，不替换其批准权。批准后仍须精确批次、路径、有效期、依赖契约与验收证据；不自动启动CLI/公共ABI任务。
