# Specification map

Navigation aid for [AGENTS.md](../../AGENTS.md) and [Engineering Bible](../ENGINEERING_BIBLE.md), not a replacement for normative sources. All applicable requirements bind every change. Start with mandatory cross-cutting reading, then select every impacted area. Baseline `38712788006c60c750c69af9377c0d2fbb2ab6d2`; reconcile with current main.

| Area | Normative sources | Implementation / verification entry points |
|---|---|---|
| Product and lifecycle | [PRODUCT_DESIGN](../product/PRODUCT_DESIGN.md), [USER_GUIDE](../product/USER_GUIDE.md), [ALGORITHM_SPEC](../algorithms/ALGORITHM_SPEC.md), [UX_SPEC](../product/UX_SPEC.md) | core/breathe.*, firmware/main.cpp, firmware/web.cpp, web/app.mjs; contract, replay |
| Scientific claims | [SCIENTIFIC_EVIDENCE](../science/SCIENTIFIC_EVIDENCE.md) | Public copy, decision labels, reports, manuals; independent review |
| Hardware and LED | [HARDWARE_SPEC](../hardware/HARDWARE_SPEC.md), [UX_SPEC](../product/UX_SPEC.md), [SOFTWARE_ARCHITECTURE](../architecture/SOFTWARE_ARCHITECTURE.md), [ALGORITHM_SPEC](../algorithms/ALGORITHM_SPEC.md) | firmware/main.cpp, core/breathe.*, platformio.ini; target build, contract, H0/G2 |
| Controller and measurement | [ALGORITHM_SPEC](../algorithms/ALGORITHM_SPEC.md), [SIGNAL_PROCESSING](../algorithms/SIGNAL_PROCESSING.md), [SOFTWARE_ARCHITECTURE](../architecture/SOFTWARE_ARCHITECTURE.md) | core/breathe.*, core/radar.*, simulator/lab.*, simulator/abi.cpp; contract, replay, parity |
| BLE and cardiac | [BLE_SPEC](../architecture/BLE_SPEC.md), [SIGNAL_PROCESSING](../algorithms/SIGNAL_PROCESSING.md), [SOFTWARE_ARCHITECTURE](../architecture/SOFTWARE_ARCHITECTURE.md), [DATA_MODEL](../telemetry/DATA_MODEL.md) | firmware/ble.cpp, core/breathe.*, firmware/device.hpp; HRS vectors, S11/S12, target build |
| Safety and privacy | [SAFETY_SPEC](../safety/SAFETY_SPEC.md), [PRIVACY_SPEC](../telemetry/PRIVACY_SPEC.md), [ALGORITHM_SPEC](../algorithms/ALGORITHM_SPEC.md) | All authorization, output, reset, recording and exposure paths; negative tests and gate review |
| Telemetry and storage | [TELEMETRY_SPEC](../telemetry/TELEMETRY_SPEC.md), [DATA_MODEL](../telemetry/DATA_MODEL.md), [PRIVACY_SPEC](../telemetry/PRIVACY_SPEC.md), [SOFTWARE_ARCHITECTURE](../architecture/SOFTWARE_ARCHITECTURE.md) | firmware/device.hpp, firmware/web.cpp, firmware/main.cpp, core/storage_policy.hpp; contract, report, browser, S13 |
| Local UI and reports | [DASHBOARD_SPEC](../reporting/DASHBOARD_SPEC.md), [REPORTING_SPEC](../reporting/REPORTING_SPEC.md), [DATA_MODEL](../telemetry/DATA_MODEL.md), [UX_SPEC](../product/UX_SPEC.md) | web/app.mjs, web/report.mjs, web/device.html, web/style.css; report golden, browser |
| Virtual Lab | [SIMULATION_SPEC](../simulation/SIMULATION_SPEC.md), [PHYSIOLOGICAL_MODEL](../simulation/PHYSIOLOGICAL_MODEL.md), [TEST_SCENARIOS](../simulation/TEST_SCENARIOS.md), [ALGORITHM_SPEC](../algorithms/ALGORITHM_SPEC.md), [SIGNAL_PROCESSING](../algorithms/SIGNAL_PROCESSING.md), [DATA_MODEL](../telemetry/DATA_MODEL.md) | simulator/*, web/lab*, web/scenarios.mjs, web/report.mjs, core/* if shared behavior changes; replay, parity, lab-view, browser-scenarios |
| Verification and delivery | [VALIDATION_PLAN](../validation/VALIDATION_PLAN.md), [ACCEPTANCE_CRITERIA](../validation/ACCEPTANCE_CRITERIA.md), [ROADMAP](../ROADMAP.md), [ADR-002](../adr/ADR-002_BASELINE.md), [SOFTWARE_ARCHITECTURE](../architecture/SOFTWARE_ARCHITECTURE.md) | tests/*, tools/*, .github/workflows/*, CMakeLists.txt, platformio.ini; [CI policy](../CI_POLICY.md), [hardware runbook](../C1_HARDWARE.md) |

Globs are navigation, not edit authorization. Shared core or schema changes impact all native, WASM and firmware consumers. Output/control changes require safety, hardware and UX review; privacy/data changes require API and report review.

## Decision status and companion reading

| Topic | Companion | Boundary |
|---|---|---|
| C1 baseline | [ADR-002](../adr/ADR-002_BASELINE.md) | Current binding Bible/specifications; historical proposal language is not additional approval |
| Sensor extensions | [ADR-003](../adr/ADR-003_PHYSIOLOGICAL_PLATFORM.md), [integration](../architecture/PHYSIOLOGICAL_INTEGRATION.md) | Future extension |
| Variable I:E | [ADR-004](../adr/ADR-004_ADAPTIVE_EXHALATION_RESEARCH.md), [research algorithm](../algorithms/ADAPTIVE_EXHALATION_RESEARCH.md) | Synthetic experiment only; physical gate closed |
| Constant hue | [ADR-005](../adr/ADR-005_PARTICIPANT_LIGHT_PREVIEW.md) | Virtual Lab presentation; physical policy unchanged |
| Standalone USB start | [ADR-007](../adr/ADR-007_RECURRING_STANDALONE_STARTUP.md), [power-on guidance](../product/POWER_ON_GREEN_GUIDANCE.md) | Owner-approved bench profile only; power-restoration ambiguity open; no unattended operation or physical adaptive mode |
| Power and thermal | [Power/thermal audit and runbook](../hardware/POWER_THERMAL_AUDIT.md) | Software audit only; electrical and thermal acceptance pending |
| Optical comfort and breathing curve | [LED rendering design](../product/LED_RENDERING_DESIGN.md), [ADR-006 Amendments 4-5](../adr/ADR-006_BENCH_LED_PALETTE_AND_COMFORT_CEILING.md), [issue #20](https://github.com/solimena/breathe-sense/issues/20) | Zero endpoint restored; always-lit withdrawn; bench validation pending |
| Scientific context | [Research references](../science/RESEARCH_REFERENCES.md), [clinical null results](../science/CLINICAL_OUTCOMES_AND_NULL_RESULTS.md), [cardiac evidence](../science/CARDIAC_EVIDENCE.md), [I:E evidence](../science/ADAPTIVE_EXHALATION_EVIDENCE.md) | Not clinical approval |

Read ADR itself before relying on status. For licensing/distribution read [license](../../LICENSE.md), [licensing](../../LICENSING.md), [CLA](../../CLA.md), [third-party notices](../../THIRD_PARTY_NOTICES.md) and [contributing](../../CONTRIBUTING.md) as applicable.

## Test selection

Use pinned toolchain and README/CI commands. Native changes: CMake and relevant CTest. Shared core/simulator: native, relevant replay and WASM parity. Web: relevant Node and browser tests. Firmware: target compile and relevant host tests. Include affected invariants and negative cases; full applicable CI remains required. Physical evidence is separate: see [C1 evidence](../C1_EVIDENCE.md) and [C1.2 record](../simulation/C1_2_VERIFICATION.md).

- [Research & Engineering Journey](../RESEARCH_AND_ENGINEERING_JOURNEY.md): historical rationale, non-normative.
- [Embedded resource regression checks](../validation/VALIDATION_PLAN.md#embedded-resource-regression-checks): runtime measurement contract.
