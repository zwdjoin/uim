# S1开工候选评审交付与恢复入口

当前仅文档审核与候选规划完成。准确候选提交904d2435ea648fdb855441a98583a687f1b32b73，基线dbd0f3a9b45afa790f18b69b93b5a91707c048c9，独立评审见INDEPENDENT_REVIEW.md。四原稿、v0.2补充、G1–G5变更、执行计划及任务均在engineering/recovery/mvp-s1-start-20261130。旧设计分支/原稿保留，未整体合并其旧状态。

待用户决定：批准CR-S1-START-001的G1–G5，仅限first_batch列出的CT/CORE/SIM/TEST/COMP-REVIEW组件批次，采用原生Codex+MAEF文件协作，独立worktree、准确SHA、独立测试及评审、专用临时构建根；允许路径逐任务列明。申请的期限为批准后七个自然日或组件独立PR交付孰先，用户可随时撤销。CLI/依赖选择不在本次建议首批实施内，不新增许可风险。

审批清单SHA256：41bb1b1a22a694e11491180248f3ed9731add6b685372799da690ce97ce7807b，清单含10份精确摘要，不包含自身；批准源必须来自用户，不能由实施者自填批准。若批准，应另记录用户原指令、时间、各G决定、任务/路径及有效期限，再开工。本轮没有这样一份批准，文件仍APPROVAL_REQUIRED。

旧IR01–06及本轮发现处置见FINDING_DISPOSITION.md和独评报告。首批已单独闭合组件评审/PR链；最终完整S1仍依赖CLI和依赖许可批准，不称组件完成即整个S1完成。M0/M1、公共ABI、正式任务、源规范门禁及验收权威均未变；没有lease/fencing或ACCEPTED。

文档结构/摘要/原件/DAG/写集检查通过，现有424个tracked基线文件内容/Git模式不变。首次辅助检查的基线采样竞态与修正见VALIDATION_NOTES.md，未以回写产品掩盖。产品构建、17项产品场景及ASan/UBSan全部NOT_RUN。未修改既有AGENTS/config/锁/adapter、MAEF数据库或产品代码。

下一会话：核对Git→本报告→START_CHANGE及approval_manifest→独立评审→用户实际批准来源。没有有效逐项批准时仅继续文档澄清；不得重放已有试用部署计划或将旧lease记录当执行权。
