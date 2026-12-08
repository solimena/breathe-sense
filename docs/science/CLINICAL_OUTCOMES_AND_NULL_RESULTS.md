# Clinical outcomes, null results and limits of inference

Updated 2026-12-08. Targeted evidence update, not a systematic review, clinical protocol or claim of efficacy. This companion to [the research register](RESEARCH_REFERENCES.md) and [normative claim limits](SCIENTIFIC_EVIDENCE.md) deliberately retains favorable, null and mixed findings. PTSD (post-traumatic stress disorder) is a specific clinical condition, distinct from transient agitation, perceived stress and anxiety symptoms. PTSD is not a new indication for BreatheSense.

## Outcome-specific evidence

| Study and primary source | Population and comparison | Reported result | What cannot be concluded |
|---|---|---|---|
| [Eight weeks of device-guided slow breathing, 2020](https://doi.org/10.1152/ajpregu.00079.2020), [PubMed](https://pubmed.ncbi.nlm.nih.gov/32847397/) | Small double-masked randomized sham-controlled study in veterans with PTSD; 25 studied, 8 weeks of daily practice | Reduced muscle sympathetic nerve activity reactivity during a mental stress task; no improvement in CAPS-IV or PCL-M PTSD scores in either group. Resting HR and BP did not show a differential improvement. | A reduction in autonomic reactivity is not evidence of reduced PTSD symptoms. No transfer to a radar-guided device. |
| [Capnometry-assisted respiratory training in veterans with PTSD hyperarousal, 2022 issue (online 2019)](https://pubmed.ncbi.nlm.nih.gov/31804108/), [full article](https://pmc.ncbi.nlm.nih.gov/articles/PMC7272253/) | 80 veterans with current or recent PTSD and hyperarousal; randomized nonblinded intervention versus waitlist; respiratory training plus sleep-related instructions | Respiratory rate decreased; no significant intervention effect on PTSD hyperarousal or hyperventilation compared with waitlist. | Slower breathing does not establish relief of PTSD hyperarousal; the intervention includes CO2 measurement that our radar cannot provide. |
| [Fincham et al., 2023, breathwork meta-analysis](https://doi.org/10.1038/s41598-022-27247-y) | 12 RCTs, 785 adults for stress; 20 studies for anxiety | Pooled subjective stress Hedges' g = -0.35 (95% CI -0.55 to -0.14); anxiety g = -0.32 (95% CI -0.48 to -0.16). | Heterogeneous methods and quality; average effects are not individual predictions or PTSD-specific evidence. |
| [Fincham et al., 2023, coherent breathing RCT](https://doi.org/10.1038/s41598-023-49279-8) | 400 randomized; approximately 5.5 versus 12 breaths/min, 10 min/day over 4 weeks; attention-matched comparator | Self-reported DASS-21 stress improved over time in both arms; primary group-by-time interaction p = 0.765. Similar absence of between-group advantage for secondary anxiety, depression and wellbeing outcomes. | No demonstrated specific advantage of the slower pace, no equivalence proof, no proof both treatments outperform no intervention. DASS-21 is not a PTSD measure. |
| [Birdee et al., 2023](https://pubmed.ncbi.nlm.nih.gov/36871835/) | 100 healthy adults randomized; 12-week slow-breathing program, equal versus longer expiration | PROMIS Anxiety improved across the program; no significant differential stress benefit of the ratios, no significant overall HRV improvement. | No universal superiority of longer exhalation; no evidence that returning to 1:1 identifies calm or that switching automatically treats symptoms. |
| [Military PTSD HRV biofeedback meta-analysis, 2024](https://doi.org/10.1093/milmed/usae003) | Five studies, 95 military participants; treatment-related PTSD symptom changes | Pooled g = -0.557 (95% CI -0.818 to -0.296); one individual study's interval crossed zero (Table III). | Small evidence base; pre/post effects cannot be treated as a pooled active-control RCT effect. Incremental benefit over simple paced breathing and durability remain unresolved. |
| [HRV biofeedback for co-occurring PTSD and chronic pain, online October 2025](https://pubmed.ncbi.nlm.nih.gov/41284543/) | 73 analyzed participants, randomized six-week HRV biofeedback versus waitlist | Reported 24.3% reduction in PTSD Checklist total scores in the intervention group, without significant change in waitlist. | Promising, but waitlist does not control for attention/expectancy; self-reported outcomes and selected comorbid population limit generalization. Not validation of our LED or controller. |

The [2023 VA/DoD PTSD guideline synopsis, published 2024](https://doi.org/10.7326/M23-2757) recommends specific trauma-focused psychotherapies and identifies insufficient evidence for several mind-body interventions, including relaxation training (recommendation 27). This is clinical context, not a determination about our untested device. BreatheSense must not be presented as a PTSD treatment, diagnostic tool, emergency monitor or replacement for professional care.

## Why these findings matter to BreatheSense

```mermaid
flowchart TD
 A["Authorized breathing guidance"] --> B["Observe respiratory rate and timing"]
 A --> C["Observe cardiac signals where valid"]
 A --> D["Ask participant about comfort and perceived state"]
 B --> E["Physiological change"]
 C --> E
 D --> F["Subjective experience"]
 E -. "Does not establish" .-> G["Clinical symptom improvement"]
 F -. "Does not establish by itself" .-> G
 H["Independent validated outcomes and comparative research"] --> G
 I["Synthetic Virtual Lab"] --> J["Software behavior only"]
 J -. "Does not establish" .-> G
```

- RR, HR, phase alignment and HRV are different measurements. None independently establishes anxiety, calm, PTSD severity, adequate ventilation or treatment success. The radar does not measure CO2; bpm alone is not beat-interval HRV.
- DASS-21 stress/anxiety, PROMIS Anxiety, PTSD-specific symptom scales (PCL, CAPS) and immediate self-reported comfort are not interchangeable outcomes. PTSD scales belong to a separately approved clinical protocol, not the current device or simulator.
- Returning toward an individual reference is a physiological observation, not proof of recovery. The simulator's scripted emotional state is synthetic ground truth, not a validated emotion detector. A nonresponse, missing data, discomfort or worsening must remain visible and must never be rewritten as success.
- Statistical non-significance is not proof of no effect or equivalence. Distinguish within-group change from between-group advantage; report confidence intervals, comparator, population, follow-up, adherence, missing data and adverse events when available. Do not equate a physiological proxy or statistical significance with clinically meaningful improvement.
- Longer exhale and gradual return to balanced timing remain research hypotheses informed by [variable timing studies](ADAPTIVE_EXHALATION_EVIDENCE.md). Do not change rates, ratios, stop conditions, consent or physical adaptation gates based on these clinical studies.

## Future evidence standard

For any future approved comparison, prespecify participant-reported stress/comfort outcomes, physiological secondary outcomes and safety/autonomy measures separately. Compare against appropriate quiet rest and matched fixed guidance where feasible; distinguish scripted, measured and self-reported data; report all prespecified outcomes including null and unfavorable results, withdrawals, discomfort, adverse events, measurement failures and uncertainty. Do not recruit PTSD or acute panic populations under the existing prototype scope. Any extension to clinical populations would need independent qualified clinical review, an appropriate research protocol and approvals before use.

This update does not establish a clinical benefit, alter implementation, or authorize a new indication. Independent clinical review and hardware validation remain pending.
