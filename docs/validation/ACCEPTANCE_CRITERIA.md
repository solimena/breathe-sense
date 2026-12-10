# Acceptance matrix
| ID | Required evidence | Gate |
|---|---|---|
| AC01 | host, C6, WASM build pinned; parity deterministic | C1 |
| AC02 | no automatic start except eligible ADR-007 standalone, invalid config rejected, stop priority across all states | C1/G2 |
| AC03 | target/lower bound, bounded step/dwell, missing comfort HOLD, no HR optimization | C1 |
| AC04 | dropout immediately freezes adaptation, continuous fixed fallback; no further slowdown | C1 |
| AC05 | stable recovery, bounded phase correction, validated lock required for adaptive control; acquisition colour separate; no flicker | C1/G1 |
| AC06 | timed sessions: confirmed absence and timeout stop; all sessions: discomfort and critical/clock fault stop; unknown not absence; standalone continues through absence | C1 |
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


## Breathing light, standalone startup, diagnostics and power (software evidence; physical acceptance pending)

The always-lit criterion AC-LED01 of the previous revision was **withdrawn** by the Product Owner after physical testing (ADR-006 Amendment 4). Physical, optical, thermal and clinical results are NOT RUN unless a row says otherwise.

| ID | Required evidence | Gate |
|---|---|---|
| AC-LED01 | Natural breathing curve on the actual controller + renderer output: reference model cycle durations (12/min 1:1 = 2.5 + 2.5 s, 8/min = 3.75 + 3.75 s, 6/min = 5 + 5 s, 6/min 2:3 = 4 + 6 s), exact zero at every end-expiration boundary with the next inhalation immediately, one peak per cycle, no extra hold (dark and peak plateau equal the quantization of the reference curve), no reversal in the non-dither path, long-run phase equals the reference clock (3.9e-13 rad over 590 s with 20–450 ms scheduler gaps), delayed snapshots and a future-stamped snapshot, startup ramp with a single first peak, fixed ceiling independent of ambient light, colour changes only at the boundary without a timing reset, single white/green palette only, STOP and every termination fully dark | C1 software (`breathingCorrectness`, `ledShape`, `ledStop`, `ledLumaBoundAndTransport`); **optical smoothness, flicker and perceived cue NOT RUN** |
| AC-LED02 | Degradation (unknown presence, poor quality, missing estimate, short absence flicker, rapidly changing radar rates) never terminates an authorized session or moves the fixed pace/phase; STOP, discomfort, critical/clock fault do; confirmed absence and deadline terminate only timed sessions; continuous standalone survives sustained absence and degradation | C1 software (`terminationSemantics`, `breathingCorrectness`) |
| AC-LED03 | Persistent diagnostics: exact termination reason and context kept after the LED stops; remaining duration or Continuous; expected (normal breathing, quantization, stage, post-STOP) versus unexpected (stale, invalid input, zero cap) dark frames; levels available, requested vs transmitted RGB; renderer statistics; reset class and boot outcome | C1 software (node tests, firmware source guards); hardware cause of the owner's earlier stop NOT RUN |
| AC-LED04 | Laboratory options default OFF: `Config::minimum` = 0 and `Config::dither` = false; the floor (2–50 %) and dithering remain selectable and, when selected, never emit RGB(0,0,0) (floor), stay within the cap and pure palette | C1 software (`laboratoryFloorOption`, `lowIntensityRendering`); A/B on the real LED NOT RUN |
| AC-LED05 | At 0 lux the default profile offers at least 32 distinct non-zero native codes per colour; one monotone rise and fall per cycle regardless of ambient; exact RGB(0,0,0) at the end of expiration; largest step 1 code | `contract` ledOpticalResolution / ledColorFidelity; `led-profiles` plots (simulated). **Optical comfort NOT RUN** |
| AC-LED06 | Single palette from `guidanceWhite`/`guidanceGreen`; no blue, no palette selection, legacy `palette` ignored; any HEX works (white, pure green, #20FF40, arbitrary tested) | `contract` ledColorFidelity; `firmware-policy` and `device-view` node tests |
| AC-LED07 | Timing diagnostics separate startup, steady, Wi-Fi activation and dashboard intervals (frequency, p50/p95/p99/max, missed); levels used per cycle and plateaus reported | `contract` timing tests; dashboard LED diagnostics (browser, synthetic fixture). **Hardware timing NOT RUN** |
| AC-UX10 | Responsive dashboard at 320/390/768/1024/1440 px: no overflow or overlap, section order overview, main charts, secondary charts, collapsible technical sections, expansion kept during live updates | `tests/browser-dashboard.mjs` (synthetic fixture, browser only) |
| AC-SA01 | Recurring standalone profile: persistent, not consumed (25 reconnects), power-on reset only, brownout/watchdog/panic/software/external/deep-sleep/unknown never start, corrupt or invalid record fails closed, unreadable storage still starts, no lux or radar-estimate dependency, no restart after STOP/discomfort/critical or clock fault while powered; no absence/deadline termination in continuous standalone, manual start supersedes, rejection reported, nothing recorded or paired | C1 software (`standalonePolicy`, `standaloneStartupOrchestration`, `firmware-policy.test.mjs`); **physical cold start, replug, reset classes, STOP NOT RUN** |
| AC-SA02 | First recognizable breathing cue within 3 s of a healthy cold power-on | software 1.04 s after the first control tick (simulated); **hardware timing NOT RUN** |
| AC-PWR01 | Software load and wake measurements: idle web, BLE and USB tasks do not poll at the former rates; per-task wall time, wake counters, heap, renderer overruns and jitter, control-loop gap, chip die temperature exposed (`/api/v1/diag` `power`, USB `power`) | C1 software (source guards, dashboard lines); **numbers on hardware NOT RUN** |
| AC-PWR02 | Electrical power and thermal behaviour (conditions A–G of the runbook): USB V/A/W, enclosure surface temperature, die temperature, rise over time | **NOT RUN — no thermal or electrical problem is claimed solved** |

See [embedded resource regression checks](VALIDATION_PLAN.md#embedded-resource-regression-checks) for the five required dimensions. Owner observations of startup, colour and continued operation are not formal optical, timing, electrical or clinical PASS results. Older test figures in this matrix identify historical software evidence, not a new execution.
