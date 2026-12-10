# Power and thermal audit (software audit; no electrical or thermal result)

Status: software audit and measurement plan for the Product Owner's report that the enclosure becomes warm during operation. **Nothing here claims that a thermal or electrical problem is solved.** Physical acceptance (AC-PWR02) is NOT RUN. Runbook: [C1_HARDWARE.md](../C1_HARDWARE.md) (conditions A–G).

## Hardware facts (verified)

Kit: Seeed MR60BHA2 (SKU 114993387) with XIAO ESP32-C6, 60 GHz radar module, BH1750, WS2812 on GPIO1, USB 5 V. Vendor reference figures ([Seeed wiki](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/), page last updated 2024-08-19): 5 V / 1 A input; 0.5 W standby; 0.8 W active; 1.4 W with Grove relay. These are **vendor reference figures, not measurements of this firmware**. The wiki links "mmWave Sensor SCH V1.0" (schematic), the "MR60BHA2 Module Technical Specification" and the "Tiny Frame Interface Manual"; those PDFs were not fetched or reviewed in this environment, and no board revision beyond "SCH V1.0" is documented — **verify the exact revision on the device**. The wiki describes no radar low-power/sleep mode and no RF, transmit-power or duty-cycle control, and gives no factory-firmware backup procedure; it warns the radar may be bricked by an incorrect firmware update.

## Audit of the firmware (code review)

| Question | Finding |
|---|---|
| Does the firmware configure radar power, duty cycle, RF or any supply GPIO? | **No.** The firmware never writes to the radar UART (only `uart.read`, `uart.begin(115200, RX17, TX16)`), never calls `pinMode`/`digitalWrite`/`gpio_*`, and sets no RF or supply parameter. Radar acquisition is continuous by design. |
| Is there a documented radar low-power mode this kit exposes? | None documented (above). Not attempted: no undocumented radar commands, RF settings, supply or vendor firmware changes. |
| CPU frequency and power management | Default CPU 160 MHz; the firmware calls neither `esp_pm_configure` nor `setCpuFrequencyMhz` by default. Automatic light sleep needs `CONFIG_PM_ENABLE` and tickless idle in the SDK config of the pinned Arduino libraries; **not verified here**, and ESP-IDF documents that RMT and USB-Serial-JTAG are not light-sleep capable on ESP32-C6 (v5.2.x page; not re-checked for 5.5.4) — light sleep is therefore not applied (UART capture, RMT, USB, watchdog, STOP deadlines). Dynamic frequency scaling is not enabled for the same reason. A laboratory USB command `cpu80`/`cpu160` (inactive only, not persisted) provides a measurement hook; the default is unchanged. |
| Wi-Fi / BLE lifecycle | Wi-Fi is never started unless USB `enable` is typed; BLE is initialized only on an explicit scan/select request. BLE stack release after use (`deinit`) is **not** implemented (unverified on hardware). |
| Task wakeups before | control 50 Hz; renderer 100 Hz always; **web task every 5 ms even with the access point off (200 Hz)**; USB poll 50 Hz; **BLE task 10 Hz with the stack uninitialized**; lux ≈ 1 Hz (one-shot with a 180 ms wait). |
| Task wakeups now | control 50 Hz (UART drain, STOP/watchdog supervision; kept: acquisition timing); renderer 100 Hz while a session is live, **10 Hz idle** (woken at once on session start/end); **web: notification-driven, 2 Hz backstop when idle** (5 ms only while the dashboard is served or a recording is written); **USB: 4 Hz idle, 20 Hz during a session**; **BLE: blocked on a notification, no polling until a request**; lux unchanged. |
| RMT / transport workload | One 24-symbol frame (~30 µs) per write; writes only on a code change or the 250 ms (lit) / 100 ms (dark) refresh; bounded 4 ms timeout; single writer. |
| UART parser / estimator | Bounded 768 bytes per 20 ms tick; `drainLimited` counts exceedance; estimator work is on the integrated waveform samples. Double-precision math on the C6 (no FPU) is software-emulated; the renderer's `pow`/`cos` per frame is measured by the new wall-time counters. |
| BH1750 | One-shot high resolution about once per second; it powers down after each measurement; it is diagnostic-only for startup. |
| Logging / flash | No logging in the standalone path; LittleFS is only written when a recording is separately authorized; NVS only on explicit policy changes. |

## Software measurements

Exposed live (not electrical): per-task loop wall time (average/maximum, including preemption), wake counters since boot, renderer overruns/jitter/write time, control-loop gap, snapshot-age bound, free/minimum heap, CPU MHz, chip die temperature. Read via the dashboard *Software load* panel, `/api/v1/diag` (`power`) or USB `power`. **Numbers on the real device: NOT RUN.** Build size and CI resource figures are reported in the PR.

Chip temperature: `temperatureRead()` (Arduino-ESP32, available when `SOC_TEMP_SENSOR_SUPPORTED`; the driver's configured range is 10–50 °C, so readings above that are less accurate). It is the **internal die temperature** and is **not** enclosure, radar-module or touch temperature; no threshold is defined and no hardware protection is claimed.

## Expected, unproven

The radar module's active consumption (vendor 0.8 W versus 0.5 W standby) is the largest known load and is outside the firmware's control; the ESP32-C6 at 160 MHz with Wi-Fi/BLE off is expected to be a smaller share. These are hypotheses until conditions A–G are measured.
