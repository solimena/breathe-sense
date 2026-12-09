# Research references and visual evidence

Evidence register, not a systematic review. The [normative evidence limits](SCIENTIFIC_EVIDENCE.md) remain binding. The figures below illustrate published findings, not BreatheSense measurements.

## E1 — Breathwork and stress: randomized-trial meta-analysis

Fincham GW, Strauss C, Montero-Marin J, Cavanagh K (2023). *Effect of breathwork on stress and mental health: A meta-analysis of randomised-controlled trials.* Scientific Reports 13, 432. [DOI](https://doi.org/10.1038/s41598-022-27247-y) · [Full text and Figure 3](https://pmc.ncbi.nlm.nih.gov/articles/PMC9828383/) · [Original Figure 3](https://www.nature.com/articles/s41598-022-27247-y/figures/3).

```mermaid
flowchart LR
 L["Lower 95% CI: -0.55"] --- G["Pooled Hedges g: -0.35"]
 G --- U["Upper 95% CI: -0.14"]
 U --- Z["No effect: 0"]
 classDef estimate fill:#dceee9,stroke:#478674,color:#21493f
 class G estimate
```

| Estimate | Hedges' g |
|---|---:|
| Lower 95% CI | −0.55 |
| Pooled | −0.35 |
| Upper 95% CI | −0.14 |
| No effect | 0 |

Mermaid interval schematic (not to scale); table preserves the exact reported interval. Negative favors breathwork. The linked original forest plot is the reference for scaled confidence intervals.

Redrawn from reported Figure 3 summary statistic (12 trials, Hedges' g −0.35, 95% CI −0.55 to −0.14). Original authors credited above; article [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Changes: pooled estimate only, new axis and layout; individual trial estimates not reproduced. Heterogeneity and study quality limit inference. No effect size for BreatheSense can be inferred.

## E2 — A slower pace is not necessarily superior

Fincham et al. (2023). *Effect of coherent breathing on mental health and wellbeing: a randomised placebo-controlled trial.* Scientific Reports 13, 22141. [DOI](https://doi.org/10.1038/s41598-023-49279-8) · [Full text](https://pmc.ncbi.nlm.nih.gov/articles/PMC10719279/) · [Original Figure 2](https://www.nature.com/articles/s41598-023-49279-8/figures/2).

400 participants, ~5.5 versus 12 breaths/min, ~10 minutes daily for four weeks. Stress improved across groups without a demonstrated between-group advantage. Figure 2 shows the distributions of stress scores at baseline, post and follow-up. Design implication: bound the controller, use HOLD, no universal slowest target. Not an equivalence proof and not validation of our device.

## E3 — Individual resonance assessment

Shaffer F, Meehan ZM (2020). *A Practical Guide to Resonance Frequency Assessment for Heart Rate Variability Biofeedback.* Frontiers in Neuroscience 14:570400. [DOI and full text](https://doi.org/10.3389/fnins.2020.570400).

Review/protocol, not a device efficacy trial. See the sections on resonance frequency selection and assessment. Figures 1 and 2 are third-party credited; link to the article rather than republishing those graphics. Resonance assessment needs adequate beat-interval data, breathing measurement and a reviewed protocol. V1 does not optimize HRV.

## E4 — Gentle voluntary breathing

[NHS, Breathing exercises for stress](https://www.nhs.uk/mental-health/self-help/guides-tools-and-activities/breathing-exercises-for-stress/). Public guidance supports comfortable unforced breathing; not a validation of our adaptive protocol.

## E5 — Inhale/exhale ratio

*Slow breathing for reducing stress: The effect of extending exhale* (2023). [PMID 36871835](https://pubmed.ncbi.nlm.nih.gov/36871835/) · [Full text](https://pmc.ncbi.nlm.nih.gov/articles/PMC10395759/). Randomized trial of 100 healthy adults comparing longer versus equal exhalation over 12 weeks; no significant differential stress reduction. Supports avoiding claims that one ratio is universally better.

## E6 — Autonomy and safety behaviors

*The role of safety behaviors in exposure-based treatment for panic disorder and agoraphobia: associations to symptom severity, treatment course, and outcome.* (2014). [PMID 25445073](https://pubmed.ncbi.nlm.nih.gov/25445073/). Context-specific research on exposure therapy, not proof BreatheSense causes or prevents dependency. Design implication is a precaution: voluntary use, accessible stop and autonomy measurement.

## E7 — Additional context: brief structured breathing

Yilmaz Balban et al. (2023). *Brief structured respiration practices enhance mood and reduce physiological arousal.* Cell Reports Medicine 4, 100895. [DOI](https://doi.org/10.1016/j.xcrm.2022.100895) · [Full text](https://pmc.ncbi.nlm.nih.gov/articles/PMC9873947/) · [Research data](https://doi.org/10.5061/dryad.mpg4f4r0v). Distinct breathing interventions (including holds and hyperventilation) were studied; their results do not justify copying those techniques into BreatheSense. Additional context, not a normative protocol change.

## What still needs research

- Reference-based radar accuracy in the intended seated setup, including phase orientation and latency.
- BLE interoperability and availability of validated beat intervals.
- Comparative rest versus fixed versus adaptive sessions with comfort, autonomy and adverse events recorded.
- No diagnosis, emergency detection, treatment or clinical benefit claim from software or before/after trends alone.

Visual policy: link original figures at the publisher, use explicitly credited redraws only when the underlying numbers and rights are clear, label synthetic examples, never invent clinical data. See [asset provenance](../assets/README.md).

## Cardiac measurement and external physiological sources (E8–E11)
[Cardiac sensing and cardiorespiratory research](CARDIAC_EVIDENCE.md) adds radar validation literature, a credited quantitative redraw, HRV measurement standards, ECG comparator literature and official Apple/Polar API references.

## Virtual Lab pace and evidence

| Source | Population and protocol | Finding and design limit |
|---|---|---|
| [Fincham et al. 2023](https://doi.org/10.1038/s41598-023-49279-8) | 400 adults recruited online, randomized to approximately 5.5 or 12 breaths/min for about ten minutes daily over four weeks. | No demonstrated advantage for 5.5 over 12 on the primary stress outcome. Twelve appears as a studied comparison rate. The trial does not assign a personal target or validate the device. |
| [Shaffer and Meehan 2020](https://doi.org/10.3389/fnins.2020.570400) | Practical protocol for individual adult resonance assessment, typically testing 4.5–6.5 breaths/min with respiratory and validated cardiac interval measurements. | Candidate rates vary by person. The simulation lacks the individual assessment and should not infer a resonance frequency or optimize HRV from a heart-rate line. |
| [Russo et al. 2017](https://doi.org/10.1183/20734735.009817) | Review of respiratory, cardiovascular and autonomic physiology in healthy humans using 4–10 breaths/min as its definition of slow breathing. | Evidence and mechanisms motivate comparisons, with heterogeneous protocols and remaining questions. The definition supplies research context for 6 and 8, not a recommendation. |
| [Zaccaro et al. 2018](https://doi.org/10.3389/fnhum.2018.00353) | Systematic review of 15 eligible studies on breathing techniques below 10 breaths/min in healthy subjects. | Reported autonomic and psychological associations span different techniques and designs. They do not establish a universal pace or indicate that a change in bpm means improved health. |
| [MedlinePlus vital signs](https://medlineplus.gov/ency/article/007198.htm) | Clinical reference for resting adult vital signs, including 12–20 breaths/min. | A reference range for spontaneous resting breathing, not a target and not an anxiety indicator. |

**Design assumptions.** The 14→12 controller example and comparisons at 8, 14 and 20 are engineering fixtures. Six illustrates slow breathing within existing simulation bounds. Five and a half is discussed for evidence context and is outside the controller's supported starting range. The light preview and timing presentation change how the signal is read on screen. The controller's bounds, dwell, steps, ratio choices, consent and physical adaptive gate govern the underlying signal.

**Measured software results.** Tests compute full cycles at fixed guide rates and validate the simulated clock, caps and rendering. These results quantify the fixture and UI only. See the [C1.1 verification record](../simulation/C1_1_VERIFICATION.md).

**Unvalidated hypotheses.** This simulation cannot establish device visibility, accessible pacing in use, any benefit from individualized adaptation, or a relationship between a signal and anxiety. Comfort, depth, ventilation, context and individual variation matter.

## Variable timing and physiological changes (R1–R10)
[Adaptive exhalation evidence](ADAPTIVE_EXHALATION_EVIDENCE.md) distinguishes controlled timing comparisons, applied training protocols and product-owner experience. Bae et al. directly included balanced timing after longer exhalation; no study validates automatic switching based on our radar. See proposed ADR-004.

## Clinical outcomes and non-confirmatory findings (E12 companion)

[Clinical outcomes, null results and limits of inference](CLINICAL_OUTCOMES_AND_NULL_RESULTS.md) records studies with physiological changes but no demonstrated PTSD symptom improvement, alongside favorable and mixed results in breathwork and HRV biofeedback. It separates outcome measures, comparison groups and clinical claims. This is a targeted evidence update, not a systematic review or a new clinical indication.

## E13 — MR60BHA2 measurement limitations and robust estimation

Targeted evidence review, 2026-12-09. See [signal processing candidates](../algorithms/SIGNAL_PROCESSING.md#robust-estimation-research-contract) and [comparative validation](../validation/VALIDATION_PLAN.md#comparative-signal-processing-benchmark-proposed). Not a systematic review. Evidence from other radars does not establish MR60BHA2 performance.

| Reference and evidence type | Finding | Design implication and limitation |
|---|---|---|
| [Seeed MR60BHA2 Wiki, firmware 1.6.12 release notes](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/#module-firmware-upgrade) — vendor documentation | Release improves stationary target retention and movement tracking; vendor explicitly reports no RR/HR accuracy update in that release. Proprietary radar processing is closed. | Separate XIAO firmware from radar firmware; independently estimate from available processed waveform. Do not claim access to RF/ADC samples or change the proprietary firmware in this work. |
| [Seeed forum, 18 March 2026](https://forum.seeedstudio.com/t/mr60bha2-breath-rate-consistently-shows-4-bpm-offset/295177) — single user report, radar 1.6.12 | Metronome 15 and 20 breaths/min, reported vendor rates about 19 and 24; user reports matching dominant FFT frequency from breath-phase output. | Direct motivation for waveform frequency cross-check; no synchronized independent reference, raw dataset or independent replication available here. Not justification to subtract 4 universally. |
| [Seeed forum, 13–14 April 2025](https://forum.seeedstudio.com/t/mr60bha2-breath-rates-doesnt-seem-to-go-below-10-bpm/292038) — user report | Overestimation at slow breathing compared with manual counting and educational Vernier belt. User tried Savitzky–Golay plotting; possible posture/sway confound. | Compare lower-rate observation and latency; suggested smoothing is not a demonstrated fix. Do not divide all readings by two or treat the forum's unverified algorithm explanations as vendor specifications. |
| [Seeed forum, 26–27 May 2025](https://forum.seeedstudio.com/t/benchmark-results-for-mr60bha2-with-esp32c6-vs-polar-h10-heartbeat-accuracy-concerns/292559) — user comparison and vendor reply | Reported minute-wise HR correlation about 0.33 against Polar H10; vendor notes limitations with stationary/occluded multiple targets, recommends a still subject in the optimal zone. | HR remains observational; correlation is not agreement. Target count cannot establish identity or guarantee single-person conditions. |
| [Dominik Mayrhofer, 2026, master's thesis ePoster](https://showreel.mdh.ustp.at/eposter/development-and-quantitative-evaluation-of-a-mmwave-contactless-vital-parameter-monitoring-prototype-with-home-assistant-integration-for-homecare-support/) — nonclinical pilot, N=5, same kit/ESPHome | After predefined outlier removal, Garmin–radar RR bias 0.16 breaths/min with limits of agreement −7.79 to 8.09; oximeter–radar HR bias −7.19 bpm with limits −38.35 to 23.97. Four lying-position scenarios; missing data and movement problems. | Outlier removal alone does not establish accuracy; compare bias, agreement, coverage and motion handling. Small sample, reference limitations and different geometry. EPoster inspected, full thesis not reviewed in this increment. |
| [mmWave-RM: A Respiration Monitoring and Pattern Classification System Based on mmWave Radar, Sensors 2024, 24(13), 4315](https://doi.org/10.3390/s24134315) — published radar methods | Uses cycle/peak detection, spectral estimation and autocorrelation to assess respiratory waveform measurements. | Candidate methods for comparison, not a transferable accuracy claim. Source indexed abstract/method excerpt inspected; full text inaccessible during this review. |
| [Frequency-Modulated Continuous Wave Radar Respiratory Pattern Detection Technology Based on Multifeature](https://pmc.ncbi.nlm.nih.gov/articles/PMC8370824/) (2021) — published radar methods | Combines FFT, autocorrelation and peak intervals with confidence evaluation and respiratory belt comparison. | Supports testing complementary estimators and disagreement; no assumption their errors are independent or that confidence thresholds transfer. Indexed methods excerpt inspected; full text inaccessible during this review. |
| [A Novel Approach to Speed Up Hampel Filter for Outlier Detection, Sensors 2025, 25(11), 3319](https://doi.org/10.3390/s25113319) — generic signal-processing methodology; [MathWorks Hampel identifier reference](https://www.mathworks.com/help/signal/ref/hampel.html) | Local median and median absolute deviation provide a robust outlier statistic. | Evaluate a causal bounded-window identifier rather than blindly replacing outliers. This is methodological evidence, not MR60BHA2 validation. |

### Project-specific engineering findings (not a participant dataset)

The 2026-12-09 bring-up confirmed communication with the radar, access to the vendor respiratory waveform, intermittent or implausibly variable scalar readings, and disagreement between scalar and independently estimated RR. Waveform availability could change separately from scalar availability. The installed radar was identified as 1.6.12; the tested XIAO build was `5ca03c0e553f20c6a90e522365940d8e7cccf174`. No personal readings, screenshots, traces, credentials or backup images are published here. These observations motivate controlled testing; they do not establish accuracy, causation or clinical outcomes.

Baseline code audit (same SHA): `core/breathe.cpp` already uses the median of up to five detected cycle periods (at least three required); it rejects periods over 12 seconds. `core/radar.cpp` applies a 5/min lower scalar RR limit, a five-second presence expiry and 700 ms waveform expiry. `firmware/main.cpp` assigns a common receive time to frames processed within a controller tick, and the estimator suppresses identical timestamps. This can lose waveform observations; actual acquisition timing is not proven by receive timing. These findings concern the tested baseline; review remediation PR #26 before implementing further changes. A smoother plot is not evidence of a more accurate sensor.

