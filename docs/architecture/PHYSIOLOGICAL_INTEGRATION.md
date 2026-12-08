# Physiological Integration Layer (PIL)

## Vision and scope

BreatheSense should be an open, vendor-neutral cardiorespiratory research platform: one contactless device is sufficient for the baseline experience, optional external sources enrich evidence and can improve measurement agreement/coverage if independently validated. The long-term aim is to approach more rigorous physiological measurement, not to claim medical-grade accuracy, diagnosis or treatment. This architecture is an extension design, not a claim that all adapters exist. The current [BLE specification](BLE_SPEC.md), [data contract](../telemetry/DATA_MODEL.md) and [controller](../algorithms/ALGORITHM_SPEC.md) remain authoritative for C1. Heart rate and HRV remain observational in V1.

```mermaid
flowchart TD
 R["MR60BHA2: motion, breath and HR"] --> U["Embedded UART adapter"]
 H["Compatible wearable: standard HRS"] --> B["Embedded BLE HRS adapter"]
 W["Watch via iPhone HRS bridge, if compatible"] --> B
 E["Saved Watch ECG / HealthKit"] -.-> G["Optional local companion / gateway"]
 P["Polar H10 SDK / ECG"] -.-> G
 O["Other research sensors"] -.-> G
 U --> N["Normalized observations: source, units, time, quality, gaps"]
 B --> N
 G -.-> N
 G -.-> F["Local waveform store"]
 N -->|Validated respiratory inputs only| C["Shared C++ controller: consent, safety, light"]
 N --> L["Local reports: separate HR, coverage and agreement"]
 F -.-> L
 classDef core fill:#dceee9,stroke:#478674,color:#21493f
 classDef future fill:#e8eff7,stroke:#7389a5,color:#243f58,stroke-dasharray:5 4
 class C,N core
 class E,P,O,G,F future
```

## Architectural boundary

Use ports and adapters (anti-corruption layer). Providers know transport, SDK and units. The core receives normalized measurements with capabilities and provenance, never vendor classes, MAC addresses or Apple-specific logic. Do not create a second mathematical controller on the phone. A transport being supported does not imply that a measurement is supported: each adapter needs a documented API, explicit permission and contract/physical tests.

| Source / modality | Adapter / transport | Data actually available | Status |
|---|---|---|---|
| MR60BHA2 radar | Embedded UART RadarProvider | Vendor breathing/HR/phase fields | C1 target; validation pending |
| Any compatible HRS device | Embedded BLE HRS central | BPM; RR intervals and contact flags if present | C1 target |
| Apple Watch via HeartCast and iPhone | Same HRS interface | BPM; RR availability unverified | C1 interoperability test |
| Apple Watch supported ECG models | Optional iOS HealthKit companion | Saved ECG waveform with sample timing, subject to permission | Future, intermittent import |
| Polar H10 | HRS for HR/RR; optional Polar SDK bridge | ECG stream at 130 Hz through SDK; HR/RR separately | HRS C1; ECG future |
| Garmin / other wearables | HRS if supported, otherwise documented vendor adapter | Capability-dependent; no assumptions | HRS candidates, other adapters future |
| Research ECG / respiratory belt / pulse oximeter / EDA / IMU | Local gateway, supported GATT/profile, file or documented API | Source-specific signals; reference eligibility verified per device | Future research |

Generic HRS is not a waveform protocol. [Bluetooth HRS](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HRS_v1.0/out/en/index-en.html) has no native measurement timestamp; optional RR values are not an ECG. For future multi-observation transport, assess [Bluetooth Generic Health Sensor Profile](https://www.bluetooth.com/specifications/specs/generic-health-sensor-profile/) and [Generic Health Sensor Service](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/GHSS/out/en/index-en.html), which includes a waveform example. Do not assume current wearables implement these newer profiles. Other candidates: documented vendor SDKs, local authenticated bridge, offline imports. No cloud dependency.

## Proposed future provider contract (informative, not a C1 scope change)

Keep existing C1 provider interfaces. At the adapter boundary, evolve towards a versioned observation envelope and capability registry; no hardware-specific schema in the controller. Conceptual interface:

```cpp
struct Capability {
  Metric metric;
  Modality modality;   // mechanical, electrical, optical, etc.
  Delivery delivery;   // live, batch, historical
  Unit unit;
  bool waveform;
};
class PhysiologicalProvider {
public:
  virtual Capabilities describe() const = 0;
  virtual ProviderStatus status() const = 0;
  virtual void start(const AuthorizedSession&) = 0;
  virtual void stop() = 0;
  virtual ~PhysiologicalProvider() = default;
  // bounded sink/queue of observations, not direct controller calls
};
```

An observation contains schema version, pseudonymous source/session, sequence, modality, metric, unit, scalar or bounded sample batch, source clock domain, measurement timestamp/interval, receive timestamp, time uncertainty, quality/reason, firmware/adapter revision and calibration/validation metadata. Capabilities include supported sample rates, lead metadata where relevant, timing support and access restrictions. Explicitly differentiate electrical RR, optical pulse interval and mechanical beat interval; heart_rate_bpm, respiratory_rate_per_min, ecg_voltage_uv, ppg_raw, accel, spo2_percent etc. are distinct concepts. Missing = null/unavailable, not zero. No forced retrofit of future waveform fields into the existing v1 schema; version and migrate with compatibility tests when extensions are approved.

## Time, quality and fusion

- Preserve original timestamps and monotonic receive times. For gateway clocks, estimate offset/drift and uncertainty with a documented synchronization method; never replace acquisition time with arrival time. Historical ECG only aligns with an overlapping session if time provenance supports it.
- Authenticate and associate source to the consenting participant/session; never select by proximity alone. Reject unknown metrics/units, malformed frames, duplicates, excessive rates, stale samples and unauthorized sources. Support gaps and disconnected adapters.
- Use signal-specific quality gates; do not infer reliability merely from vendor names or equal values. Maintain separate radar HR and wearable HR traces and disagreement/coverage. For scalar HR comparison use matching windows and compatible semantics, not one reading per arbitrary arrival.
- V1: no cardiac-driven guidance and no silent averaging. Future research: evaluate uncertainty-aware selection/fusion against independent reference; only adopt a strategy when it demonstrably improves agreement or coverage with known failure rates. No synthetic fill for missing raw ECG or RR, no fusion of incompatible intervals. Extra sensors cannot establish emotional state.
- Waveform batches retain sample period, count, units, lead/channel, gain if relevant and explicit gaps. No diagnostic ECG interpretation, arrhythmia detection or emergency monitoring in scope.

## Edge versus companion

ESP32-C6 keeps time-critical acquisition, safety, LED and the shared C++ controller independent of network or phone. HRS goes directly to the embedded collector. An optional companion on phone/PC runs vendor SDKs/HealthKit, buffers high-rate waveform data and stores it locally with consent. It publishes only authorized bounded summaries through a versioned local interface if needed; full ECG recordings may remain on the companion and join the report by session/time. Do not flood flash or share physiological data with GitHub. Companion failure never bypasses STOP or alters a valid respiratory guide. No native companion required for C1.

### Apple Watch routes

1. Live HR: Watch -> iPhone bridge app -> BLE HRS -> embedded collector, verify real compatibility and data fields.
2. ECG: supported Watch user intentionally records ECG -> saved HealthKit record -> authorized native iOS query -> optional local companion/import -> time-aligned report if overlap. HealthKit does not grant arbitrary continuous raw ECG access. Browser alone does not have HealthKit access. ECG may be missing or non-overlapping; display as such.
3. Polar H10: direct standard HRS for HR/RR; optional SDK companion for raw ECG, keeping recording rate and clock metadata. Confirm concurrent connections and data quality.

## Privacy, acceptance and future delivery

All extensions opt-in, local-first, source-specific authorization, separate recording permission, deletion and export; minimize identifiers, encrypted transport where feasible, protected local network, bounded buffers. No personal recordings or clinical claims in repository. Test capability discovery, unsupported fields, stale/late/out-of-order packets, clocks, unit conversion, same-subject association, source disagreement, connection loss, storage limits, unauthorized import, replay and deterministic reports. No effect on physical guidance until independent validity, safety and protocol review. See [cardiac evidence](../science/CARDIAC_EVIDENCE.md) and [extension roadmap](../roadmap/SENSOR_RESEARCH_ROADMAP.md).

Solid paths represent C1 target capabilities; dashed paths are proposed extensions. Hardware compatibility remains to be verified. HR/HRV cannot drive guidance in V1.
