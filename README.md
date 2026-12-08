# BreatheSense

**A small device. A gentle light. A question we can test.**

BreatheSense is an experimental, contactless cardiorespiratory biofeedback project intended to explore accessible, voluntary breathing guidance for adults at rest. The goal is a low-cost, local-first platform that engineers and researchers can inspect, simulate and eventually help improve.

> Research prototype only. Not validated for diagnosis, treatment, emergency detection or clinical use. Physical adaptive guidance is locked until validation and protocol approval.

## The actual hardware

![Seeed Studio MR60BHA2 black enclosure, SKU 114993387](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

*Official Seeed Studio photograph; [source and license](docs/hardware/HARDWARE_PHOTOS.md).*

One kit: XIAO ESP32-C6, 60 GHz radar, RGB LED, ambient light sensor, optional BLE heart-rate input and USB 5 V power. No additional MCU, display, required cloud or Home Assistant. Seated sensing remains experimental.

## How it is intended to work

![System context](docs/assets/system-context.svg)

The participant chooses to start. The light provides a gentle rhythm. When validated signal quality is temporarily lost, fixed guidance can continue in blue while the radar keeps searching; green returns only after verified synchronization. Stop always overrides guidance. Neither color represents anxiety or a medical state.

[Illustrated quick start](docs/product/QUICK_START.md) · [Actual hardware and photos](docs/hardware/HARDWARE_PHOTOS.md) · [Visual architecture](docs/architecture/VISUAL_ARCHITECTURE.md)

## Science and transparent evaluation

[Scientific references and figures](docs/science/RESEARCH_REFERENCES.md) · [Evidence limits](docs/science/SCIENTIFIC_EVIDENCE.md) · [Validation plan](docs/validation/VALIDATION_PLAN.md)

Research motivates the project but does not establish its efficacy. We aim to measure signal coverage, synchronization, comfort and autonomy, with local session reports and reproducible simulation. Heart-rate changes alone do not establish benefit.

## Beyond respiration: an extensible physiological platform

![Vendor-neutral physiological integration layer](docs/assets/physiological-integration.svg)

BreatheSense aims to study both respiratory and cardiovascular responses with the minimum contactless hardware, and to improve measurement fidelity through optional, independently validated sources. The existing V1 target uses radar HR and standard BLE heart-rate data (optional beat intervals). Future adapters may add ECG recordings from supported Apple Watches through HealthKit, ECG streams from Polar H10 via its SDK, and other documented physiological sensors through a local companion. Not all devices expose all metrics; raw ECG is not standard HRS. No medical-grade accuracy is claimed and HR/HRV do not control V1 pacing.

[Cardiac scientific evidence](docs/science/CARDIAC_EVIDENCE.md) · [Physiological integration layer](docs/architecture/PHYSIOLOGICAL_INTEGRATION.md) · [Sensor research roadmap](docs/roadmap/SENSOR_RESEARCH_ROADMAP.md)

## Engineering and contributions

- [Engineering Bible v2.0](docs/ENGINEERING_BIBLE.md) — normative specifications and release gates.
- [Visual architecture](docs/architecture/VISUAL_ARCHITECTURE.md) — system, shared C++ source and modes.
- [Roadmap](docs/ROADMAP.md) and [acceptance matrix](docs/validation/ACCEPTANCE_CRITERIA.md).
- [Contributing](CONTRIBUTING.md) and [agent contract](AGENTS.md).
- [C1 implementation issue](https://github.com/solimena/breathe-sense/issues/2).

Status: baseline merged; C1 implementation tracked separately. Hardware and benefit gates remain open. No personal physiological data belongs in this repository. Public repository; project license decision pending, no open-source license granted yet.
