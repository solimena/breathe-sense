# Optical pacer envelope (LED-02)

Scope: why the brightness-to-code mapping changed in LED-02. Evidence, engineering hypotheses and physical observations are kept apart. Software measurements here are not proof of perceptual comfort, recognisability or clinical efficacy.

## 1. Evidence

**Pacing protocols (what rate and I:E ratio).** The existing register covers this: slow-paced breathing around 4.5–6.5/min, resonance assessment ([Shaffer and Meehan 2020](https://doi.org/10.3389/fnins.2020.570400)) and the 1:1 versus longer-exhalation comparison ([2024](https://doi.org/10.1007/s10484-024-09637-2)). See `ADAPTIVE_EXHALATION_EVIDENCE.md` and `RESEARCH_REFERENCES.md`. These support the choice of pace and ratio. They do not say how a pacer should be drawn.

**Visual representation (what the light looks like).** No work found in this review compares luminance curves (triangular, sinusoidal, exponential, trapezoidal-velocity) for a single-LED breathing pacer, or measures recognition of inhale/exhale onset from brightness alone. The other references named in the task (10.1111/psyp.13952, 10.3390/e25020301, 10.3389/fcomp.2022.926649) were not re-read for this note and are not relied on for any curve choice. Peripheral paced-breathing displays (Moraveji et al., 2011) are reported to work with brightness cues, but that is not evidence for any particular curve.

**Visual perception (general).** Perceived brightness grows compressively with luminance, a power law with an exponent usually put at about 0.33–0.5 (Stevens, 1957). The ladder code is proportional to emitted light, so a linear code ramp is expected to be perceived as fast near dark and slow near the peak.

## 2. Direct-evidence gap

There is no direct evidence for any luminance curve for breathing guidance. Smooth, monotonic, one-peak or breath-like curves are not thereby validated. The curve below is an **experimental hypothesis requiring physical validation**.

## 3. Root cause investigation (host replay, software only)

Replay of the shipped controller (50 Hz) and renderer (100 Hz, latest-wins snapshot) at 8/min, ceiling 96, white and green ladders:

| Property | Result |
| --- | --- |
| Cycle | 7.50 s, error within ±10 ms |
| 1:1 | 3.75 s in / 3.75 s out |
| 2:3 program | ratio changes in steps of at most .02 per boundary; total 7.5 s |
| Peak code held | 170 ms before LED-02 (quantisation of the last code) |
| Direction changes per cycle | 1 (one peak); no extra reversal |
| Largest step | 1 code |

No defect was found in envelope, phase integration, snapshot extrapolation, ladder quantisation or scheduling. Requested intensity, transmitted RGB and the perceived waveform differ only by rounding to codes. The owner's report of multiple peaks and local reversals is not reproduced by the transmitted codes; it needs a hardware check (flicker, supply, driver or viewing conditions are not covered by this software).

Under the Stevens model with exponent 0.4, the linear code ramp keeps the perceived brightness within 10 % of its peak for about 1.86 s of a 7.5 s cycle (about 25 %). This is a model result, not a measurement.

## 4. Correction

`experimentalGamma` changes from 1.0 to 1.5, so `code = top · E^1.5`. Colours, ceiling, 100 Hz renderer, timing program, pace and safety paths are unchanged.

Candidates compared on the same quantised curve, 8/min 1:1, ceiling 96 (model exponent 0.4):

| Exponent | Contiguous dark across the wrap | Perceived within 10 % of peak | Perceived deviation from a straight ramp (rms) |
| --- | --- | --- | --- |
| 1.0 (before) | 167 ms | 1857 ms | 22.6 % |
| 1.5 (chosen) | 401 ms | 1349 ms | 13.0 % |
| 2.0 | 701 ms | 1079 ms | 6.0 % |

Rationale: the exact-zero endpoint is a requirement, and every exponent above 1 lengthens the dark gap at the exhale-to-inhale wrap, which could itself read as a pause before inhalation. 1.5 reduces the modeled perceived top plateau by about 27 % while keeping the gap near 5 % of the cycle. 2.0 fits a straight perceived ramp better but its 0.7 s dark gap was judged a larger risk for onset recognition. Neither choice is demonstrated optimal.

## 5. Remaining validation

On hardware, at 8/min and 6/min for 1:1 and 2:3: Is the onset of inhalation recognisable? Does the top still read as a hold? Does the dark gap read as a pause? Are multiple peaks still seen? If hold or pause cues persist, the next candidate is a different curve shape, not a larger exponent, and should be tested with the owner before implementation.
