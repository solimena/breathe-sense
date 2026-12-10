# Robust scalar RR / HR pipeline: parameters, benchmark and limitations

Status: **experimental, observational only, software evidence only.** Implements candidate set A of the [research contract](SIGNAL_PROCESSING.md#robust-estimation-research-contract) and the comparative-benchmark design of the [validation plan](../validation/VALIDATION_PLAN.md). It is not physical, optical, thermal or clinical validation, and no physical comparison was run (**NOT RUN**).

## What it is

`core/robust.hpp` (namespace `bs::robust`, header only, no heap) runs on the vendor respiratory-rate and heart-rate scalars after acquisition. The same source is compiled for the native tests, the WASM Virtual Lab and the ESP32-C6 firmware.

| Candidate | Role |
|---|---|
| Rolling arithmetic mean over a 20 s window | comparison reference only |
| Rolling median over the same window | simple robust baseline |
| Hampel identifier (median and scaled MAD, `score = abs(x - median) / max(1.4826 * MAD, epsilon)`), causal, with timestamp-aware change detection and level-change recovery | **selected default for RR and HR** |

The existing waveform respiratory estimator (median of the last 3-5 valid periods) is untouched and still drawn as its own series.

### Behaviour that is explicit, never silent

* **Originals are preserved.** Every observation becomes a `Record` that keeps the vendor value exactly as received (including `0` = "no estimate" and out-of-range values) with its receive time, flags and the mean, median and Hampel estimates at that moment. Nothing is overwritten, discarded or invented. A rejected sample is *flagged*, not removed from the record.
* **Warm-up:** no estimate (`null`, never `0`) until `minCount = 4` accepted samples spanning at least 3 s with at least 60 % continuity (gaps over 5 s do not count as coverage). Status `warming_up` or `insufficient_coverage`.
* **Missing / out-of-domain / no estimate:** counted, kept in the history, never windowed. RR domain 5-35 /min, HR 20-250 bpm (the domains already used by the radar decoder).
* **Stale:** after 5 s without a new observation the status is `stale` and the estimates are `null`; after a gap longer than the window the window is emptied. No held value is shown as fresh.
* **Irregular sampling:** the window is time-based (20 s), coverage is derived from timestamps, and the change check uses a slope against the last supported value, so uneven cadence is handled.
* **Duplicate / out-of-order timestamps:** recorded and counted, never processed and never given an invented time.
* **Zero MAD (flat signal):** the score uses an epsilon floor (RR 0.5 /min, HR 1 bpm; roughly the vendor resolution, not a medical value).
* **Level-change recovery:** suspicious samples are buffered; `persist = 4` consecutive suspicious samples on the same side that agree with each other re-seed the window at the new level (counted as `level_changes`). Isolated or short-cluster spikes never do. Without recovery a genuine step is rejected for the whole window (see the table).
* **Bounded:** one 32-sample window per metric plus a 32-record history and an 8-sample pending buffer. `sizeof(Scalars)` is 6296 bytes. At most one metric is processed per control pass; skipped observations (provider counter jumps) are counted as `missed_observations`.

## Selected parameters

| Parameter | RR | HR |
|---|---|---|
| Algorithm | Hampel + recovery | Hampel + recovery |
| Window | 20 s (time-based, at most 32 samples) | 20 s |
| Hampel threshold | 4.5 | 4.5 |
| Minimum accepted samples / span / continuity | 4 / 3 s / 60 % | 4 / 3 s / 60 % |
| Epsilon floor | 0.5 /min | 1 bpm |
| Rapid-change flag | 1.5 /min per s | 12 bpm per s |
| Recovery persistence | 4 samples | 4 samples |
| Stale | 5 s | 5 s |

Thresholds 3.0 and 4.5 and the with/without-recovery variants were compared; the threshold was chosen on **development seeds 1-5** and the held-out seeds 101-105 were reported afterwards. The vendor cadence (assumed 1 Hz) is **unverified**; the real cadence, range and firmware semantics must be read from the device (G1).

## Benchmark (`robust-benchmark`, host, seeded, deterministic apart from timing)

Run: `cmake -S . -B build/native && cmake --build build/native --target robust-benchmark && build/native/robust-benchmark`.
Scenarios per metric: constant, isolated spikes, clustered spikes (3 samples), genuine step, ramp, large genuine step, dropouts with timing jitter, persistent additive bias. RMSE is over the artifact scenarios (isolated, clustered, dropout); MAE over the genuine-change scenarios (step, ramp, large step); step delay is the time after the step until three consecutive estimates are within tolerance (RR 1.5 /min, HR 5 bpm); the last column is the share of samples in the first 20 s after a genuine step that were flagged suspicious (it includes the unavoidable first few). "Own coverage" is the share of observations with an available estimate (warm-up and dropouts).

```
### Development seeds 1-5

| Metric | Method | RMSE on artifact scenarios | MAE on genuine changes | Own coverage | Artifact precision / recall | Genuine-step delay | Genuine-step samples flagged |
|---|---|---|---|---|---|---|---|
| RR | raw vendor value | 1.78 | 0.28 | 100% | 0.82 / 0.82 | 0.0 s (0 missed) | 15% |
| RR | rolling mean 20 s | 0.57 | 0.52 | 99% | 0.82 / 0.82 | 18.5 s (0 missed) | 15% |
| RR | rolling median 20 s | 0.11 | 0.54 | 99% | 0.82 / 0.82 | 10.0 s (0 missed) | 15% |
| RR | Hampel 3.0 + change recovery | 0.09 | 0.29 | 99% | 0.75 / 0.82 | 3.0 s (0 missed) | 15% |
| RR | Hampel 4.5 + change recovery | 0.09 | 0.29 | 99% | 0.82 / 0.82 | 3.0 s (0 missed) | 15% |
| RR | Hampel 3.0 without recovery | 0.09 | 0.81 | 99% | 0.44 / 0.82 | 20.0 s (0 missed) | 85% |
| HR | raw vendor value | 6.90 | 0.96 | 100% | 0.84 / 1.00 | 0.0 s (0 missed) | 15% |
| HR | rolling mean 20 s | 2.26 | 1.57 | 99% | 0.84 / 1.00 | 18.1 s (0 missed) | 15% |
| HR | rolling median 20 s | 0.39 | 1.63 | 99% | 0.84 / 1.00 | 10.0 s (0 missed) | 15% |
| HR | Hampel 3.0 + change recovery | 0.29 | 0.88 | 99% | 0.57 / 1.00 | 3.1 s (0 missed) | 16% |
| HR | Hampel 4.5 + change recovery | 0.29 | 0.89 | 99% | 0.84 / 1.00 | 3.0 s (0 missed) | 15% |
| HR | Hampel 3.0 without recovery | 0.29 | 2.44 | 99% | 0.49 / 1.00 | 20.0 s (0 missed) | 85% |

### Held-out seeds 101-105

| Metric | Method | RMSE on artifact scenarios | MAE on genuine changes | Own coverage | Artifact precision / recall | Genuine-step delay | Genuine-step samples flagged |
|---|---|---|---|---|---|---|---|
| RR | raw vendor value | 1.84 | 0.28 | 100% | 0.81 / 0.76 | 0.0 s (0 missed) | 15% |
| RR | rolling mean 20 s | 0.56 | 0.52 | 99% | 0.81 / 0.76 | 18.5 s (0 missed) | 15% |
| RR | rolling median 20 s | 0.11 | 0.53 | 99% | 0.81 / 0.76 | 10.0 s (0 missed) | 15% |
| RR | Hampel 3.0 + change recovery | 0.08 | 0.29 | 99% | 0.75 / 0.76 | 3.0 s (0 missed) | 15% |
| RR | Hampel 4.5 + change recovery | 0.08 | 0.29 | 99% | 0.81 / 0.76 | 3.0 s (0 missed) | 15% |
| RR | Hampel 3.0 without recovery | 0.08 | 0.81 | 99% | 0.44 / 0.76 | 20.0 s (0 missed) | 85% |
| HR | raw vendor value | 7.12 | 0.96 | 100% | 0.84 / 1.00 | 0.0 s (0 missed) | 15% |
| HR | rolling mean 20 s | 2.26 | 1.57 | 99% | 0.84 / 1.00 | 18.3 s (0 missed) | 15% |
| HR | rolling median 20 s | 0.37 | 1.61 | 99% | 0.84 / 1.00 | 10.0 s (0 missed) | 15% |
| HR | Hampel 3.0 + change recovery | 0.29 | 0.86 | 99% | 0.58 / 1.00 | 3.0 s (0 missed) | 15% |
| HR | Hampel 4.5 + change recovery | 0.29 | 0.88 | 99% | 0.84 / 1.00 | 3.0 s (0 missed) | 15% |
| HR | Hampel 3.0 without recovery | 0.29 | 2.43 | 99% | 0.50 / 1.00 | 20.0 s (0 missed) | 85% |

Host cost: 4.55 us per (RR + HR) observation pair; fixed state: sizeof(Scalars) = 6296 bytes.
```

### Reading the results

* The rolling mean is the smoothest but the worst artifact rejector and has an 18 s lag; it is kept as a comparison only.
* The median removes artifacts well but lags genuine changes by about 10 s and is biased during them.
* Hampel with recovery has the lowest artifact error, follows a genuine sustained change in about 3 s (the persistence interval) and keeps genuine-change error at the level of the raw values. Without recovery it rejects a genuine step for the entire window, which is why recovery is part of the default and not optional.
* Threshold 4.5 has clearly better artifact **precision** than 3.0 with identical recall and delay on both metrics, so 4.5 is the default. The simplest candidate that stays sufficiently robust on all four criteria is therefore Hampel for both metrics; the median alone is simpler but fails the "preserve genuine sustained changes" criterion.
* A persistent additive bias (and any artifact lasting longer than `persist` samples) is **not** removed by any candidate: a sustained shift is indistinguishable from a real change by design.

## Cost (host figure only)

About 4-5 us per RR+HR observation pair on the development host, once per second per metric. The ESP32-C6 has no FPU, so the device cost is higher; it is **measured on the device and published in `/api/v1/diag` as `robust.cost_us.last/max`** and in the dashboard technical details. The expected load is far below one control-loop pass per second, but the on-device measurement, the renderer cadence under load and the control loop gap with the pipeline enabled and bypassed are **NOT RUN** until the owner flashes the artifact.

## Baseline semantics

* **Rolling observed reference:** the median of accepted samples in the current window, with the scaled MAD band `reference +/- threshold x max(MAD, epsilon)`. It is labelled as an observed reference in the charts. It is never a target and nothing is pulled toward it or toward the guide rate.
* **Pre-guidance baseline:** only exists if a session has an explicit baseline stage (V0 protocol); it is the median/MAD of accepted samples in that stage and is shown as a separate dotted line. **Continuous standalone has no baseline stage and is never delayed or interrupted to obtain one.**

## Where it appears

* Device dashboard: main RR and HR charts (thin neutral originals, prominent green selected value, optional mean/median/Hampel, red suspicious markers, reference band, guide rate and waveform-derived RR or BLE HR, visibility checkboxes, visible algorithm/window/count/coverage/status); overview cards show the conditioned value next to the original; technical details list counts, cost and baseline.
* Virtual Lab: Advanced diagnostics, driven by the same C++ through `lab_robust()`. The lab simulates a vendor scalar once per second from a separate random generator, so existing lab outputs are unchanged; motion at or above 0.6 injects artifacts.

## Backward compatibility and bypass

* The pipeline is additive and **observational**. It does not feed the controller, acquisition quality, LED or guidance, and no existing source file of those components references it (guarded by `tests/robust-view.test.mjs`). The 40-column events row and the 31-column lab row are unchanged; new data is only in `/api/v1/diag` (`robust` block) and the additive ABI functions `lab_robust`, `lab_robust_size`, `lab_robust_bypass`.
* **Diagnostic bypass, no reflash:** USB `robust off` / `robust on`; `POST /api/v1/robust` with `mode=off|on` (dashboard: Technical details, "Bypass conditioning"). Not persistent; a reboot returns to enabled. Bypass skips all processing and the dashboard falls back to the previous charts and overview.
* Test coverage: `robustScalars()` in `tests/contract.cpp` includes a lab run proving all 31 lab columns are bit-identical with the pipeline enabled and bypassed.

## Limitations

Synthetic data only; the artifact model is mine, not the vendor's. The real artifact structure, vendor cadence and the 0 = "no estimate" semantics are unverified. Conditioned values carry no accuracy claim and no clinical or anxiety meaning. Any use for control, acquisition quality or guidance needs a separate decision after physical comparison (G1/G2).

## Memory budget and the stack regression at `9180cc0`

`9180cc0` crashed the control task with a stack protection fault because the robust results were added to `LiveDiag`, a local object of the 6144-byte control stack that is also copied by value on the web and USB stacks. Sizes below come from the real structures compiled on a host (x86-64, so pointer-bearing fields are an upper bound for the 32-bit target); on-device stack margins are **NOT RUN** until the owner reads them from the new diagnostics.

| Item | `62a900d` (working) | `9180cc0` (crashed) | this correction |
|---|---|---|---|
| `LiveDiag` (control stack local; by-value copy in web and USB tasks) | 672 B | 2488 B | 672 B (compile-time `static_assert` <= 1024) |
| Robust results and recent records | none | inside `LiveDiag` | 1816 B `RobustLive`, static storage, mutex-published, control never waits |
| Largest robust temporary on a stack | none | about 3.1 kB (`reset()` built a temporary `Pipeline`) | none: in-place `reset()`; `observe()` frame about 224 B (host figure) |
| Persistent robust state (`Scalars`, static) | none | 6296 B | 6296 B |
| Task stack sizes (control / led / lux / hrs / usb / web) | 6144 / 4096 / 3072 / 6144 / 3072 / 12288 | same | same (no blanket increase) |

The USB `power` command also copied the 2488 B `LiveDiag` onto the 3072-byte USB stack, which would have overflowed it.

New diagnostics: `power.memory` in `/api/v1/diag` and the dashboard technical details list the free stack at the deepest point so far for every task (control, led, lux, hrs, usb, web; bytes, flagged LOW under 512 B), plus free heap, **minimum free heap** and the largest free block; the USB command `memory` prints the same JSON. Stack protection, watchdogs and panic resets are unchanged.

## ACQ-01: temporal aggregation

The benchmark stream above is 1 Hz and reproduces unchanged after the pipeline moved from a 32-observation window to 1 s time bins. The assumption "about 1 Hz" is no longer needed: windows, coverage and recovery persistence are expressed in time (see `ACQUISITION_AND_TEMPORAL_WINDOWS.md`). `Scalars` is 6760 B static after the change (6296 B before).

