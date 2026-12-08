# Placement: one device, one person at rest

The intended BreatheSense product fits on a desk or small table, without a wearable or bed installation. **Seated operation is a research hypothesis until G1.** Do not present the following test geometry as validated manufacturer advice.

![Seated experimental layout](../assets/placement-seated.svg)

## Position options and measurement limits

![Seated, lying and standing placement schematics](../assets/placement-positions.svg)

| Position | Evidence and validation status |
|---|---|
| Seated | Priority product scenario; beta datasheet illustration, newer Wiki warning. Validate chest-height tabletop geometry. |
| Supine / lying | Vendor sleep mounting is reference geometry, not evidence of awake guidance accuracy; validate awake lying and other angles separately. Secure the unit; do not require overhead mounting for light-only guidance. |
| Standing still | Chest-height geometry is a hypothesis; no posture-specific approval found for MR60BHA2. Test separately only under reviewed safe protocol, no standing if dizzy or unstable. |
| Moving, exercise, multiple people | Not intended for vital measurements. |

[M3: Seeed firmware reporting documentation v1.6.12 and later](https://wiki.seeedstudio.com/ha_with_mr60bha2/#explanation-of-radar-sensor-data-reporting-mechanism-for-v1612-and-later) describes a single stationary target, stable radar and 0.5–1.5 m core zone. Out-of-range readings may remain at their last value; no target can produce zero and environmental motion can produce spurious HR. Do not interpret frozen or zero readings as physiology. The older beta specification lists 0.4–1.5 m; use the newer core zone as the conservative test boundary, verify exact firmware. Fixed manual guidance does not require a valid radar estimate; physical use still requires the verified stop and protocol gates.

## A practical starting geometry for G1

- Stable tabletop, approximately chest height; orient the radar front toward the chest. Keep the LED naturally visible and avoid forcing head position. One subject, comfortable supported seating.
- Start at 0.8–1 m; compare 0.6, 0.8 and 1.0 m, then other distances only within the module's documented limits. Do not recommend a single optimal distance until measured.
- Give the module time to establish a reading. The beta datasheet §4.1 gives a typical detection establishment time of 1 min; do not promise readiness on a timer.
- Keep the beam free of additional people, moving curtains/plants, reflective metal/mirrors, water movement, glass or thin wood barriers, other nearby radar sources and vibration. Use the kit's specified 5 V/1 A supply. Not a requirement for a perfectly still person: quantify natural small movements, do not instruct a participant to freeze.

![Interference examples](../assets/placement-interference.svg)

## Manufacturer evidence and its conflict

| Source | What it supports | What it does not establish |
|---|---|---|
| [M1: Seeed kit Wiki, specifications and installation](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/#installation-method-and-sensing-range) | Vital sensing up to 1.5 m; presence up to 6 m; recommends sleep only and warns about seated/exercise errors; listed interference sources | Reliable measurements on a desk |
| [M2: MR60BHA2 beta technical specification, 5 March 2024, §4.1 pp. 3–4 and §6.3 p. 9](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/datasheet/MR60BHA2_Breathing_and_Heartbeat_Module.pdf#page=9) | 0.4–1.5 m chest distance; front-facing, chest-height side mounting with seated illustration; separate inclined sleep installation | Current kit firmware desk performance, exact acquisition latency or clinically validated accuracy |

**Both documents are retained, not reconciled by assumption.** For sleep the Wiki specifies a different mounting geometry: 1 m above the bed head, 45° downward toward the bed centre, chest within 1.5 m. This is a vendor reference geometry for comparative validation, not the BreatheSense user workflow. The original diagram is linked rather than copied (datasheet marked all rights reserved). The vendor's beta datasheet lists 90% measurement accuracy without a sufficiently defined test metric here; do not convert it into an error bound or clinical claim.

## Verification rather than instructions to the user

Use [C1 hardware runbook](../C1_HARDWARE.md) and [validation plan](../validation/VALIDATION_PLAN.md). Record exact kit and radar firmware revision, distance, orientation, seated, awake supine and separately approved standing condition, movement, acquisition time and coverage. Compare respiratory rate AND phase to an independent reference, and HR against a suitable independent cardiac reference. Include failure windows and compare across conditions; do not substitute presence range for vital range. Preserve original hardware and firmware backup. If the seated signal fails, keep adaptive locked and investigate measurement limitations; no new hardware purchase is required by this document.

Original schematic drawings are illustrative, not mechanical drawings or RF coverage maps. [Source rationale](../product/USAGE_RATIONALE.md).
