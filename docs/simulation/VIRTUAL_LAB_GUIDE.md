# BreatheSense Virtual Lab

[Open the Virtual Lab](https://solimena.github.io/breathe-sense/). It runs in a modern phone or computer browser without a kit, an installation or a Bluetooth device. Every signal is synthetic. The light uses the same C++17 controller compiled to WebAssembly.

## Try an example

1. Choose **Fixed rhythm** and press **Run example** to see a light right away. The default **Baseline to recovery** and the **Signal loss** regression example begin with observation. Running an example authorizes the selected prerecorded sequence.
2. Watch the light and the two charts together. The light brightens through the simulated inhale and fades through the exhale. Blue indicates a fixed pace, including signal loss and recovery. Green indicates synchronized guidance in the engine. The text also describes the current mode.
3. In **Breathing**, compare the measured rate from the synthetic radar estimator with the guide rate emitted by the controller. Both use breaths/min. A test target line appears only when adaptive guidance is active. A gap indicates a missing estimate.
4. In **Heart rate**, compare the simulated radar and wearable readings in beats/min (bpm). A missing wearable value shows as a dash and leaves a gap. Heart readings are observational. A difference between sources or a change in bpm does not indicate anxiety or improvement.
5. **Stop** turns the light off and ends guidance, including during pause and after the last replay frame. **Reset** clears the current run. At **1×**, one synthetic second advances per foreground second in normal conditions. **10×** is accelerated test playback, with the light animation muted so rapid simulated cycles are not displayed as flashes. The clock pauses in background tabs.

Both charts show the last 50 synthetic seconds on fixed labeled scales. Lines use both color and stroke pattern. The raw waveform and measured cycle position are in **Advanced diagnostics**.

## Run your own test

Choose a preset or enter a starting guide rate between 6 and 30 breaths/min. The preset also sets the synthetic person's spontaneous rate. The cycle readout shows the full period and the inhale and exhale portions. For example, 14 breaths/min is approximately 4.286 seconds per full cycle, 12 is 5 seconds, 8 is 7.5 seconds and 6 is 10 seconds. The test ratios are 1:1 and opt-in 2:3.

A spontaneous rate describes the modeled person's own rhythm. The starting guide is the initial pace of the light. The measured rate is the estimator's result. The current guide can change only under the controller's conditions, and the test endpoint limits adaptive changes. In **Advanced diagnostics**, choose fixed or adaptive mode, the endpoint, the inhale/exhale ratio and the protocol before starting. Authorize the simulated session and press **Start test**. **Confirm pace** gives explicit comfort input. Dwell, rate and phase checks still govern any change. **Discomfort** stops the run.

The default 14→12 is a synthetic engineering scenario. The 12 preset is a studied comparator, 6 is a slow-breathing research illustration within the existing bounds, and 8, 14 and 20 are engineering comparison points. These are simulation controls. People can breathe comfortably at different rates, depths and ventilation levels. Adults at rest commonly breathe 12–20 times a minute. [MedlinePlus vital signs](https://medlineplus.gov/ency/article/007198.htm) · [Research and design traceability](../science/RESEARCH_REFERENCES.md#virtual-lab-pace-and-evidence).

## Diagnostics and results

- **Enhanced preview** maps emitted RGB relative to the engine’s current ambient cap. This makes the peak color legible at ordinary simulated light levels. **Raw RGB** shows the emitted RGB directly. In both modes, the accompanying drive and cap are raw engine values. The halo follows the displayed intensity and disappears at zero output. Screen luminosity and perceived room brightness are separate physical measurements.
- **Step 100 ms** pauses and advances one engine sample. The synthetic person and sensor controls let you vary lag, noise, drift, movement, room light, presence, phase orientation, additional signals and wearable connectivity. Phase is cycle position in radians. Lock means rate and phase are valid and synchronized. Fallback holds a fixed pace during signal loss. Recovery checks that alignment is stable again.
- **Save a report for this run** opts in for the next interactive start, example or imported replay. **Results** shows when a report is available. Open it to see metrics and their explanations, import a synthetic session, print or save as PDF, or export CSV, JSON or NDJSON. A report summarizes the synthetic observations. Exporting an input trace saves replay inputs, including when recording is off. Import and export remain local to the browser.
- Useful examples include S01 (idle baseline), S02 (changing pace), S05 (signal loss), S07 (recovery), S10 (timeout), S11 (wearable loss), and S18 (report gaps). The [scenario register](TEST_SCENARIOS.md) lists all 18.

## Browser screenshots

The paired images show the same 32.2-second synthetic trace at 14 breaths/min and 40 lux. Chromium captured the first viewport at each size. The mobile layout uses browser emulation.

| Viewport | Before | After |
|---|---|---|
| Desktop 1440 × 900 | [Baseline](../assets/virtual-lab/before-desktop.png) | [Session workspace](../assets/virtual-lab/after-desktop.png) |
| Mobile 390 × 844 | [Baseline](../assets/virtual-lab/before-mobile.png) | [Session workspace](../assets/virtual-lab/after-mobile.png) |

## Maintain the public preview

GitHub Pages uses GitHub Actions and the `github-pages` environment restricted to `main`. The [deployment workflow](https://github.com/solimena/breathe-sense/actions/workflows/pages.yml) builds only the synthetic preview for publication. After an owner-approved merge, check the workflow annotations and test the live URL by starting a signal-loss example, observing the charts on mobile and exporting a saved report. A pull request can build and verify its static bundle independently. See the [local build instructions](../../README.md) and [C1.1 verification record](C1_1_VERIFICATION.md).

## C1.2 recovery demonstrations

Choose **Baseline to recovery (S19)**. Run starts an explicitly authorized synthetic sequence with a dark 55-second baseline and a countdown to guidance. The model's breathing and heart rate then vary independently. Use full-run trends to see the baseline, change, return and observation period together. The experimental timing begins after valid stable alignment and scripted participant acceptance. Its 12 breaths/min guide moves from equal timing to 2:3 and back, before the final dark observation. The guide timings describe the light.

- **S20** starts elevated and has no individual reference or further comfort confirmation. A fixed rhythm can continue; no recovery outcome is promised.
- **S21** illustrates excitement and movement. Overlapping readings and lost signal make physiological interpretation uncertain.
- **S22** observes a model at four breaths/min, or one cycle per 15 seconds. The shared estimator can leave the measured rate blank below its supported range. Guide configuration retains the 6–30 breaths/min range.

The research panel separates scripted subjective state, descriptive within-person breathing comparisons, and actual authorized guide timing. The model line is the synthetic rate, while the measured line comes from the signal estimator. Turn on **Show full-run trends** for the entire time range. Vertical marks and the event list show changes. Report recording remains opt-in. Timings in a synthetic report are controller output; an independent phase reference is required to measure actual inhale/exhale boundaries.

Selecting an example changes its description; **Run example** authorizes its playback. **Pause** freezes playback. **Stop** darkens the light and cancels pending scripted starts. Run an example again or explicitly authorize a new test to restart. At 10× or with reduced motion, phase text and a steady indicator represent active guidance. In participant view the hue is constant green; raw and enhanced controller RGB remain available as diagnostics.

[Research basis and constraints](../science/ADAPTIVE_EXHALATION_EVIDENCE.md) · [Experimental capability](../adr/ADR-004_ADAPTIVE_EXHALATION_RESEARCH.md)

[See the desktop and mobile captures, reproduction notes and verification results](C1_2_VERIFICATION.md).
