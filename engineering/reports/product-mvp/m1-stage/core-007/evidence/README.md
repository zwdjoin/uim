# CORE-007 raw verification evidence

Source commit: `e4c2db78bbb861cd9fb7734ebe5859830f7eb324` (CORE-007 product implementation). These raw logs were captured from the tested source tree immediately before that commit; the commit contains exactly that tested tree. The evidence-only follow-up commit does not change product code.

- Strict C11 Debug build: `-Wall -Wextra -Wpedantic -Werror`, C11 required, extensions disabled.
- Full root CTest: 11/11 passed, including Core tests and C/C++ ABI probes.
- Core ASan + LeakSanitizer: 9/9 passed; UBSan: 9/9 passed.
- Bootstrap validator, vector check, and bootstrap build passed.
- Existing product batches S1–S4 passed: 15, 1, 2, and 19 tests respectively.
- Production archive symbol check found no `uim_event_queue_test_*` or `uim_timer_test_*` hooks.

The logs are raw command output, retained without edits. Formal M0/M1 acceptance status is unchanged.
