# Visual architecture

Target architecture for the C1 prototype. The normative [software architecture](SOFTWARE_ARCHITECTURE.md) and [controller specification](../algorithms/ALGORITHM_SPEC.md) take precedence.

## System context
```mermaid
flowchart TD
 U["Adult at rest: voluntary session"] -->|Chest motion| R["MR60BHA2 radar"]
 H["Optional compatible HRS wearable"] -->|BLE| C
 P["USB-C 5 V supply"] --> C
 R -->|UART| C["XIAO ESP32-C6: acquisition, quality, safety and controller"]
 L["BH1750: ambient light"] --> C
 C -->|RGB| G["Light: fixed or validated adaptive guidance"]
 C <-->|Authorized local Wi-Fi| B["Phone / PC: start, stop, live data, reports"]
 C --> S["Bounded local session storage"]
 T["STOP: global priority; no restart"] -.-> C
 classDef core fill:#dceee9,stroke:#478674,color:#21493f
 classDef safe fill:#fbe7e4,stroke:#b25450,color:#692a28
 class C core
 class T safe
```

The radar supplies contactless motion-derived measurements through UART. The optional BLE central subscribes to standard HRS notifications. Heart rate and available RR intervals are observational in V1; neither HR nor HRV determines the breathing target. Wi-Fi exposes an authorized local browser interface; the phone is not required for continuous execution once a safe stop is available.

## Shared source, separate infrastructure
```mermaid
flowchart TD
 subgraph SHARED["Shared portable C++17 domain core"]
 Q["Respiratory estimator and quality"] --> C["Session control, safety and bounded pacing"]
 H["HRS parser"] --> T["Telemetry and provenance"]
 C --> P["Phase and LED renderer"]
 C --> T
 end
 SHARED --> E["ESP32-C6 firmware: UART, BLE, lux, RGB, Wi-Fi, flash"]
 SHARED --> N["Native CMake / CTest: seeded fixtures, replay, golden reports"]
 SHARED --> W["Emscripten WASM: browser Virtual Lab, synthetic provider"]
 classDef core fill:#dceee9,stroke:#478674,color:#21493f
 class Q,C,H,T,P core
```

The physical firmware, host test runner and browser/WASM use the same controller source. Hardware adapters, browser rendering and persistence are platform specific. The virtual lab runs on the browser, not inside the ESP32.

## State and failure handling
```mermaid
flowchart TD
 I["Idle / observe: LED off"] -->|Explicit start| A["Manual / acquire: blue"]
 A -->|Valid phase lock, adaptive authorized| G["Adapt / hold: green"]
 G -->|Invalid or stale signal| F["Fallback: blue, last accepted pace"]
 A -->|Signal unreliable| F
 F -->|Stable valid cycles| R["Recover: blue, bounded phase correction"]
 R -->|Valid phase lock| G
 R -->|Signal lost| F
 G -->|Step conditions not met| G
 S["STOP: LED off, no auto restart"]
 I -.-> S
 A -.-> S
 G -.-> S
 F -.-> S
 R -.-> S
 classDef blue fill:#e0eefb,stroke:#487ca1,color:#183b55
 classDef green fill:#e2f2e8,stroke:#42866d,color:#214f3b
 classDef stop fill:#fce8e6,stroke:#b25450,color:#692a28
 class A,F,R blue
 class G green
 class S stop
```

Green is restricted to validated adaptive mode with phase lock, after hardware gates. Blue is manual, fallback or recovery. Invalid measurements immediately freeze changes to pace; acquisition continues. STOP overrides the entire state machine, including fallback and fade. Explicit session authorization is required.

## Telemetry
```mermaid
flowchart LR
 B["Baseline: spontaneous, 2 min"] --> D["Optional guidance: 6 min"]
 D --> A["Post: spontaneous, 2 min"]
 B --> V["Valid sample windows by source"]
 D --> V
 A --> V
 V --> K["Medians, coverage, synchronization, comfort and events"]
 V --> M["Missing / invalid: explicit gaps; never zero-fill"]
 K --> R["Local report and optional export"]
 M --> R
```

[Illustrative numeric charts and explicit gaps](../reporting/REPORTING_SPEC.md#visual-companion).

Read [reporting formulas](../reporting/REPORTING_SPEC.md), [privacy](../telemetry/PRIVACY_SPEC.md), [simulation](../simulation/SIMULATION_SPEC.md) and [validation](../validation/VALIDATION_PLAN.md). Figures are explanatory and do not imply implemented or validated functionality.

## Vendor-neutral physiological integration (future extension)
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
[Integration design and capability matrix](PHYSIOLOGICAL_INTEGRATION.md) distinguishes current HRS from future waveform/ECG adapters, local companion and observation provenance. C1 scope unchanged.

## Diagram conventions
Solid edges show current/target C1 paths; dashed physiological paths are proposed future integrations. STOP is global. Mermaid diagrams are editable Markdown; no rendered asset regeneration needed. See [variable timing research](../algorithms/ADAPTIVE_EXHALATION_RESEARCH.md) for proposed, non-normative transitions.
