# Standard report and KPI definitions
Protocol V0 proposed evaluation: 2 min spontaneous baseline, 6 min optional guidance, 2 min spontaneous post, explicit 10 min overall deadline. Normal voluntary session may be 5 min; no obligatory baseline wait. Timestamp stage windows, exclude invalid gaps. Report medians of valid time-weighted rate samples per stage, not last sample alone. RR delta = post median - pre median; percent = 100*delta/pre if positive nonzero. Same for HR separately per source. Report valid duration / stage duration (coverage) for each metric; no interpolation. Default proposed report minimum 70% valid time and >=3 cycles for respiratory aggregate; otherwise unavailable with reason. Synchronization MAE = time-weighted mean |R-G| during validated closed-loop samples. Phase lock = valid paired phase time fraction with abs(wrapped error)<=configured threshold; unavailable if phase unvalidated. Regularity = sample CV of valid cycle durations (>=5 cycles, no crossing gaps). Time to target = first sustained dwell with measured rate within configured tolerance, only valid closed-loop, else not reached/censored. Autonomous retention = post time within target tolerance / valid post time; report coverage and optional comfort, not therapeutic outcome. Signal recovery = time from fallback to validated lock, count incomplete/censored episodes. Mode fractions use total session duration including gaps. HRV: RMSSD=sqrt(mean consecutive NN difference squared), SDNN=sample stddev NN; only validated beat intervals, contiguous artifact-reviewed windows (prefer 5min), log count, exclusions, window and method; no interpolation over missing beats, no BPM-derived HRV, otherwise unavailable.
Report include session ID, version, timestamps, protocol, sources, coverage, before/during/after, charts, events, missingness, comfort optional and adverse event/stop reason. No causal or anxiety inference. PDF client-side print, CSV/JSON with schema; history compare only matching protocol/posture and source or mark differences. Use synthetic golden report fixture with known metrics and missing data.

## Visual companion
```mermaid
flowchart LR
 B["Baseline: spontaneous, 2 min"] --> D["Optional guidance: 6 min"]
 D --> A["Post: spontaneous, 2 min"]
 B --> V["Valid sample windows by source"]
 D --> V
 A --> V
 V --> K["Medians, coverage, synchronization, comfort and events"]
 V --> M["Missing / invalid: explicit gaps; never zero-fill"]
 K --> R["Local report and optional export"]
 M --> R
```

### Synthetic chart example

These are explicitly illustrative numbers, not a recorded session. Sample at minute 5 is invalid; the measured trace is deliberately split into two plots so no line crosses the gap. A real report overlays the guide with valid measured segments and marks stages and missingness.

```mermaid
xychart-beta
 title "Synthetic measured breathing before gap"
 x-axis "Sample time (min)" ["0","1","2","3","4"]
 y-axis "Breaths/min" 0 --> 30
 line [22,22,21,19,17]
```

**Minute 5: no valid measurement.** Do not interpolate or interpret as zero.

```mermaid
xychart-beta
 title "Synthetic measured breathing after gap"
 x-axis "Sample time (min)" ["6","7","8","9","10"]
 y-axis "Breaths/min" 0 --> 30
 line [15,14,14,15,14]
```


```mermaid
xychart-beta
 title "Synthetic guide during authorized interval"
 x-axis "Sample time (min)" ["2","3","4","5","6","7","8"]
 y-axis "Breaths/min" 0 --> 30
 line [21,19,17,16,15,14,14]
```

| Minute | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Measured | 22 | 22 | 21 | 19 | 17 | — | 15 | 14 | 14 | 15 | 14 |
| Guide | — | — | 21 | 19 | 17 | 16 | 15 | 14 | 14 | — | — |
The chart illustrates missing-data display; the formulas above govern actual reports.
