# Evidence for variable inhale/exhale timing

Reviewed 2026-12-08. Evidence register, not a systematic review or clinical protocol. All ratios below are inspiration:expiration (I:E), unless noted. No published study identified in this search establishes the superiority of automatic 1:1 → 2:3 → 1:1 switching based on MR60BHA2 signals.

## Direct precedents for changing timing

| Source | Actual protocol | Finding and relevance |
|---|---|---|
| [Bae et al., 2021](https://doi.org/10.1111/psyp.13905) | 28 healthy younger/older adults, intrinsic rate maintained; equal timing and 1:2 cues; paced 1:1 followed the task blocks to test residual effects. | RMSSD and HF-HRV higher in extended-exhale blocks; HF-HRV remained elevated for four minutes after the extended-exhale block. Achieved E:I 1.33 versus 1.08, not the nominal 2 versus 1. Direct experimental precedent for returning to balanced timing after longer exhalation, not proof of anxiety relief, automatic switching, or the specific 2:3 ratio. |
| [Birdee et al., 2023](https://pmc.ncbi.nlm.nih.gov/articles/PMC10395759/) | Two weeks of basic slow breathing without prescribed ratio, followed by ten weeks randomized to equal or longer exhale, guided by yoga instructors. See Methods and Fig. 2 (assigned vs actual timing). | Both groups improved on self-reported stress; no significant differential benefit. Precedent for staged, taught changes and monitoring actual timing, not automatic switching. |
| [Do Longer Exhalations Increase HRV During Slow-Paced Breathing?, 2024](https://doi.org/10.1007/s10484-024-09637-2) | Participants trained at 1:1 over 5–6 weeks, then tested at 1:1 and 1:2 at 6/min; original and replication. | No significant HRV advantage for either ratio. Direct within-participant timing comparison, not a stress-triggered transition. |
| [iPREP applied HRV biofeedback protocol, 2024](https://doi.org/10.1007/s10484-024-09644-3) | In operational police training, distinct reset/recovery breathing techniques; individualized recovery pace, visual cue at I:E 2:3, comfort rating, deliberately flexible boundaries; practice during stressful scenarios. See Table 1, Modules 4–5, Fig. 8. | Published applied protocol adapted from clinical biofeedback and informed by field studies. Context-specific, not a trial isolating I:E or validating our proposed switch. Supports gradual and comfortable cueing rather than rigid timing. Do not copy deep breaths or holds. |

### Examples of changing timing in published protocols

```mermaid
flowchart TD
 subgraph BAE["Bae 2021: controlled timing comparison"]
  A["Intrinsic breathing rate"] --> B["Equal and extended-exhale task blocks"]
  B --> C["Return to paced 1:1"]
  C --> D["Assess residual HRV"]
 end
 subgraph IPREP["iPREP 2024: applied protocol"]
  E["Individualized training"] --> F["Recovery breathing at I:E 2:3"]
  F --> G["Practice during stressful training scenarios"]
 end
 D -.-> H["BreatheSense research hypothesis"]
 G -.-> H
 H --> I["Voluntary smooth transition and autonomy"]
```

Schematic summaries, not exact trial timelines or reproduced scientific figures. Bae includes other conditions and counterbalanced order; iPREP is a distinct applied protocol. Neither establishes the proposed automatic adaptation's efficacy.

## Other comparative evidence

| Source | Result and limitation |
|---|---|
| [Lin et al., 2014](https://pubmed.ncbi.nlm.nih.gov/24380741/) | 47 adults; 5.5 and 6 breaths/min with equal and extended timing; favorable HRV at 5.5/min with 1:1. Not evidence that 1:1 identifies calm. |
| [Laborde et al., 2021](https://doi.org/10.3390/su13147775) | Acute slow-paced breathing comparisons of ratio and pauses; findings support researching longer exhale but not a universal prescription. |
| [Balban et al., 2023](https://pmc.ncbi.nlm.nih.gov/articles/PMC9873947/) | Exhale-focused cyclic sighing improved positive affect and respiratory rate compared with mindfulness over one month; double inspiration and other protocol differences prevent isolation of I:E. No sighing or holds copied into BreatheSense. |
| [Czub et al., 2024](https://pubmed.ncbi.nlm.nih.gov/39476253/) | N=828, single ten-minute session, rates 6–12/min; lower rates associated with lower post-session anxiety; no significant I:E effect. |
| [McAllister et al., 2026](https://doi.org/10.1016/j.cpnec.2026.100360) | N=66; 3 s inhale/6 s exhale or box breathing before virtual social stress task versus normal breathing. Some acute stress-reactivity measures attenuated; no isolated ratio comparison or demonstrated HRV/cortisol effect. |
| [Fincham et al., 2023](https://doi.org/10.1038/s41598-023-49279-8) | N=400, 5.5 vs 12/min over four weeks; no demonstrated superiority on primary outcome. |
| [Shaffer & Meehan, 2020](https://doi.org/10.3389/fnins.2020.570400) | Individualized resonance assessment, typically 4.5–6.5/min; advises standardizing I:E during frequency comparison. |

## Physiological changes are not anxiety detection

[Elgendi et al., 2026, systematic review](https://doi.org/10.1038/s43856-025-01234-6) covers 26 wearable anxiety-detection studies (2014–2024), including respiratory, ECG, PPG and EDA modalities; methodological heterogeneity limits comparisons. No validation of this kit or universal thresholds. [Digital biomarkers of health and anxiety, systematic review/meta-analysis 2026](https://www.jmir.org/2026/1/e73812) addresses wrist-worn signals, not radar validity. Respiratory rate, variability, heart rate and HRV can change with movement, posture, medication, caffeine, excitement, illness and distress. No rate, ratio or combination alone establishes anxiety or calm. HRV requires validated intervals and respiratory context; slow breathing can shift respiratory oscillations outside the standard HF band. No ventilation/CO2 inferred.

## Evidence hierarchy and origin of proposal

- Published controlled experiments: Bae, Lin, Birdee, Czub, Balban, McAllister and the 2024 replication. Their outcomes and methods differ.
- Published practice protocol: iPREP, informed by previous research and applied training; distinguish protocol description from isolated proof of timing efficacy.
- Product-owner experience: longer comfortable exhalation during agitation and more balanced breathing once relaxed. Anecdotal observation, not research data or a general rule. No personal medical records stored.
- BreatheSense design hypothesis: voluntary, quality-gated, smooth shift from a comfortable balanced guide to a modest longer exhale and optionally back, based on participant preference and observable change. Not clinically established; natural resting I:E need not equal 1:1. Returning to natural breathing without guidance is equally valid.

See [proposed research algorithm](../algorithms/ADAPTIVE_EXHALATION_RESEARCH.md), [ADR-004](../adr/ADR-004_ADAPTIVE_EXHALATION_RESEARCH.md), and [normative claim limits](SCIENTIFIC_EVIDENCE.md). No change to C1 behavior or physical gate.
