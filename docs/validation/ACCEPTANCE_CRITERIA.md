# Acceptance matrix
| ID | Required evidence | Gate |
|---|---|---|
| AC01 | host, C6, WASM build pinned; parity deterministic | C1 |
| AC02 | no auto-start, invalid config rejected, stop priority across all states | C1/G2 |
| AC03 | target/lower bound, bounded step/dwell, missing comfort HOLD, no HR optimization | C1 |
| AC04 | dropout immediately freezes adaptation, continuous blue fallback; no further slowdown | C1 |
| AC05 | stable recovery, bounded phase correction, green only on lock; no flicker | C1/G1 |
| AC06 | confirmed absence, timeout, discomfort, fatal fault stop; unknown not absence | C1 |
| AC07 | envelope I:E 1:1 and opt-in 2:3 no holds; stop <=250ms measured | C1/G2 |
| AC08 | HRS parser vectors below, stale/disconnect, explicit pairing, real target client | C1/G2 |
| AC09 | invalid data null, source/time metadata, gaps, raw separate, storage bounded | C1/G2 |
| AC10 | responsive live dashboard, export/import, PDF print, synthetic report golden tests | C1 |
| AC11 | auth/consent/delete, no cloud, offline core, safe reset | C1/G2 |
| AC12 | simulation uses same core, all scenario IDs and replay | C1 |
| AC13 | hardware revision/restore, reference measurements and coverage | H0/G1 |
| AC14 | coexistence, heap/power/flash/LED, actual BLE interoperability | G2 |
| AC15 | benefit study distinct, no medical claim | G3 |

HRS hex vectors: 00 4B ->75 no RR; 01 2C 01 ->300 protocol value; 10 4B 00 04 00 03 ->75, RR 1000/750ms; 18 4B 01 00 00 04 ->energy 1 and RR 1000; 10 4B 00 ->reject. Add contact flags, odd RR lengths, truncated HR16, empty RR, invalid intervals, unsupported service, duplicate names, rotating identity. For every criterion mark PASS/FAIL/NOT RUN with command/artifact and environment. No synthetic evidence labeled physical.

## Proposed signal-processing acceptance extensions (review before implementation)

These are subordinate evidence requirements mapped to existing IDs, not a relaxation or replacement of AC01–AC15. See [benchmark plan](VALIDATION_PLAN.md#comparative-signal-processing-benchmark-proposed).

| Existing IDs | Candidate evidence |
|---|---|
| AC09, AC13 | Raw/derived/source/time provenance; explicit null/quality; no fabricated sample timing or fresh held estimates; identical replay references; report error, bias, coverage and agreement. |
| AC09, AC12 | Deterministic synthetic outlier, zero-MAD, gap, duplicate, warm-up, low-rate, harmonic, sustained-step and recovery fixtures; no masking of genuine changes. |
| AC03–06, AC13 | Quality and phase independent; no inference of comfort; invalid data never authorize adaptation; actual independent G1 reference, physical adaptive lock remains. |
| AC01, AC12, AC14 | Native/WASM parity, target build, bounded memory and measured processing cost; concurrent load and STOP regression separate from accuracy. |
| AC07, AC11, AC15 | No change to authorization, stop/reset, privacy or physical/clinical claims; optical verification separate. |

Acceptance is NOT RUN for new candidates. Freeze quantitative benchmark limits before evaluation; retain existing G1 targets and review any future policy or measurement-domain amendment.


## LED always-lit guidance and diagnostics (software evidence; physical acceptance pending)

| ID | Required evidence | Gate |
|---|---|---|
| AC-LED01 | Active guidance never transmits RGB(0,0,0) (controller ticks and 50/100/200 Hz renderer frames), minimum ≥ 1 code and ≥ 10 % of the permitted peak by default, peak/ceiling unchanged, pure white/green only, no black frame at white↔green switches; STOP, termination and faults fully dark | C1 software; **owner optical acceptance NOT RUN** |
| AC-LED02 | Degradation (unknown presence, poor quality, missing estimate, short absence flicker) never terminates an authorized session; confirmed absence, STOP, discomfort, fault, clock fault, deadline do; sustained 600 s session with intermittent degradation | C1 software |
| AC-LED03 | Persistent diagnostics: exact termination reason and context, every dark interval with cause, levels, requested vs transmitted RGB, renderer statistics, remaining duration | C1 software; hardware cause of the owner's observed stop NOT RUN |
