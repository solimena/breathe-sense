# ADR-003 — Vendor-neutral physiological extension vision

Status: proposed documentation/design direction for owner review. C1 normative requirements remain unchanged.

Context: breathing and radar HR alone provide limited measurement context. The owner requests an extensible intermediate integration layer for ECG-capable wearables and future physiological sources, with the goal of higher measurement fidelity.

Decision proposal: preserve single-device autonomy and existing generic HRS in C1. Extend via provider adapters, capability negotiation, normalized observations, explicit provenance/quality/time and optional local gateway for proprietary SDKs and waveform data. Treat Apple Watch saved ECG as intermittent HealthKit import, not raw live HRS. Keep cardiac observations separate from control until separate research and approval. Evaluate standards first, vendor adapters only when necessary. No universal device compatibility claim. No claim of medical-grade accuracy.

Consequences: new adapters can be added without duplicating the controller; richer validation/reporting becomes possible; waveform storage, time alignment, authorization, privacy, cross-source validity and interoperability require separate implementation and tests. No license change, no new dependency, no changes to current Codex issue. See [PIL](../architecture/PHYSIOLOGICAL_INTEGRATION.md).
