# C1.4 LED rendering: hardware-grounded implementation brief

Status: proposed engineering design and bench validation; not measured optical safety or a physical adaptive unlock. Issue [#20](https://github.com/solimena/breathe-sense/issues/20). Existing normative safety, consent, physical color and auto-start policies remain binding until explicitly reviewed.

## Verified target

| Item | Target |
|---|---|
| Kit | Seeed MR60BHA2, SKU 114993387; XIAO ESP32-C6 |
| LED | One WS2812, GPIO1, GRB wire order, 8-bit channels |
| Factory reference | ESPHome 3.6, RMT LED strip |
| Ambient | BH1750, I2C 0x23, SDA22/SCL23; 1 s update |
| Radar | UART RX17/TX16, 115200, 8N1 |
| Power | USB 5 V; exact board/LED revision to verify |
| Current stack | pioarduino 55.03.39, Arduino-ESP32 3.3.9, ESP-IDF 5.5.4; see platformio.ini and C1 evidence |

Sources: [Seeed kit wiki](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/), [factory YAML pinned at 45a50c8](https://github.com/Seeed-Studio/xiao-esphome-projects/blob/45a50c834eb06f60a0da53c6c27fc55bf84a577f/projects/seeedstudio-mr60bha2-kit/seeedstudio-mr60bha2-kit.yaml), [Arduino RGB driver 3.3.9](https://github.com/espressif/arduino-esp32/blob/3.3.9/cores/esp32/esp32-hal-rgb-led.c), [Arduino RMT API](https://docs.espressif.com/projects/arduino-esp32/en/latest/libraries/rmt.html). See [hardware runbook](../C1_HARDWARE.md). The factory config does not establish the internal PWM frequency, optical output, diffuser properties or actual installed LED revision.

The pinned rgbLedWrite delegates to rgbLedWriteOrdered, uses 24 RMT symbols and initializes at 10 MHz; its transmission calls rmtWrite with RMT_WAIT_FOR_EVER. Do not assume it is nonblocking, or that the BSP default color order is correct on GPIO1. Use explicit GRB when applicable and verify the actual wire order. Data timing, renderer cadence and internal LED PWM are independent. Do not use ESP32 LEDC PWM directly on a WS2812 data pin. Check the pinned driver API, resource ownership and error handling before choosing the transport.

## Proposed implementation contract

```mermaid
flowchart TD
 A["50 Hz shared controller: authorization, pace, phase, safety"] --> B["Coherent timestamped render snapshot"]
 C["BH1750 at 1 Hz"] --> D["Filtered ambient cap"]
 D --> B
 B --> E["Single-writer renderer: benchmark 50, 100, 200 Hz"]
 E --> F["Continuous envelope, bounded amplitude, calibrated mapping"]
 F --> G["8-bit GRB quantization and bounded RMT transport"]
 G --> H["Existing WS2812"]
 S["STOP / termination / fault"] --> I["Invalidate snapshot generation; priority dark"]
 I --> G
```

The following C++-like interface is illustrative, not a drop-in patch or a second controller. Adapt it to the current actual core, transport and synchronization primitives. Do not extrapolate across a phase/ratio discontinuity. Preserve existing state semantics and test parity.

```cpp
struct RenderSnapshot {
    uint64_t generation;
    uint64_t time_us;
    double phase_rad, pace_per_min, inhale_fraction;
    double ambient_cap, comfort_ceiling, startup_gain;
    bool active;
};
// Pure math shared across host, WASM and firmware:
double envelope(double phase_rad, double inhale_fraction);
// Hardware renderer: sole owner of the LED transport.
// Snapshot read must be coherent; STOP invalidates prior generation.
// Evaluate within bounded fresh timestamp interval only.
// Clamp amplitude to min(ambient cap, comfort ceiling).
// Apply perceptual mapping and quantize once, at transport boundary.
// If unauthorized, stale, terminated or faulted: prioritize RGB(0,0,0).
```

Benchmark 50/100/200 Hz on the target; select the lowest rate achieving measurable improvement, with a 200 Hz candidate (5 ms). Do not mandate a faster scheduler if quantization or transport dominates. Maintain 50 Hz controller timing; inspect phase math, elapsed-time interpolation, FreeRTOS tick granularity and timer scheduling. Use monotonic time, not increments assuming exact wake cadence. One hardware writer; bounded sends, no unbounded queued RGB frames; use latest-wins snapshots and generation invalidation, priority darkness, test delayed/in-flight writes and watchdog. Investigate existing bounded RMT API or a compatible transport before replacement; record timing and errors. If transport failure prevents a dark command, do not claim software can guarantee darkness; document unplug as independent physical stop and investigate reset behavior.

Retain cosine rise/fall, gamma mapping evaluated rather than blindly applied, smooth startup gain, bounded ambient adaptation and independent conservative comfort ceiling. Distinguish requested floating-point amplitude, actual RGB bytes, and measured optical output. Do not use temporal dithering by default. Color reference #8FD9AA is sRGB, not a calibrated drive value; constant green in preview and isolated bench mode only until physical palette policy reviewed. No increase to the current maximum ceiling, no arbitrary minimum brightness to conceal steps.

## Quantization example (synthetic arithmetic, not optics)

At a digital scale of 5%, direct scaling of RGB(143,217,170) with nearest-integer rounding produces peak RGB(7,11,9). The green channel has only 12 possible integer codes from dark to peak; updating faster cannot add codes. This is an illustrative scale calculation, not a selected physical cap. Compare distinct codes, dark plateaus, maximum step, hue deviation, cadence and jitter at multiple caps and rates. Report actual results rather than promising invisible steps.

## Verification and documentation

Use deterministic native/WASM tests, browser reduced-motion and accelerated modes, target compile, tests of stop during output, stale generations, clock jitter, fallback, startup and lux failures; verify no regression of physiological control, telemetry or consent. Hardware pending: identify part revision, check driver/bus behavior under concurrent radar, BLE, Wi-Fi and storage; measure emitted modulation, glare and afterimage complaints without deliberately provoking discomfort. Assess enclosure diffuser and indirect visibility before considering a passive change. BH1750 is not an optical safety instrument.

[CIE temporal light modulation measurement guidance](https://www.cie.co.at/publications/guidance-measurement-temporal-light-modulation-light-sources-and-lighting-systems) and [US DOE flicker research](https://www.energy.gov/cmei/ssl/flicker-research) give measurement context; not proof of compliance. See [color evidence and product direction](POWER_ON_GREEN_GUIDANCE.md). Issue #20 implementation must update README, UX/hardware docs, validation/runbook and actual firmware behavior as appropriate, separating proposed, tested and pending. No clinical claims, auto-start authorization or physical adaptive unlock. 

## Amendment (proposed, ADR-006): transport, ceiling and bench palette

- **Single-writer renderer.** The 50 Hz controller publishes a latest-wins `led::Snapshot`; one renderer task is the only LED writer, uses `esp_timer` monotonic time and evaluates the envelope continuously from the snapshot (max age 120 ms). The shared `led::Transport` checks a terminated-generation counter before evaluation, immediately before the send and after it; STOP invalidates the generation and notifies the renderer at once. Wire encoding is the explicit GRB encoder in `core/led.hpp`, pinned by a host test to the pinned driver's order and timing, transmitted with `rmtWrite` and a 4 ms timeout (the vendor `rgbLedWriteOrdered` waits forever). Failures are counted and retried, three in a row fault the session, the task watchdog is the dark fallback. A termination between the last check and the send cannot recall that one frame; it is followed by a dark frame and counted. Not measured.
- **Rate.** Renderer rate is selectable (serial `led50`/`led100`/`led200`, idle only); `ledbench` writes dark frames for 5 s at each rate and prints write time, wake lateness and overruns. Results are pending hardware.
- **Ceiling and quantization.** Conservative independently bounded ceiling (default 10 gray-code, candidate), joint monotone 8-candidate quantizer with a hard post-quantization luminance bound, no temporal dithering by default. These apply to the production palette's brightness as well; only the bench palette changes hue logic. See ADR-006 for the table and limits.
- **Palette.** Bench green/white as in ADR-006; production colours unchanged.

## Amendment (proposed, ADR-006): hue-preserving quantization and experimental default palette

The quantizer admits only exact black or a triplet within 6° (RGB-space angle, candidate) of the palette colour, so no red, blue-only or other off-palette code is transmitted; luminance stays monotone and below the ceiling. Consequence: longer dark plateau and a larger first lit step at low ceilings (table in ADR-006). The device default is the soft white / soft green palette for authorized experimental sessions; legacy production colours require `palette=production`. Physical appearance is NOT RUN.

## Always-lit guidance and temporal dithering (owner-approved requirement, ADR-006 Amendment 3)

During active guidance the bench renderer never emits RGB(0,0,0): the target is `max(1 code, top·(m + (1 − m)·gain·E^0.75))`, `m` = 10 % of the permitted peak by default (configurable), capped at `top`. STOP, termination, faults, stale or inactive snapshots, baseline/post stages remain exactly dark; the snapshot-staleness bound (120 ms) is unchanged and is reported as a dark cause. A first-order accumulator in the single-writer renderer distributes the fractional part between adjacent codes (default on, switchable), identical on all channels of white. Frames carry a `DarkCause`; `DarkLog` records dark frames and intervals while a session is authorized. The legacy production palette keeps its hue-preserving quantizer and does not meet the always-lit requirement. Measured properties are mathematical only; optical, flicker and colour acceptance on the onboard LED are NOT RUN.
