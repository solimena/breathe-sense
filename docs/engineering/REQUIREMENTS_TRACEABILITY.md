# Requirements traceability

Rows describing earlier increments are historical evidence. Current semantics are defined by [UX_SPEC](../product/UX_SPEC.md), [SAFETY_SPEC](../safety/SAFETY_SPEC.md) and the current acceptance criteria; preserve requirement IDs and historical tests without treating superseded colour, ambient, duration or absence policies as active.

Initial navigation matrix at `38712788006c60c750c69af9377c0d2fbb2ab6d2`. Maps existing requirement families to implementation and acceptance areas, not exhaustive line-by-line coverage or new test results. Exact meanings are in the source specifications and [acceptance matrix](../validation/ACCEPTANCE_CRITERIA.md). File groups are starting points for inspection, not claims that every line is verified.

| Requirement / source | Implementation area | Acceptance IDs | Existing verification entry points |
|---|---|---|---|
| [P01–P07](../product/PRODUCT_DESIGN.md) | core/breathe.*, firmware/*, web/* | AC01–03, AC08–12, AC15 | contract, target build, browser, parity; product review |
| [HW01–HW05](../hardware/HARDWARE_SPEC.md) | platformio.ini, firmware/main.cpp, firmware/device.hpp, core/radar.* | AC01, AC07, AC13–14 | target build, H0/G1/G2 physical measurements |
| [S01–S07](../safety/SAFETY_SPEC.md) | core/breathe.*, firmware/main.cpp, firmware/web.cpp, web/app.mjs | AC02–07, AC09, AC11, AC15 | tests/contract.cpp, tests/replay.cpp, browser; physical STOP separate |
| [UX01–UX04](../product/UX_SPEC.md) | core/breathe.*, firmware/main.cpp, web/lab* | AC04–07, AC14 | contract, replay S05–S10/S14/S17, browser-scenarios; physical optics pending |
| [Controller: state machine and control math](../algorithms/ALGORITHM_SPEC.md) | core/breathe.*, simulator/lab.*, firmware/main.cpp | AC02–07, AC12 | contract, replay, parity; physical adaptation locked |
| [SP01–SP03](../algorithms/SIGNAL_PROCESSING.md) | core/radar.*, core/breathe.*, simulator/lab.* | AC03–06, AC09, AC13 | contract, replay, parity; independent G1 reference |
| [Architecture](../architecture/SOFTWARE_ARCHITECTURE.md) | core/*, firmware/*, simulator/*, web/*, build files | AC01, AC12, AC14 | native/target/WASM builds, tests/parity.mjs; physical resource checks separate |
| [BLE01–BLE03](../architecture/BLE_SPEC.md) | core/breathe.*, firmware/ble.cpp, firmware/device.hpp | AC08, AC09, AC14 | contract HRS vectors, S11/S12, browser/target build |
| [T01–T03](../telemetry/TELEMETRY_SPEC.md), [data model](../telemetry/DATA_MODEL.md) | firmware/device.hpp, firmware/main.cpp, firmware/web.cpp, core/storage_policy.hpp, web/report.mjs, simulator/abi.cpp | AC09–12 | contract, S13, tests/report.mjs, browser, parity |
| [Privacy](../telemetry/PRIVACY_SPEC.md) | firmware/web.cpp, firmware/ble.cpp, web/app.mjs, storage | AC09, AC11 | contract, browser fixture; device security/delete G2 |
| [Dashboard](../reporting/DASHBOARD_SPEC.md), [report metrics](../reporting/REPORTING_SPEC.md) | web/app.mjs, web/report.mjs, web/device.html, web/style.css | AC09–11, AC15 | tests/report.mjs, tests/browser.mjs; semantic/accessibility review |
| [SIM01](../simulation/SIMULATION_SPEC.md), [model](../simulation/PHYSIOLOGICAL_MODEL.md), [scenarios](../simulation/TEST_SCENARIOS.md) | simulator/*, core/*, web/lab*, web/scenarios.mjs | AC01, AC12, AC15 | tests/replay.cpp, tests/parity.mjs, tests/lab-view.test.mjs, tests/browser-scenarios.mjs |
| [Evidence limits](../science/SCIENTIFIC_EVIDENCE.md), [user guide](../product/USER_GUIDE.md) | public copy, UI labels, reports, decisions | AC15, applicable AC02–07 | claim review and gate decisions; no efficacy inferred |
| [Validation](../validation/VALIDATION_PLAN.md), [roadmap](../ROADMAP.md), [ADR-002](../adr/ADR-002_BASELINE.md) | release evidence, CI, hardware runbook | AC01–15 | [C1 evidence](../C1_EVIDENCE.md), [C1.2 verification](../simulation/C1_2_VERIFICATION.md), actual CI/physical artifacts |

Unnumbered requirements use source path and exact section or quoted invariant; do not invent IDs. Mapping is a review aid, not certification. Consult actual verification records and later reviewed evidence. No new verification results obtained by writing this matrix.

## Per-task trace

Issue and PR carry detailed deltas, not duplicated normative text.

| Requirement + source revision | Acceptance ID | Actual file/symbol | Named assertion/artifact/review | Result/environment/limitation |
|---|---|---|---|---|
| Example: UX02 at task base | AC07 | To be specified | Envelope/quantization assertions to be named | NOT RUN (example) |
| Example: UX04 / S02 | AC02, AC07 | To be specified | STOP priority, no stale output; physical latency separate | NOT RUN (example) |

Use PASS / FAIL / NOT RUN / N/A with reason; link CI run/commit and test or artifact. Planned checks are NOT RUN; host results do not pass hardware gates. N/A must be justified. Update structural mappings when they change; preserve prior evidence records. Independent reviewer inspects actual code, dependencies, source specs and assertions. Owner decides unresolved risks and gates.

## Planned consistency checks

Candidates: links/anchors, requirement ID existence, named test references, configuration/schema compatibility and safety-invariant tests. Not implemented here; CI and classifier unchanged. Automation cannot certify semantic consistency or scientific validity. Manual conformity review mandatory; add useful checks in a separately reviewed task.
| [ADR-006 (proposed)](../adr/ADR-006_BENCH_LED_PALETTE_AND_COMFORT_CEILING.md), [LED rendering](../product/LED_RENDERING_DESIGN.md) | core/led.*, core/breathe.*, core/radar.*, firmware/main.cpp, firmware/web.cpp, web/device-view.mjs, web/app.mjs | AC02–07, AC09, AC13–14 | tests/contract.cpp (ledCeilingAndAmbient, ledShape, ledPalette, ledStop, rendererParity, radarTiming, slowObservation, presenceAndRawDiagnostics, ambientEstimator, presenceMultiTargetAndReacquisition, radarInvalidFramesAndTiming, ledLumaBoundAndTransport, ledColorFidelity, acquisitionChain), tests/device-view.test.mjs, parity, browser; optics, PWM, self-illumination and renderer rate NOT RUN physically |


## Proposed robust estimation trace (2026-12-09)

Research planning only; not implementation coverage. Coordinate with [PR #26](https://github.com/solimena/breathe-sense/pull/26) before assigning residual work. Use existing requirement IDs and exact sections; candidate numeric settings not yet approved physical defaults.

| Evidence / requirement source | Candidate implementation area | Acceptance IDs | Planned assertion / evidence |
|---|---|---|---|
| [E13](../science/RESEARCH_REFERENCES.md#e13--mr60bha2-measurement-limitations-and-robust-estimation), SP01–02, [scalar candidates](../algorithms/SIGNAL_PROCESSING.md#robust-estimation-research-contract) | core/radar.*, bounded scalar history, telemetry/report consumers | AC09, AC12, AC13 | Spike/step, zero MAD, no stale-as-fresh, raw retained, bias/coverage comparison |
| SP03, same research contract | core/breathe.*, shared candidate estimators, simulator/replay | AC01, AC09, AC12, AC13–14 | Low-rate, drift/harmonic, gap and timing fixtures; independent frequency and phase reference; target resources |
| SP02–03, S02–04, [controller measurement interface](../algorithms/ALGORITHM_SPEC.md#proposed-robust-measurement-interface-informative) | Quality assessment, core/controller boundary, diagnostic UI | AC02–06, AC09–13 | Uncertainty/ambiguity, disagreement and sustained-change recovery; no physical unlock, no restart |
| [Comparative benchmark](../validation/VALIDATION_PLAN.md#comparative-signal-processing-benchmark-proposed), [acceptance extensions](../validation/ACCEPTANCE_CRITERIA.md#proposed-signal-processing-acceptance-extensions-review-before-implementation) | Existing tests, replay, G1/G2 evidence records | AC01, AC07, AC09, AC11–15 | Frozen comparison, held-out metrics, target budgets, private physical references, STOP separate |

All planned assertions/physical checks NOT RUN. No code or schema changes in the documentation PR. Reconcile concurrent traceability edits at merge and avoid duplicate issues.


## Issues #20, #23, #24 increment (software verification only)

| Requirement | Implementation | Verification (host/CI) | Not run |
|---|---|---|---|
| #20 pure green/white, scalar γ 0.75, boundary palette commit | `core/led.hpp`, `core/led.cpp`, `core/breathe.cpp` | `contract`: ledLegibility, ledPalette, ledColorFidelity, ledStop, rendererParity | Optical measurement, human legibility |
| #20 ambient-adaptive map, no startup flash | `led::ambientFraction`, controller slews | `contract`: ledAmbientAdaptive | BH1750 self-illumination, flicker |
| #23 one-shot standalone autostart, pending-start arbitration | `core/standalone.hpp` (`decide`, `StartupArbiter`), `firmware/standalone_nvs.hpp`, `firmware/main.cpp`, `/api/v1/standalone`, USB `disarm` | `contract`: standaloneAutostart, standaloneStartupOrchestration; `tests/firmware-policy.test.mjs` (Wi-Fi/NVS source guards) | NVS error paths, reset classification, STOP timing at boot, bounded dark first frame on hardware; recurring policy |
| #24 fallback + 1:1 → 2:3 → 1:1 program | `Config::program`, controller | `contract`: timingProgram | Lab UI protocol comparison table, parity ABI inputs (not yet added) |

All physical and clinical checks NOT RUN.

## Product-behaviour remediation (owner test failure 2026-12-09; ADR-006 Amendment 4, ADR-007; software verification only)

| Requirement | Implementation | Verification (host/CI) | Not run |
|---|---|---|---|
| Always-lit withdrawn; zero endpoint restored; laboratory floor and dithering default off | `Config::minimum`/`dither` defaults, `led::Renderer`, `scalarTarget` | `contract`: breathingCorrectness, laboratoryFloorOption, ledShape, rendererParity; AC-LED01, AC-LED04 | Optical smoothness, flicker, A/B on the LED |
| Reference breathing model, one authoritative phase, no discarded time, wrap not clamp, snapshot ordering | `envelope()`, `SessionController::step` (full dt), `Renderer::evaluate` (skew, wrap), `ledTask` (snapshot before clock) | `contract`: breathingCorrectness (model cases, long-run phase, jitter, delayed/future snapshots) | Scheduler behaviour on the target |
| Startup ramp bounded to the first inhalation; ambient cap raised at boundaries only | `led::startupGain(t, Ti)`, controller cap latch | `contract`: breathingCorrectness, ledAmbientAdaptive, ledCeilingAndAmbient | BH1750 self-illumination |
| Colour fidelity, fallback, degradation never terminates; absence audit | controller (unchanged), `terminationSemantics` | `contract`: terminationSemantics, ledColorFidelity, ledPalette; AC-LED02 | Radar absence behaviour for a still person |
| Recurring standalone USB startup, reset semantics, persistent policy, no restart | `core/standalone.hpp` v3, `StartupArbiter`, `firmware/main.cpp`, `firmware/standalone_nvs.hpp`, `/api/v1/standalone*`, USB `standalone*`; ADR-007 | `contract`: standalonePolicy, standaloneStartupOrchestration; `firmware-policy.test.mjs`; AC-SA01, AC-SA02 | Cold start, replug, reset classes, STOP, power restoration |
| Persistent diagnostics, expected vs unexpected dark | `led::DarkLog`, `DarkCause`, `LiveDiag`, `web/device-view.mjs`; AC-LED03 | `device-view.test.mjs`, contract | Real cause of the earlier stop |
| Power: idle polling removed, load/wake/heap/die-temperature telemetry, runbook | `firmware/main.cpp`, `web.cpp`, `ble.cpp`, `web/device-view.mjs`; [power audit](../hardware/POWER_THERMAL_AUDIT.md); AC-PWR01 | source guards, dashboard tests | Electrical power, enclosure temperature (AC-PWR02) |

All physical, optical, thermal and clinical checks NOT RUN.
| Final LED fluidity and dashboard remediation (ADR-006 Amendment 5): ladder quantization, single palette from two HEX constants, brightness constants, timing and cycle diagnostics, responsive dashboard | `core/led.hpp/.cpp`, `core/breathe.*`, `firmware/main.cpp`, `firmware/web.cpp`, `web/device.html`, `web/app.mjs`, `web/device-view.mjs`, `web/style.css` | `contract`: ledOpticalResolution, ledColorFidelity, rendererParity; `tools/led_profiles.cpp`; node `device-view`/`firmware-policy`; `tests/browser-dashboard.mjs`; physical results NOT RUN |
| Robust vendor RR/HR conditioning (observational, bypassable, originals preserved) | `core/robust.hpp`, `core/radar.*` (additive raw accessors), `firmware/main.cpp`, `firmware/web.cpp`, `simulator/lab.*`, `web/robust-view.mjs`; [benchmark](../algorithms/ROBUST_SCALAR_BENCHMARK.md) | `robustScalars()` in contract, `robust-view.test.mjs`, dashboard and lab browser checks | Physical accuracy, on-device cost, renderer cadence (NOT RUN) |
| [BLE_INGEST_V1](../architecture/BLE_INGEST_V1.md) (issues #31, #32, #36; unreleased 1.1.0) | core/ingest.hpp, firmware/ingest.cpp, firmware/web.cpp, web/ingest-view.mjs, ios/ | none new (not a gate); AC01, AC07 unaffected | tests/ingest.cpp, tests/ingest-view.test.mjs, tests/firmware-policy.test.mjs, tests/browser-dashboard.mjs, `swift test`; physical iPhone and ESP32-C6 steps NOT RUN |
