# BreatheSense

**A small device. A gentle light. A question we can test.**

BreatheSense is an experimental, contactless cardiorespiratory biofeedback project intended to explore accessible, voluntary breathing guidance for adults at rest. The goal is a low-cost, local-first platform that engineers and researchers can inspect, simulate and eventually help improve.

> Research prototype only. Not validated for diagnosis, treatment, emergency detection or clinical use. Physical adaptive guidance is locked until validation and protocol approval.

## Try the Virtual Lab — no installation

[**Launch BreatheSense Virtual Lab**](https://solimena.github.io/breathe-sense/)

The public browser simulator runs the shared C++ engine in WebAssembly on desktop and mobile. No kit, account, app or download is required. It uses synthetic data only. Choose **Baseline to recovery** and press **Run example** to see the breathing light and both live charts together. For an interactive experiment, choose a synthetic pace, authorize guidance and press **Start test**. See the [Virtual Lab guide and browser screenshots](docs/simulation/VIRTUAL_LAB_GUIDE.md).

The public site follows the latest successful main-branch [Pages deployment](https://github.com/solimena/breathe-sense/actions/workflows/pages.yml). Use only synthetic data in the public demo.

## User manual

[English](docs/product/manual/USER_GUIDE.en.md) · [Italiano](docs/product/manual/USER_GUIDE.it.md) · [Deutsch](docs/product/manual/USER_GUIDE.de.md) · [Français](docs/product/manual/USER_GUIDE.fr.md) · [Español](docs/product/manual/USER_GUIDE.es.md)

[Placement guide](docs/hardware/PLACEMENT_GUIDE.md) · [Why these instructions? Sources and evidence](docs/product/USAGE_RATIONALE.md). Choose a comfortable resting position; measurement validity is posture-dependent and still under investigation. [Build your own kit (DIY)](docs/hardware/DIY_SETUP.md) · [Planned preconfigured product and release requirements](docs/product/PRODUCT_RELEASE_PATH.md).

## The actual hardware

![Seeed Studio MR60BHA2 black enclosure, SKU 114993387](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

*Official Seeed Studio photograph; [source and license](docs/hardware/HARDWARE_PHOTOS.md).*

One kit: XIAO ESP32-C6, 60 GHz radar, RGB LED, ambient light sensor, optional BLE heart-rate input and USB 5 V power. No additional MCU, display, required cloud or Home Assistant. Seated sensing remains experimental.

## How it is intended to work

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

The participant chooses to start. The light provides a gentle rhythm. When validated signal quality is temporarily lost, fixed guidance can continue in blue while the radar keeps searching; green returns only after verified synchronization. Stop always overrides guidance. Neither color represents anxiety or a medical state.

[Illustrated quick start](docs/product/QUICK_START.md) · [Actual hardware and photos](docs/hardware/HARDWARE_PHOTOS.md) · [Visual architecture](docs/architecture/VISUAL_ARCHITECTURE.md)

## Science and transparent evaluation

[Scientific references and figures](docs/science/RESEARCH_REFERENCES.md) · [Evidence limits](docs/science/SCIENTIFIC_EVIDENCE.md) · [Validation plan](docs/validation/VALIDATION_PLAN.md)

Research motivates the project but does not establish its efficacy. We aim to measure signal coverage, synchronization, comfort and autonomy, with local session reports and reproducible simulation. Heart-rate changes alone do not establish benefit.

[Variable exhalation timing: evidence and proposed research](docs/science/ADAPTIVE_EXHALATION_EVIDENCE.md) · [Proposed research controller](docs/algorithms/ADAPTIVE_EXHALATION_RESEARCH.md). Current device behavior is unchanged.

## Beyond respiration: an extensible physiological platform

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

BreatheSense aims to study both respiratory and cardiovascular responses with the minimum contactless hardware, and to improve measurement fidelity through optional, independently validated sources. The existing V1 target uses radar HR and standard BLE heart-rate data (optional beat intervals). Future adapters may add ECG recordings from supported Apple Watches through HealthKit, ECG streams from Polar H10 via its SDK, and other documented physiological sensors through a local companion. Not all devices expose all metrics; raw ECG is not standard HRS. No medical-grade accuracy is claimed and HR/HRV do not control V1 pacing.

[Cardiac scientific evidence](docs/science/CARDIAC_EVIDENCE.md) · [Physiological integration layer](docs/architecture/PHYSIOLOGICAL_INTEGRATION.md) · [Sensor research roadmap](docs/roadmap/SENSOR_RESEARCH_ROADMAP.md)

## Licensing and scientific collaboration

BreatheSense welcomes personal DIY, eligible research, educational use and noncommercial improvements under its [license](LICENSE.md). Commercial uses outside the license require separate permission. Researchers can cite the exact release or commit using [CITATION.cff](CITATION.cff). Contributions intended for inclusion require the adopted [CLA](CLA.md), including institutional rights-holder approval where applicable. See [contributing](CONTRIBUTING.md) and [licensing details](LICENSING.md). The license is not clinical or product approval.

## Engineering and contributions

- [Engineering Bible v2.0](docs/ENGINEERING_BIBLE.md) — normative specifications and release gates.
- [Visual architecture](docs/architecture/VISUAL_ARCHITECTURE.md) — system, shared C++ source and modes.
- [Roadmap](docs/ROADMAP.md) and [acceptance matrix](docs/validation/ACCEPTANCE_CRITERIA.md).
- [Contributing](CONTRIBUTING.md) and [agent contract](AGENTS.md).
- [C1 implementation issue](https://github.com/solimena/breathe-sense/issues/2).

Status: C1 prototype implemented. Hardware and benefit gates remain open. No personal physiological data belongs in this repository. Public, source-available project. The owner adopts the [PolyForm Noncommercial 1.0.0 license](LICENSE.md) through the approved licensing PR; see [licensing and commercial permissions](LICENSING.md), [contributor agreement](CLA.md), [third-party notices](THIRD_PARTY_NOTICES.md) and [citation metadata](CITATION.cff). No claim of OSI-approved open source.

## Developer: build the Virtual Lab locally

Install CMake, Node.js and the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) at version **4.0.23**. Activate the SDK in your shell.

```sh
tools/build-web.sh
python -m http.server 3000 --bind 127.0.0.1 --directory build/preview
```

Open `http://127.0.0.1:3000/`. The Lab uses the same C++17 sensing and controller implementation as native tests and the embedded build. Try 1×, 10× or single step, or load S01–S18 from Replay. Record explicitly to obtain a session report, or export an input trace to replay it. The preview accepts synthetic data. Static hosts can serve the contents of `build/preview/` at any base path, with `.wasm` served as `application/wasm`. For GitHub Pages deployment, see the [maintainer guide](docs/simulation/VIRTUAL_LAB_GUIDE.md#maintainers-one-time-setup-and-deployment).

## Firmware and verification

```sh
python -m pip install cmake==3.31.6 platformio==6.1.19
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native -j 4
ctest --test-dir build/native --output-on-failure
tools/build-web.sh
node tests/parity.mjs
node tests/report.mjs
export PATH="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/tools/toolchain-riscv32-esp/bin:$PATH"
pio run -t buildfs
cp .pio/build/xiao_esp32c6/littlefs.bin build/c1-littlefs.bin
pio run -j 4
tools/package-firmware.sh build/c1-littlefs.bin
```

The local dashboard bundle can be built with `tools/build-web.sh --device-only` without Emscripten. The CI workflow publishes checksummed firmware and a synthetic-only static site bundle. Follow the [hardware runbook](docs/C1_HARDWARE.md) for factory backup, flashing, restore and field validation. See the [C1 acceptance matrix](docs/C1_EVIDENCE.md) for results and remaining gaps, and the [Engineering Bible v2.0](docs/ENGINEERING_BIBLE.md) for normative requirements.
