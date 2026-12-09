# Adaptive controller
Normative behavior, numerical defaults below proposed for simulation only. Hardware adaptive_enabled=false until H0/G1, accessible stop and reviewed protocol. Consent and explicit session start mandatory; authorized manual/fallback pace chosen by user, no universal clinical rate. Session default 5 min for normal prototype; 10 min evaluation protocol separate. No automatic start from HR/RR or presence.

## State machine / priority
STOP (user stop/discomfort, timeout, confirmed absence, watchdog/fatal fault) > session authorization > sensing quality > control. Stop immediately dark, clear consent, no auto resume. IDLE at boot. OBSERVE no LED, collect baseline. MANUAL fixed comfortable user-chosen pace, blue. ACQUIRE/ADAPT green only once valid respiratory rate AND phase and synchronization confirmed. HOLD green only while validated phase-lock; otherwise blue fixed pace. FALLBACK blue when signal invalid/stale/unknown during active authorized session, continue radar search and LED uninterrupted at last explicitly accepted comfortable guide pace (if none, configured fallback). No further slowing. RECOVER blue until valid stable and phase aligned, then crossfade green. FADE on planned completion optional, followed by AUTONOMOUS observation LED off; absolute session deadline and stop override fade. Confirmed absence ends session; temporary missing measurement does not. If no authorized fallback pace, do not start guidance. Fatal hardware failure distinct from signal dropout.

## Control math
R = median measured breaths/min over valid cycle window; G = guide rate; E=abs(R-G). P = 60/G seconds, Ti=qP, Te=(1-q)P. q=.5 default, optional reviewed q=.4 (2:3), no hold or forced depth. Config includes target G_target, lower/upper bounds, max step, dwell, rate tolerance, phase tolerance, quality and recovery thresholds, duration, fallback, consent and protocol version. Validate finite positive values, bounds, duration, no target below lower bound. Refuse invalid config. No target HR. Start guide near observed spontaneous rate only within reviewed bounds and user comfort; if outside bounds do not force abrupt change, HOLD/manual or end. Initial phase acquisition follows validated breathing phase; independent guide oscillator thereafter; do not chase each breath.
At cycle boundaries, if R and phase valid, user explicitly confirmed comfort for current stage, stable E<=tolerance for dwell, phase error within bound, G>G_target and previous pace tolerated, set G_next=max(G_target,G_min,G-step). Otherwise HOLD. No continuing decrease after target, plateau or absent comfort. Do not accelerate to chase non-adherence. If user prefers previous comfortable pace, return smoothly or stop. Comfort cannot be inferred from HR or compliance; if confirmation not available, no further decrease. Step at boundary, slew frequency/phase continuously, never jump or reverse abruptly. Phase error wrap(theta_breath-theta_guide) in [-pi,pi]; bounded correction only during reliable acquisition/recovery, no instantaneous phase reset. If phase lock unattainable use blue fixed guide. Stop on any explicit discomfort; no physiological inference of safety.

Simulation candidate constants: target 12/min, initial fallback 12/min only if selected, bounds 6–30/min, step 0.5/min per >=30s stable dwell, E<=1/min, phase error <= pi/4, quality bad for 2s triggers fallback (invalid input freezes adaptation immediately), recovery >=3 valid cycles and 10s, phase slew <=0.1 cycle/cycle, color fade 2s, normal fade 10s, stop target <=250ms. These are synthetic engineering test settings, not approved human protocol. No automatic progression to 6/min. Configurable after G1 and safety review. All state transitions log reason, timestamp, previous/new values, protocol, quality. HR and HRV observational only. Individual resonance research deferred.

## Visual companion
```mermaid
flowchart TD
 I["Idle / observe: LED off"] -->|Explicit start| A["Manual / acquire: blue"]
 A -->|Valid phase lock, adaptive authorized| G["Adapt / hold: green"]
 G -->|Invalid or stale signal| F["Fallback: blue, last accepted pace"]
 A -->|Signal unreliable| F
 F -->|Stable valid cycles| R["Recover: blue, bounded phase correction"]
 R -->|Valid phase lock| G
 R -->|Signal lost| F
 G -->|Step conditions not met| G
 S["STOP: LED off, no auto restart"]
 I -.-> S
 A -.-> S
 G -.-> S
 F -.-> S
 R -.-> S
 classDef blue fill:#e0eefb,stroke:#487ca1,color:#183b55
 classDef green fill:#e2f2e8,stroke:#42866d,color:#214f3b
 classDef stop fill:#fce8e6,stroke:#b25450,color:#692a28
 class A,F,R blue
 class G green
 class S stop
```
The diagram is informative; this specification governs the controller.

## Proposed future timing research (informative only)
[Adaptive exhalation research controller](ADAPTIVE_EXHALATION_RESEARCH.md) describes quality-gated changes from individual reference and consent-based smooth timing transitions, with explicit return/autonomy. Existing C1 static q, HR observational-only policy and safety gates remain binding. No automatic anxiety inference or new behavior authorized.

## Proposed robust measurement interface (informative)

The [robust estimation research contract](SIGNAL_PROCESSING.md#robust-estimation-research-contract) separates measurement conditioning from guide control. A conditioned vendor value, independent waveform frequency, estimated phase, and guide rate are different quantities. No candidate median, Hampel, autocorrelation or spectral result automatically becomes a validated controller input. Agreement, stable measurements or low RR are not evidence of calm or comfort. A persistent physiological change is not permission to start/restart a session. Until independent G1 evidence and reviewed changes, keep all current controller gates, physical adaptation lock, authorized guide bounds, STOP priority, unknown-versus-absence semantics and existing fallback behavior. This companion does not change the binding state machine, palette or numerical defaults.

