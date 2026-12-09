# BreatheSense C1 hardware runbook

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
2. Install the official flashing utility locally with `python -m pip install esptool==5.3.0`. Close the serial monitor. If USB does not enter download mode automatically, hold BOOT while connecting USB or while pressing and releasing RESET, then release BOOT. Identify the port afresh after each mode change. Use `/dev/ttyACM0` below as an example only.
3. Read the flash ID, then take two complete copies. The backup may contain Wi-Fi credentials. Restrict permissions and store it privately. If the copies fail verification, resolve the backup before proceeding.

```sh
PORT=/dev/ttyACM0
umask 077
python -m esptool --chip esp32c6 --port "$PORT" flash-id
python -m esptool --chip esp32c6 --port "$PORT" --after no-reset read-flash 0x0 0x400000 seeed-original.bin
python -m esptool --chip esp32c6 --port "$PORT" read-flash 0x0 0x400000 seeed-original-check.bin
cmp seeed-original.bin seeed-original-check.bin
sha256sum seeed-original.bin > seeed-original.sha256
```

## Install C1

Use the `breathesense-xiao-esp32c6` CI bundle for the desired PR commit. The four files form one versioned set. An initial install replaces the factory flash layout and initializes the C1 LittleFS image. Reflashing the LittleFS image also replaces local session history. Export sessions first when upgrading.

```sh
sha256sum -c SHA256SUMS
python -m esptool --chip esp32c6 --port "$PORT" write-flash \
  0x0000 bootloader.bin 0x8000 partitions.bin \
  0x10000 firmware.bin 0x2a0000 littlefs.bin
```

The factory app region is `0x10000–0x29ffff` (2,686,976 bytes). The LittleFS region is `0x2a0000–0x3fffff` (1,441,792 bytes). Use USB reset if the kit stays in download mode. Open a 115200 baud USB serial terminal with newline sending. The LED must be dark and the access point absent. Type `enable` to explicitly activate an isolated WPA access point which accepts one client. Connect an iPhone or PC to the displayed SSID, stay connected if prompted about lack of internet, and open `http://192.168.4.1`. Enter the separate access code from USB. Keep the serial console private. Credentials are generated anew on activation after reset. The WPA-protected AP is the C1 deployment path. LAN mode and TLS are deferred.

## Boot and STOP check

With a stable empty bench setup, confirm LED off on power-on and reset. On a synthetic/bench-only run, select a comfortable test pace and authorize the session. Verify the active palette under normal sensing and radar signal loss: the experimental default is neutral white while acquiring and pure green once acquired (the legacy blue/green palette only on explicit request). Stop through the dashboard, over USB serial with `stop`, and by disconnecting USB power. Use a common timebase or video with interval resolution sufficient to measure accepted software STOP to LED dark. Include HTTP traffic, BLE activity, and LittleFS writes. Record all tries and the worst case. Deadline, reset, power return and confirmed absence must leave the LED dark and require new authorization, except for the one-shot standalone start described below, which is separately armed. After stop verification, voluntary manual use follows the [prototype user guide](product/USER_GUIDE.md). Select an external heart sensor only with its participant’s authorization.

## Restore Seeed

Prefer the verified same-device full image from the H0 backup. Check its SHA-256 and use USB download mode. Perform these destructive commands only for an intentional restore. `verify-flash` checks the data against the saved image.

```sh
sha256sum -c seeed-original.sha256
python -m esptool --chip esp32c6 --port "$PORT" --after no-reset erase-flash
python -m esptool --chip esp32c6 --port "$PORT" --after no-reset write-flash 0x0 seeed-original.bin
python -m esptool --chip esp32c6 --port "$PORT" verify-flash 0x0 seeed-original.bin
```

Reset the device and confirm the original USB log, AP or configured factory behavior, UART readings and RGB/lux functions. If the backup is unusable, use Seeed’s web installer for the exact kit in desktop Chrome or Edge with USB access. The currently inspected installer identifies its ESP32-C6 factory image as v3.5. It cannot restore the owner’s original settings. The procedures here write only the XIAO flash. Leave the radar module firmware in its original state.

## Field evidence

- **H0** Record part numbers, revisions, XIAO flash ID, factory backup digest, restore result, radar revision if reported, observed RF switch and pin behavior, idle/start, LED brightness at several lux levels, held USB disconnect and power-bank auto-off.
- **G1** Agree on the acquisition protocol and thresholds before recording. Use an independently referenced respiratory belt or validated timing reference for phase, a manual reference for rate only if needed, and an independent cardiac comparator for HR. Reference instruments are validation equipment outside the kit. Start at about 0.8–1 m facing the chest. Test supine and seated rest, orientation, distance, motion, empty scene, adjacent room and multiple targets. Record cadence, latency, timestamp offset, rate MAE/bias and Bland–Altman limits, median absolute phase error, valid coverage, dropouts and failure rates by condition. Proposed pre-collection thresholds are RR MAE ≤2/min, phase median absolute error ≤π/4, coverage ≥90% in intended stationary conditions and radar HR MAE ≤5 bpm if evaluated.
- **G2** Run 30 minutes of radar, BLE, Wi-Fi and LED together. Measure worst accepted STOP latency ≤250 ms, heap watermark, firmware/LittleFS use, power, thermals, lux feedback, brownout/reset, slow-client effects and real BLE HRS compatibility. Check authentication, export and deletion over the actual AP. Treat Watch via HeartCast, contact flags and RR availability as source-specific physical checks. A browser mock provides interface evidence only.
- **G3** Follow the separate [validation plan](validation/VALIDATION_PLAN.md) for a reviewed comparative benefit study. There are no human measurements in this delivery.

Preserve the physical adaptive lock until H0/G1, verified stop and owner approval of a protocol. Record all decision and risk evidence using the [validation plan](validation/VALIDATION_PLAN.md). Application deletion removes the session and its sidecars from LittleFS. Browser copies and exported files require separate deletion. Wear leveling prevents a guarantee of forensic erasure.

## Experimental optical profile (ADR-006 proposed, owner testing)

The dashboard start form defaults to the **experimental white → green** palette; the legacy blue/green palette must be selected explicitly. The form shows "Next session will use …" and the live panel shows "Active session palette …" separately. Ceiling default 10, range 4–16. A manual session is authorized through the dashboard as usual and nothing starts on its own, except for the one-shot standalone start below. Expect: neutral white `(n,n,n)` while acquiring or uncertain, pure green `(0,n,0)` when the dashboard shows an acquired signal, the palette changing only at a cycle boundary (no crossfade, **no black frame**; after a quality loss white returns at the next cycle boundary, up to one period, about 10 s at 6/min, after the 4 s loss debounce), intensity following the guide envelope (cos^0.75) between a minimum and the unchanged peak. **The LED must never go fully off while a session is active** (owner-approved requirement, ADR-006 Amendment 3): the minimum is 10 % of the permitted peak and at least one code (form field *Minimum brightness*, 2–50 %), reached at each end-expiration; dark means STOP, end of session, a fault, or the baseline/post stage of a V0 protocol. Temporal dithering between adjacent codes is on by default (checkbox in the start form); for an A/B comparison run one session with it on and one with it off at the same pace, ceiling and room, and record which is smoother and whether any flicker is visible at the lowest levels (the modulation can be 5–20 Hz at the lowest fractions). Calibration: try minimums 5, 10, 15, 20 %. In a dark room the ceiling is reduced (about 30 % of the ceiling at 0 lux, nominal code 3 at the default ceiling, which is a legibility limit: see ADR-006 amendment 2 and its open low-code cases). Record observations: first-step visibility from zero, bluish white, glare at your viewing distance, lux readings with the LED dark versus lit (self-illumination), and worst-case STOP-to-dark with video. Try ceilings 6, 8, 10, 12.

### Standalone one-shot start (issue #23, owner policy review pending, NOT physically validated)

Wi-Fi stays off by default, including during and after a standalone start; the access point exists only after you type `enable` on USB serial. Nothing in the standalone path enables Wi-Fi, BLE pairing or recording.

1. Arm: enable the AP (`enable`), open the dashboard, expand **Standalone one-shot start**, enter an accepted fixed pace (6–30/min, no default), tick both the consent and the restoration-risk boxes, press **Arm next power-on**. The status line shows the armed pace. Disarm there, or over USB with `disarm` (`standalone` prints the status). Disarm also cancels a start that is still pending after boot.
2. Eligible boot: only a reset the ESP32-C6 reports as power-on is eligible (brownout, watchdog, software, panic, deep sleep, external and unknown resets are not, and leave the arm untouched). At such a boot the stored arm is read, validated, erased and read back as gone **before** the control tasks run. Any storage error, corrupt or version-mismatched record, build mismatch or unverified erase leaves the device dark.
3. Waiting for light: the consumed authorization is pending for at most 3 s after boot and needs a fresh, successful BH1750 reading (at most 2.5 s old). STOP, discomfort, `disarm`, a fault, confirmed absence, a manual start, or the deadline cancel it for good; a later reading never starts it. The start then uses the normal manual controller at the armed pace with the white-then-green experimental palette, the startup ramp and the normal session bounds. Rejected or cancelled starts are reported (`standalone` outcome) and not retried.
4. One-shot: once consumed there is no second start after STOP, deadline, absence, fault, reset or power return. Power restoration cannot be told apart from a deliberate USB plug-in, so an armed device may start one session after an unexpected restoration (the risk the owner accepts when arming). STOP does not erase a not-yet-consumed arm; only disarm does.
5. Build identity: an arm is valid only for the firmware build that wrote it (32-bit hash of the build date/time stamp). Flashing a new build leaves a stale arm that is erased dark at the next eligible boot. Limitation: builds with an identical stamp, or an incremental build that did not recompile `main.cpp`, are not distinguished.
6. Checklist to run only after this firmware passes the unarmed checks (all NOT RUN): reset class observed for USB plug-in, USB power return and reset button; dark at every boot until eligible; STOP at boot, during the wait and at peak with video; disarm during the wait; manual start during the wait; stale/absent BH1750 (cover or disconnect); LED dark at power-up before any command; AP absent throughout.

Renderer benchmark (idle device, USB serial 115200): `ledbench`; `led50`, `led100`, `led200` select the renderer rate. Capture the printed lines. Also record the **Acquisition evidence** panel (raw vs debounced state, first blocker, dwell progress, interruptions and their cause, cycles and period spread, observed presence report interval) at the moment you expect green but see white: it is the evidence for the 8 s dwell versus 5 s presence expiry question. Also record `render_failures`, `render_blocked_before_send` and `render_late_dark` (transport race counters) and `drain_limited`. Green requires a presence report within 5 s: if presence is event-driven the LED returns to white after 5 s while the estimate keeps running, which is expected and is the evidence the owner capture should clarify. `/api/v1/diag` and the dashboard compact diagnostics show frame cadence, presence interval, same-tick samples and estimator resets; for presence cadence use the opt-in raw capture (now carries rx uncertainty) and attach it only to your own notes, never to GitHub.

### Reading the diagnostics after an unexpected stop

The dashboard section *Session and LED diagnostics* stays populated after the LED stops (until the next start). Note: **the default authorized duration is 300 s (5 min)**; a stop near that time with *Deadline reached* is expected behaviour, and the remaining time is shown while the session runs. For any other stop read *Last termination*: *Confirmed absence* shows the presence state and report age (an explicit radar *Absent* for 2 s; unknown presence or poor signal never ends a session), *Fatal fault* shows the fault cause (fatal flag or renderer heartbeat), *Clock fault* shows the control-loop gap (limit 500 ms; also see the worst gap). *Dark intervals during sessions* and *Dark frames by cause* list every dark frame while authorized (stale snapshot, invalid input or stage, zero cap, terminated generation); a healthy always-lit session shows none. *Requested vs controller vs transmitted* shows the fractional target, the controller RGB and the last RGB written to the LED; *Effective brightness levels* shows how many lit codes the current ambient cap leaves (3 white / 4 green in a dark room at ceiling 10). Record the screen after each stop. All of this is NOT RUN on hardware.
