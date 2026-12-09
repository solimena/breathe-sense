# Signal processing
SP01 raw provider frames carry source, sequence, monotonic reception and vendor timestamp if exposed, firmware version, units. Preserve available total/breath/heart phase, rate, presence, distance separately; no imaginary fields or guaranteed cadence. Log malformed/dropout/duplicate/out-of-order. SP02 quality per metric: missing, unverified, valid, invalid, stale; reasons explicit (motion suspected, multi-target, absent, out-of-range, gap, saturation, unsupported, calibration incomplete). Never convert missing to zero. Distinguish presence PRESENT/ABSENT/UNKNOWN; unknown is not absence. Confirm absence independently with debounce; no tracking identity.
SP03 phase algorithm proposed: unwrap only if vendor semantics verified; remove slow drift using causal filter; select calibrated respiratory band, preserve raw waveform and measure filter delay. Detect alternating extrema/zero crossings with refractory periods based on approved acquisition range; estimate rate as 60/median(last 3–5 valid cycle durations seconds); report latency, coverage, variability and disagreement with vendor rate. Phase orientation and inspiratory/expiratory timing require independent reference; until validated, no claim of phase sync, no adaptive hardware. Sample rate from measured cadence, not hardcoded; use gap-aware filtering, reset after gaps. Proposed 5–35/min measurement test range; not pacing prescription. Quality thresholds from G1, versioned, do not fake vendor confidence. Maintain separate validity of presence, rate and phase. Calibration and phase validation mandatory. Sensor amplitude is relative only; no tidal volume, CO2 or depth target. Cardiac HR optional, no influence on slow-down decision in V1. No interpolation across invalid intervals for metrics.

## Robust estimation research contract

Status: proposed extension for owner review, 2026-12-09; [evidence E13](../science/RESEARCH_REFERENCES.md#e13--mr60bha2-measurement-limitations-and-robust-estimation). Existing SP01–SP03, controller, physical measurement validation and guide limits remain binding. Numerical candidates below are engineering comparison settings, not accepted physical defaults. Do not silently change existing behavior in a docs-only PR. Reconcile [hardware remediation PR #26](https://github.com/solimena/breathe-sense/pull/26) and issues #20/#24 before scheduling implementation.

### Acquisition, estimates and controller boundary

```mermaid
flowchart TD
  R["MR60BHA2 UART: vendor-processed outputs"] --> A["Decode, receive time, sequence, freshness and provenance"]
  A --> RAW["Original scalar and waveform diagnostics"]
  A --> S["Scalar RR / HR: robust candidate estimates"]
  A --> W["Waveform: causal drift and noise handling"]
  W --> C["Cycle periods / phase candidate"]
  W --> F["Autocorrelation / FFT frequency cross-check"]
  S --> Q["Quality assessment and disagreement"]
  C --> Q
  F --> Q
  Q --> D["Source-specific values, uncertainty and reasons"]
  D --> UI["Local dashboard / consented export"]
  D --> G["Existing controller and safety gates"]
  SAFE["Authorization / STOP / absence / timeout / fault"] --> G
```

Do not merge raw scalar, conditioned scalar, waveform-derived RR, phase and guide into a single value. Preserve source, units, reception time, actual vendor acquisition time only if exposed, window span, age, quality, count/coverage, algorithm version, and reason. Keep raw bytes/samples separate from derived estimates; no invented timestamps. If samples in a burst have ambiguous acquisition times, record that uncertainty, not synthetic equally spaced acquisition times. An uncertain or unsupported metric stays unverified/invalid/stale as appropriate. Missing is null, not zero. Presence, RR, HR and phase quality remain independent. Raw diagnostics may remain available even when an estimate is unavailable; privacy and bounded retention still apply.

### A. Scalar RR and HR candidates (no control from HR)

Compare raw vendor output against causal rolling median, a causal Hampel identifier, and optional timestamp-aware change detection. Median of rates is not the same as 60 divided by median cycle period; preserve the latter as the existing waveform baseline. Maintain separate histories for RR and HR and count only actual new observations (not repeated dashboard snapshots). Use finite in-domain samples from a bounded time window; require minimum coverage/count, expire windows after gaps, do not carry a held value forward as fresh.

For the Hampel candidate, use prior-window median m and MAD = median(abs(x_i - m)); score abs(x - m) / max(1.4826 * MAD, epsilon). Compare candidate thresholds (e.g. 3 and 4.5), sample counts (3/5/9), and time-window candidates (5/10/20 seconds), subject to actual cadence and adequate samples. Epsilon is a documented, metric-specific scale floor based on resolution/noise, not an arbitrary medical threshold. Test zero MAD and flat signals explicitly. The factor 1.4826 is a Gaussian consistency scale, not a probability guarantee. Use a causal window, not future samples. Record suspicious original values and reason; a candidate replacement/median is an explicitly derived estimate, never a measured sample. Mark unavailable if no trustworthy support remains.

Rate-of-change check: compare elapsed time and previous supported estimate, not a hardcoded per-sample jump. A rapid 2-to-20 breaths/min transition is a suspicious fixture, not proof of artifact. Compare isolated spikes, clustered spikes, real sustained steps and ramps. Require persistent evidence to establish a new level, allow recovery without permanent rejection, and report change-detection delay and false rejection. Thresholds must be tuned on development fixtures then frozen for independent evaluation. Do not hard clamp a sustained rate to the previous level. Smoothing cannot correct a persistent additive/multiplicative bias; do not subtract 4 or divide by two based on anecdotal reports.

### B. Waveform frequency and phase candidates

Preserve the existing cycle-period median baseline and compare with causal detrending/band-pass candidates, normalized autocorrelation and windowed spectral estimation (FFT, or bounded direct spectral evaluation if cheaper on C6). The vendor waveform is already processed; no raw RF, displacement calibration or phase orientation assumed. Use observed timing, adequate contiguous samples and measured filter group delay. Do not interpolate across invalid intervals or treat synthetic interpolation as measured data. Regular sampling for FFT requires a justified time grid and adequate timestamp certainty; otherwise abstain or use a documented irregular-sampling method. Test aliased frequencies, drift, phase wraps only when vendor semantics support unwrapping, harmonics and double-counted peaks. Prefer supported fundamental periods rather than a blindly selected strongest harmonic.

For research observations at 4, 4.5, 5, 6 through ordinary resting rates, compare window lengths 30/60/90 seconds with coverage and completed-cycle requirements. Four cycles at 4/min require 60 seconds, not including warm-up; FFT bin spacing is 60/T breaths/min (1/min at T=60 seconds), not an accuracy guarantee. Zero-padding does not improve physical frequency resolution. Study effects of finite windows, harmonics, irregularity and startup. Keep frequency cross-check separate from causal cycle/phase timing; no FFT-window delay in LED control, no claim of inspiration/expiration alignment before G1. Current physical guide floor and adaptation lock unchanged; unsupported slow natural rates must not be forced upward.

### C. Quality and arbitration

Start with interpretable per-metric flags: freshness and timing certainty, presence ambiguity, usable coverage, completed cycles, periodicity/peak prominence, motion/drift indicators, disagreement between candidate RR estimates and vendor RR, warm-up and unsupported range. Neither agreement between algorithms sharing one sensor nor a stable median is proof of physiological validity. A vendor scalar mismatch may indicate scalar bias rather than bad waveform; do not require vendor agreement as an absolute gate without validation. Do not treat unknown presence as confirmed absence. Evaluate conservative hysteresis and bounded acquisition/recovery dwell with separate enter/exit criteria; no unvalidated confidence percentage. Acquisition quality and physiological calibration are distinct, and neither implies calm or distress.

Select the simplest bounded method meeting the [comparative benchmark](../validation/VALIDATION_PLAN.md#comparative-signal-processing-benchmark-proposed). Candidates are not required production dependencies; no Kalman/ML, new hardware or proprietary radar reflashing unless justified and separately reviewed. Use shared deterministic C++17 and versioned constants with replay parity, fixed memory budgets, and explicit reset behavior. Preserve safety and consent independently of quality estimation. No controller input change or physical color-policy change follows merely from this research contract.

## Implementation status of candidate set A

Mean (comparison), median and Hampel with change recovery are implemented in `core/robust.hpp` as an **observational** pipeline and benchmarked on synthetic fixtures; see [ROBUST_SCALAR_BENCHMARK.md](ROBUST_SCALAR_BENCHMARK.md). It does not feed the controller. Candidate sets B and C are not implemented.
