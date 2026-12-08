# Proposed adaptive exhalation research controller

Status: implemented for deterministic synthetic replay only. Physical use requires separate review, reference-based validation and protocol approval. Existing C1.2 issue #11 retains static ratio choice; no HR-based pacing or automatic anxiety diagnosis.

## Inputs and uncertainty

During an explicitly authorized observation/session, build a recent within-person reference from comfortable, stable, same-posture breathing. No mandatory historical profile or cloud. A reference is not a verified calm state. Separate raw observations, signal validity and self-reported state. If the user lacks a reference, allow a voluntary fixed comfortable guide or no guidance. Never infer baseline calm from 14/min or from a low heart rate.

| Feature | Proposed use |
|---|---|
| Respiratory rate (median) | Persistent change relative to own reference, not absolute anxiety threshold. |
| Breath interval variability (robust dispersion) | Compare windows with adequate completed cycles; irregularity is nonspecific. |
| Actual I:E | Optional only after independently validating phase boundary timing; not configured guide ratio or sine-wave phase. |
| Motion, presence, coverage, timestamp, source quality | Reject unreliable windows; do not label artefacts agitation. |
| HR from radar and optional BLE | Source-specific observational context, no silent averaging or mandatory wearable. Not a control trigger in C1. |
| HRV | Research-only from validated beat intervals with respiration and adequate windows; unavailable if only bpm. |
| User input | Request support, choose ratio, confirm comfort, return to previous pace or stop. Required for changing guidance in proposed initial protocol. |

Candidate feature method for future synthetic tests: median and median absolute deviation of valid cycle durations in matched reference and recent windows; report changes and uncertainty rather than probabilities of anxiety. Require enough complete valid cycles, sustained deviation across windows, hysteresis and movement exclusion. Window lengths, thresholds, feature weights and classification performance are not scientifically calibrated and must be prespecified and validated; no invented anxiety score. HR/HRV are explanatory signals, not targets. No passive alert or automatic session initiation.

## Physiological change detector (proposed)

```mermaid
flowchart TD
 A["Radar: respiration, phase, movement, presence"] --> C["Respiratory quality and timestamp checks"]
 C --> D{"Reliable matched windows?"}
 D -->|No| E["Uncertain: freeze changes"]
 D -->|Yes| F["Compare personal reference: rate, variability, I:E if validated"]
 F --> G["Report physiological change and uncertainty"]
 B["Optional wearable: HR and valid intervals"] -.-> G
 F --> H{"Sustained respiratory change?"}
 H -->|No| I["Keep accepted timing"]
 H -->|Yes| J["Optional neutral suggestion"]
 K["Participant request / comfort"] --> L{"Explicit acceptance?"}
 J --> L
 L -->|No| I
 L -->|Yes| M["Bounded timing change subject to quality gates"]
```

Cardiac observations are contextual only. No emotional classification; no suggestion without a reliable respiratory comparison, unless requested directly by the participant. All timing changes require acceptance and controller gates.

## Proposed state sequence

```mermaid
flowchart TD
 A["Observe: personal reference, LED off"] --> B{"Explicit start?"}
 B -->|No| A
 B -->|Yes| C["Balanced guide 1:1, if comfortable"]
 C --> D{"Request or accept longer exhale?"}
 D -->|No| C
 D -->|Yes| E{"Valid signal and stable phase?"}
 E -->|No| F["Freeze changes; last accepted fixed guide"]
 E -->|Yes| G["Gradually extend 1:1 to 2:3"]
 G --> H["Maintain comfortable timing"]
 H --> I{"Stable and participant prefers return?"}
 I -->|No| H
 I -->|Yes| J["Gradually return 2:3 to 1:1"]
 J --> K["Balanced guidance or autonomous breathing"]
 F --> L{"Recovered signal and renewed acceptance?"}
 L -->|No| F
 L -->|Yes| M["Resume only accepted timing or end"]
 S["STOP / discomfort / deadline / fault: LED off; no restart"]
 C -.-> S
 G -.-> S
 H -.-> S
 J -.-> S
 F -.-> S
 classDef neutral fill:#e8eff1,stroke:#617c85,color:#182d33
 classDef guide fill:#e0eefb,stroke:#487ca1,color:#183b55
 classDef extend fill:#e2f2e8,stroke:#42866d,color:#214f3b
 classDef warn fill:#f7ebd9,stroke:#a17c43,color:#513d22
 classDef stop fill:#fce8e6,stroke:#b25450,color:#692a28
 class A,K,M neutral
 class C,J guide
 class G,H extend
 class F warn
 class S stop
```

STOP is globally available in every state; dashed edges illustrate its priority. The participant may end guidance immediately without meeting physiological criteria. Signal loss freezes changes in any state. Recovery never forces 1:1.

1. **Observe:** LED off, optional authorized baseline; show measurements and validity. User can start even without historical baseline by choosing a comfortable fixed guide.
2. **Balanced guide:** explicitly authorized 1:1 if comfortable. Start near supported comfortable rate, no forced acceleration/slowing.
3. **Possible change:** sustained reliable deviation from personal reference may invite a neutral suggestion within the active session, e.g. "Would you like a gentler, longer exhale?" The participant may also request this without a detected deviation. No claim of anxiety; no change without consent and comfort. Do not suggest repeatedly or interrupt.
4. **Extend gently:** after explicit acceptance, valid signal and stable phase, move toward 2:3, within approved rate bounds. Hold total cycle period constant during timing changes, no breath holds, no forced depth. If not comfortable, stop or return to last accepted timing. No automatic 1:2 or more extreme ratio.
5. **Maintain:** fixed chosen timing while comfortable, no perpetual optimization. Return toward reference is an observation, not proof of calm. If signal invalid, freeze changes, retain last explicitly accepted comfortable fixed guidance (blue) only while authorized; STOP overrides.
6. **Return / autonomy:** after sustained reliable stable readings and participant confirms preference, gradually return to 1:1 at same comfortable period, or end guidance and observe natural breathing. The user may request return or stop at any time; no need to meet physiological thresholds to stop. If the person prefers longer exhale or their natural ratio differs, do not force 1:1.

## Mathematical design for simulation only

Define P=60/G seconds, q=inspiration fraction of cycle, Ti=qP, Te=(1-q)P. q=0.5 balanced, q=0.4 longer exhale. At 6/min: 5/5 s → 4/6 s → 5/5 s. Intermediate q values require a separate reviewed configuration contract (current C++ only accepts .5 or .4). Candidate synthetic transition at complete cycle boundaries:
```
q_next = q + clamp(q_requested - q, -delta_q, +delta_q)
```
Illustrative delta_q=0.02 per completed cycle yields five cycles each way; not a clinically established dose, may be slower based on reviewed protocol. Maintain continuous phase/brightness, zero derivative at cycle boundary; no midcycle jumps. Keep q in [0.4,0.5]. Do not change frequency and ratio in same adaptation step; frequency bounds, dwell and comfort gates from existing specification remain. Freeze on missing data; do not infer actual I:E from LED. Log requested, active, last accepted q, reason, consent, quality, timestamp, source provenance and participant feedback. No change to physical guide limits or adaptive lock.

## Illustrative timing chart

```mermaid
xychart-beta
 title "Illustrative 6 breaths/min: changing timing, not frequency"
 x-axis "Breathing cycle" [1,2,3,4,5,6,7,8,9,10,11]
 y-axis "Seconds" 0 --> 7
 line [5,4.8,4.6,4.4,4.2,4,4.2,4.4,4.6,4.8,5]
 line [5,5.2,5.4,5.6,5.8,6,5.8,5.6,5.4,5.2,5]
```

The lower line during the middle cycles is inspiration; the upper is expiration. Both are equal at cycles 1 and 11. Each pair totals 10 seconds. The maintenance interval at 2:3 is omitted. Values are derived from the proposed formula, not measured or clinically prescribed.

| Cycle | Inhale (s) | Exhale (s) | I:E milestone |
|---:|---:|---:|---|
| 1 | 5.0 | 5.0 | 1:1 |
| 2 | 4.8 | 5.2 | Transition |
| 3 | 4.6 | 5.4 | Transition |
| 4 | 4.4 | 5.6 | Transition |
| 5 | 4.2 | 5.8 | Transition |
| 6 | 4.0 | 6.0 | 2:3 |
| 7 | 4.2 | 5.8 | Transition |
| 8 | 4.4 | 5.6 | Transition |
| 9 | 4.6 | 5.4 | Transition |
| 10 | 4.8 | 5.2 | Transition |
| 11 | 5.0 | 5.0 | 1:1 |

## Validation

Simulation: known reference vs sustained changes, noise, motion, different natural I:E, low spontaneous rates, no reference, no consent, conflicting HR, missing BLE, dropout, recovery, repeated/late commands, stop during either ramp, no auto-restart. Assert bounded q, constant period during transitions, continuous LED, no holds, no anxiety label, no unapproved changes, stable fallback, time/provenance, native/WASM parity. Explicitly test that positive excitement or movement cannot be reliably differentiated by features alone.

G1: respiratory belt or validated waveform comparator, independent inhale/exhale transition labels, synchronized acquisition and error/coverage by posture/rate/ratio; validate on natural breathing and approved paced patterns, not merely rate agreement. G3: separately approved randomized/counterbalanced comparison of equal, fixed longer exhale, adaptive sequence and appropriate quiet/rest comparator; matched session duration, guide frequency, instruction, comfort, context and measurement. Prespecify self-reported state anxiety/stress, comfort, agency, adverse effects and autonomous retention, with cardiac indices secondary. Measure actual ratio and adherence; report uncertainty, false suggestions, missing data and nonresponse. No induced acute panic or clinical populations in initial research. No result implied by software tests.

Scientific rationale: [evidence register](../science/ADAPTIVE_EXHALATION_EVIDENCE.md). Bae's return-to-1:1 task and iPREP's applied recovery protocol inspire the proposal, but neither validates this switching algorithm.
