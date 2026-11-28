# MAEF / Codex 本机兼容性审计

## 实际检测
- Codex CLI 0.166.0、Git 2.50.1、CMake 4.4.5可运行；CMake安装于临时venv，不是全局依赖。
- codex --help、exec --help、resume --help实际退出0。帮助列出exec JSON事件、output-schema、output-last-message、resume、worktree、sandbox/approval选项；只证明命令接口被当前二进制公布。
- 帮助输出出现PATH aliases创建受限警告；没有忽略或隐去该限制，原始stderr在JSON内。
- 当前PATH未发现maef；仓库仅包含适配候选配置，无MAEF实现。/Users/zwd/work深度4内（跳过构建/依赖/版本目录）及Homebrew/local bin的名称搜索未发现框架源码。不能据此宣称整机不存在MAEF。

## 能力矩阵
|能力|状态|证据/后续|
|---|---|---|
|版本固定|BLOCKED|framework.lock version/git_commit为空|
|DAG与任务静态解析|PARTIAL|UIM本地检查通过，非MAEF执行证明|
|持久任务/原子领取/租约/fencing|UNVERIFIED|未取得MAEF接口|
|Codex runner|PARTIAL|版本/help可运行；未执行模型任务、配置加载或外层runner协议|
|Git worktree|PASS（Git工具）|独立audit分支/Worktree实际创建；不等于MAEF集成通过|
|checkpoint|PARTIAL|Git中有手工检查点，无框架恢复验证|
|event log/outbox/恢复|UNVERIFIED|未注入中断、重试或过期令牌|
|quality gate/acceptance engine|NOT IMPLEMENTED in UIM / UNVERIFIED externally|UIM只有候选策略列表|
|Codex roles/权限策略|UNVERIFIED|.codex配置存在，未验证实际加载与强制执行|

## 后续协议
先定位真实MAEF仓库、批准版本和入口；读取接口后再验证，不猜测命令。依次测试隔离任务领取、租约过期拒绝、fencing旧令牌、重复投递、未知结果协调、崩溃恢复、证据SHA绑定和质量门禁。使用无业务副作用的临时夹具。
本轮未调用Codex模型或外部provider，未新建第二套调度器，未启动正式任务或持续调度。
