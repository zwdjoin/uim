# WP3-A.3.2 exact candidate run manifest

## Inputs

- Renode outer source: `93cc2400fb754f6d14e9360163a1ac8d73f886f1` (v1.17.1).
- Infrastructure source base: `e4b33f5431ec1590bfc639658527536a8feae158`; only candidate change was TIMER `TASKS_SHUTDOWN` stop+clear and its regression test. `git diff` SHA-256 at the final outer candidate: `511315dfc87271b504d3f10736ce596516e68b9f197a46537e9b39b18de98817`.
- Zephyr source: `36940db938a8f4a1e919496793ed439850a221c2` (v3.7.0); Nordic HAL `ab5cb2e2faeb1edfad7a25286dcb513929ae55da`; SDK 0.17.4, GCC 12.2.0.
- Node A diagnostic ELF SHA-256: `b274af833680f4f45834370e5fba4a74f75aeb04ca3196c5e674cd04a150cbf0`.
- Node B diagnostic ELF SHA-256: `f6c682f5ebe8363f917cd28731b6c0b3c226262ba60f59ab049303e475a17aea`.
- These two ELFs include temporary Zephyr HAL diagnostic printks. They are trace-only diagnostic builds; the corresponding source checkout was restored. They are not positive acceptance artifacts.

## Build and loaded assemblies

Command:

```bash
XDG_CONFIG_HOME=/workspace/wp3a32-xdg \
DOTNET_CLI_HOME=/workspace/.dotnet-home-wp3a3 \
NUGET_PACKAGES=/workspace/.nuget-wp3a3 \
PATH=/workspace/.tooling/dotnet:$PATH \
dotnet build src/Renode/Renode.csproj -c Release --no-restore
```

Result: exit 0, build succeeded, 0 warnings, 0 errors. Outer source files contain no temporary `WP3A_DEBUG` instrumentation in this final build.

Runtime command wrapper: `/workspace/wp3a32-renode-clean/renode` (invokes `/workspace/wp3a32-renode-clean/output/bin/Release/Renode.dll`).

- Renode.dll runtime path: `/workspace/wp3a32-renode-clean/output/bin/Release/Renode.dll`
- Renode.dll SHA-256: `a1308287c928d423a31946e4b3e9974c09ec32b2d87741143f32607cc844c34b`
- Infrastructure.dll runtime path: `/workspace/wp3a32-renode-clean/output/bin/Release/Infrastructure.dll`
- Infrastructure.dll SHA-256: `a7e35e9843f4ac92abeeda0d99681c8e83e9fe58ab10a7e3c6788dfe0023cd6f`

## Validation commands and outcomes

- Focused TIMER tests (with `XDG_CONFIG_HOME=/workspace/wp3a32-xdg`): `dotnet test src/Infrastructure/src/Emulator/Peripherals/Test/PeripheralsTests/PeripheralsTests.csproj -c Release --filter 'FullyQualifiedName~NRF52840_TimerTests' --logger 'console;verbosity=normal'` — exit 0, 3 passed.
- Full peripheral suite: `dotnet test src/Infrastructure/src/Emulator/Peripherals/Test/PeripheralsTests/PeripheralsTests.csproj -c Release --no-restore --logger 'console;verbosity=minimal'` — exit 0, 136 passed, 5 skipped, 0 failed (141 total).
- NRF52840 Robot: `/workspace/.venv-wp3a3-robot/bin/python tests/run_tests.py -T robot --skip-building tests/platforms/NRF52840.robot` with PATH including `/workspace/.tooling/dotnet` and this Renode worktree — exit 0, suite success; 1 explicitly tagged test skipped; XML saved as `nrf52840-robot-output.xml`.
- ACK diagnostic scenario: Renode exit 0. Raw script, complete Renode log and both UART logs are saved in this directory. Result is not success: HAL returns `tx_armed=0`, A and B both report `Result: 5`; no ACK PSDU is observed.

## Generated Robot output note

The run wrote Robot artifacts under `/workspace/wp3a32-renode-clean/tests/tests/`. That directory was already present in this outer worktree before this turn; artifacts were left in place and the run's XML was copied here. No UIM product source or Core API/ABI was changed.

## Final clean-probe rerun

After the temporary `WP3A_VT` instrumentation had been removed from source, the outer app was rebuilt with the command above and the diagnostic scenario was re-run. Exact rerun artifacts are under `clean-final/` (`two-node.resc`, `renode.log`, both UART logs). Command:

```bash
XDG_CONFIG_HOME=/workspace/wp3a32-xdg DOTNET_CLI_HOME=/workspace/.dotnet-home-wp3a3 NUGET_PACKAGES=/workspace/.nuget-wp3a3 PATH=/workspace/.tooling/dotnet:$PATH /workspace/wp3a32-renode-clean/renode --disable-xwt --console --execute 'logLevel -1; include @/workspace/uim-wp3-a/engineering/reports/product-mvp/wp3-a/evidence/wp3-a3-2/shutdown-clear/clean-final/two-node.resc; quit'
```

Process exit code: 0. Protocol result: FAIL / NO_ACK on both nodes. A has ACK_REQ=1, B accepts seq 7 and HAL decides auto ACK, but its ACK transmit call reports `tx_armed=0`, `now=1001978`, `ramp=130`, RADIO Disabled and TXREADY false. A and B each report `Result: 5`; the Renode log has no 5-byte ACK PSDU. The process exit code is not a MAC success signal.

The command rebuilt the exact-source application after deleting all temporary `WP3A_VT` lines from the outer embedded Infrastructure source. Assembly paths and hashes remained as listed above. This rerun is diagnostic only; its firmware still contains temporary Zephyr HAL printk statements and is not acceptance firmware.
