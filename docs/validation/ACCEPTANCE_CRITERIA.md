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
