# Cardiac sensing and cardiorespiratory research

## Why measure the heart?

BreatheSense is an experimental cardiorespiratory biofeedback platform, not only a breathing timer. The respiratory signal tells us about cycle rate and timing. Heart rate (HR) provides complementary observations of cardiovascular response before, during and after voluntary breathing. Beat timing and electrocardiographic signals may support more rigorous future study of respiratory sinus arrhythmia (RSA), heart rate variability (HRV) and cardiorespiratory coupling. None of these observations alone identifies anxiety, comfort or safety. Lower HR is not automatically a better outcome.

## E8 — Evidence for radar measurement
Liebetruth M, Kehe K, Steinritz D, Sammito S (2024). *Systematic Literature Review Regarding Heart Rate and Respiratory Rate Measurement by Means of Radar Technology*. Sensors 24(3), 1003. [DOI](https://doi.org/10.3390/s24031003) · [Full text, §3 and Figure 3](https://www.mdpi.com/1424-8220/24/3/1003).

```mermaid
xychart-beta
 title "Proportion of studies by maximum deviation threshold"
 x-axis ["HR <5%","HR <10%","Resp <5%","Resp <10%"]
 y-axis "Studies (%)" 0 --> 100
 bar [48,87,37,85]
```

| Metric | Studies reporting deviation | Below 5% | Below 10% |
|---|---:|---:|---:|
| HR | 39 | 48% | 87% |
| Respiratory rate | 27 | 37% | 85% |

131 articles included qualitatively; 114 contained experimental work. Among the 39 studies reporting percentage HR deviation, 48% and 87% reported maximum deviations below 5% and 10%, respectively. For respiratory rate (27 studies), the corresponding proportions were 37% and 85%. These are proportions of heterogeneous studies, NOT measurement accuracy percentages for a device, participants, or all radar observations. The review identifies movement and interference as unresolved challenges and limited comparability. Original Figure 3 is available in the article. Redraw uses its reported rounded values; CC BY 4.0; credit to original authors. No extrapolation to the MR60BHA2.

## E9 — The selected MR60BHA2
[Seeed kit guide](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/) · [Vendor library implementation](https://github.com/Seeed-Projects/Seeed-mmWave-library/blob/main/src/SEEED_MR60BHA2.cpp).

Radar estimates mechanical chest motion, with respiration typically dominating the smaller cardiac component; motion, posture, harmonics, orientation, distance and other people can confound measurement. The vendor driver exposes heart/breath rates and phase fields; availability, meaning, sample cadence, latency and usable cardiac beat timing must be tested on the purchased revision. The manufacturer recommends sleep scenarios and warns of seated/exercise inaccuracies. The heart phase is NOT an ECG, and it cannot establish electrical R-wave timing or diagnostic morphology. Do not claim a verified accuracy figure or clinically usable HRV from this sensor. An optional wearable comparator is not a substitute for validating the respiratory phase.

[Community comparison with Polar H10](https://forum.seeedstudio.com/t/benchmark-results-for-mr60bha2-with-esp32c6-vs-polar-h10-heartbeat-accuracy-concerns/292559) is an exploratory report, not a controlled peer-reviewed study. Use it to identify failure modes only.

## E10 — Beat intervals and HRV
Task Force of ESC/NASPE (1996). *Heart rate variability: standards of measurement, physiological interpretation and clinical use*. [Reference](https://doi.org/10.1111/j.1542-474X.1996.tb00275.x). See also the [2015 ESC/EHRA joint position statement](https://doi.org/10.1093/europace/euv015) and [HRV standardisation checklist](https://pmc.ncbi.nlm.nih.gov/articles/PMC7082649/).

An average HR in beats/min is distinct from individual interbeat intervals and an electrical ECG waveform. HRV metrics such as RMSSD and SDNN require sufficient valid normal-to-normal intervals, documented artifact handling, recording duration, posture, respiration, and clock uncertainty. PPG pulse intervals and radar mechanical intervals are not interchangeable with electrical RR intervals without validation. Do not estimate HRV from averaged BPM. Prefer ECG-based intervals for reference work; no diagnostic interpretation.

Shaffer and Meehan (2020), [resonance frequency assessment](https://doi.org/10.3389/fnins.2020.570400), explains the role of respiration and cardiac oscillations in individual biofeedback. The potential for assessing coupling or individual resonance motivates future research, not a V1 feedback policy. RSA varies with breathing and other factors; an increase in HRV is not proof of anxiety relief.

## E11 — External ECG-based comparison
*Validity of the Polar H10 Sensor for Heart Rate Variability Analysis during Resting State and Incremental Exercise in Recreational Men and Women* (2022). [Full text](https://pmc.ncbi.nlm.nih.gov/articles/PMC9459793/). A specific comparison against a 12-channel ECG in studied conditions supports investigating H10 as a practical beat-interval comparator; it is not a blanket diagnostic equivalence or substitute for reference ECG. Polar's [official SDK product documentation](https://github.com/polarofficial/polar-ble-sdk/blob/master/documentation/products/PolarH10.md) documents 130 Hz ECG streaming in microvolts via its SDK. That is a separate interface from standard HRS.

Apple documents user-initiated ECG on supported watches and read-only access to saved voltage samples through [HealthKit HKElectrocardiogram](https://developer.apple.com/documentation/HealthKit/HKElectrocardiogram) and [HKElectrocardiogramQuery](https://developer.apple.com/documentation/healthkit/hkelectrocardiogramquery). [Apple Watch ECG workflow](https://support.apple.com/guide/watch/ecg-apdea4c50a57/26/watchos/26). This is an intermittent recording, not a continuously available generic BLE ECG stream. Model, region, permissions and recording availability matter.

## From evidence to validation

1. Compare radar HR against time-aligned reference ECG or an appropriate validated chest strap at rest, including natural and comfortable paced breathing, posture and motion conditions already defined in G1.
2. For matching windows report bias, MAE, Bland–Altman agreement, coverage and latency, stratified by condition. Include failed windows rather than silently selecting successful observations.
3. If individual beat timing is available, separately validate detection, missed/extra beats, interval errors and alignment; accurate average HR does not establish accurate beat intervals.
4. Document source, signal type, time uncertainty, validation status, device/firmware and protocol. Do not automatically average contradictory sensors or declare either source a clinical reference simply because it is wearable.
5. With separate approval, investigate ECG/HRV and respiration coupling and compare rest/fixed/adaptive sessions. Evaluate comfort, autonomy and adverse events; distinguish measurement validity from clinical benefit.

No hardware measurements or medical validation have been completed in this document. [Multisensor architecture](../architecture/PHYSIOLOGICAL_INTEGRATION.md) describes how to add sources while retaining the standalone baseline.
