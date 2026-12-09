# ADR-006 — Bench green/white palette, comfort ceiling, acquisition semantics and renderer transport

Status: **PROPOSED — awaiting Product Owner approval** (amended after the physical test of `00959b2`). Issue [#20](https://github.com/solimena/breathe-sense/issues/20). This text describes the behaviour actually implemented in PR #26 (reconciled with the independent review of that PR). Every number below is a **bench candidate, not a validated physical default**: the ceiling range 4–16, default 10, gamma 1.6, palette weights, the 8 s / 4 s acquisition hysteresis, the 6 s startup ramp, the 0.25 period-spread limit and the 3–35 breaths/min observation domain. The physical adaptive lock, authorization, consent and STOP gates are unchanged.

## What applies to which build

- **Experimental device default** (`/api/v1/start` without `palette`, or `palette=bench`): the soft white / soft green colour logic and the colour-mix hysteresis. This is the Product Owner's explicit request for authorized experimental sessions on the physical prototype; the legacy blue/green production palette is selected only by `palette=production`. The core `Config` default (Virtual Lab, replay, parity) stays Production. See the UX_SPEC proposed amendment.
- **All builds, including the production blue/green palette:** the new renderer task and transport, the comfort ceiling and ambient compensation (so peak production brightness is lower than the previous build, which reached code ~36 at 31 lux), the hard post-quantization bound, the startup ramp, and the radar/estimator diagnostics and observation domain. Production **hues** and their selection policy are unchanged; production **brightness** is not. This is a request for owner decision, not a claim of preserved behaviour.

## Decisions requested

1. **Experimental palette (device default).** `BenchGreenWhite`: soft green (reference #8FD9AA) when the respiratory signal is acquired, soft neutral white (reference #F5F5F5) otherwise. White↔green is a slew of 1/3 per second behind an 8 s (to green) / 4 s (to white) debounce. Guidance continues through signal loss. Dark after STOP, confirmed absence, fatal fault, deadline or reset.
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

## Quantization (colour fidelity first)

**Defect found by physical test.** The first quantizer minimised luminance error with a weak chroma term and a per-channel monotone rule. For a rising sweep at nominal luma cap 7.2 its first lit output was (1,0,0) for production blue, neutral white and soft green: a red pulse before every rising cycle, independent of driver or optics.

**Current algorithm.** `Quantizer::step` searches the integer triplets near the target, admits only exact black or a triplet whose direction in RGB space is within 6° of the target colour (angle bound; a candidate, not photometric), then picks the smallest luminance error plus a strong hue penalty (weight 300). Luminance is kept monotone with the envelope direction, never above the ambient-limited ceiling. No temporal dithering. If no hue-preserving code is near the target the output is exact black.

**Cost, stated not hidden** (soft green, session path, gamma 1.6; white is exact neutral triplets with 1-code steps, first lit luma 1.0):

| ceiling | distinct lit codes | first lit luma | largest luma step (% of peak) | max hue error | dark fraction of cycle |
|---|---|---|---|---|---|
| 6 | 4 | 2.72 | 49 % | 4.2° | 47 % |
| 8 | 6 | 2.72 | 38 % | 4.2° | 42 % |
| 10 | 9 | 2.72 | 27 % | 4.2° | 39 % |
| 12 | 12 | 2.72 | 23 % | 4.2° | 36 % |
| 16 | 18 | 2.72 | 17 % | 4.2° | 33 % |

Compared with the previous quantizer (24 % dark at ceiling 10, first step ~1 code) green now has a longer dark plateau and a visible first step in exchange for correct hue. A diffuser or a higher ceiling (12–16) reduces the step; neither is applied. Whether it looks acceptable is NOT RUN.

## Acquisition: raw quality, debounce and presence cadence

- **Two states are separate.** Raw acquisition (instantaneous: all criteria in decision 2 hold) and the displayed colour (debounced: raw must hold continuously for 8 s to turn green, and be lost for 4 s to return to white). The dashboard and `/api/v1/diag` show both, the first blocker in precedence order (no data, stale, non-finite, absent, multi-target, presence never reported, presence expired, warming up, rate missing, rate out of domain, irregular period spread), dwell progress, the number of times raw acquisition was lost before green and the blocker at the last loss.
- **Known conflict, not resolved by assumption.** The 8 s dwell needs presence to be fresh (≤ 5 s old) continuously. If the radar reports presence only on change, or more slowly than every 5 s, green is unreachable by design and the blocker reads "presence report older than 5 s". The cadence is undocumented and unverified; nothing here assumes it and no latch or vendor-rate agreement substitutes for fresh evidence. Evidence comes from the owner's next capture (observed report interval, interruptions and blockers). If the protocol is shown to be event-driven, separating acquisition quality from presence freshness is a proposal to be approved with regression tests; it is not implemented.
- **Why green was not seen before.** The owner's session had the production palette selected, for which green requires a validated lock the hardware never reports. That alone explains no green. The missing "signal acquired" label with Present and an unverified estimate is **not explained**: it can be presence age, cycles, period spread, an overdue crossing or flapping that restarts the dwell. Synthetic end-to-end tests show green is reachable (about 28 s after start at 12/min with presence every 1 s) and unreachable with a single presence report or reports every 6 s, with the correct blocker; real-signal behaviour is NOT RUN.

## Dashboard (regression fixed)

`drawChart` extracted y values incorrectly (it filtered flattened `[time, value]` pairs by index), so the axis bounds were NaN and the RR, HR, raw and filtered charts were blank while the fixed-range phase chart still drew. Bounds, constant series, isolated points, missing values, phase wrap and multi-series drawing are now tested in `tests/device-view.test.mjs` and the browser test checks plotted points and real curve pixels. The estimated phase is plotted from diagnostics with explicit "unverified" provenance; the row phase column stays validated-only.

## Known limitations (not hidden)

- At a low ceiling an 8-bit WS2812 has only about 7–17 usable codes; the first step from zero and visible steps are inherent. A passive diffuser would be the remedy and needs owner approval (no new hardware here).
- Equal-weight white on a GRB LED will probably look bluish; an optical trim is documented as pending and not implemented.
- BH1750 self-illumination is bounded by an estimate, not measured; the BH1750 is not an optical safety instrument. PWM and flicker are unmeasured.
- Renderer rate (50/100/200 Hz) is selectable and benchmarked on hardware with the dark-frame `ledbench`; results are NOT RUN.
- Hue fidelity, dark plateau and first-step visibility on the real LED, optical comfort, STOP-to-dark timing, radar presence cadence and any reference accuracy are NOT RUN. Robust estimation algorithms are out of scope (PR #27 documents them).
- Physical adaptive guidance stays disabled.

## Amendment 2 — pure single-channel green, scalar quantization, ambient map (issue #20; software verification only)

Status: implemented for the experimental bench palette; Product Owner optical review NOT RUN.

- The bench palette transmits only neutral white `(n,n,n)` or pure green `(0,n,0)`. The hue-preserving quantizer stays for the production palette. Scalar level: `n = round(top · gain · E^γ)` with `top = floor(cap / weight)` (white weight 1, green weight 0.7152 in nominal luma), exact 0 at E = 0, never above the cap.
- Exponent γ = 0.75 is the initial candidate, compared in `tests/contract.cpp` against cos^1.6 (previous), cos^1.0, cos^0.5 and Gaussian k = 1, 2 at equal peak and at equal mean code. At cap 10 (green) the dark plateau per cycle is 7.4 % for 0.75 versus 11.8 % for 1.0 and 21.0 % for 1.6 (equal mean); 0.5 is shorter still (2.6 %) but its early steep rise is the least cosine-like. This is a numerical comparison, not a perceptual result.
- Scaling by the integer top code (not the unfloored cap/weight) removes an early-saturation plateau found by the legibility matrix (green cap 10 at 6/min: 24 % → within tolerance).
- Palette changes (white ↔ green) are committed only at a cycle boundary, where the output is exactly dark: no hue crossfade, no held or reset cycle, respiratory period and phase untouched. After a quality loss, white resumes at the next end-expiration (≤ one period, ≤ 10 s at 6/min) after the existing 4 s debounce. STOP never waits for a boundary.
- Ambient map (fraction of the ceiling by lux 0/1/5/10/30/100/500): previous 0.50/0.58/0.69/0.76/0.87/1.00/1.00; now 0.30/0.39/0.52/0.59/0.72/0.87/1.00. Dark-room cap at the default ceiling is nominal code 3. Rise is slow (τ 8 s, ≤ 0.02/s), fall faster (τ 2 s, ≤ 0.25/s) with no overshoot; 500 → 0 lux reaches within 10 % of the dark cap in 4.7 s in simulation. Failed or stale lux selects the floor through the same limits. Startup begins dark and ramps; the first 1 s is ≤ 1 code.
- Legibility matrix (6/12/20/30 per min, 1:1 and 2:3, white and green, caps 2–16, 100 Hz renderer): tolerances written before the matrix were dark ≤ 25 % of the cycle, top-code plateau ≤ 20 %, step ≤ 2 codes, ≥ 3 distinct codes on each half-cycle and period error ≤ 10 ms. All 32 cases with ≥ 10 codes meet them. The split at 10 codes was chosen after seeing the data (post hoc) and is NOT an acceptance criterion: of the 64 cases with fewer than 10 codes, 8 meet the tolerances and **56 remain OPEN** (all caps ≤ 6 white, ≤ 4 green; e.g. 6/min white cap 6: 21.5 % plateau; every rate and both ratios). The test prints each open case; they are never compensated by raising the ceiling, and caps 2–3 are flagged illegible (`legible=false`). This is a property of the transmitted sequence, not evidence that a person can follow the cue.
- Not measured: LED optical output, perceived brightness, flicker, diffuser behaviour, BH1750 self-illumination. NOT RUN.
