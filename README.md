# BreatheSense

> **Unreleased development line (1.1.0).** For the stable baseline use [v1.0.0](https://github.com/solimena/breathe-sense/tree/v1.0.0). The [1.1.0 connectivity and physiological research architecture](docs/architecture/CONNECTIVITY_AND_RESEARCH_1_1.md) is a proposal and backlog, not a list of implemented features. The public Virtual Lab remains the stable deployment.

**A small device. A gentle light. A question we can test.**

BreatheSense is an experimental, contactless cardiorespiratory biofeedback project intended to explore accessible, voluntary breathing guidance for adults at rest. The goal is a low-cost, local-first platform that engineers and researchers can inspect, simulate and eventually help improve.

> Research prototype only. Not validated for diagnosis, treatment, emergency detection or clinical use. Physical adaptive guidance is locked until validation and protocol approval.

> **Developers:** [Local development guide](docs/development/LOCAL_DEVELOPMENT.md) · **Install a firmware on a Mac:** [macOS quick start](docs/hardware/MACOS_QUICK_START.md)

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

## How the current research prototype works

```mermaid
flowchart TD
 U["Adult at rest: voluntary session"] -->|Chest motion| R["MR60BHA2 radar"]
 H["Optional compatible HRS wearable"] -->|BLE| C
 P["USB-C 5 V supply"] --> C
 R -->|UART| C["XIAO ESP32-C6: acquisition, quality, safety and controller"]
 L["BH1750: diagnostic illuminance"] --> C
 C -->|RGB| G["Light: fixed guidance; physical adaptation locked"]
 C <-->|Authorized local Wi-Fi| B["Phone / PC: start, stop, live data, reports"]
 C --> S["Bounded local session storage"]
 T["STOP: global priority; no restart"] -.-> C
 classDef core fill:#dceee9,stroke:#478674,color:#21493f
 classDef safe fill:#fbe7e4,stroke:#b25450,color:#692a28
 class C core
 class T safe
```

White indicates missing, uncertain or acquiring respiratory signal; green indicates current engineering acquisition criteria are met. Standalone keeps guiding at the same pace during loss and recovery. Neither colour indicates validated synchronisation, anxiety, calm or safety. STOP always overrides guidance. See [UX_SPEC](docs/product/UX_SPEC.md).

[Illustrated quick start](docs/product/QUICK_START.md) · [Actual hardware and photos](docs/hardware/HARDWARE_PHOTOS.md) · [Visual architecture](docs/architecture/VISUAL_ARCHITECTURE.md)

### Product direction: power on, breathe naturally, unplug to stop

The owner-operated [ADR-007](docs/adr/ADR-007_RECURRING_STANDALONE_STARTUP.md) bench profile starts continuous fixed guidance on eligible cold USB power-on: default 6 breaths/min, configurable, with gradual 1:1 and 2:3 timing transitions. No computer, Wi-Fi, phone or button is necessary. The user may ignore the light or unplug. Timed manual and research sessions are separate. This is not a released product; power-restoration ambiguity and independent validation remain open.

```mermaid
flowchart TD
 A["Cold USB power-on"] --> B{"Eligible reset?"}
 B -->|Yes| C["Continuous fixed guidance"]
 B -->|No| I["Idle: dark"]
 C --> D{"Acquisition criteria met?"}
 D -->|No| W["White: keep guiding"]
 D -->|Yes| G["Green: same pace"]
 W --> D
 G --> D
 S["STOP / discomfort / critical or clock fault / unplug"] --> I
 S -.-> C
```

A stable respiratory rate is not a diagnosis of relaxation. If a person naturally breathes at 4/min, do not force a different rate or target 2/min. The current synthetic model can represent 4/min but its estimator cannot yet validate it; physical guidance at that rate is not approved. Report the limitation, not a fabricated calm state.

### Why a gentle green light?

A systematic review by [Jonauskaite and Mohr (2025)](https://doi.org/10.3758/s13423-024-02615-z), covering 132 publications and 42,266 participants, found that green, blue-green, blue and white are often associated with positive, lower-arousal emotions. [Wilms and Oberfeld (2018)](https://doi.org/10.1007/s00426-017-0880-8), in an LED-display experiment with 62 participants, found that hue, brightness and saturation jointly influence arousal. These findings support investigating a soft green cue, not a clinically proven calming color or a universally optimal RGB value.

The current palette is white `#FFFFFF` and green `#20FF40`, with a fixed configurable brightness ceiling. Ambient illuminance is diagnostic only. The owner approved the more distinguishable green; cue timing and optical comfort remain under investigation. RGB codes are not therapeutic doses. See [UX_SPEC](docs/product/UX_SPEC.md) and [colour research](docs/product/POWER_ON_GREEN_GUIDANCE.md).

[Research & Engineering Journey](docs/RESEARCH_AND_ENGINEERING_JOURNEY.md) explains the evolution and lessons learned. [Robust scalar benchmark](docs/algorithms/ROBUST_SCALAR_BENCHMARK.md) compares mean, median and Hampel on synthetic data; conditioning remains observational, not a control input.

## Science and transparent evaluation

**What the literature supports, what remains uncertain, and what we still need to demonstrate.**

This is a visual summary of selected published studies, not a systematic review or a clinical evaluation of BreatheSense. Results from breathing exercises, HRV biofeedback and radar research cannot be transferred directly to our prototype.

```mermaid
flowchart TD
 A["Scientific evidence at a glance"]
 A --> B["Supportive findings"]
 A --> C["Mixed or inconclusive findings"]
 A --> D["Not established for BreatheSense"]
 B --> B1["Breathwork: lower self-reported stress and anxiety on average in a 2023 meta-analysis"]
 B --> B2["Some breathing protocols affect autonomic physiology"]
 C --> C1["No universal optimal breathing rate or inhale/exhale ratio"]
 C --> C2["PTSD symptoms: favorable and null findings across different protocols"]
 D --> D1["Reliable anxiety or calm detection from radar signals"]
 D --> D2["Clinical benefit or superiority of adaptive timing"]
 classDef support fill:#e2f2e8,stroke:#42866d,color:#214f3b
 classDef mixed fill:#f7ebd9,stroke:#a17c43,color:#513d22
 classDef unknown fill:#e8eff1,stroke:#617c85,color:#182d33
 class B,B1,B2 support
 class C,C1,C2 mixed
 class D,D1,D2 unknown
```

### 1. Breathwork: promising average effects, not a guarantee

Fincham et al. (2023) pooled randomized trials of breathwork against non-breathwork controls. The chart displays published standardized effect estimates (Hedges' g); negative values favor breathwork for these symptom outcomes.

```mermaid
xychart-beta
 title "Breathwork vs control: pooled effect estimates"
 x-axis ["Stress","Anxiety"]
 y-axis "Hedges g" -0.6 --> 0
 bar [-0.35,-0.32]
```

| Outcome | Trials | Hedges' g | 95% confidence interval |
|---|---:|---:|---:|
| Self-reported stress | 12 (785 adults) | −0.35 | −0.55 to −0.14 |
| Self-reported anxiety | 20 | −0.32 | −0.48 to −0.16 |

[Primary study and original figures](https://doi.org/10.1038/s41598-022-27247-y). Chart shows point estimates only; the table supplies uncertainty. These are standardized differences, not percentages, not individual predictions and not BreatheSense measurements. Protocols varied and most studies had moderate risk of bias.

### 2. Controlled comparisons: important null results

```mermaid
flowchart TD
 A["Fincham 2023: 400 randomized, 4 weeks"] --> B["5.5 breaths/min"]
 A --> C["12 breaths/min"]
 B --> D["Both groups reported lower stress over time"]
 C --> D
 D --> E["No demonstrated advantage of 5.5/min"]
 F["Birdee 2023: 100 randomized, 12 weeks"] --> G["Longer exhalation"]
 F --> H["Equal inhale and exhale"]
 G --> I["Both groups reported less psychological stress"]
 H --> I
 I --> J["No significant difference between ratios"]
 classDef mixed fill:#f7ebd9,stroke:#a17c43,color:#513d22
 class E,J mixed
```

[Rate comparison](https://doi.org/10.1038/s41598-023-49279-8) · [Ratio comparison](https://doi.org/10.1016/j.ctim.2023.102937). A nonsignificant difference is not proof of equivalence or absence of benefit. Neither comparison establishes an optimal personalized pace or validates automatic ratio switching.

### 3. PTSD: physiological response and clinical outcomes can diverge

PTSD (post-traumatic stress disorder) is a distinct clinical condition, not ordinary agitation and not a BreatheSense indication.

```mermaid
flowchart TD
 A["2020 device-guided slow breathing: 25 studied"] --> B["Reduced sympathetic reactivity to a stress task"]
 A --> C["No demonstrated PTSD symptom improvement"]
 D["2022 capnometry training: 80 randomized"] --> E["Reduced respiratory rate"]
 D --> F["No significant PTSD hyperarousal benefit vs waitlist"]
 G["2024 HRV biofeedback meta-analysis: 5 studies, 95 military participants"] --> H["Favorable pooled symptom change: g = -0.557"]
 H --> I["Small evidence base; not a pooled active-control effect"]
 J["2025 HRV biofeedback waitlist trial: 73 analyzed"] --> K["24.3% lower PTSD checklist score in intervention group"]
 K --> L["Waitlist and selected comorbid population limit inference"]
 classDef support fill:#e2f2e8,stroke:#42866d,color:#214f3b
 classDef mixed fill:#f7ebd9,stroke:#a17c43,color:#513d22
 class B,E,H,K support
 class C,F,I,L mixed
```

[2020 trial](https://doi.org/10.1152/ajpregu.00079.2020) · [2022 trial](https://pmc.ncbi.nlm.nih.gov/articles/PMC7272253/) · [2024 meta-analysis](https://doi.org/10.1093/milmed/usae003) · [2025 trial](https://pubmed.ncbi.nlm.nih.gov/41284543/) · [Clinical outcomes and null results](docs/science/CLINICAL_OUTCOMES_AND_NULL_RESULTS.md). Different outcomes and study designs are intentionally not combined into a single effect chart. The 24.3% is a reported within-group score reduction, not a response rate or a predicted benefit.

### 4. Contactless sensing: evidence for radar technology, not our kit

A 2024 systematic review reported the following proportions of studies meeting maximum percentage-deviation thresholds:

```mermaid
xychart-beta
 title "Radar studies reporting maximum deviation below thresholds"
 x-axis ["HR <5%","HR <10%","Breathing <5%","Breathing <10%"]
 y-axis "Studies (%)" 0 --> 100
 bar [48,87,37,85]
```

| Metric | Studies reporting percentage deviation | Below 5% | Below 10% |
|---|---:|---:|---:|
| Heart rate | 39 | 48% | 87% |
| Respiratory rate | 27 | 37% | 85% |

[Liebetruth et al. (2024), original review and Figure 3](https://doi.org/10.3390/s24031003) · [Cardiac and radar evidence](docs/science/CARDIAC_EVIDENCE.md). Adapted from reported rounded values; original article CC BY 4.0, credited to its authors. These percentages describe heterogeneous studies, not individual measurement accuracy or the MR60BHA2's accuracy. Motion, interference and posture remain important limitations.

### 5. From evidence to validation

```mermaid
flowchart TD
 A["Published research: motivates design hypotheses"] --> B["Virtual Lab: synthetic software verification"]
 B --> C["Pending: physical measurement validation against independent references"]
 C --> D["Pending: safety, comfort and autonomy validation"]
 D --> E["Pending: approved comparative participant research"]
 E --> F["Only then: evaluate supported benefit claims"]
 G["Breathing rate, HR and valid HRV observations"] -.-> H["Cannot independently establish anxiety, calm or clinical improvement"]
 B -.-> H
 classDef pending fill:#f7ebd9,stroke:#a17c43,color:#513d22
 classDef done fill:#e0eefb,stroke:#487ca1,color:#183b55
 class B done
 class C,D,E,F pending
```

The proposed smooth 1:1 → 2:3 → 1:1 timing transition is a research hypothesis, not a proven therapeutic protocol. Software verification and a simulated return to baseline cannot establish human recovery. Hardware and benefit gates remain open; physical adaptive guidance remains locked. Report nonresponse, adverse events, missing data and null results, not only favorable outcomes.

### Research library

| Topic | Read more |
|---|---|
| Breathwork, stress and breathing frequency | [Research references and original figures](docs/science/RESEARCH_REFERENCES.md) |
| Variable inhale/exhale timing | [Adaptive exhalation evidence](docs/science/ADAPTIVE_EXHALATION_EVIDENCE.md) · [Research controller](docs/algorithms/ADAPTIVE_EXHALATION_RESEARCH.md) |
| Cardiac sensing, radar and HRV | [Cardiac evidence](docs/science/CARDIAC_EVIDENCE.md) |
| Clinical outcomes and negative findings | [Clinical outcomes and null results](docs/science/CLINICAL_OUTCOMES_AND_NULL_RESULTS.md) |
| Scientific claim limits and next tests | [Evidence limits](docs/science/SCIENTIFIC_EVIDENCE.md) · [Validation plan](docs/validation/VALIDATION_PLAN.md) |

Independent scientific and clinical review is welcome, especially corrections to our interpretation of the literature. This summary reflects selected references reviewed through 8 December 2026; it is not a formal evidence-grading exercise.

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
