# C1.2 verification

Baseline: main `56173cb`, including PRs #12–14 and the owner’s diagnostics synchronization fix. C1 and Pages use Node 24.23.0 LTS for project tests. Emscripten remains 4.0.23 and its SDK-managed emulator remains independent of the workflow Node runtime. The documentation scope optimization, license, CLA and physical gate are preserved.

## Reproduction and screenshots

The public deployment has S01–S18. Mobile-emulated WebKit loaded the public URL directly. Chromium rendered an HTTPS-verified copy of the deployed assets because the headless browser rejected the environment’s certificate on direct navigation. S01 remained dark as designed. S05 showed a pulse at 1× after its delayed start. At 10× the old preview was dark by design, even once the engine started guidance. This reproduces a visibility issue with accelerated playback and a discoverability issue with delayed guidance. Other reported failures have not been attributed to a single cause.

| View | Deployed S01 reference | Local S19 at the accepted longer timing |
|---|---|---|
| Desktop | [Before](../assets/c1-2/before-desktop.png) | [After](../assets/c1-2/s19-desktop.png) |
| Mobile | [Before](../assets/c1-2/before-mobile.png) | [After](../assets/c1-2/s19-mobile.png) |

S19 is new, so the deployment has no corresponding S19 frame. [S19 timeline and accepted guide timing](../assets/c1-2/s19-timing.png).

## Results

- CMake/CTest, Emscripten, reports, presentation and comparison tests, and documentation-scope classifier passed locally. S01–S22 compared 34,600 frames × 31 native/WASM fields. The existing 27-field session rows remain compatible; synthetic JSON can carry additive timing-event metadata.
- The slow observation matrix covers 4, 4.5, 5.5, 6 and 14 breaths/min. Four and 4.5 preserve model rate and show missing estimates. No slow observation authorizes a guide.
- In S19 the phase-locked guide at 12 breaths/min applied five 0.02 steps down to an inhale fraction of 0.4 at 214.2 synthetic seconds, then five steps back to 0.5 at 279.2 seconds. Tests cover loss of signal, missing confirmation, changed HR and STOP in each ramp. No ratio research capability is enabled by the physical entry point.
- Chromium and mobile-emulated Playwright WebKit exercised all 22 browser examples at the intended dark stages or visible 1× pulse stages and asserted STOP. Browser regression also covers raw RGB, reports, paused and exhausted replay, mobile layout and the dashboard fixture. The browser scenario test checks a delayed-start cancellation and the reduced-motion indicator.
- ESP32-C6 compilation and LittleFS image building ran locally. GitHub Actions builds and packages the PR commit.
- Physical iPhone, physical hardware, independent phase-boundary measurement and clinical checks were not run. Live Pages smoke testing applies after owner-approved merge.

Reproduce with the [existing C1 build commands](../../README.md) and `node tests/browser-scenarios.mjs` after serving the preview. Set `C12_SCREENSHOTS` to a target directory and `BASELINE_ORIGIN` to the deployed build or its local mirror to capture the comparison.
