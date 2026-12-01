# M0工程与候选契约独立评审

评审者：原生独立子Agent /root/m0_independent_review，未参与候选工具或契约编写。准确候选01bfb60e899bae9dfb65d54fe07415496a3ea416，对比main fa3c403cc3ccb7b87622dc3125471a1754ad98ce。

结论：未发现阻断本批候选工程工具及契约文档提交人工审核的问题。不是公共契约冻结、CR批准、正式权限扩展、M0通过或ACCEPTED。

## 实际审阅

已读取AGENTS、baseline/source清单、CR-M0-001至005的候选边界、现有gate policy与核查工具、新增14份ct候选、契约矩阵及24任务工程输出审计。14候选均UNFROZEN、approval=null。CT002保留C标量不携带clock/domain/epoch事实，跨域转换和错误值仅为建议；公共128位身份不被S1 uint64替代。CT003/004/005拆分既有事实与新提议，S1表复制/user借用/同步接口明确仅局部有效。

任务对账涵盖deliverables与required_artifacts并集，包含证据报告路径；path_revision_proposal.json明确18项旧候选权限仍漏交付物的建议路径，仅提案不生效。没有通过改写任务权限掩盖缺口。

工具evaluate拒绝畸形policy/evidence及空或重复必需门禁，校验项目内普通文件，拒绝链接/逃逸/特殊文件和重复artifact；CLI未知任务、缺参、读取失败保持结构化BLOCKED/exit2。READY_FOR_INDEPENDENT_REVIEW仅表示候选完整性，reviewer字符串不认证身份。JSON严格解析、拒重复键和NaN/Infinity；YAML兼容输入保留。

## 发现与关闭

1. 初稿CT003/004/005把新增建议或S1局部规则混入existing_constraints，易误称公共既有契约。修订为observed_current和PROPOSED明确分层，补精确S1来源，已关闭。
2. 初稿load统一YAML解析，扩大.json证据语法，可能接受未加引号键/尾逗号。修订为按.json严格解析，补反例且保留YAML正例，已关闭。修复前探针原件由工具作者归档。
3. 主Agent补充发现任务审计遗漏deliverables证据路径。最终报告以两类交付并集核对，未将旧7项统计当完整缺口，已关闭。

## 独立验证

准确01bfb60执行PYTHONDONTWRITEBYTECODE=1 /private/tmp/maef-contracts-py311/bin/python -m unittest discover -s tests/m0 -v：14项通过，exit0（0.226秒）。本Reviewer另做14候选approval=null/UNFROZEN断言通过；Git diff保护路径检查无输出：AGENTS/.codex、公共schemas/include、正式tasks、source/baseline/framework锁与adapter、experiments产品、CI未改变。结构报告为PASS_CANDIDATE_STRUCTURE_ONLY，不是产品测试。

早期WIP独立13项通过不冒称最终结果；新增严格JSON反例后按最终SHA重跑14项。未运行产品契约测试、未恢复15份规范、未签发正式任务或租约。候选源码/文件能通过结构检查不证明语义充分或批准身份可信。
