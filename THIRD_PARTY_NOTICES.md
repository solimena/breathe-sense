# Third-party notices and distribution review

This is a versioned preliminary dependency and attribution register, not a completed SBOM or legal clearance. The root [LICENSE.md](LICENSE.md) applies only to covered original BreatheSense material. The following upstream terms remain independent. The inventory reflects the inspected source configuration at commit cc9795ea92adad491bce167cf52cc5cfa3dd4868; revalidate against the actual output for every release.

## Runtime / firmware and WebAssembly

| Component | Version/source checked | Upstream terms and obligations |
|---|---|---|
| Arduino-ESP32 | 3.3.9, selected by [pioarduino platform 55.03.39 manifest](https://github.com/pioarduino/platform-espressif32/blob/55.03.39/platform.json) | LGPL-2.1 family and component-specific terms; [upstream license](https://github.com/espressif/arduino-esp32/blob/3.3.9/LICENSE.md), [local copy](licenses/third-party/Arduino-ESP32-LICENSE.md). Review statically linked executable distribution, corresponding library source/modifications and ability to relink with modified library; no restrictions on rights guaranteed by LGPL. |
| ESP-IDF / bundled Espressif libraries | Platform manifest lists IDF v5.5.4; Arduino prebuilt library package 3.3.9 | Apache-2.0 for original ESP-IDF portions, component-specific licenses and binary terms. [Upstream copyright and license guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/COPYRIGHT.html). Exact resolved components and versions must be checked; do not infer them from platform tag alone. |
| NimBLE-Arduino | [a17bec675cd421a5f83bb5fe266fd5b498990aa4](https://github.com/h2zero/NimBLE-Arduino/tree/a17bec675cd421a5f83bb5fe266fd5b498990aa4) | Apache-2.0 and bundled component notices; [license](licenses/third-party/NimBLE-Arduino-LICENSE), [notice](licenses/third-party/NimBLE-Arduino-NOTICE), copied from pinned source. |
| Emscripten | [4.0.23](https://github.com/emscripten-core/emscripten/tree/4.0.23) | MIT or NCSA; [license](licenses/third-party/Emscripten-LICENSE), includes references to bundled libraries. Verify actual linked libc/libc++/compiler-rt/JS runtime and required notices for emitted MJS/WASM. |
| GCC/RISC-V runtime, newlib, SDK/bootloader/filesystem | Resolved through platform manifest/build | Exact linked components, runtime exceptions and obligations pending binary inventory; no blanket license statement. |

## Build and test tooling (not automatically distributed as part of the product)

CMake 3.31.6 ([license](https://github.com/Kitware/CMake/blob/v3.31.6/Copyright.txt)), PlatformIO Core 6.1.19 ([upstream](https://github.com/platformio/platformio-core)), pioarduino platform 55.03.39 ([manifest](https://github.com/pioarduino/platform-espressif32/blob/55.03.39/platform.json), Apache-2.0), Node.js 22.16.0 ([license](https://github.com/nodejs/node/blob/v22.16.0/LICENSE)), Playwright 1.57.0 ([upstream](https://github.com/microsoft/playwright)), Python 3.12, esptool 5.3.0 and CI actions. Their own notices apply if redistributed. A build-time tool license does not by itself license the application's original source or every generated component.

## Research and documentation

- Seeed Studio MR60BHA2 kit photos are externally linked with source and attribution in [HARDWARE_PHOTOS.md](docs/hardware/HARDWARE_PHOTOS.md). See [Seeed Wiki license](https://wiki.seeedstudio.com/License/) and specific source terms; do not assume a generic license covers the linked beta datasheet or product imagery outside the Wiki. No claim of ownership of Seeed firmware, hardware, trademarks or datasheet.
- Seeed's [Arduino reference at ade050c](https://github.com/Seeed-Projects/Seeed-mmWave-library/tree/ade050c62f874c214fe83ebb586d723c46b03226) is a protocol reference. C1 runbook describes an independently implemented decoder; verify provenance against upstream and preserve any applicable notices if code is derived or incorporated. Do not relabel vendor code.
- Published papers, original figures, numerical summaries and credited redraws: see [research references](docs/science/RESEARCH_REFERENCES.md), [cardiac evidence](docs/science/CARDIAC_EVIDENCE.md), [asset provenance](docs/assets/README.md). Original Fincham and Liebetruth CC BY 4.0 materials and adaptations retain original attribution and applicable rights. No claim to rights in linked papers or scientific facts. Preserve credits when converting figures to Mermaid.
- Verify AI-assisted source and images for provenance and third-party obligations; a generated file is not proof of exclusive ownership.

## Required distribution checks — open

Before accepting the first external contribution, confirm project owner authority, audit any existing contributor rights and adopt the reviewed CLA. Before expanding binary distribution or offering products for sale, complete the following:

1. Generate a version-specific software bill of materials and record exact source versions for all linked objects, prebuilt archives, SDK components and bootloader, plus generated browser runtime. Review the current CI artifacts and Pages deployment too; research status does not exempt them from upstream terms.
2. Collect required upstream copyright notices, full license texts, modifications, source-access information, and any additional required notices. Verify the complete corresponding source, object/relinking materials or another legally permitted compliance mechanism for LGPL-linked binaries, with documented practical instructions and no contradictory restrictions. Review compatibility of the actual combined work with PolyForm and other upstream terms. Do not imply this preliminary list solves copyleft obligations.
3. Include the root license, project notice and applicable upstream notices with each covered distribution; ensure browser users can access notices. Do not bundle secrets, personal data or proprietary vendor images without permission. Verify the final packaged content, not just repository links.
4. Record findings and qualified legal review in a release-specific compliance record. If obligations cannot be met, pause affected distribution until corrected. Hardware sales require independent product conformity review.

The copied upstream texts retain their original terms; inclusion does not relicense the underlying components. This inventory is not exhaustive. No commercial or research release is cleared by this file alone.
