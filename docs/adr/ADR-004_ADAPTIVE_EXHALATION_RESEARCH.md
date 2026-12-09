# ADR-004 — Variable exhalation timing research

Status: synthetic Virtual Lab research authorized by the owner in issue #11. Physical implementation remains a separate proposal subject to H0/G1 and protocol review.

Context: the owner observes that longer exhalation may feel helpful during agitation and balanced timing may feel natural afterwards. Published experiments manipulate timing (Bae et al. includes a return to 1:1), and applied protocols such as iPREP use 2:3 with individual comfort. Evidence is mixed; there is no validated MR60BHA2 anxiety detector or demonstrated superiority of automatic ratio switching.

Proposal: separate quality-gated physiological change observations from subjective state; investigate a participant-authorized, bounded and reversible transition 1:1 → 2:3 → 1:1 or autonomous breathing. Maintain frequency during ratio adjustment, no holds or forced depth. No automatic start, no diagnostic label, no automatic ratio change without acceptance/comfort, no cardiac optimization, no physical adaptive enablement. Research-only algorithm and test parameters in [adaptive exhalation controller](../algorithms/ADAPTIVE_EXHALATION_RESEARCH.md). Evidence and provenance in [scientific register](../science/ADAPTIVE_EXHALATION_EVIDENCE.md).

Consequences: new measurement and protocol validation, explicit ratio transition consent, separate feature and control domains, independent comparison with fixed ratios. Existing static choice in issue #11 is not replaced. Do not implement unreviewed physical behavior or market as anxiety detection.

## Visual design
[State flow, physiological change detector and numerical timing chart](../algorithms/ADAPTIVE_EXHALATION_RESEARCH.md). [Published protocol diagrams and sources](../science/ADAPTIVE_EXHALATION_EVIDENCE.md).

## Addendum — fixed-guidance fallback and open-loop timing program (issue #24; synthetic only)

Missing, invalid or ambiguous radar input never changes guidance: the fixed accepted pace and timing continue and only the palette state reflects acquisition. The optional research timing program (`Config::program`, shared core and Virtual Lab only) runs 1:1 → 2:3 → 1:1 as a preauthorized, deterministic schedule in complete cycles, requires `exhaleOptIn`, never reads a measurement, keeps the respiratory frequency constant, and changes the inhale fraction only at a cycle boundary (exact dark) by at most 0.02 per cycle, with return/cancel ramping back to 1:1 and STOP/deadline dominating. The physical firmware controller refuses it. Fixed versus alternating protocols are compared in the Lab; no benefit, safety or acceptability claim follows. Physical adaptive guidance and automatic ratio switching stay disabled until their gates are satisfied.
