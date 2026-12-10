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
 P -->|Existing validated respiratory inputs only| C["Biofeedback<br/>Existing C++ core / safety / LED"]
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
 class P,C,D,T,F core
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

- Stable documentation: [v1.0.0 docs](https://github.com/solimena/breathe-sense/tree/v1.0.0/docs), immutable by policy. `main` remains the stable line until reviewed release; if a stable fix is needed, merge to main separately and reconcile into development.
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
| [BIO-01 #34](https://github.com/solimena/breathe-sense/issues/34) | HRS interoperability | ARCH-01 |
| [VAL-01 #35](https://github.com/solimena/breathe-sense/issues/35) | Comparison and evidence | BIO-01 |
| [BIO-02 #36](https://github.com/solimena/breathe-sense/issues/36) | Extended physiology import | ARCH-01 |
| [SCI-01 #37](https://github.com/solimena/breathe-sense/issues/37) | HRV / RSA | BIO-01, BIO-02, VAL-01 |
| [SCI-02 #38](https://github.com/solimena/breathe-sense/issues/38) | Protocol / resonance research | SCI-01, reviewed protocol |
| [REL-01 #39](https://github.com/solimena/breathe-sense/issues/39) | Integration and release readiness | accepted in-scope work |

Legacy open issues #11, #16, #20, #23, #24, #25 require explicit acceptance reconciliation; do not close merely because the v1.0.0 tag exists. Research items may be deferred from the actual release if data or validation prerequisites are not met, with owner approval and clear release notes.
