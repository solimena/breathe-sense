# Agent contract
Read docs/ENGINEERING_BIBLE.md and every linked normative file before coding. MUST requirements and safety gates are binding. User is product owner; architecture/spec changes require explicit ADR approval. Implement one coherent C1 PR, not a sequence of experimental rewrites. Do not modify unrelated code, use cloud services or add hardware. Never use a personal dataset, credentials, real device identifiers or physiological readings in GitHub/CI. Only synthetic fixtures.

- Use a single portable C++17 core, deterministic clock-injected host tests and same source compiled for device and browser/WASM. No independent JS controller.
- Use a single reproducible C6 target stack; verify vendor APIs, pins and licensing, pin versions. No fake hardware success; separate mock, build, physical and clinical results.
- Adaptive feature OFF on physical device until H0/G1, stop verification and reviewed protocol; simulation may exercise it explicitly. Do not interpret a software test as clinical validation.
- Deliver actual BLE HRS client, radar adapter, RGB/BH1750, local browser UI, reports and virtual lab in C1; no mandatory Home Assistant or Apple app.
- No automatic session start, diagnosis, target BPM, forced breathing or HRV optimization. STOP always wins.
- Open a PR; do not merge without owner approval. Report tests, command outputs, coverage of acceptance IDs, unresolved gates, dependencies, flash/recovery steps and resource measurements. Keep documentation synchronized. If blocked, preserve safe modes and report the blocker; never silently relax a criterion.
