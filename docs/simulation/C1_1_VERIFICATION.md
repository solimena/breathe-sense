# C1.1 verification record

Issue [#7](https://github.com/solimena/breathe-sense/issues/7), starting point `554520925f0470c7904d65aa6c4d9f3e03e5b9cf`.

## Evidence and implementation boundary

The [evidence-to-design register](../science/RESEARCH_REFERENCES.md#virtual-lab-pace-and-evidence) distinguishes study results, simulator assumptions, software measurements and open questions. The only shared-controller addition is an output diagnostic for the ambient cap already computed by the engine. WASM/native simulator rows append this as field 28. Existing report rows retain their v1 layout, so saved sessions and replay inputs remain compatible. Core pace, dwell, thresholds, ratios, HR handling and physical adaptive gating are the baseline implementation.

The browser uses a 100 ms fixed synthetic step. It budgets steps against foreground wall time at 1× or 10×. Rendering reads the last pair of samples, interpolates within their bounds and advances no engine time. The visual preview may lag by one sample. Stop and Discomfort apply immediately and pause playback. Hidden tabs pause; gaps longer than 250 ms in foreground wall updates are capped to avoid a catch-up burst. The accelerated view and reduced-motion preference suppress light animation. Chart redraws use persistent canvases and occur up to four times per second in normal playback. Closed diagnostics and results avoid continuous chart work.

## Test evidence

| Check | Result |
|---|---|
| Native contract, authorization, failure and STOP priority | PASS via CMake and CTest |
| Native/WASM parity | PASS for S01–S18, 26,070 rows × 28 fields at absolute tolerance 1e-8 |
| Regression against the baseline native executable | PASS. All 27 original fields matched exactly over all 26,070 rows |
| Report golden, schema and missing values | PASS via `node tests/report.mjs` |
| Perceptual treatment, input-independent clock and chart gaps | PASS via `node --test tests/lab-view.test.mjs`. Covers blue/green, dark/40 lux/bright cap values, smooth interpolation, instant off, independent wearable gaps and hidden charts |
| Session workspace, timing, replay, STOP, reports and controls | PASS via Playwright 1.57.0 on Chromium and WebKit with real browser rendering and synthetic inputs. Includes 390 × 844, 1440 × 900, 1×/10× foreground timing, background/pause, raw/enhanced appearance, replay end/trace capacity and the device dashboard API fixture |
| ESP32-C6 | PASS on XIAO ESP32-C6 release configuration, 53,104 bytes reported static RAM, 1,529,300 bytes of application space reported by PlatformIO. These are link-time figures |
| Real hardware, physical iPhone, first-time user study and clinical validation | NOT RUN |

At 40 lux the fixed-mode run reached cap 0.170256. Expected and measured whole-cycle periods below are for fixed pacing, without acquisition or recovery slew. Native phase wrap times were sampled every 20 ms. Tests cover 1:1 and 2:3 split points and compare each complete measured cycle against its nominal period within one 20 ms tick.

| Rate (breaths/min) | Nominal (s) | Observed mean (s), 40 lux |
|---|---:|---:|
| 6 | 10.000 | 10.000 |
| 8 | 7.500 | 7.500 |
| 12 | 5.000 | 5.000 |
| 14 | 4.286 | 4.285 |
| 20 | 3.000 | 3.000 |

Representative local commands with the [pinned toolchains](../../README.md):

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native -j 4
ctest --test-dir build/native --output-on-failure
tools/build-web.sh
node tests/parity.mjs
node tests/report.mjs
node --test tests/lab-view.test.mjs
pio run -j 5
pio run -t buildfs
```

Serve `build/preview` and `build/device-web` on ports 3000 and 3001, install Playwright 1.57.0, then run `node tests/browser.mjs` with Chromium and with `BROWSER_ENGINE=webkit`. Use `BROWSER_MODULE` for the absolute path to Playwright's `index.mjs` when installed outside the checkout. Locally, the browser runs used Node 22.16.0, system Chromium and Playwright WebKit 26.0 in mobile emulation. The real-device UI uses an API fixture in these tests.

For the [viewport captures](VIRTUAL_LAB_GUIDE.md#browser-screenshots), serve a build from the baseline SHA separately and use `node tests/capture-lab.mjs before output-directory baseline-URL` and `node tests/capture-lab.mjs after output-directory revised-URL`. The helper loads the same synthetic trace and captures the first viewport after pausing.

## Maintained workflow stack

The action runtime is Node 24. Both workflows pin the test runtime to Node 24.23.0 LTS. The official release notes and immutable `action.yml` files were checked. The Pages composite includes an immutable transitive upload-artifact revision.

| Action | Official release | Pinned revision |
|---|---|---|
| checkout | [v6.1.0](https://github.com/actions/checkout/releases/tag/v6.1.0) | `d23441a48e516b6c34aea4fa41551a30e30af803` |
| setup-node | [v6.5.0](https://github.com/actions/setup-node/releases/tag/v6.5.0) | `249970729cb0ef3589644e2896645e5dc5ba9c38` |
| setup-python | [v6.3.0](https://github.com/actions/setup-python/releases/tag/v6.3.0) | `ece7cb06caefa5fff74198d8649806c4678c61a1` |
| upload-artifact | [v7.0.2](https://github.com/actions/upload-artifact/releases/tag/v7.0.2) | `cf430e030ddbb5b0abf93d22962f4752f3646cd9` |
| configure-pages | [v6.0.0](https://github.com/actions/configure-pages/releases/tag/v6.0.0) | `45bfe0192ca1faeb007ade9deae92b16b8254a0d` |
| upload-pages-artifact | [v5.0.0](https://github.com/actions/upload-pages-artifact/releases/tag/v5.0.0) | `fc324d3547104276b827a68afc52ff2a11cc49c9` |
| ↳ upload-artifact | [v7.0.0](https://github.com/actions/upload-artifact/releases/tag/v7.0.0) | `bbbca2ddaa5d8feaa63e36b76fdaad77386f024f` |
| deploy-pages | [v5.0.1](https://github.com/actions/deploy-pages/releases/tag/v5.0.1) | `368f82528645a54fb793d4d04e342629a3f51346` |

Pages builds its own artifact from the authorized main commit, including local native/WASM parity and report checks. Publication uses only the synthetic bundle and Pages write permissions apply only to the deploy job. Inspect workflow annotations and smoke-test the live site after an owner-approved merge. The updated Pages publication step and physical gates are outside pull-request verification.
