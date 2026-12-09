# BreatheSense C1 hardware runbook

> **Installing a precompiled firmware on a Mac?** Follow the [macOS quick start](hardware/MACOS_QUICK_START.md). **Building from source?** See the [local development guide](development/LOCAL_DEVELOPMENT.md).

C1 targets Seeed kit SKU 114993387 with the XIAO ESP32-C6, MR60BHA2 radar, one onboard WS2812 GRB and BH1750. Verify the exact kit label and PCB revisions before applying this pin map. This is a technical research prototype. Physical adaptation is disabled in the firmware and cannot be enabled by the dashboard. Complete the stop checks before any voluntary test with a participant.

| Peripheral | Pins and setup |
|---|---|
| Radar UART | XIAO RX GPIO17, TX GPIO16, 115200 8N1 |
| WS2812 GRB | GPIO1, one LED |
| BH1750 | I²C SDA GPIO22, SCL GPIO23, address 0x23 |
| Power and service | USB-C 5 V according to the manufacturer specifications |
| Radio antenna path | Onboard antenna through the XIAO Arduino board variant |

Pin and protocol references

- [Seeed kit wiki](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/) and [XIAO ESP32-C6 setup](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/).
- [Seeed canonical ESPHome kit YAML v3.6 at 45a50c8](https://github.com/Seeed-Studio/xiao-esphome-projects/blob/45a50c834eb06f60a0da53c6c27fc55bf84a577f/projects/seeedstudio-mr60bha2-kit/seeedstudio-mr60bha2-kit.yaml).
- [Seeed documented factory web installer](https://wiki.seeedstudio.com/ha_with_mr60bha2/) and [installer manifest v3.5](https://limengdu.github.io/MR60BHA2_ESPHome_external_components/firmware/seeedstudio-mr60bha2-kit.manifest.json). The installed version can differ from the web installer.
- [Seeed MIT Arduino UART reference at ade050c](https://github.com/Seeed-Projects/Seeed-mmWave-library/tree/ade050c62f874c214fe83ebb586d723c46b03226) and [ESPHome component at 1c59db6](https://github.com/limengdu/MR60BHA2_ESPHome_external_components/tree/1c59db64eedbe5e7d0bfedebfc32a5de139ca92d). The C1 decoder independently implements the checksummed frame format with fixed buffers and length checks. Phase field orientation, units and sample cadence remain open for G1.

## Back up the original flash

1. Photograph PCB/radar labels, record factory version where available, and check that the device is the documented 4 MiB kit. Use a data-capable USB cable. Keep any real capture or backup off Git and CI.
2. Use the pinned esptool through uv as in the [macOS quick start](hardware/MACOS_QUICK_START.md) (no global `pip install`, which macOS rejects as externally managed). Define once: `esptool() { uvx --python 3.13 --with "cryptography==48.0.1" --no-build-package cryptography --from esptool==5.3.0 esptool "$@"; }`. The commands below then use `esptool`. Close the serial monitor. If USB does not enter download mode automatically, hold BOOT while connecting USB or while pressing and releasing RESET, then release BOOT. Identify the port afresh after each mode change. Use `/dev/ttyACM0` below as an example only.
3. Read the flash ID, then take two complete copies. The backup may contain Wi-Fi credentials. Restrict permissions and store it privately. If the copies fail verification, resolve the backup before proceeding.

```sh
PORT=/dev/ttyACM0
umask 077
esptool --chip esp32c6 --port "$PORT" flash-id
esptool --chip esp32c6 --port "$PORT" --after no-reset read-flash 0x0 0x400000 seeed-original.bin
esptool --chip esp32c6 --port "$PORT" read-flash 0x0 0x400000 seeed-original-check.bin
cmp seeed-original.bin seeed-original-check.bin
sha256sum seeed-original.bin > seeed-original.sha256
```

## Install C1

Use the `breathesense-xiao-esp32c6` CI bundle for the desired PR commit. The four files form one versioned set. An initial install replaces the factory flash layout and initializes the C1 LittleFS image. Reflashing the LittleFS image also replaces local session history. Export sessions first when upgrading.

```sh
shasum -a 256 -c SHA256SUMS   # on Linux: sha256sum -c SHA256SUMS
esptool --chip esp32c6 --port "$PORT" write-flash \
  0x0000 bootloader.bin 0x8000 partitions.bin \
  0x10000 firmware.bin 0x2a0000 littlefs.bin
```

The factory app region is `0x10000–0x29ffff` (2,686,976 bytes). The LittleFS region is `0x2a0000–0x3fffff` (1,441,792 bytes). Use USB reset if the kit stays in download mode. Open a 115200 baud USB serial terminal with newline sending. The LED must be dark and the access point absent. Type `enable` to explicitly activate an isolated WPA access point which accepts one client. Connect an iPhone or PC to the displayed SSID, stay connected if prompted about lack of internet, and open `http://192.168.4.1`. Enter the separate access code from USB. Keep the serial console private. Credentials are generated anew on activation after reset. The WPA-protected AP is the C1 deployment path. LAN mode and TLS are deferred.

## Boot and STOP check

With a stable empty bench setup, confirm LED off on power-on and reset. On a synthetic/bench-only run, select a comfortable test pace and authorize the session. Verify the guidance colours under normal sensing and radar signal loss: one palette only, soft white `#FFFFFF` while acquiring and soft green `#60D99A` once acquired (the two constants in `core/led.hpp`). Stop through the dashboard, over USB serial with `stop`, and by disconnecting USB power. Use a common timebase or video with interval resolution sufficient to measure accepted software STOP to LED dark. Include HTTP traffic, BLE activity, and LittleFS writes. Record all tries and the worst case. Deadline, reset, power return and confirmed absence must leave the LED dark and require new authorization, except for the one-shot standalone start described below, which is separately armed. After stop verification, voluntary manual use follows the [prototype user guide](product/USER_GUIDE.md). Select an external heart sensor only with its participant’s authorization.

## Restore Seeed

Prefer the verified same-device full image from the H0 backup. Check its SHA-256 and use USB download mode. Perform these destructive commands only for an intentional restore. `verify-flash` checks the data against the saved image.

```sh
sha256sum -c seeed-original.sha256
esptool --chip esp32c6 --port "$PORT" --after no-reset erase-flash
esptool --chip esp32c6 --port "$PORT" --after no-reset write-flash 0x0 seeed-original.bin
esptool --chip esp32c6 --port "$PORT" verify-flash 0x0 seeed-original.bin
```

Reset the device and confirm the original USB log, AP or configured factory behavior, UART readings and RGB/lux functions. If the backup is unusable, use Seeed’s web installer for the exact kit in desktop Chrome or Edge with USB access. The currently inspected installer identifies its ESP32-C6 factory image as v3.5. It cannot restore the owner’s original settings. The procedures here write only the XIAO flash. Leave the radar module firmware in its original state.

## Field evidence

- **H0** Record part numbers, revisions, XIAO flash ID, factory backup digest, restore result, radar revision if reported, observed RF switch and pin behavior, idle/start, LED brightness at several lux levels, held USB disconnect and power-bank auto-off.
- **G1** Agree on the acquisition protocol and thresholds before recording. Use an independently referenced respiratory belt or validated timing reference for phase, a manual reference for rate only if needed, and an independent cardiac comparator for HR. Reference instruments are validation equipment outside the kit. Start at about 0.8–1 m facing the chest. Test supine and seated rest, orientation, distance, motion, empty scene, adjacent room and multiple targets. Record cadence, latency, timestamp offset, rate MAE/bias and Bland–Altman limits, median absolute phase error, valid coverage, dropouts and failure rates by condition. Proposed pre-collection thresholds are RR MAE ≤2/min, phase median absolute error ≤π/4, coverage ≥90% in intended stationary conditions and radar HR MAE ≤5 bpm if evaluated.
- **G2** Run 30 minutes of radar, BLE, Wi-Fi and LED together. Measure worst accepted STOP latency ≤250 ms, heap watermark, firmware/LittleFS use, power, thermals, lux feedback, brownout/reset, slow-client effects and real BLE HRS compatibility. Check authentication, export and deletion over the actual AP. Treat Watch via HeartCast, contact flags and RR availability as source-specific physical checks. A browser mock provides interface evidence only.
- **G3** Follow the separate [validation plan](validation/VALIDATION_PLAN.md) for a reviewed comparative benefit study. There are no human measurements in this delivery.

Preserve the physical adaptive lock until H0/G1, verified stop and owner approval of a protocol. Record all decision and risk evidence using the [validation plan](validation/VALIDATION_PLAN.md). Application deletion removes the session and its sidecars from LittleFS. Browser copies and exported files require separate deletion. Wear leveling prevents a guarantee of forensic erasure.

## Experimental optical profile (ADR-006 Amendment 5, owner testing)

There is **one guidance palette** (Amendment 5): soft white `#FFFFFF` while the signal is uncertain or acquiring, soft green `#60D99A` when acquisition is reliable. Both are the constants `guidanceWhite` and `guidanceGreen` in `core/led.hpp`; to change a colour edit that one line and rebuild (renderer, controller, dashboard preview and optical tests all follow). The obsolete blue/green production palette no longer exists; a legacy `palette` argument in an old client request is ignored. The dashboard has no palette selector and shows the two colours reported by the firmware.

A manual session is authorized through the dashboard as usual and nothing starts on its own, except for the one-shot standalone start below. Expect: white `(n,n,n)` while acquiring or uncertain, soft green (the ladder of `#60D99A`, e.g. (25,34,28) at the top of the 32-level default in a dark room) when the dashboard shows an acquired signal, the colour changing only at a cycle boundary (no crossfade, **no black frame**), intensity following the guide envelope and **exact RGB (0,0,0) at the end of every exhalation**. There is no always-lit minimum and no default dithering. Laboratory-only options (brightness floor 2–50 %, temporal dithering A/B) remain off unless explicitly set.

**Brightness calibration (comfort NOT validated).** Brightness is a fixed ceiling (gray-equivalent code, default 96, range 4–255; ADR-006 Amendments 6–7), unaffected by ambient light. Earlier P16/P32/P64 profiles (ceiling 20/40/80 with a dark-room fraction) are historical comparisons in `docs/assets/led-profiles.svg`. The dashboard start form has a collapsible *LED brightness calibration* section with the fixed *brightness ceiling* (4–255, default 96); ambient light does not change it (Amendment 7). Procedure with the smoked diffuser: for each ceiling (for example 40, 77 and 96) start a session in a dark room and at room light, film at ≥ 60 fps, and record whether the cue is smooth, whether the peak is comfortable, and whether steps or flicker are visible. Do not raise the ceiling beyond what is comfortable; a physical comfort result is the owner's to record.

**Timing measurement.** In the dashboard open *Technical details → LED diagnostics*: it lists the renderer and control intervals (frequency, p50/p95/p99/max, missed deadlines) separately for the first 15 s after power-on, steady state, the first 3 s after Wi-Fi activation and dashboard activity, with the worst gap and the activity flags present when it occurred. Compare the *startup* and *steady* rows to decide whether the earlier 166 ms control gap and ~170 ms renderer jitter belong to startup or to steady operation. These are firmware software timings; none has been measured on hardware by the author (**NOT RUN**).

### Standalone USB start (ADR-007; recurring owner-operated bench profile; NOT physically validated)

**Ordinary use needs no computer.** After flashing, **unplug USB and plug it in again** (the first boot after a flash is probably a watchdog/USB reset class, which is deliberately not eligible). From then on, every deliberate USB power-on starts the bounded fixed-guidance bench session by itself: 6 breaths/min (1:1 = 5 s + 5 s, 2:3 = 4 s + 6 s), white / soft-green guidance, default comfort ceiling 96 (experimental, smoked diffuser) with ambient cap, no time limit (continuous), no recording, BLE or Wi-Fi. Wi-Fi exists only after `enable` over USB.

- **What you should see:** LED dark at power-on, the first rise within about three seconds of a healthy cold start (software figure: ≈ 1 s after the first control tick; **hardware timing NOT RUN, record it with a phone video**), then smooth breathing that returns to zero at the end of every exhalation. White while the signal is unacquired or degraded, green once acquisition is reliable (acquisition quality only; adaptive guidance is locked). After five minutes, STOP, discomfort, confirmed absence or a fault the light turns off and stays off until USB is reconnected.
- **Reset classes:** only a power-on reset starts a session. Software reset, watchdog, brownout, panic, external (reset button), deep sleep and unknown resets never do. `standalone` over USB prints the reset class, boot reason and start outcome; the dashboard shows the same in plain words.
- **Policy control (optional, USB 115200):** `standalone` (status), `standalone off` (persistent disable, also cancels a pending start), `standalone on 6` (persistent enable at a pace 6–30), `standalone default` (back to the built-in profile). Dashboard: *Standalone USB start* section.
- **Corrupt policy:** a readable but invalid record fails closed (dark, reported as `persisted policy corrupt`); `standalone default` or `standalone on 6` repairs it. An unreadable store does not block a start.
- **Absence:** if the radar reports "no human" for 2 s (and no "present" report follows) the session ends. If you plug the device in and sit down afterwards the first seconds may end the session; sit in view first, or reconnect. This rule is NOT weakened; the owner decision on a startup grace is open (ADR-007).
- **Power restoration:** a cold power restoration is indistinguishable from a deliberate reconnection. Do not leave the device on a switched or unattended supply. Unplugging USB is the physical stop.

#### Physical startup and STOP checklist (all NOT RUN; do not mark passed without the observation)

1. Cold plug-in ×10: LED dark → breathing starts each time; record time to first visible rise.
2. Unplug/replug ×10, including a power bank: same result; no computer, no Wi-Fi.
3. Reset button, a software reset, brownout (brief supply dip) and a deliberate watchdog test: **no** session starts.
4. USB `stop` / dashboard STOP / discomfort: dark immediately and no restart while plugged in (wait ≥ 6 minutes).
5. Continuous standalone (ADR-007 amendment): no time limit; keeps running through absence and signal loss (white, then soft green again on recovery) and ends only on STOP, discomfort or a critical fault; reason shown in *Last termination*; no restart.
6. Stand away from the radar after the start: session ends after ≈ 2 s of explicit absence; record the *Last termination* context.
7. Cover the BH1750 / disconnect it: session still starts (conservative brightness), lux reported as unavailable.
8. Optional: `standalone off`, unplug/replug → dark; `standalone default` → starts again.
9. Wi-Fi network list shows no BreatheSense AP and no BLE advertising during standalone operation.

### Breathing-light acceptance (ADR-006 Amendment 4; all NOT RUN)

Use dark-room and bright-room conditions, ceilings 20, 40 and 80, 12/min 1:1, 6/min 1:1 and 2:3. Film at ≥ 60 fps. Check: smooth rise and fall; zero at the end of every exhalation; next rise starts immediately (no hold); one peak per cycle; no extra pulse in the first cycle or at a colour change; white and green fidelity unchanged; no flicker. Then A/B on the **same pace and ceiling**: start form *laboratory floor* 10 % and *dithering* on/off; renderer `led50`/`led100`/`led200`. Record which is preferred and why. Report the dark-room staircase honestly (32 white / 34 green codes at P32); do not raise the ceiling to hide it. Compare with the replay in `docs/assets/led-curves.svg`.

Renderer benchmark (idle device, USB serial 115200): `ledbench`; `led50`, `led100`, `led200` select the renderer rate (inactive only). Capture the printed lines and the dashboard fields `render_failures`, `render_overruns`, `render_max_jitter_us`, `render_max_write_us` and the *Software load* panel.

### Reading the diagnostics after an unexpected stop

The dashboard section *Session and LED diagnostics* stays populated after the LED stops (until the next start). **Timed manual sessions default to 300 s (5 min)** (a stop near that time with *Deadline reached* is expected; the remaining time is shown while they run). **Standalone USB sessions are continuous** (dashboard: *Continuous*) and end only on STOP, discomfort or a critical fault. For any other stop read *Last termination*: *Confirmed absence* shows the presence state and report age; *Fatal fault* names the cause (flag or renderer heartbeat older than 250 ms); *Clock fault* shows the control-loop gap (limit 500 ms). Darkness at the end of exhalation and quantization plateaus are listed as *expected dark frames*; only stale snapshots, invalid input and a zero cap are *unexpected dark intervals*. Reset class and boot outcome of the current boot are shown in the standalone line. Paste the *Last termination* text, the unexpected-dark counters and `power` (USB) into the issue.

### Thermal and power measurement runbook (physical; NOT RUN — no thermal or electrical result is claimed)

Vendor reference only (Seeed wiki): 5 V / 1 A input; 0.5 W standby, 0.8 W active, 1.4 W with Grove relay. These are not measurements of this firmware. Hardware: same kit, same USB supply, same room, same enclosure, no other change. Instruments: inline USB power meter (V, A, W, logging if possible), a contact thermocouple or IR thermometer for the enclosure surface (state emissivity/placement), room thermometer, stopwatch. The ESP32-C6 die temperature (`power` over USB, dashboard *Software load*, via `temperatureRead()`) is **not** enclosure, radar or touch temperature.

| Condition | Firmware / setup |
|---|---|
| A | USB powered, idle (no session; standalone disabled with `standalone off`) |
| B | Standalone fixed guidance, Wi-Fi/BLE off — **previous build** (6865f2f artifact, for the baseline) |
| C | Standalone fixed guidance after power optimization — this build |
| D | Dashboard enabled (`enable`), no client connected |
| E | Dashboard actively connected (events/diag polling) |
| F | BLE active (heart-rate sensor connected), if applicable |
| G | Vendor firmware reference — only after a verified backup and tested restore (see above) |

For each: record USB voltage and current at 1 Hz for 30 min (peak and steady state), total power, room temperature, enclosure surface temperature every 2 min until it settles, die temperature, and the firmware's `power` line at start and end. Optional lab comparison C vs C-80: `cpu80` over USB while idle (not persisted; default stays 160 MHz). Do not conclude that heat is resolved until A–F are compared on hardware; the radar module is expected to dominate (vendor active 0.8 W vs standby 0.5 W) and the firmware has no control over it.
