# ADR-006 — Bench green/white palette, comfort ceiling and acquisition-quality semantics

Status: **PROPOSED — awaiting Product Owner approval.** Issue [#20](https://github.com/solimena/breathe-sense/issues/20). Nothing here changes the production physical policy; the bench profile is opt-in per authorized session and defaults off.

## Decision requested

1. **Bench palette (isolated).** `BenchGreenWhite`: soft green (reference #8FD9AA) when the respiratory signal is acquired and reliable, soft neutral white (reference #F5F5F5) when missing, uncertain or acquiring. White↔green is a smooth slew (1/3 per second) behind an 8 s up / 4 s down debounce. Guidance continues through temporary signal loss. Dark after STOP, confirmed absence, fatal fault, deadline or reset. The production blue/green policy remains the default and is unchanged.
2. **Green means acquisition quality only.** Criteria: presence latched, a finite fresh waveform within the cadence-derived gap, and at least three accepted cycles with period spread ≤ 0.25. It is not a physiological, calm, anxiety or safety state and conveys none.
3. **Independent comfort ceiling.** The ceiling is a gray-equivalent luminance code, default 10, bounded 4–16 (`Config::valid()`), never raised by ambient compensation. Ambient compensation can only reduce the ceiling (floor 50 %), and a lux failure holds the last bounded value. Palette colours are normalised by nominal Rec.709 luminance so green and white have equal perceived ceiling.
4. **Zero is a normal endpoint.** The LED reaches actual RGB (0,0,0) at the end of every guided expiration; the next cycle resumes smoothly. No artificial minimum brightness and no authorization is needed at that point.
5. **Measurement-domain extension (observation only).** Estimator and vendor-scalar decoder observe 3–35 breaths/min; 5–35 stays the specified range. Values below 5 are labelled "outside specified range (observed, unverified)" and never reach the guide or unlock adaptation. The physical guide floor is unchanged (6/min). Low rate is not absence, distress or calm.
6. **Presence is a latch, not a freshness clock.** Presence frames are event-driven or periodic on an unverified cadence; a 5 s expiry previously destroyed the waveform of a stationary subject. Presence now latches until an Absent report, and its age and observed interval are diagnostics. Confirmed-absence semantics and the safety gate are preserved.

## Candidates pending validation (H0/G2)

Ceiling 10, gamma 1.6, palette weights, 6 s startup gain, 8 s ambient time constant and the 0.25 spread limit are candidates. Quantization table (gamma 1.6, G-channel codes, max luma step joint vs plain, dark fraction): ceiling 6 → 7 codes, 13.1 % vs 16.7 %, 28.4 %; 8 → 9, 9.8 vs 12.5, 25.8 %; 10 → 11, 7.9 vs 10.0, 24 %; 12 → 13, 6.6 vs 8.3, 22.6 %; 16 → 17, 4.9 vs 6.3, 20.6 %. Gamma 2.2 gave a ~32 % dark plateau and 1.0 gave 12–14 % with unchanged maximum step, so 1.6 is a compromise that needs photometric review.

## Known limitations (not hidden)

- At a low ceiling an 8-bit WS2812 has only about 7–17 usable codes; the first step from zero and visible steps are inherent. A passive diffuser or optical attenuator would be the remedy and needs owner approval (no new hardware here).
- Equal-weight white on a GRB LED will probably look bluish; an optical trim is documented as pending and not implemented.
- BH1750 self-illumination is estimated (dark-frame bound) not measured; the BH1750 is not an optical safety instrument. PWM/flicker is unmeasured.
- Renderer rate (50/100/200 Hz) is configurable and benchmarked on hardware with the dark-frame `ledbench` command; results are pending.
- No radar presence-cadence conclusion is possible until the owner's raw capture exists.
- Physical adaptive guidance stays disabled.
