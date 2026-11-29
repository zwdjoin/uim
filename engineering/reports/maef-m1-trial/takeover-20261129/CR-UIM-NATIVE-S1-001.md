# 首批S1原生Codex执行方式变更提案

状态：PROPOSED / 未批准 / 未生效；日期2026-11-29。仅准备变更，不修改AGENTS或已生效任务权限。

来源：本轮用户授权准备；现行AGENTS正式任务须MAEF调度、revision/lease/fencing；既有CR-M0-005及manual_m0_only；本地design/s1-candidates-20261129 d614c88与四件套归档831005c（未合并，6项独立评审问题OPEN）。这些SHA是本地线索，非本PR自动包含或批准的实现依据。

提议仅在维护者明确批准具体S1范围、四件套版本/摘要、未决项关闭、独立评审及此执行例外后，允许单个原生Codex主执行者在独立Git worktree进行首批单节点只读温度实验。继续复用S1局部DOC/CT/CORE/SIM/CLI/TEST/REVIEW任务和.maef/templates/TASK格式，不创建平行调度器或MAEF数据库。

执行记录必须列来源条款/版本/摘要、验收条件、任务依赖、允许写路径、基线及实现SHA、工作区和起止Git状态、实际命令/退出码/失败复现、测试证据/独立评审及下一步。文件模板只是记录，不自动推进任务状态。以版本受控的任务范围为依据调用scope-audit；其PASS仅证明路径匹配，不能代替来源、人审或产品验收。当前S1局部任务尚非scope-audit可直接加载的正式任务，不为让检查PASS伪造approved=true。

提议允许的产品路径仅experiments/mvp-s1/**及engineering/recovery/mvp-s1/**、engineering/reports/mvp-s1/**；临时构建放独立worktree外的明确临时目录，其写入权限也需批准。不得修改根AGENTS、公共ABI/Schema、source_manifest、baseline、任务registry、CI或现有配置。批准记录须注明如何对现行AGENTS执行条款产生限定例外，不能只将本文件改成APPROVED就假定生效。

原生Codex不声称拥有未实现的lease/fencing/Runner保障；不得多执行者并行修改同任务，同范围执行权有歧义就停止并协调。不得伪造租约、验收receipt或签名。无scheduler/runner/Bridge/数据库迁移。实际验收仍遵循有效独立流程；S1通过也不表示全局M0或百节点MVP通过。

待决定：准确材料版本及摘要、6项评审问题处置、G1～G5各项决定、执行例外起止/撤销条件、允许路径和构建位置、评审身份与验收责任。任何一项缺失保持产品实现阻断；本轮M0归档、核对和候选检查继续允许。

## 与并行新增既有成果的关系

交付前核对发现本分支已新增并保留2e4860c：engineering/reports/maef-m1-trial/mvp/UIM-MVP-CODEX-EXEC-001.yaml与REFERENCE_UPDATE_REVIEW.md。既有任务是M0只读单Agent检查候选，应优先复用；本文件仅补充若未来扩大到S1产品实验所需的限定执行方式例外，不新建第二个活动任务，也不取代该候选。两者均未生效。
