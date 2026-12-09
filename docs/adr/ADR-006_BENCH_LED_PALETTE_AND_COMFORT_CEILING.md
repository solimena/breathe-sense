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
