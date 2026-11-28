# UIM Bootstrap V0.1.0 — 候选工程包

此包是 M0 工程准备资产，不是完整冻结规范或已实现产品。15份规范路径均为明确缺失占位，原文片段另存；不要用摘要替代。任务、测试和场景均为候选定义。MAEF 是外部框架，不在此实现。

## 本地启动（Linux/macOS）

```bash
cd uim-bootstrap-v0.1.0
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements-bootstrap.txt
python tools/bootstrap/initialize_project.py
cmake --preset bootstrap
cmake --build --preset bootstrap
ctest --preset bootstrap
python tools/bootstrap/validate.py --strict
```

最后命令预期退出2（严格冻结尚阻塞），并非产品测试失败。普通校验仅检查候选结构。CMake只编译候选头文件，不存在正式Core或Simulator。

## 交给 Codex

1. 把完整原始对话导出的15份规范放到 `engineering/source_manifest.yaml` 指定路径，保留原文及版本；核对SHA256及审批。不要删除缺失标记来绕过门禁。
2. 在新目录执行 `git init -b main`，核对文件后自行提交。不要直接覆盖已有仓库。
3. 使用 Codex 打开此目录，读取 `START_CODEX.md`，先执行 M0。检查已有 MAEF 真实接口，再做薄适配；不要执行未验证的 maef 命令。
4. 校对任务DAG、原始验收号、测试向量，补齐每项可执行验收，冻结公共契约；独立评审批准后才能启动 M1–M5。

## 文件导航
- `specifications/`：原文占位和真实片段；`engineering/source_manifest.yaml`：来源状态。
- `engineering/tasks/`、`task_dag.json`、`traceability/matrix.csv`：候选任务与追踪。
- `schemas/`、`contracts/`、`include/uim/`：未冻结候选公共契约。
- `test_vectors/`、`scenarios/`：参考测试输入与候选场景。
- `.agents/skills/`、`.codex/`、`engineering/agent_profiles/`：候选角色与规则。
- `VALIDATION_REPORT.md`：实际验证报告；`FILE_MANIFEST.sha256`：交付时文件摘要（不含自身）。


## Context Transfer V0.1.0
先阅读 CONTEXT.md、HANDOVER.md、START_CONTEXT_TRANSFER.md。原文状态见 engineering/context_sources.yaml；仍以 source_manifest.yaml 为冻结门禁。迁移整理稿不能替代规范。
