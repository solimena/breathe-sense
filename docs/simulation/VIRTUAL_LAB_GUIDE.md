# Try BreatheSense in your browser

**[Launch the Virtual Lab](https://solimena.github.io/breathe-sense/)**

No ESP32, software installation, GitHub login or download needed. Open the link in a modern browser on a phone, tablet or computer. The public site is synthetic-only: it runs the same C++ controller compiled to WebAssembly, not a JavaScript imitation. It is not the physical-device dashboard and is not evidence of clinical effectiveness.

## First experiment

1. Open the link. Wait for the shared engine to load; the LED and controller state are shown in **Integrated RGB**.
2. Scroll to **Replay**. Select **S05** and press **Run scenario** to replay a signal dropout. Read the state/reason, LED and live signals.
3. Select **S07** for recovery or **S02** for convergence; press **Run scenario**. **Reset** clears the current run.
4. For an interactive experiment, reset, set the synthetic person's spontaneous rate (for example 18 breaths/min), select a comfortable simulated pace of 18 and a synthetic target of 14, check **Authorize simulated guidance**, **Record this synthetic session** and **Exercise adaptive controller**, then press **Start**. These values are synthetic test inputs, not personal breathing recommendations.
5. Set **Speed** to 10× if desired. **Confirm current pace** allows a further step only when the controller's conditions are met. Toggle **Dropout** in **Synthetic person and sensors** to observe fixed blue guidance; clear it to allow gradual recovery. Toggle **BLE connected** to simulate disconnection. **Discomfort** or **Stop** ends the session.
6. Review **Live signals** and **Session report**. With recording enabled, the completed session can be exported locally; PDF uses the browser print action. **Export input trace** saves a synthetic replay fixture. Import only synthetic fixtures.

Green means phase-locked adaptive guidance in the simulation; blue means fixed/manual/fallback/recovery. Colors do not diagnose anxiety or indicate medical safety. The physical adaptive feature stays locked until hardware and protocol gates pass.

## Useful replay scenarios

| Scenario | Test |
|---|---|
| S01 | No automatic start |
| S02 | Bounded controller convergence |
| S04 | HOLD when following/comfort conditions are missing |
| S05 | Signal dropout and blue fallback |
| S07 | Stable recovery and phase alignment |
| S10 | Stop and timeout |
| S11 | BLE loss |
| S18 | Report with missing measurements |

See [all scenarios](TEST_SCENARIOS.md). On mobile, scroll to the relevant section; no physical Bluetooth connection is needed. If the site returns 404 or WASM fails to load, check the [deployment workflow](https://github.com/solimena/breathe-sense/actions/workflows/pages.yml), use a current browser and reload after a successful deployment.

## Maintainers: one-time setup and deployment

1. Under repository [Settings → Pages](https://github.com/solimena/breathe-sense/settings/pages) → **Build and deployment → Source**, choose **GitHub Actions**. Keep the `github-pages` environment restricted to the default branch.
2. Merge the Pages workflow PR. Open [Actions → Deploy Virtual Lab](https://github.com/solimena/breathe-sense/actions/workflows/pages.yml). If the push-triggered deployment did not succeed, select **Run workflow**, choose `main` and run. The workflow builds and verifies the merged C++/WASM source using pinned toolchain versions.
3. Confirm both build and deployment succeed; open the deployment URL. Verify engine load, S05/S07, mobile layout and report export. Future pushes to main automatically redeploy.
4. Publish only `build/preview/`, never the device dashboard, raw captures, firmware or secrets. Do not upload participant traces. No public backend is required.

[GitHub Pages setup documentation](https://docs.github.com/en/pages/getting-started-with-github-pages/configuring-a-publishing-source-for-your-github-pages-site). Until a successful deployment, the link is not verified live.

For developer local builds, see the [README](../../README.md). Physical accuracy, BLE interoperability, and physiological benefit remain separate validation gates.
