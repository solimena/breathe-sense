# BreatheSense 1.1.0 — Connectivity and physiological research architecture

**Status: proposed / unreleased.** Development branch: `develop/1.1.0`. Stable baseline: [v1.0.0](https://github.com/solimena/breathe-sense/tree/v1.0.0), commit `01f3ec633a4807040401084ef1e50d7605ff88e2`. This document describes the target runway, not implemented capabilities. It does not override approved ADRs, the Engineering Bible or physical validation gates.

## Architecture

```mermaid
flowchart TD
 subgraph Sources["Independent physiological sources"]
  R["MR60BHA2 radar<br/>Respiration / HR"]
  W["Apple Watch"]
  H["Other BLE wearables<br/>HR / optional intervals"]
  W --> I["iPhone<br/>Existing HRS bridge / authorized HealthKit import"]
 end
 R --> U["UART adapter"]
 I -->|Live HRS| B["BLE HRS central adapter"]
 H --> B
 I -.->|Timestamped imports / bounded summaries| K["Local companion / HealthKit adapter"]
 U --> P
 B --> P
 K -.-> P
 P["Physiological Integration Layer<br/>Capabilities · time · quality · provenance"]
 P --> X["Clock synchronization / alignment"]
 P --> Q["Per-metric source arbitration<br/>Preferred valid wearable HR; radar fallback"]
 X --> V
 X --> A
 Q --> T
 Q --> A
 P -->|Existing respiratory input path only, unchanged| C["Biofeedback<br/>Existing C++ core / safety / LED"]
 P --> V["Sensor Validation<br/>Agreement / coverage / latency"]
 P --> A["HRV Analytics<br/>Intervals / RSA / coupling"]
 P --> D["Local session recorder<br/>Consent / bounded storage"]
 A -.-> L["Resonance Lab<br/>Candidate assessment"]
 A -.-> E["Research Lab<br/>Protocol comparison"]
 D --> V
 D --> E
 C --> T["UI transport abstraction<br/>Wi-Fi / BLE GATT / native bridge"]
 V --> T
 A --> T
 L -.-> T
 E -.-> T
 D --> T
 T --> F["Existing dashboard / charts<br/>Local exports / scientific reports"]
 S["Synthetic Virtual Lab<br/>Shared portable C++ / WASM"] -.-> F
 classDef source fill:#e8eff7,stroke:#7389a5,color:#243f58
 classDef core fill:#dceee9,stroke:#478674,color:#21493f
 classDef research fill:#f5f1e6,stroke:#a88b54,color:#584321
 class R,W,H,I,U,B,K source
 class P,X,Q,C,D,T,F core
 class V,A,L,E,S research
```

Dashed paths are conditional research/extensions; all new paths require implementation and verification. Analytics and full waveform storage may run locally on the phone or PC, not necessarily on the C6. The controller remains independent of external sources. Cardiac observations do not drive physical guidance; STOP and existing standalone behavior remain unchanged.

### Connectivity and trust

```mermaid
flowchart LR
 W["PC / Android<br/>HTTPS Web Bluetooth"] --> G["Authenticated BLE GATT peripheral"]
 I["iPhone<br/>Reuse existing local BLE solution first"] --> G
 H["iPhone HRS bridge / compatible wearable"] --> C["Existing BLE HRS central"]
 N["Existing Wi-Fi dashboard"] --> A["Authorized device API"]
 subgraph Device["ESP32-C6"]
 G --> A
 C --> P["PIL"]
 A --> P
 P --> S["Existing controller and recorder"]
 end
```

- No proprietary watchOS application. No required cloud, subscription or extra MCU. Reuse existing HRS adapter, dashboard, report pipeline, simulation and licensed/free components before new development.
- Secure initial enrollment, encrypted/bonded connections where supported, revocation and bounded reconnection. No unauthenticated commands or telemetry. Safari lacks native Web Bluetooth; prove iPhone route on real hardware before claiming support. Do not weaken current Wi-Fi authorization.
- BLE central/peripheral coexistence, Wi-Fi coexistence and five embedded resource budgets require measurement against v1.0.0. Offload heavy analytics and waveform storage when appropriate.
- Existing [PIL](PHYSIOLOGICAL_INTEGRATION.md), [BLE specification](BLE_SPEC.md), [data model](../telemetry/DATA_MODEL.md) and [cardiac evidence](../science/CARDIAC_EVIDENCE.md) remain the starting point. ARCH-01 must reconcile versioned interfaces and proposed ADRs before runtime work.

## Observation and research capabilities

| Metric | Source | Delivery and use |
|---|---|---|
| HR | Radar / HRS wearable | Live comparison with aligned windows |
| Respiratory rate / phase | Radar; independent reference if available | Live radar; Apple Watch respiratory rate is generally sleep-based, not a guaranteed live seated reference |
| Interbeat intervals / SDNN | HRS if present / HealthKit | Validate actual availability; no synthesis from BPM |
| RMSSD, pNN50, LF, RSA / coherence | Valid intervals and aligned respiration | Local observational analysis with sufficient data and artifact policy |
| SpO2 | Authorized HealthKit | Intermittent contextual observation; not CO2 or ventilation |
| ECG | Voluntary saved Apple ECG | Import and compare timing only if overlapping; no continuous stream or diagnosis |
| Sleep, resting HR, activity | HealthKit or other provider | Optional historical context |

Keep independent traces, original measurement time and receive time, clock uncertainty, modality, quality, consent and missingness. Never treat a wearable as ground truth by brand alone. Compare matched windows using bias, MAE, RMSE, Bland–Altman agreement, coverage, dropout and latency; report condition metadata and negative results. Export locally using existing CSV/JSON/PDF pathways. Share only consented, anonymized evidence, never personal raw data in the repository.

Research questions: [cardiac evidence](../science/CARDIAC_EVIDENCE.md), [adaptive exhalation evidence](../science/ADAPTIVE_EXHALATION_EVIDENCE.md), [claim limits](../science/SCIENTIFIC_EVIDENCE.md). Examine RSA and candidate individual resonance using sufficiently reliable intervals; compare balanced and extended exhalation with controlled/counterbalanced protocols and subjective comfort. Synthetic-first; no physical adaptive unlock or new human study without reviewed protocol and applicable approvals. No diagnosis, anxiety detection, automatic clinical decisions or efficacy claims.

## Timing, alignment and primary-source policy

Owner direction: after explicit one-time enrollment, seek the authorized wearable at eligible power-on and prefer its valid observations per metric. Keep independent radar acquisition for research and diagnostics; persist data only with recording consent. This is a proposed design contract pending ARCH-01 reconciliation with normative specs and applicable ADR approval, not permission to unlock physical adaptation.

```mermaid
flowchart TD
 R["Radar provider"] --> N["Immutable source observations<br/>Measurement support / reception / quality"]
 W["Watch via iPhone or other wearable"] --> N
 N --> S["ClockSynchronizer<br/>Offset / drift / uncertainty / boot epochs"]
 S --> A["SignalAligner<br/>Bounded windows / missingness"]
 N --> Q["SourceArbitrator<br/>Trust / subject / freshness / capability"]
 Q --> M["Primary observation per metric<br/>HR: wearable when eligible"]
 N --> L["Independent radar and wearable logging<br/>Opt-in recording"]
 A --> V["Research comparison<br/>Raw / clock-aligned / optional lag-compensated"]
 M --> D["Existing dashboard and observational analytics"]
 V --> D
 L --> D
 R --> C["Existing respiratory controller / LED<br/>No new cardiac control path"]
 classDef core fill:#dceee9,stroke:#478674,color:#21493f
 classDef source fill:#e8eff7,stroke:#7389a5,color:#243f58
 classDef research fill:#f5f1e6,stroke:#a88b54,color:#584321
 class N,S,A,Q,M,D,C core
 class R,W source
 class L,V research
```

### Clock contract

- Use ESP monotonic time within a boot epoch; every source identifies its own clock/epoch, sequence, measurement start/end or estimated instant, reception time, timing quality and uncertainty. Preserve original values and units. Never confuse repeated polled values with independent observations.
- Standard HRS has no original measurement timestamp. Record reception and optional beat intervals with explicit uncertainty; do not infer exact beat time or continuous HRV from average BPM. Radar vendor estimates may also lack a measurement timestamp; retain packet reception and characterize internal window/lag.
- For an optional timestamp-capable iPhone bridge, use four-timestamp request/response (T1 ESP send, T2 phone receive, T3 phone send, T4 ESP receive). Offset phone minus ESP = ((T2-T1)+(T3-T4))/2; RTT = (T4-T1)-(T3-T2). Use a robust offset/drift mapping, reject high-RTT outliers, track uncertainty including asymmetry, and invalidate mappings on clock discontinuity/reboot. Map HealthKit wall-clock sample intervals through an explicitly tracked bridge clock epoch. Phone–ESP sync does not remove Watch acquisition or OS delivery delay.
- Candidate engineering parameters, not accepted constants: 8–16 initial exchanges, refresh every 30–60 seconds, bounded circular scalar windows. Size buffers after measuring actual sample cadence, filter support, heap and task budgets; no blocking work in radio callback or LED/control task.

### Alignment and research evidence

Three separately identified views: original measurements (or receive-time), clock-aligned matched windows, and optional research-only sensor-lag compensation. The latter uses cross-correlation only with sufficient valid overlap and signal variation, bounded plausible lag, identifiable stable peak and confidence; periodic ambiguity, constant signals, gaps or excessive uncertainty yield unavailable. Establish lag on independent calibration windows where feasible; disclose fitted parameters and evaluate on held-out windows. Do not use lag optimization to conceal error or rewrite raw or primary values. Report lag itself, unadjusted and adjusted agreement, comparable-window counts and coverage. Account for unequal sampling and existing robust-filter window support; no fabricated interpolation counted as measurement.

The existing HR/respiratory charts remain the UI entry point. Show independently selectable traces, shared session axis, age, quality, source and timing uncertainty, visible gaps and source switches. Respiratory rate overlay requires a contemporaneous independent respiratory measurement; Apple Watch sleep respiratory rate is not a live daytime reference. Basic scalar alignment, arbitration and agreement may execute on ESP; high-rate waveform/spectral analysis can remain local on the companion/PC. Test known offset, drift, jitter, asymmetric RTT, resets, late/dropout samples, periodic ambiguity, filter delay and injected bias using deterministic fixtures.

### Enrollment, boot and selection

```mermaid
stateDiagram-v2
 [*] --> RadarOnly
 RadarOnly --> SeekingPeer: eligible boot + prior opt-in
 SeekingPeer --> RadarOnly: no authorized peer / bounded retry
 SeekingPeer --> AwaitingData: authorized BLE connection
 AwaitingData --> WearablePreferred: subject bound + valid fresh HR
 AwaitingData --> RadarOnly: stale / disconnect / invalid identity
 WearablePreferred --> RadarOnly: stale / disconnect / subject change / revoke
 RadarOnly --> SeekingPeer: retry permitted
 WearablePreferred --> RadarOnly: STOP / revoke / session invalidation
```

This diagram concerns wearable acquisition and observation priority, not guidance start or LED state. STOP always wins; acquisition lifecycle after STOP must respect approved session/consent policy. Pair once in authenticated enrollment, then reconnect only to authorized identities using supported bonding/privacy resolution; never trust a transient address or name. If identity cannot be verified, require explicit selection. Separate permission for acquisition, session, recording and sharing. No automatic new pairing or recording. Do not assume a paired Watch belongs to the radar subject; invalidate or require renewed binding on confirmed departure or ambiguity.

Arbitration is per metric and deterministic: prefer authorized, same-subject, fresh and valid wearable HR, with entry/recovery hysteresis; immediately invalidate on trust loss or disconnection. Fall back to independently valid radar HR, else missing. Record transition reason, time, source and quality. Respiratory phase/presence and existing respiratory guidance remain unchanged; no silent averaging, no cardiac-driven pacing, no SpO2/HRV-based control. Missing beat intervals remain missing. Radar acquisition is independent of wearable availability.

HRS phase: reuse existing client and an existing free compatible iPhone bridge (if verified), ESP central / phone peripheral. Extended bridge phase: prefer phone central / ESP peripheral for timestamp-capable ingestion when justified, subject to actual iOS background restoration tests. Boot reconnect is best effort; no promise that ESP startup launches an iOS app after force-quit, restarts a Watch session or produces continuous HealthKit data. No proprietary watchOS app.

## Implementation sequence and validation gates

1. In parallel with ARCH-01, run BIO-01 phase A on unmodified v1.0.0: start existing HRS bridge, scan/select with current dashboard, verify notifications, optional RR, independent traces, cadence, background behavior and restart limitations. Record actual firmware/app/OS versions; keep personal captures local. No flash required.
2. ARCH-01: approve concrete versioned interfaces, security/consent/rearm decisions, test vectors, resource budget and CI/release-line rules. No runtime implementation before applicable decisions are approved.
3. BLE-01 and BIO-01 phase B: shared BLE lifecycle/secure enrollment, boot reconnection, normalized observations and per-metric selection. Reuse stack, keep Wi-Fi compatibility; run host/CI then real ESP/iPhone tests and five resource checks.
4. BLE-02 and VAL-01: reuse existing UI; provide receive-time overlay first, matched-window metrics and exports. Timestamp alignment and lag analysis only with supported evidence. Keep stable raw traces and scientific limitations.
5. BIO-02: reuse-first extended HealthKit/clock bridge only after baseline limitations established; test on actual iOS. SCI-01/02 follow adequate data and approved research protocols; defer unsupported features explicitly rather than invent measurements.
6. REL-01: review regression/physical evidence, release scope, docs and rollback; owner-approved merge/tag. No change to existing clinical/physical adaptive gates.

## Versioned documentation and branching

```mermaid
gitGraph
 commit id: "baseline" tag: "v1.0.0"
 branch develop/1.1.0
 checkout develop/1.1.0
 commit id: "architecture"
 commit id: "connectivity"
 commit id: "research"
 commit id: "verification"
 checkout main
 merge develop/1.1.0 id: "reviewed release" tag: "v1.1.0"
```

Illustrative future history, not a claim that development or release commits already exist.

- Stable documentation: [v1.0.0 docs](https://github.com/solimena/breathe-sense/tree/v1.0.0/docs), immutable by policy. `main` remains the stable 1.0.x line until reviewed release. Fix applicable legacy defects on stable first, then forward-port via a reviewed PR/cherry-pick or merge to development, with linked issue/PR and relevant CI on both lines. Do not backport 1.1-only features. Before promotion, retain `maintenance/1.0.x` at the final approved stable commit if continuing support; release future 1.0.x fixes there and forward-port to 1.1.x. Never move existing tags.
- Unreleased code and docs evolve together on `develop/1.1.0`. Feature branches start from the current development tip and PRs target development. Documentation/specification, traceability and implementation are reviewed together. Use the development baseline when AGENTS.md refers to current main for reconciliation; stable main remains a separate release reference.
- Before implementation, audit CI triggers/checks for development and feature PRs; preserve the full applicable suite and stable-only Pages publication. No accidental public deployment of unreleased UI. Optional preview must be explicitly separate and synthetic-only by default.
- Before release: owner-reviewed integration PR into main, all applicable gates reported, tag and release notes; tag the exact approved commit. Future versioned documentation site can expose stable versions and clearly labeled Next, but is not a prerequisite.
- No history rewriting or retagging. No release date or feature acceptance implied by this proposal.

## Backlog and dependencies

| Work package | Scope | Depends on |
|---|---|---|
| [ARCH-01 #31](https://github.com/solimena/breathe-sense/issues/31) | Architecture and contracts | baseline |
| [BLE-01 #32](https://github.com/solimena/breathe-sense/issues/32) | Secure GATT dashboard | ARCH-01 |
| [BLE-02 #33](https://github.com/solimena/breathe-sense/issues/33) | Reused dashboard / iPhone route | BLE-01 |
| [BIO-01 #34](https://github.com/solimena/breathe-sense/issues/34) | HRS baseline, then enrollment and primary observations | Phase A: v1.0.0; phase B: ARCH-01 / BLE-01 contracts |
| [VAL-01 #35](https://github.com/solimena/breathe-sense/issues/35) | Comparison and evidence | BIO-01 |
| [BIO-02 #36](https://github.com/solimena/breathe-sense/issues/36) | Extended physiology import | ARCH-01 |
| [SCI-01 #37](https://github.com/solimena/breathe-sense/issues/37) | HRV / RSA | BIO-01, BIO-02, VAL-01 |
| [SCI-02 #38](https://github.com/solimena/breathe-sense/issues/38) | Protocol / resonance research | SCI-01, reviewed protocol |
| [REL-01 #39](https://github.com/solimena/breathe-sense/issues/39) | Integration and release readiness | accepted in-scope work |

Legacy open issues #11, #16, #20, #23, #24, #25 require explicit acceptance reconciliation; do not close merely because the v1.0.0 tag exists. Research items may be deferred from the actual release if data or validation prerequisites are not met, with owner approval and clear release notes.
