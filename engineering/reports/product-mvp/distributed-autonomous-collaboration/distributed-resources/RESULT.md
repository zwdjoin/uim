# Distributed Resource Management Validation

- Product implementation commit: `7e6b00a711eff5af4583aa89bf7f58b56bc68c5f`
- Validation type: local engineering tests; not MAEF Runner evidence and not formal product acceptance.
- Language modes: repository strict C11 and C++17 configurations.
- Platform: Linux x86_64.
- macOS: deferred validation backlog; not passed.

Full repository CTest result for this implementation commit:

- Debug/bootstrap: 54/54 passed.
- ASan/LSan: 54/54 passed.
- UBSan: 54/54 passed.

The tests include Core resource C ABI layout checks, authenticated resource
queries, default-deny and session-generation checks, bounded timeout/UNKNOWN
behavior, cache expiry, a real three-Core chain query through the simulator,
existing remote Capability and multi-hop regressions, and lifecycle/scale tests.

Raw CTest logs are stored beside this file. `sha256sums.txt` records their
integrity hashes.
