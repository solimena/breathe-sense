# Persistent acquisition and temporal statistical windows (ACQ-01)

The LED colour represents acquisition only: white = no usable acquisition, green = acquisition established and maintained. It is not validated synchronisation, calm, anxiety or medical safety. The physical adaptive lock is unchanged, nothing here feeds the controller's guidance, and the cycle counts and debounce times below are **experimental engineering choices, not clinically validated thresholds**.

## 1. Acquisition state logic (`core/acquisition.hpp`)

| State | Colour | Meaning |
| --- | --- | --- |
| Searching | white | no confirmed presence episode |
| Establishing | white | person present; collecting initial respiratory evidence |
| Established | green | initial acquisition complete; maintained |
| Interrupted | green | established; an anomaly is inside its debounce, nothing is restarted |
| Reacquiring | white | same presence episode; usable data was persistently lost; evidence rebuilt |

**Initial acquisition.** Presence is Present and waveform frames are fresh and finite. Evidence is the estimator's accepted respiratory periods counted from the start of the attempt: two consecutive periods agreeing within 25 % (`|p1-p2|/mean`) establish; if they disagree, a third is required and the three must agree (MAD/median at most 0.25). The estimator's rate output (three periods) is not required. Periods accepted while no presence episode existed never count.

**Maintenance.** Established persists while presence is Present and fresh waveform frames arrive. Isolated outliers, irregular breathing, rapid physiological change, inability to reconstruct phase, rejected periods, high short-window dispersion and loss of the waveform-derived rate do not change the colour. Estimates and quality indicators keep updating independently.

**Loss and recovery.** An anomaly (stale or invalid waveform, unresolved or multi-target presence) must persist 5 s without a clean tick to count as loss: white, same episode, evidence rebuilt from periods accepted after the loss. A vendor "no target" must persist 4 s to be a confirmed departure, which invalidates the previous person's state; a new presence then starts a new episode with fresh initial acquisition. Colour still changes only at a cycle boundary, so phase and timing are untouched.

**The former 8 s dwell** (and 4 s loss dwell in the controller) is removed. It was redundant after complete credible cycles had been observed and made brief anomalies restart the whole procedure. The controller now follows the tracker output; persistence lives in one place. At 12/min on clean synthetic input, first green moves from 28.2 s to 15.2 s.

**Separate states in `/api/v1/diag`.** Presence (`radar.presence_*`), initial and persistent acquisition (`acquisition.persistent`: state, episode, `initial_cycles` of `initial_required`, anomaly and its duration, counters), waveform quality (`radar.signal`), phase and rate (`estimate`), conditioned RR and HR (`robust`) and `validated_synchronization` (always false) are reported independently. Held or stale filtered values are never counted as evidence of acquisition.

## 2. Estimator history

A rejected period (false or missed crossing) used to clear every held period. It no longer does: accepted periods stay held for up to 60 s, and the rate and phase are published only while the newest accepted period is fresh (22 s and 1.35 periods), so nothing stale is shown as current. Estimator thresholds are unchanged. Counters of rejected periods are kept.

## 3. Temporal coverage of RR and HR

Observed on hardware: RR 32 window observations at 28 % coverage covering about 2 s, HR 32 observations at 96 % about 9 s. The 32-element buffers were count windows designed for roughly 1 Hz vendor scalars; at about 16 Hz (RR) and 3.5 Hz (HR) they held 2 s and 9 s. Repeated values and bursts also weighted the statistics by packet count. The vendor cadence is not fixed and not assumed: the pipeline now reports the smoothed observation rate and the share of repeated values (`observation_hz`, `repeat_fraction`).

Observations are aggregated into 1 s time bins (the bin median). The window (nominal 20 s) holds bins, so it represents 20 s whatever the packet rate; a burst weighs the time it spans. The Hampel level-change rule needs four agreeing bins spanning at least 2.5 s. `span_ms` is the effective window and `partial` marks a window shorter than about 90 % of nominal. Charts and `status` use these values. Each record is one closed bin (last original vendor value exactly as received, plus the number of vendor values folded) or one rejected observation; counts of all observations, out-of-domain and out-of-order values stay exact. Retention is unchanged (32 records per metric, 16 published; 600 on the dashboard). Both metrics are now served on every control pass, so the faster stream can no longer starve the other.

Contract tests show 1 Hz, 3.5 Hz and 16 Hz streams giving the same estimate and about 19-20 s of effective span. The benchmark (`tools/robust_benchmark.cpp`) at 1 Hz reproduces its earlier results (Hampel 4.5 with recovery, 3.0 s step delay). This is synthetic evidence; hardware cadence must be read from the new `observation_hz` fields.

## 4. Resources (host sizes, x86-64 upper bound; on-device figures NOT RUN)

| Item | before | after |
| --- | --- | --- |
| `Scalars` (static) | 6296 B | 6760 B |
| `RobustLive` (static, published under mutex) | 1816 B | about 2.1 kB |
| `RadarProvider` (static) | 1080 B | 1224 B |
| `LiveDiag` (control stack local) | 672 B | about 720 B (guard: at most 1024) |
| Largest new stack temporary | none | 128 B (`closeBin`) |
| Task stacks | unchanged | unchanged |

Observing a vendor value is an append; the median and MAD work runs once per closed bin and metric. Renderer frequency, jitter and the 100 Hz path are untouched.
