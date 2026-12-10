# Engineering Bible v2.0 — 2026-12-08
Consolidated specification baseline following merged PR #26; this documentation revision is subject to owner review. Consolidates v1.0.1, ADR-001 v1.1.0 and later decisions; previous TFT, dual MCU and fail-dark-on-transient-radar-loss requirements are superseded. MUST = binding; SHOULD = recommended; MAY = optional. Numerical controller constants are proposed engineering defaults for simulation, not clinically validated prescriptions. Change via ADR.

## Normative documents
| Area | Document |
|---|---|
| Product | [PRODUCT_DESIGN](product/PRODUCT_DESIGN.md), [USER_GUIDE](product/USER_GUIDE.md) |
| Evidence | [SCIENTIFIC_EVIDENCE](science/SCIENTIFIC_EVIDENCE.md) |
| Hardware | [HARDWARE_SPEC](hardware/HARDWARE_SPEC.md) |
| Software | [SOFTWARE_ARCHITECTURE](architecture/SOFTWARE_ARCHITECTURE.md), [BLE_SPEC](architecture/BLE_SPEC.md) |
| Algorithms | [ALGORITHM_SPEC](algorithms/ALGORITHM_SPEC.md), [SIGNAL_PROCESSING](algorithms/SIGNAL_PROCESSING.md) |
| Experience | [UX_SPEC](product/UX_SPEC.md) |
| Safety | [SAFETY_SPEC](safety/SAFETY_SPEC.md) |
| Data | [TELEMETRY_SPEC](telemetry/TELEMETRY_SPEC.md), [DATA_MODEL](telemetry/DATA_MODEL.md), [PRIVACY_SPEC](telemetry/PRIVACY_SPEC.md) |
| Web | [DASHBOARD_SPEC](reporting/DASHBOARD_SPEC.md), [REPORTING_SPEC](reporting/REPORTING_SPEC.md) |
| Virtual lab | [SIMULATION_SPEC](simulation/SIMULATION_SPEC.md), [PHYSIOLOGICAL_MODEL](simulation/PHYSIOLOGICAL_MODEL.md), [TEST_SCENARIOS](simulation/TEST_SCENARIOS.md) |
| Verification | [VALIDATION_PLAN](validation/VALIDATION_PLAN.md), [ACCEPTANCE_CRITERIA](validation/ACCEPTANCE_CRITERIA.md) |
| Delivery | [ROADMAP](ROADMAP.md), [ADR-002](adr/ADR-002_BASELINE.md) |

## Current behaviour and resource discipline

[UX_SPEC](product/UX_SPEC.md) defines the current light and [SAFETY_SPEC](safety/SAFETY_SPEC.md) the continuous standalone exception. Physical adaptation remains locked. Earlier ADR decisions remain historical where explicitly superseded.

Functional modularity MUST include bounded and isolated computational resource use. Preserve stack, heap and real-time margins; keep diagnostic consumers independent of control and STOP. The [agent contract](../AGENTS.md) and [validation plan](validation/VALIDATION_PLAN.md#embedded-resource-regression-checks) govern verification. See the [research journey](RESEARCH_AND_ENGINEERING_JOURNEY.md) for the rationale.

## Release gates
H0 hardware identity, pinout, original firmware and recovery. G1 physiological measurement validity, including seated rest, phase and confounders. G2 technical integration, stop and privacy. G3 clinical/benefit study separate from software release. H0/G1 + stop verification + approved protocol mandatory before real adaptive use; G2 before standalone release. No automatic approval. Manual guidance is voluntary and subject to verified stop. C1 builds and simulates all V1 capabilities; C2 physical validation and correction; C3 only as needed. Three cycles is a target, not a guarantee.

## Companion visual documentation (informative)
- [Visual architecture](architecture/VISUAL_ARCHITECTURE.md)
- [Actual hardware and manufacturer photos](hardware/HARDWARE_PHOTOS.md)
- [Illustrated quick start](product/QUICK_START.md)
- [Research references and visual evidence](science/RESEARCH_REFERENCES.md)

These guides explain the baseline; they do not change any normative requirement.

## Cardiorespiratory extension documentation (informative)
- [Cardiac evidence](science/CARDIAC_EVIDENCE.md)
- [Physiological Integration Layer](architecture/PHYSIOLOGICAL_INTEGRATION.md)
- [Sensor research roadmap](roadmap/SENSOR_RESEARCH_ROADMAP.md)
- [Proposed ADR-003](adr/ADR-003_PHYSIOLOGICAL_PLATFORM.md)

No change to the running C1 issue or release gates.

## Public manuals (informative)
[Five language user manuals](product/manual/README.md), [placement guide](hardware/PLACEMENT_GUIDE.md) and [instruction rationale](product/USAGE_RATIONALE.md) explain existing requirements and validation boundaries. No normative change.
