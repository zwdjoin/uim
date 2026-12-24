# Owner Dispatch Diagnostic Attempts

These are preserved nonfinal attempts; they are not counted as passes. Final evidence is in the parent directory's `renode-repeat-1.xml` through `renode-repeat-3.xml`.

| File | Observed issue | SHA-256 |
|---|---|---|
| `shared-renode-config-lock.log` | Renode exited before emulation because the shared config lock was invalid; rerun used isolated `XDG_CONFIG_HOME`. | `f1e3492db58a4c55c46dfdcded9d9c2e5b3a5e94feb024888c5a1881a4ae87f3` |
| `first-concurrent-test-assertion.log` | Concurrent fixture ran and exposed an outdated UART assertion. | `2d5e7ac2e14c9ab264da76c8e663f010d97355fc1c2a2984f5567defa9c62895` |
| `premature-stop-test.log` | Test shutdown preempted the existing Core immediate-work assertion; sample sequencing was corrected. | `7bafe14d42f197dbe0ad235c79d3af60561bd1201f70e1ac02bbdd3758eaa53b` |
| `robot-wait-order-test.log` | Robot waited for an earlier UART marker only after later output; assertions were reordered. | `33221c63d2aeefcaa570b4d6afd7db521cc2bbc2ed02e376aadbaec11a36bd8a` |
