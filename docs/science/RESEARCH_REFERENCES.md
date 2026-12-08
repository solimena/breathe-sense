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
