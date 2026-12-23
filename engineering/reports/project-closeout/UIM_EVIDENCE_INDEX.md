# UIM 项目收尾证据索引

最终核验时间：2026-12-23 UTC；最新 main `77eb42fd1f88c0ff5a5151e7be53003155066261`。

## GitHub 主线与 CI

- PR #119: https://github.com/zwdjoin/uim/pull/119 — Head `dda36eb6f68e9d45cd63d085fb0d364f3da3a6e3`, historical merge `c2839672d5c09f5c20f45e88cd443e9102504862` (also the C0 experiment baseline).
- PR #121: https://github.com/zwdjoin/uim/pull/121 — reviewed Head `5dde4234c0e866196ee8cdb94512b172ee6f4cb0`; merge `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`; exact-head required checks and independent docs review passed.
- PR #122: https://github.com/zwdjoin/uim/pull/122 — reviewed Head `8344d6938858a5e4bb9dae07eedadb445e750c2a`; merge/current main `77eb42fd1f88c0ff5a5151e7be53003155066261`; exact-head required checks and independent docs review passed.
- PR #119-era main push CI at `c283967…` (historical, prior to final closeout): Studio UI https://github.com/zwdjoin/uim/actions/runs/51348255004, Bootstrap structural checks https://github.com/zwdjoin/uim/actions/runs/51348254929, WP3-B Zephyr Core-only https://github.com/zwdjoin/uim/actions/runs/51348254926, Studio https://github.com/zwdjoin/uim/actions/runs/51348255030 — all SUCCESS; macOS skipped jobs excluded.
- PR #121 merge main runs at `2876466…`: Studio https://github.com/zwdjoin/uim/actions/runs/51381073084, Studio UI https://github.com/zwdjoin/uim/actions/runs/51381073087, Bootstrap structural checks https://github.com/zwdjoin/uim/actions/runs/51381073172, WP3-B Zephyr Core-only https://github.com/zwdjoin/uim/actions/runs/51381073242 — all SUCCESS.
- PR #122 merge main runs at `77eb42f…`: Studio https://github.com/zwdjoin/uim/actions/runs/51384646256, Studio UI https://github.com/zwdjoin/uim/actions/runs/51384646151, Bootstrap structural checks https://github.com/zwdjoin/uim/actions/runs/51384646312, WP3-B Zephyr Core-only https://github.com/zwdjoin/uim/actions/runs/51384646164 — all SUCCESS. macOS skipped is not counted as pass.
- PR #119 exact-Head checks include Studio/Runtime, Studio Browser, Worker ASan/UBSan, mesh ASan/UBSan, MCU crypto, product-batch, Zephyr Core-only and Ubuntu bootstrap successes. macOS checks were SKIPPED, not passed.

## WP3-B reports

- `engineering/reports/product-mvp/wp3-b/WP3-B1-ACCEPTANCE.md`
- `engineering/reports/product-mvp/wp3-b/WP3-B2-ACCEPTANCE.md`
- `engineering/reports/product-mvp/wp3-b/WP3-B3-ACCEPTANCE.md`
- `engineering/reports/product-mvp/wp3-b/WP3-B4-ACCEPTANCE.md`
- B4 SHA-256 evidence: ELF `f6ac974fd176407e1c374b6fcf3509694f10ee9066e3b51dd2ead24210b527cc`; HEX `4b29b6f2bee9d6b62defae2e567247a4923140192b97b290491686831882adb8`; map `c0509c5277b32b83bcd8f5813ac37fd893a218b4419dda5cf89418fb283124b0`.
- B4 independent review linked from PR #117 comment: https://github.com/zwdjoin/uim/pull/117#issuecomment-7993844919.
- B4 Host CTest 37/37 and Renode 3 independent runs × 3 runtime generations are recorded in the report and `evidence/b4/`.

## WP3-C.0 local-only experiment

Not present in current main. Exact experiment branch `experiment/wp3-c0-6lowpan-udp`, baseline `c283967…`, final SHA `a3494c35707102fbd98d2bb2ee1a8b8f1dface44`; previous commit `fea70aab52c637dd19d65df5aaaee51f249451e0`.

- Report: `engineering/reports/product-mvp/wp3-c/WP3-C0-REPORT.md` at the experiment SHA.
- Environment: `engineering/reports/product-mvp/wp3-c/ENVIRONMENT.md`.
- Evidence tree: `engineering/reports/product-mvp/wp3-c/evidence/` (compressed UART/Renode logs, `.resc`, Robot output and build logs).
- Renode outer SHA `93cc2400fb754f6d14e9360163a1ac8d73f886f1`; infrastructure commit `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`; API tree `d49937e93d46f602d6db5abf50c17300bf6943c2`.
- Runtime loaded `Infrastructure.dll` SHA-256 `7d907193c7c4ff2e13a2361202c099883c57f1434a3bab9c2f7b1f2b21fe957e`; Renode.dll SHA-256 `173461de4aa1b85008efd61d0674d8089c153ae91a6d5ae7ed2b41c42b2ef66b`.
- Default ACK-required run: NO_ACK; no successful ACK event closure.
- Diagnostic no-ACK/ALOHA: 56/512/1080 B, three repeat runs; 1080 B CRC32 `82e05eb1`; explicitly not acceptance.
- Independent session-Agent read-only review: PASS, exact C0 SHA `a3494c35707102fbd98d2bb2ee1a8b8f1dface44`, no blocking findings. This is not a formal GitHub review/comment or product acceptance. The reviewer noted Robot asserts the 1080-byte exchange; separate archived logs support the broader 56/512/1080 repeat claim.
- CCA controlled three-round busy/release and runtime peak RAM remain incomplete/UNKNOWN.

## PR / Issue records

- UIM PR #102–#112 and #114–#119: see `UIM_DELIVERY_MATRIX.md` and GitHub PR pages.
- Renode Fork PR #1–#3: see `UIM_DELIVERY_MATRIX.md`.
- Issues #95/#101/#106/#113/#120: https://github.com/zwdjoin/uim/issues/95, `/101`, `/106`, `/113`, `/120`.
- MAEF lock: `.maef/framework.lock.json` (0.5.2, host NOT_CONFIGURED); Progress revision 35: `.maef/progress.json`. CLI was unavailable in this environment; no recover result is claimed.
