# ADR-006 — Bench green/white palette, comfort ceiling, acquisition semantics and renderer transport

Status: **PROPOSED — awaiting Product Owner approval.** Issue [#20](https://github.com/solimena/breathe-sense/issues/20). This text describes the behaviour actually implemented in PR #26 (reconciled with the independent review of that PR). Every number below is a **bench candidate, not a validated physical default**: the ceiling range 4–16, default 10, gamma 1.6, palette weights, the 8 s / 4 s acquisition hysteresis, the 6 s startup ramp, the 0.25 period-spread limit and the 3–35 breaths/min observation domain. The physical adaptive lock, authorization, consent and STOP gates are unchanged.

## What applies to which build

- **Opt-in bench profile** (`palette=bench` on an authorized start): the green/white colour logic and the colour-mix hysteresis.
- **All builds, including the production blue/green palette:** the new renderer task and transport, the comfort ceiling and ambient compensation (so peak production brightness is lower than the previous build, which reached code ~36 at 31 lux), the hard post-quantization bound, the startup ramp, and the radar/estimator diagnostics and observation domain. Production **hues** and their selection policy are unchanged; production **brightness** is not. This is a request for owner decision, not a claim of preserved behaviour.

## Decisions requested

1. **Bench palette (isolated).** `BenchGreenWhite`: soft green (reference #8FD9AA) when the respiratory signal is acquired, soft neutral white (reference #F5F5F5) otherwise. White↔green is a slew of 1/3 per second behind an 8 s (to green) / 4 s (to white) debounce. Guidance continues through signal loss. Dark after STOP, confirmed absence, fatal fault, deadline or reset.
2. **Green means acquisition quality only.** It is true only when all of the following hold at the same time: the controller's own `presence()` is `Present` (a presence report within the last 5 s and no unresolved multi-target report), the newest waveform frame is finite and within the cadence-derived gap, and the estimator has at least three accepted cycles with period spread ≤ 0.25. It conveys no physiological, calm, anxiety or safety state.
3. **Independent comfort ceiling.** A gray-equivalent luminance code (nominal Rec.709 weights over the byte values, not a photometric measurement), default 10, bounded 4–16 by `Config::valid()` and again by the quantizer.
   - Ambient compensation can only lower the ceiling. The ambient fraction ranges from 0.5 (dark or sensor failure) to 1.0 (≥100 lux) on a logarithmic scale, filtered with an 8 s time constant and limited to 5 %/s.
   - **A failed or missing lux sample selects the 0.5 floor, approached through that slew.** It does not hold the last value. The effective lux is the minimum of the last ten samples, which bounds the positive feedback of the LED lighting its own sensor.
   - **Hard post-quantization bound.** The continuous target is bounded, and in addition `Quantizer::step` rejects every 8-bit candidate whose nominal luma exceeds the ambient-limited ceiling (itself clamped to 16). The renderer applies the same bound. Quantization can therefore never overshoot the ceiling; it can only fall below it. Tested for both palettes, ceilings 4/6/10/16, dark, bright and failed lux, and hue transitions.
4. **Zero is a normal endpoint.** The LED reaches RGB (0,0,0) at the end of every guided expiration; the next cycle resumes smoothly. No minimum brightness and no authorization step at that point.
5. **Measurement-domain extension (observation only, bench candidate).** The estimator and vendor-scalar decoder observe 3–35 breaths/min; 5–35 remains the specified range. Values below 5 are labelled "outside specified range (observed, unverified)" and never reach the guide or unlock adaptation. The physical guide floor (6/min) is unchanged. Low rate is not absence, distress or calm. Hardware quality is never `Valid`.
6. **Presence semantics (corrected).** `presence()` is unchanged in meaning: a presence report older than 5 s is `Unknown` (not `Absent`, so it can never trigger confirmed-absence STOP), and an explicit `Absent` still stops a session after the existing confirmation. What changed:
   - The estimator is no longer reset when presence expires to `Unknown` (only on explicit `Absent`, a non-finite frame, or a waveform gap). A stationary subject therefore keeps a waveform and estimate even if the radar sends event-driven presence once.
   - Acquisition (green) is **withdrawn** while presence is `Unknown`; it is not latched. The previous implementation of the diagnostic flag `presentLatched` (any frame within 5 s) is removed and replaced by `presenceFresh`, which equals the controller's `presence() == Present`.
   - A report of more than one target makes presence `Unknown` until a later single-target report or an explicit `Absent`. It no longer expires after 5 s on its own, so a periodic waveform with no new target-count evidence cannot restore green.
   - Whether the radar sends presence periodically or only on change remains **unknown** until the owner's raw capture; the observed interval is shown in diagnostics.
7. **Waveform validity.** A non-finite waveform frame is counted, discards the cycle history and published estimate at once (quality `Invalid`, not served as fresh during the gap window) and the next finite frames restart from zero cycles. The raw sample stays visible in engineering diagnostics. A waveform gap longer than the cadence-derived limit (700–3000 ms) gives `Stale` and the estimator restarts, never bridging across it.
8. **Radar timing.** `rxMs` is the control-tick time at which bytes were drained. `uncertaintyMs` is only the interval since the previous drain. It is **not a verified bound on the vendor's sample age**: the UART buffer can hold older frames, and a tick that stops at the 768-byte drain limit with data remaining is counted (`drainLimited`) and its receive times may be older still. Frames drained in the same tick share one receive time, stay in raw diagnostics, are counted and are never integrated or given invented times. The sample time is never reconstructed.
9. **Renderer transport.**
   - One renderer task is the only LED writer. The control task publishes a latest-wins snapshot; STOP and every termination invalidate the generation and wake the renderer at once. The decision path (`led::Transport`) is shared with host tests: permit check, a second check immediately before the send, a third after it.
   - The transmit uses the pinned driver's `rmtWrite` with a **4 ms timeout** and the explicit GRB encoder (pinned by a host test against the 3.3.9 driver's channel order and bit timing), instead of `rgbLedWriteOrdered`, which waits without a timeout. A failure or timeout is counted, forces a retransmit (dark after termination) and three in a row fault the session. The task watchdog and a renderer heartbeat remain the fallback to a dark reset.
   - **Residual limitation:** a termination that lands after the last pre-send check cannot recall the frame already handed to the driver. It is followed immediately by a dark frame and counted (`render_late_dark`). The exposure is one transmission plus scheduling latency; it is bounded by design and **not measured**. No STOP-to-dark time is claimed as verified.
   - The renderer statistics are published as one coherent structure under the lock once per iteration.

## Quantization (candidate evidence, gamma 1.6)

G-channel codes / max luma step, joint vs plain / dark fraction: ceiling 6 → 7 codes, 13.1 % vs 16.7 %, 28.4 %; 8 → 9, 9.8 vs 12.5, 25.8 %; 10 → 11, 7.9 vs 10.0, 24 %; 12 → 13, 6.6 vs 8.3, 22.6 %; 16 → 17, 4.9 vs 6.3, 20.6 %. The hard bound did not change these figures. Gamma 2.2 gave a ~32 % dark plateau and 1.0 gave 12–14 % with unchanged maximum step.

## Known limitations (not hidden)

- At a low ceiling an 8-bit WS2812 has only about 7–17 usable codes; the first step from zero and visible steps are inherent. A passive diffuser would be the remedy and needs owner approval (no new hardware here).
- Equal-weight white on a GRB LED will probably look bluish; an optical trim is documented as pending and not implemented.
- BH1750 self-illumination is bounded by an estimate, not measured; the BH1750 is not an optical safety instrument. PWM and flicker are unmeasured.
- Renderer rate (50/100/200 Hz) is selectable and benchmarked on hardware with the dark-frame `ledbench`; results are NOT RUN.
- Optical comfort, STOP-to-dark timing, radar presence cadence and any reference accuracy are NOT RUN. Robust estimation algorithms are out of scope (PR #27 documents them).
- Physical adaptive guidance stays disabled.
