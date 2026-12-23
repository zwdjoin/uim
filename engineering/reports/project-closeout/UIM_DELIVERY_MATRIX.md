# UIM 交付矩阵（最新核验基线：main `77eb42fd1f88c0ff5a5151e7be53003155066261`）

## WP1–WP3 汇总

| 工作包/切片 | 代码/成果 | PR/集成 | 验证证据 | 当前结论 |
|---|---|---|---|---|
| WP1 Core/MCU 评估 | 只读评审和差距基线 | Issue #101 记录 | 维护者评论及评审资料链接 | 有条件通过的技术评估，不是产品验收 |
| WP2-A Crypto backend | Host OpenSSL 与 MCU 候选 backend 隔离 | #110 产品合并 `b2148d2218203324462f45c004721681e1d2a5f0`；#111 文档合并 `8107ff661777e3c27174d87d9d57cd521bccd643` | PR #110 记录的 Host/候选后端 CTest、smoke、CI；非 MCU 硬件 | 已交付；目标硬件行为仍未验证 |
| WP3-A Renode RADIO | Fork RADIO PHYEND/TX/CCA 等修复迭代 | Renode Fork #1/#2 merged；#3 open；UIM #112 open | 模型/Robot/CI 有局部成功；UIM 默认 ACK NO_ACK | PARTIAL |
| WP3-B.1 Zephyr Core-only | module、nRF52840 target、独立 C11 固件 | #114 merged `58aa0c56b88199070dc4d7ee376f196c2bc4628e` | 精确 Head CI、构建/链接证据见 B1 报告 | 已交付 |
| WP3-B.2 bounded memory | 静态有界 allocator、失败与复用语义 | #115 merged `6e0890e25a6c8a51d670506abd2a672b6655a7b1` | 测试、资源报告见 B2 | 已交付 |
| WP3-B.3 Zephyr Runtime | owner thread、clock、poll/wake、provider lifecycle | #116 merged `705df83753082f0bfc0a298caf98c38ec9eebb04` | PR 精确 Head review/CI；B3 报告 | 已交付 |
| WP3-B.4 Renode 生命周期 | 真实 C11 Core ELF 单节点生命周期、故障注入 | #117 merged `2bf7e4933ca575c08d28802a787756c9ff51bc57` | Host CTest 37/37；Renode 3/3 runs × 3 generations；资源见 B4 报告 | Renode 软件验收通过；非实体硬件/无线 |
| WP3-B closeout | B4/main 文档同步 | #118 merged `ed479275e7d91ac8e18b28a85597495d56972317`; #119 merged `c2839672d5c09f5c20f45e88cd443e9102504862`; #121 merged `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`; #122 merged `77eb42fd1f88c0ff5a5151e7be53003155066261` | #121/#122 exact-head required CI and post-merge main CI passed; macOS skipped | 项目阶段收尾集成完成 |
| WP3-C.0 | 双节点 6LoWPAN/IPv6/UDP feasibility probe | 本地 commits `fea70aa…`, `a3494c3…`，未推送/未合并 | Default ACK NO_ACK；no-ACK diagnostic 3 repeats；review PASS exact final SHA | PARTIAL；未集成 main |

## UIM PR 对账

| PR | 状态 | Head | Merge SHA / 说明 |
|---|---|---|---|
| #102 | MERGED | `e143e9c6c53f45bc24d265ed4844a31cb7c9a45e` | `0fcca13427a83809ccc9df7842153c9fc29923fd` |
| #103 | MERGED | `3290052bb37f008de336dce3603d55e4592434a2` | `59cb7183ce4a0d3f8a8133522351ea2522c8fed2` |
| #104 | MERGED | `207643944f4c3b46af5360d6938195115c21ee37` | `885e9bab56fe52ea49cbc7f7c959270adbc7bec5` |
| #105/#106 | ISSUES | — | WP2/WP3 planning/authorization records; not PRs |
| #107 | MERGED | `311278aa3ddfc2905cf0cf616a89f1c01f805921` | `3fa67cc02ba1c3a76f26f0d63bcf5895cee63818` |
| #108 | MERGED | `fb20a7ee925cf7f1bafc4070967af2fe6e55a20f` | `4da0029d236d3b5d86860e968c98c8c10bd0b0bc` |
| #109 | MERGED | `fcb2b68d219faeed2ba55fca6639978a9b92ddae` | `98192f83e74579e1d4f6772d77f70b047b572575` |
| #110 | MERGED | `7471ce5ea8c7b24f391918b875428552efe8073c` | `b2148d2218203324462f45c004721681e1d2a5f0` |
| #111 | MERGED | `84f367c7f9d30051061be00eeba30fbe2c4d9703` | `8107ff661777e3c27174d87d9d57cd521bccd643` |
| #112 | OPEN | `e3b022213e959b30ee03d5efd01e87e4f8754f34` | Checks successful with macOS skipped; no formal GitHub review evidenced; do not alter in this closeout |
| #113 | ISSUE OPEN | — | WP3-B authorization request; B1–B4 budget already consumed 4/4 |
| #114 | MERGED | `e145e929df4b117622e740907a3878a5024a6fd8` | `58aa0c56b88199070dc4d7ee376f196c2bc4628e` |
| #115 | MERGED | `6a5d7ec938a8313428610cc823cf192a38524e67` | `6e0890e25a6c8a51d670506abd2a672b6655a7b1` |
| #116 | MERGED | `66cfc65aad40fb5bd20432f80daa08cd38c12866` | `705df83753082f0bfc0a298caf98c38ec9eebb04` |
| #117 | MERGED | `6df72e5266676088a3f37d154d12e239fdec9291` | `2bf7e4933ca575c08d28802a787756c9ff51bc57` |
| #118 | MERGED | `88bed59830faf939a3f47610304e10a458c7631d` | `ed479275e7d91ac8e18b28a85597495d56972317` |
| #119 | MERGED | `dda36eb6f68e9d45cd63d085fb0d364f3da3a6e3` | `c2839672d5c09f5c20f45e88cd443e9102504862` |
| #121 | MERGED | `5dde4234c0e866196ee8cdb94512b172ee6f4cb0` | `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b` |
| #122 | MERGED | `8344d6938858a5e4bb9dae07eedadb445e750c2a` | `77eb42fd1f88c0ff5a5151e7be53003155066261` |

PR #90–#100 (Studio/Core stages) are merged; exact product delivery is summarized in Issues #89/#95 and historical project records. Open PRs #80/#6/#1 are historical and unrelated to this closeout; they remain open.

## Renode Infrastructure Fork

| PR | State | Head | Merge SHA / evidence |
|---|---|---|---|
| #1 | MERGED | `3ec0d856636153dfe0d6ca3a4ae61bdfcc392acd` | `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`; Release build and PeripheralsTests passed |
| #2 | MERGED | `842c061d61095d277f972af99a08df44f60e2d29` | `d2b044d93273bd3fb91b71f2719a676a4e5b0210`; required checks passed |
| #3 | OPEN | `63fd8bfafbb1fdaba33d0b1d4086ccd246b44fc4` | CI passed; not merged; ACK/CCA follow-up scope |

## Formal status and authorization

- Issue #95 closed; Studio V0.2 five product PRs #96–#100 were delivered under its ended 5/5 authorization.
- Issue #101 remains an evaluation/planning issue, not blanket product authorization.
- Issue #113 remains open; WP3-B authorized budget 4/4 was consumed by #114–#117. #118/#119 are docs and do not count.
- Issue #106 remains open; WP3-A is partial and PR #112 remains open.
- Issue #120 remains open; C0 was authorized for 7 days from 2026-12-23 14:35:05Z. Its outcome is partial. C1–C3 are not authorized.
- No formal REQ/TC/DAG/Gate/M0/M1 status changed in this closeout.
