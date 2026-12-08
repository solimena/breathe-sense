# Why the user manual says this

Evidence-to-instruction register, reviewed 2026-12-08. This is not a clinical protocol. The English manual is the translation reference. Each localized manual uses the same source IDs, so its instructions can be audited without maintaining five copies of the bibliography.

## Source register

| ID | Type | Source and relevant location |
|---|---|---|
| M1 | Manufacturer guidance | [Seeed MR60BHA2 kit Wiki](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/), Specifications and Installation method and sensing range |
| M2 | Manufacturer technical document | [MR60BHA2 technical specification (beta), 5 March 2024](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/datasheet/MR60BHA2_Breathing_and_Heartbeat_Module.pdf), §4.1 pp.3–4, §6.3 p.9 and §7 |
| M3 | Manufacturer firmware reporting | [Seeed v1.6.12 and later reporting](https://wiki.seeedstudio.com/ha_with_mr60bha2/), Troubleshooting / Breathing & Heartbeat Detection: single stationary target, stable device, 0.5–1.5 m core zone, held/zero readings and interference. |
| S1 | Scientific evidence | Liebetruth et al., Sensors 2024;24:1003, [systematic radar review](https://doi.org/10.3390/s24031003), results/discussion: heterogeneous accuracy and motion/interference limitations |
| S2 | Public health guidance | [NHS breathing exercises for stress](https://www.nhs.uk/mental-health/self-help/guides-tools-and-activities/breathing-exercises-for-stress/), reviewed 12 June 2026: comfortable position, gentle unforced breathing |
| S3 | Scientific evidence | Fincham et al., Scientific Reports 2023;13:22141, [randomized trial](https://www.nature.com/articles/s41598-023-49279-8), N=400, ~5.5 vs 12 breaths/min, 10 min/day over 4 weeks, no demonstrated superiority on primary outcome; Shaffer & Meehan 2020, [resonance assessment](https://doi.org/10.3389/fnins.2020.570400), individualized 4.5–6.5/min assessment with cardiac interval and respiratory monitoring |
| P1 | BreatheSense design and implementation | [C1 hardware runbook](../C1_HARDWARE.md), [safety](../safety/SAFETY_SPEC.md), [C1 evidence](../C1_EVIDENCE.md) |
| P2 | Pending validation | [Placement guide](../hardware/PLACEMENT_GUIDE.md), [validation plan](../validation/VALIDATION_PLAN.md), H0/G1/G2 |
| P3 | Design decision, not therapeutic dose | [Controller specification](../algorithms/ALGORITHM_SPEC.md), [UX](UX_SPEC.md) |
| P4 | Design / data limits | [BLE](../architecture/BLE_SPEC.md), [privacy](../telemetry/PRIVACY_SPEC.md), [cardiac evidence](../science/CARDIAC_EVIDENCE.md), [PIL](../architecture/PHYSIOLOGICAL_INTEGRATION.md) |

## Instruction traceability

| Instruction | Why | Status / source |
|---|---|---|
| Use one stationary subject and an unobstructed front-facing geometry | Chest motion is small; other motion and multipath can corrupt estimates | M1/M2/S1; device-specific performance pending |
| Tabletop, 0.8–1 m starting distance | Fits intended use and beta datasheet geometry; current Wiki warns about desk use | P2, M1/M2; experimental, not manufacturer-approved seated use |
| Comfortable sitting, lying, or exploratory stationary standing | Avoid forced posture; geometry and measurement quality depend on position | M1/M2/M3/S2/P2; standing and awake lying not validated; current manufacturer sleep recommendation retained |
| Treat frozen, missing and zero sensor readings as suspect | Vendor firmware can hold readings or output zero outside valid conditions | M3/P2 |
| Wait for acquisition, not a fixed promise | Datasheet gives typical establishment time, not a validated response bound | M2/P2 |
| Avoid moving/reflection sources and vibration | Radar measurement depends on the scene | M1/S1 |
| Use correct 5 V USB supply | Kit rating, not bare-module supply rating | M1/P1 |
| Explicit Start, Stop, optional recording, no auto-resume | Agency, safety and privacy; physical checks pending | P1/P3/P4 |
| Gentle inhale/exhale, no forced pace/depth or holds | Public guidance and individualized research; trial does not justify one universal rate | S2/S3/P3 |
| Blue fixed; green adaptive only after gates | Communicate controller state, not emotional state | P1/P3 |
| Compare HR sources separately; no HRV from average BPM | Mechanical, optical and electrical measurements differ | P4/S1 |
| Stop on discomfort and seek help for severe symptoms | Precaution, not a diagnostic function | P1/S2/S3 |
| Simulator is synthetic | Software tests do not establish human efficacy or sensor accuracy | P1/P4 |

No new controller values, hardware gates or clinical claims. For extended bibliography see [research references](../science/RESEARCH_REFERENCES.md) and [cardiac evidence](../science/CARDIAC_EVIDENCE.md). For translations, preserve every warning, qualification, unit and ID. Translation drafts need native-speaker review before product release.

## Product setup paths

[DIY setup](../hardware/DIY_SETUP.md) describes existing C1 steps for independent builders. [Preconfigured product direction](PRODUCT_RELEASE_PATH.md) describes future retail experience, not an available product. No normative or licensing change.
