# Visual architecture

Target architecture for the C1 prototype. The normative [software architecture](SOFTWARE_ARCHITECTURE.md) and [controller specification](../algorithms/ALGORITHM_SPEC.md) take precedence.

## System context
![System context: a single C6 kit with radar, optional BLE, local browser and LED](../assets/system-context.svg)

The radar supplies contactless motion-derived measurements through UART. The optional BLE central subscribes to standard HRS notifications. Heart rate and available RR intervals are observational in V1; neither HR nor HRV determines the breathing target. Wi-Fi exposes an authorized local browser interface; the phone is not required for continuous execution once a safe stop is available.

## Shared source, separate infrastructure
![Three build targets use the same portable C++17 core](../assets/software-architecture.svg)

The physical firmware, host test runner and browser/WASM use the same controller source. Hardware adapters, browser rendering and persistence are platform specific. The virtual lab runs on the browser, not inside the ESP32.

## State and failure handling
![Controller states and signal recovery](../assets/controller-states.svg)

Green is restricted to validated adaptive mode with phase lock, after hardware gates. Blue is manual, fallback or recovery. Invalid measurements immediately freeze changes to pace; acquisition continues. STOP overrides the entire state machine, including fallback and fade. Explicit session authorization is required.

## Telemetry
![Synthetic report example with missing measurements](../assets/session-report-example.svg)

Read [reporting formulas](../reporting/REPORTING_SPEC.md), [privacy](../telemetry/PRIVACY_SPEC.md), [simulation](../simulation/SIMULATION_SPEC.md) and [validation](../validation/VALIDATION_PLAN.md). Figures are explanatory and do not imply implemented or validated functionality.

## Vendor-neutral physiological integration (future extension)
![Physiological integration layer](../assets/physiological-integration.svg)
[Integration design and capability matrix](PHYSIOLOGICAL_INTEGRATION.md) distinguishes current HRS from future waveform/ECG adapters, local companion and observation provenance. C1 scope unchanged.
