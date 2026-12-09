# ADR-007 — Recurring standalone USB startup (owner-operated bench profile)

Status: **APPROVED DIRECTION (Product Owner directive, 2026-12-09); implemented in PR #26 with software verification only.** Physical startup, STOP and power-restoration tests, thermal acceptance and the open decisions at the end are **pending**. Supersedes the one-shot standalone proposal (issue #23, previously described in POWER_ON_GREEN_GUIDANCE.md); the one-shot arm is rejected for ordinary use.

## Decision

Plug-and-play USB startup is the intended product experience for the accepted owner-operated bench profile: the user deliberately connects USB power; the device initializes and starts the approved bounded fixed-guidance session by itself. No computer, USB console command, Wi-Fi connection, WPA password, local access code, dashboard Start action or per-session arm is required, and none is needed again after unplugging.

**Profile (compiled into the shipped bench firmware, `BS_STANDALONE_BENCH=1`, `BS_STANDALONE_PACE=12`).** Fixed pace 12 breaths/min, I:E 1:1 (the engineering reference configuration, not a therapeutic target), white/green bench palette, comfort ceiling 10 with ambient cap, 300 s session limit, no baseline/post stages, no recording or raw storage, no BLE, no adaptation, Wi-Fi off. Controller defaults only: natural zero endpoint, no dithering.

**Policy (persistent, never consumed).** `core/standalone.hpp` v3 record in NVS key `policy`: enabled flag, pace 6–30, consent, CRC. Owner controls (all optional, authenticated or USB): `standalone off` / dashboard *Disable* (persists a disabled policy and cancels a pending start of this boot), `standalone on [pace]` / dashboard *Save pace and enable* (needs consent and risk acknowledgement in the dashboard), `standalone default` / *Restore built-in profile*. Absent record → the compiled-in profile applies. A readable but corrupt or invalid record **fails closed** (dark, reported, left in place until rewritten). An unreadable store does **not** block an ordinary start (storage is not a startup dependency) and is reported as `AuthorizedStorageUnavailable`. Old one-shot `arm` records live under another NVS key and are ignored.

**Boot decision (one per boot).** Only a power-on reset is eligible. Software reset, watchdog, brownout, panic, external reset, deep sleep and unknown resets never start a session. Because the decision is made once per boot, STOP, discomfort, confirmed absence, a fault, the session deadline or any termination is **never** followed by an automatic restart while USB stays connected; only a new power-on can start again. The start does not wait for a BH1750 sample or a radar estimate (missing lux selects the conservative ambient floor and is reported); it is issued on the first control tick, bounded by a 3 s deadline, and loses to STOP, discomfort, disable, fault, a manual start, a live session and confirmed absence (`StartupArbiter`). Software timing: first lit frame about 1.0 s after the first control tick at 12/min in simulation; hardware cold-boot time **NOT RUN**.

## Safety statements that remain

- **Power-restoration ambiguity is an explicit hardware limitation.** A cold power restoration (mains flicker, power-bank wake, cable bump) is indistinguishable from a deliberate reconnection on this kit. Reset classification does **not** prove user intent. Recurring startup is therefore restricted to the accepted owner-operated bench profile until the residual risk and the physical startup/STOP tests have been reviewed by the Product Owner. **Unattended operation and physical adaptive guidance remain locked.** Unplugging USB is the independent physical stop.
- STOP, discomfort, confirmed absence (2 s explicit radar absence), genuine faults, clock faults and the 300 s deadline outrank startup and end the session; nothing restarts it.
- Connecting USB does not authorize recording, BLE collection, data sharing or adaptive guidance.

## Supersedes / amends (explicit)

- SAFETY_SPEC S01/S02 and AGENTS.md "no automatic session start": amended to allow **only** this owner-approved bench profile; every other automatic start, restart after reset/power loss/disconnect/fault, and any restart after a session ended remain prohibited.
- POWER_ON_GREEN_GUIDANCE.md "rearm unresolved; no physical auto-start authorization": resolved by this ADR for the bench profile with the limitation above.
- Issue #23 one-shot semantics: replaced.

## Open decisions for the Product Owner (not implemented)

1. Session limit: 300 s stays pending owner approval of another duration; nothing is silently extended or restarted. After the deadline the device is dark until the next power-on.
2. **Plug-in versus sitting down.** The device starts at power-on, before the user may be in view. An explicit radar "no human" report that is not followed by "present" within 2 s ends the session (and cancels a pending start). Options: keep (current), a bounded startup grace period before absence can terminate, or a longer confirmation time for this profile. Not changed without a decision; radar report cadence for a still person is unmeasured.
3. Whether `External` (reset button) and `USB`-controller resets should also be eligible. After flashing, a first boot is likely not a power-on reset: unplug and replug once.
4. Whether the production blue/green palette needs a standalone profile at all.

## Verification

`tests/contract.cpp` `standalonePolicy` (25 reconnects, reset classes, corrupt/invalid/old-version records, storage failure, no profile) and `standaloneStartupOrchestration` (real controller; no lux, unknown presence, STOP/discomfort/disable/fault/absence/late start/deadline, no restart after any ending for 3 000 ticks, ineligible resets, manual supersession, rejection); `tests/firmware-policy.test.mjs` source guards (Wi-Fi only via USB `enable`, boot branch records/pairs/adapts nothing). Hardware: **NOT RUN.**

## Amendment (Product Owner, 2026-12-09 23:12): continuous standalone guidance, brightness 96/255, green #60D99A

The five-minute deadline and the absence restriction of this ADR are **withdrawn for the standalone profile**. The cold USB power-on start (power-on reset class only, no restart, no recording, no Wi-Fi, no BLE) is unchanged and does not depend on radar presence. The profile is now continuous (`Config::continuous`): it ends only on STOP, discomfort, a critical fault or a clock fault, never on absence, missing physiological data or unreliable acquisition. White = unavailable or unreliable acquisition, soft green = reliable; the colour recovers automatically and the respiratory phase is never restarted by an acquisition change. White fixed guidance repeats the existing open-loop 1:1 -> 2:3 -> 1:1 timing program (default 6/6 cycles, cycle-boundary transitions) at the unchanged 12/min. No physiological adaptation; the adaptive lock is unchanged. Timed manual and research sessions keep their duration and absence behaviour. Where earlier text in this document says otherwise (300 s deadline, absence end), this amendment prevails. The dashboard shows "Continuous" instead of a countdown. Physical acceptance NOT RUN.

**Default pace (Product Owner, 2026-12-09 23:21).** The standalone default pace is 6 breaths/min (`BS_STANDALONE_PACE=6`, `standalone::Profile::pace`); the former 12/min was an engineering test setting. 1:1 = 5 s inhalation + 5 s exhalation, 2:3 = 4 s + 6 s. Adult resonance-frequency breathing typically falls within 4.5-6.5 breaths/min; 6/min is a reasonable experimental default, not a universally optimal or clinically validated prescription. The pace stays configurable (6-30); the repeating gradual ratio transitions, continuous operation and the adaptive lock are unchanged. Earlier "12/min" statements in this ADR read 6/min.
