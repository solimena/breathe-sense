# BreatheSense: Research & Engineering Journey

A concise account of decisions and lessons, not a release changelog. Baseline: [PR #26](https://github.com/solimena/breathe-sense/pull/26), merged 10 December 2026 as `657eaff`. Current requirements live in the [Engineering Bible](ENGINEERING_BIBLE.md); historical ADRs and exact commits preserve provenance.

## Motivation and design

The project began with someone dear to the Product Owner in mind: explore whether an affordable, unobtrusive, voluntary breathing cue could help, without another screen or required wearable. Research on slow-paced breathing, HRV and contactless sensing informs hypotheses; it does not prove benefit or permit anxiety inference. Existing projects offer useful sensing and research approaches; BreatheSense explores the combination of a small local-first radar kit, autonomous fixed guidance and a shared portable research core. See [scientific evidence](science/SCIENTIFIC_EVIDENCE.md).

## From architecture to a working prototype

The owner retains product and architectural responsibility. A shared C++17 core runs on the ESP32-C6, native tests and WebAssembly Virtual Lab; hardware and UI are adapters. Simulations allow deterministic experiments but do not establish real measurement accuracy. The initial physical adaptation lock remains. The project uses AI assistance as disclosed in [AGENTS](../AGENTS.md).

## Optical experiments and autonomous operation

Early low digital ceilings and ambient compensation left only a few distinct RGB codes. Attempts at a permanent minimum and temporal dithering made the cue harder to read; the owner rejected them. A natural zero endpoint and default no dithering were restored (`6ece14f`). The renderer adopted a monotone colour ladder (`d86aa2e`). Mid-cycle ambient cap changes could cause actual reversals; fixed ceiling and continuous standalone were implemented (`62a900d`). The owner withdrew five-minute and absence limits for standalone while retaining timed research sessions and fault protections. Default pace changed from 12 to 6/min; white/green acquisition semantics replaced the earlier adaptive colour mapping. A more saturated green was approved on the real device. A near-linear envelope was adopted, but the owner still reports a perceived hold and local reversals at 8/min: this remains an open optical investigation. See [UX](product/UX_SPEC.md), [ADR-006](adr/ADR-006_BENCH_LED_PALETTE_AND_COMFORT_CEILING.md) and [ADR-007](adr/ADR-007_RECURRING_STANDALONE_STARTUP.md).

## Signal conditioning and resource isolation

The original waveform estimator uses the median of valid periods. Scalar vendor RR/HR conditioning was added independently: mean, median and Hampel with recovery. Held-out synthetic experiments favored Hampel for the tested artifact and sustained-change scenarios; physical accuracy remains unverified. The original measurements are retained, and conditioning does not control the light. See [benchmark](algorithms/ROBUST_SCALAR_BENCHMARK.md).

The integration in `9180cc0` caused a real control-task stack protection fault despite passing CI. Enlarged diagnostic copies and a large reset temporary were removed: robust diagnostics moved to dedicated static storage and reset became in-place. The owner observed restored startup. A subsequent missing JSON field prevented the new charts from rendering, illustrating the need to test the real serialization boundary. The engineering lesson: functional modularity also requires isolation of computational resources. The [resource checks](validation/VALIDATION_PLAN.md#embedded-resource-regression-checks) capture this lesson.

## Evidence and open work

Distinguish software tests, informal owner observations, instrumented hardware evidence and controlled participant research. Pending: independent respiratory/cardiac reference comparison and phase validation, optical output and perception, real timing/stack/heap under concurrent load, electrical/thermal and STOP verification, controlled benefit evaluation. A stable graph is not proof of accuracy; green is not a clinical state. No physical adaptive unlock until the applicable gates and reviewed protocol. Record negative and null findings.

The current optical question is not which mathematical curve looks attractive, but which representation communicates the intended breathing phases accurately and comfortably. Published visual pacing protocols motivate continuous inhale/exhale cues; they do not validate a particular RGB intensity envelope. Future changes need a documented hypothesis, objective output trace and independent perceptual/physical verification.
