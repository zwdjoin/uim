# MAEF / Codex 兼容性整改进展
日期：2026-11-28；接续M0审计，未宣称正式通过。

## 已定位的真实框架
源码：/Users/zwd/Downloads/maef_core_p2_5；wheel：maef_core-0.2.5-py3-none-any.whl。版本要求Python>=3.11，使用临时3.11 venv和源码副本。
原目录只读；源码文件及wheel摘要见m0-remediation/maef_source.json。未安装全局框架，未复制私钥到UIM。
另发现maef-codex-native-zh-v2.1为提示词/Skill包，与具有SQLite/P2签名的Python框架不同，未静默替换框架路线。

## 真实测试
- Core/P2/Bridge：首次48 passed、1 failed（CLI子进程PATH无python）；修正临时PATH后失败项1 passed。合计49个测试均取得有效通过记录，首次失败保留。
- contracts参考回归：26 passed。
- MAEF CLI --help及CodexCLIRunner.probe运行成功，probe明确sandbox_attested=false。
- 测试包括框架临时夹具的并发领取、租约/旧epoch拒绝、Outbox未知操作不自动重放、签名需求/基线、质量检查、集成和独立验收签名。夹具使用Fake/本地离线Runner，不是UIM真实Codex端到端。
- UIM load_project真实尝试被.multiagent/project.yaml缺失阻塞，未创建UIM数据库或会话桥接。
证据：m0-remediation/maef_tests.json和uim_maef_load.json。

## Codex实际能力
Codex CLI 0.166.0。初次沙箱内Runner启动因app-server初始化权限失败。获准在外层执行后，内部read-only夹具成功：JSONL事件可解析，Skill文件实际通过cat读取，输出符合单字段JSON Schema，退出0。
过程中WebSocket证书名称校验失败，CLI回退HTTPS后完成；保留警告，不代表网络稳定性验证通过，未关闭证书校验。
角色TOML均可解析，但根配置没有注册agents；实际角色加载、重启恢复、权限强制隔离和UIM/MAEF真实runner闭环仍未验证。
证据：runner_probe_sandbox_failure.json、runner_probe.json、role_config.json。

## 适配与审批阻塞
MAEF framework-build.json是明确标注的开发夹具，commit及artifact_digest非真实release provenance；未将其写入正式framework.lock。
UIM task/agent_result与MAEF v1.1格式和RESULT_SCHEMA不同。薄映射提案见engineering/remediation/maef_mapping.candidate.yaml及CR-M0-005。
可信框架来源、P2需求/基线/任务签名、operator trust store、独立reviewer身份和UIM接口映射尚未批准；不启动正式调度。
