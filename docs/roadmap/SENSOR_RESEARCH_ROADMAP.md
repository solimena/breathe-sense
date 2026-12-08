# Optional physiological sensor research roadmap

This companion roadmap is additive; it does not expand the running C1 issue or authorize medical use.

| Stage | Deliverable | Gate |
|---|---|---|
| C1 (existing) | Single radar kit, actual generic HRS client with optional RR intervals, source-specific data, reports and simulator | Existing software acceptance criteria |
| H0/G1/C2 (existing) | Compare radar respiratory and cardiac measurements with independent references, real BLE interoperability, document coverage and error | Existing hardware/safety gates |
| E1 (future proposal) | Versioned provider capability registry, local companion/import boundary, cross-source time/provenance contract, synthetic conformance fixtures | Owner approval, no C1 rewrite |
| E2 (future proposal) | Apple HealthKit saved ECG import and Polar SDK ECG capture as optional adapters, local waveform viewer/export, alignment and quality report | Permission, device/API and physical verification |
| E3 (future proposal) | Reference-validated beat intervals, HRV/coupling analysis, potential sensor-selection/fusion evaluation, optional additional modalities | Independent measurement validation, reviewed protocol |
| G3 / further research | Supervised comparative evaluation of benefit and any proposed adaptation changes | Appropriate ethics/regulatory review and evidence |

Prioritize reference-quality beat timing and ECG, not collecting every possible metric. A native phone companion is optional, not required for base use. Research must report negative results, unsupported devices and missing data. More sensors do not confer medical-grade performance or establish anxiety. Never change physical control based on new metrics without a separate reviewed ADR and validation.
