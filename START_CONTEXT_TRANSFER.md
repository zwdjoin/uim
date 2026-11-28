# 启动指南
解压到独立目录；不要覆盖已有仓库。先运行 `shasum -a 256 -c FILE_MANIFEST.sha256`，再按README安装校验依赖。执行 `python tools/bootstrap/validate.py` 与 `python tools/bootstrap/validate_context.py`；严格模式 `python tools/bootstrap/validate.py --strict` 目前应返回2。
原文暂存示例：`python tools/bootstrap/stage_original.py UIM-SPEC-001 0.1.0 /path/to/original.md --source "原会话标题及消息位置"`。版本必须以实际原文为准。暂存不自动认定全文或批准。
在Codex打开目录，使用HANDOVER.md接管提示词。若远端为空，可在审查文件后执行 `git init -b main`、`git add .`、`git commit -m "Initialize UIM context transfer V0.1.0"`、`git remote add origin git@github.com:zwdjoin/uim.git`、`git push -u origin main`。若远端已有提交，先clone并对照差异，在独立分支提交，禁止强推。此包未实际提交。
