# WP3-A.3.2 ACK layered diagnosis (current checkpoint)

## Result

ACK closure is **PARTIAL / NOT CLOSED**. The exact clean-source outer Renode build with the candidate TIMER fix still reports `NO_ACK`; no positive ACK trial is counted.

## Layered observations

| Layer | Evidence | Result |
|---|---|---|
| Zephyr packet construction | Final UART: `A_TX_FCF=0x8861 ACK_REQ=1` | PASS |
| Receiver delivery | Final UART: `B_RX_FCF=0x8861 ACK_REQ=1`, `B_RX_OK seq=7 payload=UIM-REQ` | PASS |
| Nordic HAL auto-ACK decision | Diagnostic UART: `filtered=1 parse=1 req=1 auto=1`; HAL entered `nrf_802154_trx_transmit_ack` | PASS |
| ACK buffer generation | HAL calls ACK builder before TX; exact ACK bytes were not logged | SOURCE-VERIFIED / CONTENT UNKNOWN |
| ACK TX scheduling | B: `tx_armed=0 now=1001978 ramp=130 fem=1 radio_state=0 txready=0`; A: `tx_armed=0 now=1 ramp=130 ...` | FAIL |
| ACK RADIO / medium TX | No 5-byte ACK PSDU in exact final Renode Noisy log | NOT OBSERVED |
| Sender ACK receive/match | A reports `Result: 5` (`NRF_802154_TX_ERROR_NO_ACK`) | FAIL |
| Zephyr socket submission | App prints submission separately from MAC completion | Not ACK evidence |

## Findings and limits

1. Zephyr 3.7.0 Nordic HAL calls `TASKS_SHUTDOWN` at the start of RX-frame setup and comments that it must force the TIMER to stop and count from 0 (`nrf_802154_trx.c`, `nrf_802154_trx_receive_frame`). The Renode model previously only stopped the timer. This is a real model-contract gap supported by the HAL comment and its use of SHUTDOWN instead of STOP/CLEAR (Anomaly 78); Zephyr BSIM also resets on SHUTDOWN, while explicitly noting its reset detail is an assumption.
2. A candidate Infrastructure fix now stops and clears each internal timer value on SHUTDOWN. Its focused regression verifies reset to zero, remains stopped, then restarts. This fix alone does **not** close ACK: exact final E2E still returns NO_ACK.
3. Temporary event instrumentation recorded a virtual-time split: B TIMER START at 10.590 ms from 0, COMPARE0 at 10.599 ms at count 1, then another START at 10.600 ms while stopped at count 1. A's second START at 10.600 ms happened while the timer was still running; its COMPARE0 followed at 10.601 ms. B's timer therefore resumed after compare-stop and ran during the long receive wait. Exact virtual-time lines are in `shutdown-clear/virtual-event-trace.log`.
4. RADIO DISABLED events occurred with modeled state already Disabled at 10.575020/10.580000 ms on B and 10.581100/10.587320 ms on A. These observations explain the duplicated startup path, but do not alone prove a Renode defect: Zephyr BSIM source also assumes a DISABLED event when DISABLE is issued in Disabled state. Whether the HAL's second start is expected in the target hardware sequence remains unresolved. No RADIO state semantics were changed from this observation.
5. At the failed ACK attempt, B's timer count is well beyond its ramp compare; A's attempt sees count 1 equal to the stopped compare, so it does not advance to the 130-tick target. Both return `tx_armed=0` before any ACK PSDU is emitted.
5. Existing `ShouldDeliver802154AckFrameOverWirelessMedium` injects an ACK PSDU and proves transport only. It does not prove Nordic HAL automatic generation, TX scheduling, ACK matching, or Zephyr success.

## Validation snapshot

- Focused `NRF52840_TimerTests`: 3/3 passed after the candidate SHUTDOWN clear change.
- Full `PeripheralsTests`: 136 passed, 5 skipped, 0 failed (141 total).
- Renode outer Release build: passed, 0 warnings/errors for the clean-source candidate build.
- `tests/platforms/NRF52840.robot`: passed; 1 explicitly skipped test (UARTE shell), macOS not involved.
- Final two-node diagnostic E2E: Renode exit 0, but both MAC transmissions report `Result: 5`; ACK closure FAIL.
- 100 positive ACK repetitions: NOT RUN; blocked until one real ACK is emitted, received and matched.
- Negative ACK and repeat scenarios: NOT RUN; a correct positive path is not established.
- No physical nRF52840, RF or power testing was performed.

Exact commands, DLL hashes, UART logs and Renode output are in `shutdown-clear/`. Test failures from an initially misconfigured config-lock path and an incorrect first test assertion were retained in the session; successful reruns are separate results and do not erase those failures.

## Exact-source rerun after removing temporary model probes

The temporary virtual-time source probes were removed and the outer Renode application was rebuilt. The embedded Infrastructure candidate retained only TIMER SHUTDOWN stop+clear and its regression. A new run under `shutdown-clear/clean-final/` reproduced the same failure: Zephyr exits no protocol path successfully; both nodes report NO_ACK and neither shows an ACK PSDU. Renode process exit code 0 only means the simulation command completed. This rules out the temporary probe statements as a condition for the observed failure, but it does not establish the underlying ACK root cause.

CI for Infrastructure PR #3 exact HEAD `63fd8bfafbb1fdaba33d0b1d4086ccd246b44fc4` completed SUCCESS in run `51287571107`. The PR is still OPEN and GitHub formal review list is empty. A separate source-level review found no blocker for the narrow TIMER diff, but is not a GitHub formal approval.
