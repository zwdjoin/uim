# WP3-A.3.2 progress checkpoint

## Baseline and worktrees

- UIM branch: `experiment/wp3-a-zephyr-renode`
- UIM HEAD: `cba9cd3a2fdf0cad62a5161a7736041a07f5bb32`
- Renode outer: `93cc2400fb754f6d14e9360163a1ac8d73f886f1` (v1.17.1)
- Infrastructure PR branch base: `e4b33f5431ec1590bfc639658527536a8feae158`
- Infrastructure candidate modifies `NRF52840_Timer.TASKS_SHUTDOWN` to stop and clear all timer counters; focused regression passes. Independent source review found no blocker, bound to the diff against e4b33f5. Formal GitHub Review is separate.
- Zephyr: `36940db938a8f4a1e919496793ed439850a221c2` (v3.7.0); Nordic HAL: `ab5cb2e2faeb1edfad7a25286dcb513929ae55da`; SDK 0.17.4, GCC 12.2.0.

## Current ACK status

- Request bit is set and B accepts the frame.
- HAL auto-ACK decision is true and ACK transmit path is entered.
- Exact final run still does not arm TX: B sees timer current 1,001,978 vs ramp target 130; A sees 1 vs target 130. RADIO remains Disabled, TXREADY false, `tx_armed=0`.
- Neither node emits a 5-byte ACK PSDU; Zephyr reports `Result: 5` (`NRF_802154_TX_ERROR_NO_ACK`).
- The TIMER SHUTDOWN fix is a supported model correction but is insufficient for end-to-end ACK. Temporary virtual-time trace shows B starts at 10.590 ms, stops at CC0=1 at 10.599 ms, then restarts from 1 at 10.600 ms; A's second start occurs while still running, before its 10.601 ms CC0 compare. Modeled DISABLED events at 10.575020/10.580000 ms (B) and 10.581100/10.587320 ms (A) precede these paths. Zephyr BSIM also emits DISABLED when DISABLE occurs in Disabled state, so whether repeated event handling is incorrect remains UNKNOWN.
- No 100-positive batch, negative test matrix or ACK completion claim. Do not repeat the same failure batch until the scheduling layer changes.

## Tests and evidence

- Focused TIMER tests: 3/3 pass after SHUTDOWN reset change.
- Full Infrastructure PeripheralsTests: 136 pass, 5 skip, 0 fail (141 total).
- Renode outer Release build: successful, no warnings/errors on clean-source candidate build.
- NRF52840 Robot suite: successful; 1 tagged skip; Bluetooth and Bluetooth HCI UART regressions passed.
- Exact two-node ACK run: Renode exit 0, MAC result remains NO_ACK. Full UART/Renode logs are under `shutdown-clear/`.
- Runtime binary paths/hashes and exact rerun commands are in `shutdown-clear/RUN-MANIFEST.md`.

## Scope and next step

No UIM product code, Core API/ABI, formal REQ/TC/DAG/Gate or hardware settings were changed. Continue in the same Infrastructure PR branch and WP3-A evidence directory. Next investigate the RADIO DISABLED → PPI TIMER START → COMPARE0_STOP → ACK ramp sequence using virtual-time and peripheral-event evidence; do not assume duplicate event semantics or alter ACK success state. 100 positive repetitions remain blocked until one true ACK traverses the RADIO and WirelessMedium and Zephyr completes TX successfully.

## Final exact-source revalidation (2026-12-23)

- Removed all temporary `WP3A_VT` diagnostic source statements from the outer Renode worktree. Its embedded Infrastructure diff now contains only the TIMER SHUTDOWN stop+clear change and its regression test; no RADIO behavior change.
- Rebuilt the Renode v1.17.1 outer Release app using the exact command in `shutdown-clear/RUN-MANIFEST.md`: exit 0, 0 warnings/errors. Loaded paths and hashes are unchanged: `output/bin/Release/Renode.dll` SHA-256 `a1308287c928d423a31946e4b3e9974c09ec32b2d87741143f32607cc844c34b`; `Infrastructure.dll` SHA-256 `a7e35e9843f4ac92abeeda0d99681c8e83e9fe58ab10a7e3c6788dfe0023cd6f`.
- Re-ran the exact two-node diagnostic with this rebuilt app. Renode exits 0, but this is not protocol success: A sends `FCF=0x8861` with ACK_REQ=1; B receives sequence 7 and HAL decides auto ACK is requested, then reports `tx_armed=0`, timer `now=1001978`, ramp target 130, RADIO state Disabled and TXREADY false. A and B report Zephyr `Result: 5` (NO_ACK); no 5-byte ACK PSDU is observed. Raw outputs are in `shutdown-clear/clean-final/`.
- Exact-head PR #3 CI run `51287571107` completed SUCCESS for `63fd8bfafbb1fdaba33d0b1d4086ccd246b44fc4`. PR remains OPEN and has no GitHub formal reviews (`reviews: []`). Existing source-level independent review is not a GitHub approval.
- ACK closure remains PARTIAL. Positive success count remains 0; 100 positive repetitions and negative scenarios remain NOT RUN. The timer fix is not identified as the ACK root cause. Repeated DISABLED event semantics and HAL timer scheduling remain unresolved pending direct authoritative or controlled event evidence.
