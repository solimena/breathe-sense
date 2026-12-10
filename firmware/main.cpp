#include "device.hpp"
#include "radar.hpp"
#include <algorithm>
#include <Wire.h>
#include <esp32-hal-rmt.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include "soc/soc_caps.h"
#include "standalone_nvs.hpp"

namespace device {
QueueHandle_t starts, observations, rawFrames, beats;
std::atomic<unsigned> stopRequest{0};
std::atomic<bool> returnPace{false};
std::atomic<uint32_t> recordingSession{0}, beatDrops{0};
std::atomic<unsigned> renderRequest{0};
std::atomic<bool> benchRequest{false};
TaskHandle_t webTask = nullptr, bleTask = nullptr;
std::atomic<uint32_t> wakesUsb{0}, wakesWeb{0}, wakesBle{0};
std::atomic<bool> robustBypassRequest{false};
std::atomic<uint32_t> wifiStartedMs{0}, httpActiveUntilMs{0}, usbActiveUntilMs{0};
namespace {
portMUX_TYPE latestLock = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE renderLock = portMUX_INITIALIZER_UNLOCKED;
Snapshot latest;
LiveDiag latestDiag;
std::atomic<float> ambient{NAN};
std::atomic<uint32_t> ambientSeq{0};
std::atomic<bool> fatal{false};
constexpr int ledPin = 1;
HardwareSerial uart(1);
RadarProvider radar;
bs::robust::Scalars robustScalars;   // control task only
RobustLive robustPublished;   // static storage (not stack): written by the control task and read by web/USB, both only under robustMutex
SemaphoreHandle_t robustMutex = nullptr;
uint32_t robustUsLast = 0, robustUsMax = 0;
bool robustPublishedBypass = false;
uint64_t robustLastPublish = 0;
TaskHandle_t controlHandle, luxHandle, usbHandle;
SessionController controller(false);

// ---- recurring standalone USB startup (owner-approved, ADR-007) -------------------------------------
// Evaluated once in setup(), before any task can light the LED. The persistent policy is NOT consumed: the owner-approved
// bench profile compiled into this firmware (12 breaths/min, 1:1, ceiling 40, 300 s, white/soft-green guidance, no
// recording, no adaptation) starts after every eligible power-on without a computer, console, Wi-Fi or dashboard. The
// reset reason classifies the boot but never proves intent: a cold power restoration cannot be told apart from a
// deliberate USB reconnection on this hardware (documented limitation).
NvsStandaloneStore standaloneStore;
#ifndef BS_STANDALONE_BENCH
#define BS_STANDALONE_BENCH 1
#endif
#ifndef BS_STANDALONE_PACE
#define BS_STANDALONE_PACE 6
#endif
constexpr bs::standalone::Profile benchProfile{BS_STANDALONE_BENCH != 0, double(BS_STANDALONE_PACE)};
bs::standalone::ResetClass classifyReset() {
    using bs::standalone::ResetClass;
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return ResetClass::PowerOn;
    case ESP_RST_BROWNOUT: return ResetClass::Brownout;
    case ESP_RST_TASK_WDT: case ESP_RST_INT_WDT: case ESP_RST_WDT: return ResetClass::Watchdog;
    case ESP_RST_SW: return ResetClass::Software;
    case ESP_RST_PANIC: return ResetClass::Panic;
    case ESP_RST_DEEPSLEEP: return ResetClass::DeepSleep;
    case ESP_RST_EXT: return ResetClass::External;
    default: return ResetClass::Unknown;
    }
}
// The pending boot authorization lives in this arbiter (core/standalone.hpp), owned by the control task
// after setup(). Other tasks only set the flags below or read the published atomics.
bs::standalone::StartupArbiter startup;
std::atomic<uint8_t> standaloneReason{uint8_t(bs::standalone::BootReason::NotConfigured)};
std::atomic<uint8_t> standaloneReset{uint8_t(bs::standalone::ResetClass::Unknown)};
std::atomic<uint8_t> standaloneOutcome{uint8_t(bs::standalone::StartupOutcome::None)};
std::atomic<bool> disarmRequest{false};   // owner disabled the profile during this boot: cancels a still-pending boot start
std::atomic<uint64_t> ambientOkMs{0};   // clockMs() of the newest successful BH1750 sample, 0 = none (diagnostic only)
std::atomic<float> chipTempC{NAN};
std::atomic<uint32_t> wakesLux{0};

// ---- LED transport ---------------------------------------------------------------------------------
// The renderer task is the only writer of the LED. The control task publishes the latest coherent
// snapshot (latest wins, no queue) and invalidates a terminated generation before anything else.
// The decision path (permit check, re-check before the send, post-send dark) is led::Transport,
// the same code the host tests exercise. Wire encoding is the explicit GRB encoder in core/led.hpp,
// pinned against the Arduino-ESP32 3.3.9 rgbLedWriteOrdered source. Unlike that function, which
// waits RMT_WAIT_FOR_EVER, the transmit here uses rmtWrite with a 4 ms timeout (a frame takes about
// 30 us): a timeout is an error, counted, retried, and after three in a row the session is faulted.
// Not covered: a termination that lands after the last pre-send check cannot recall the frame
// already handed to the driver; it is followed at once by a dark frame. That exposure (one frame
// time plus scheduling latency) is bounded by design, counted in diagnostics, and not measured.
led::Snapshot renderLatest;
std::atomic<uint32_t> terminatedGeneration{0};
std::atomic<uint64_t> renderHeartbeatMs{0};
TaskHandle_t renderTask = nullptr;
struct RenderStats {
    uint32_t hz = 100, frames = 0, writes = 0, overruns = 0, maxJitterUs = 0, maxWriteUs = 0, failures = 0, blocked = 0,
             lateDark = 0, consecutiveFailures = 0;
    uint8_t written[3]{};
    // Dark frames while a session was authorized, by cause, and the newest frame's requested level.
    uint32_t darkFrames[led::darkCauseCount]{}, darkIntervals = 0, darkLongestMs = 0, top = 0;
    uint8_t lastDarkCause = 0;
    uint64_t lastDarkAtMs = 0;
    double requested = 0;
    uint32_t busyMaxUs = 0, busyAvgUs = 0;
};
RenderStats renderStats;   // only ever replaced as a whole under renderLock, so readers see one coherent set
// WP-01 timing and curve diagnostics (fixed-size, no allocation). The renderer task owns renderTiming/cycleTracker/curve*;
// every 10th frame (10 Hz) one coherent copy is published under renderLock for the web task. controlTiming is written by
// the control task and read by the web task, both under renderLock (a few instructions per tick).
constexpr size_t curveSamples = 160;   // one sample per 8 live frames (12.5 Hz): ~12.8 s, about 2.5 cycles at 12/min
struct RenderExtra {
    led::TimingBook timing;
    led::CycleSummary cycle;
    uint8_t curveLevel[curveSamples]{};
    uint16_t curveRequested[curveSamples]{};   // requested ladder code x16 (fixed point)
    uint16_t curveCount = 0, curveHead = 0;
    uint8_t curveGreen = 0;
};
RenderExtra renderExtra;
led::TimingBook renderTiming, controlTiming;
led::CycleTracker cycleTracker;
RenderExtra renderLocal;
std::atomic<uint64_t> sessionStartedMs{0};

// What the system was doing when an interval was measured (bit 0 access point on, 1 HTTP request handled in the last
// 500 ms, 2 recording, 3 USB command in the last 500 ms, 4 first 3 s of a session).
uint8_t activityFlags(uint64_t nowMs) {
    uint8_t flags = 0;
    if (wifiStartedMs.load()) flags |= 1;
    if (httpActiveUntilMs.load() > nowMs) flags |= 2;
    if (recordingSession.load()) flags |= 4;
    if (usbActiveUntilMs.load() > nowMs) flags |= 8;
    const uint64_t started = sessionStartedMs.load();
    if (started && nowMs >= started && nowMs - started < 3000) flags |= 16;
    return flags;
}
led::TimingContext timingContext(uint64_t nowMs) {
    return led::timingContextFor(nowMs, wifiStartedMs.load() != 0, wifiStartedMs.load());
}
constexpr uint32_t transmitTimeoutMs = 4;

bool transmit(const led::Bytes& rgb) {
    const auto symbols = led::encodeGrb(rgb);
    rmt_data_t data[24];
    for (size_t i = 0; i < 24; ++i) {
        data[i].level0 = 1;
        data[i].duration0 = symbols[i].high;
        data[i].level1 = 0;
        data[i].duration1 = symbols[i].low;
    }
    return rmtWrite(ledPin, data, RMT_SYMBOLS_OF(data), transmitTimeoutMs);
}

bool sessionLive() {
    led::Snapshot snap;
    portENTER_CRITICAL(&renderLock);
    snap = renderLatest;
    portEXIT_CRITICAL(&renderLock);
    return snap.active && snap.generation > terminatedGeneration.load();
}

// Dark-frame benchmark of the transmit path at 50, 100 and 200 Hz. No light is emitted: every frame
// is RGB(0,0,0) but has the same 24-symbol transmission and scheduling cost as a lit frame.
void runBench() {
    Serial.println("LED benchmark: dark frames only, 5 s each at 50, 100 and 200 Hz. Do not start a session.");
    for (uint32_t hz : {50u, 100u, 200u}) {
        const uint64_t period = 1000000ULL / hz;
        const uint64_t start = esp_timer_get_time();
        uint64_t next = start + period, maxWrite = 0, sumWrite = 0;
        int64_t maxLate = 0;
        uint32_t frames = 0, overruns = 0, failures = 0;
        const led::Bytes darkRgb{};
        while (esp_timer_get_time() - start < 5000000ULL) {
            if (sessionLive()) { Serial.println("LED benchmark aborted: a session is active."); return; }
            while (static_cast<int64_t>(esp_timer_get_time() - next) < 0) vTaskDelay(1);
            const uint64_t before = esp_timer_get_time();
            const int64_t late = static_cast<int64_t>(before - next);
            if (late > maxLate) maxLate = late;
            if (late > static_cast<int64_t>(period)) ++overruns;
            if (!transmit(darkRgb)) ++failures;
            const uint64_t took = esp_timer_get_time() - before;
            sumWrite += took;
            if (took > maxWrite) maxWrite = took;
            ++frames;
            next += period;
            if (static_cast<int64_t>(esp_timer_get_time() - next) > static_cast<int64_t>(period)) next = esp_timer_get_time() + period;
            renderHeartbeatMs = esp_timer_get_time() / 1000;
            esp_task_wdt_reset();
        }
        Serial.printf("bench hz=%lu frames=%lu write_us_mean=%lu write_us_max=%lu wake_late_us_max=%lld overruns=%lu failures=%lu\n",
                      static_cast<unsigned long>(hz), static_cast<unsigned long>(frames),
                      static_cast<unsigned long>(frames ? sumWrite / frames : 0), static_cast<unsigned long>(maxWrite),
                      static_cast<long long>(maxLate), static_cast<unsigned long>(overruns), static_cast<unsigned long>(failures));
    }
    Serial.println("LED benchmark done.");
}

void ledTask(void*) {
    if (esp_task_wdt_add(nullptr) != ESP_OK) fatal = true;
    if (!rmtInit(ledPin, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 10000000)) fatal = true;
    else transmit({0, 0, 0});   // first frame is dark, through the bounded transmit path
    led::Transport transport;
    led::DarkLog darkLog;
    led::Snapshot snap;
    RenderStats stats;
    uint64_t next = esp_timer_get_time(), previousWake = 0, busySumUs = 0;
    bool wasLive = false;
    for (;;) {
        const unsigned requested = renderRequest.exchange(0);
        if (requested == 50 || requested == 100 || requested == 200) stats.hz = requested;
        // Idle (no authorized session) the renderer only has to keep the LED dark and the heartbeat fresh: 10 Hz instead
        // of the renderer rate. The control task wakes it at once when a session starts or ends.
        const uint64_t period = 1000000ULL / (wasLive ? stats.hz : 10u);
        const uint64_t now = esp_timer_get_time();
        bool notified = false;
        if (next > now) {
            const TickType_t ticks = pdMS_TO_TICKS((next - now + 999) / 1000);
            notified = ulTaskNotifyTake(pdTRUE, ticks ? ticks : 1) > 0;
        }
        // Read the snapshot FIRST and take the clock afterwards: a snapshot published between a clock reading and the
        // snapshot read would otherwise be stamped after "now" and render as a stale (dark) frame. (core/led.cpp
        // additionally tolerates a 10 ms skew.)
        portENTER_CRITICAL(&renderLock);
        snap = renderLatest;
        portEXIT_CRITICAL(&renderLock);
        const uint64_t t0 = esp_timer_get_time();
        renderHeartbeatMs = t0 / 1000;
        const bool live = snap.active;
        if (live != wasLive) {   // session start/end: re-arm the cadence immediately
            wasLive = live;
            next = t0;
            previousWake = 0;
        }
        if (!notified) {
            if (previousWake) {
                const int64_t interval = static_cast<int64_t>(t0 - previousWake);
                const uint32_t jitter = static_cast<uint32_t>(interval > static_cast<int64_t>(period) ? interval - period : period - interval);
                if (live && jitter > stats.maxJitterUs) stats.maxJitterUs = jitter;
                if (live) renderTiming.observe(timingContext(t0 / 1000), static_cast<uint32_t>(std::min<int64_t>(interval, 0xffffffffLL)),
                                               static_cast<uint32_t>(period), t0 / 1000, activityFlags(t0 / 1000));
            }
            previousWake = t0;
            next += period;
            if (static_cast<int64_t>(t0 - next) > static_cast<int64_t>(period)) {
                if (live) ++stats.overruns;
                next = t0 + period;
            }
        }
        ++stats.frames;
        const uint32_t writesBefore = transport.writes();
        uint32_t tookUs = 0;
        const auto result = transport.step(snap, t0, [&](const led::Bytes& rgb) {
            const uint64_t w0 = esp_timer_get_time();
            const bool ok = transmit(rgb);
            const uint32_t took = static_cast<uint32_t>(esp_timer_get_time() - w0);
            if (took > tookUs) tookUs = took;
            return ok;
        }, [] { return terminatedGeneration.load(); });
        darkLog.observe(snap.active, result.frame, t0);
        cycleTracker.observe(live, result.frame, t0);
        if (live && (stats.frames & 7) == 0) {   // decimated curve of the ACTUAL transmitted code against the requested target
            const size_t at = renderLocal.curveHead;
            renderLocal.curveLevel[at] = std::max({result.frame.rgb[0], result.frame.rgb[1], result.frame.rgb[2]});
            renderLocal.curveRequested[at] = static_cast<uint16_t>(std::min(65535.0, std::max(0.0, result.frame.requested * 16.0 + .5)));
            renderLocal.curveGreen = result.frame.green;
            renderLocal.curveHead = (at + 1) % curveSamples;
            if (renderLocal.curveCount < curveSamples) ++renderLocal.curveCount;
        } else if (!live && renderLocal.curveCount) { renderLocal.curveCount = renderLocal.curveHead = 0; }
        for (size_t i = 0; i < led::darkCauseCount; ++i) stats.darkFrames[i] = darkLog.frames[i];
        stats.darkIntervals = darkLog.intervals;
        stats.darkLongestMs = darkLog.longestMs;
        stats.lastDarkCause = darkLog.lastCause;
        stats.lastDarkAtMs = darkLog.lastAtUs / 1000;
        stats.requested = result.frame.requested;
        stats.top = static_cast<uint32_t>(result.frame.top);
        if (tookUs > stats.maxWriteUs) stats.maxWriteUs = tookUs;
        stats.writes = transport.writes();
        stats.failures = transport.failures();
        stats.blocked = transport.blocked();
        stats.lateDark = transport.lateDark();
        stats.consecutiveFailures = transport.consecutiveFailures();
        if (transport.writes() != writesBefore) memcpy(stats.written, transport.last().data(), 3);
        // A transmit path that keeps failing cannot guarantee dark: fault the session.
        if (stats.consecutiveFailures >= 3) fatal = true;
        // Wall time of this iteration (snapshot copy, evaluation, transport), including preemption.
        const uint32_t busy = static_cast<uint32_t>(esp_timer_get_time() - t0);
        busySumUs += busy;
        if (busy > stats.busyMaxUs) stats.busyMaxUs = busy;
        stats.busyAvgUs = static_cast<uint32_t>(busySumUs / stats.frames);
        // One coherent publication per loop iteration.
        portENTER_CRITICAL(&renderLock);
        renderStats = stats;
        if (stats.frames % 10 == 0) {
            renderLocal.timing = renderTiming;
            renderLocal.cycle = cycleTracker.last;
            renderExtra = renderLocal;
        }
        portEXIT_CRITICAL(&renderLock);
        esp_task_wdt_reset();
        if (benchRequest.exchange(false)) {
            if (sessionLive()) Serial.println("LED benchmark refused: a session is active.");
            else {
                runBench();
                transport.forceRefresh();
                next = esp_timer_get_time();
            }
        }
    }
}

void luxTask(void*) {
    Wire.begin(22, 23);
    Wire.setTimeOut(25);
    for (;;) {
        ++wakesLux;
#if SOC_TEMP_SENSOR_SUPPORTED
        // Internal die temperature once per second (verified API: Arduino-ESP32 temperatureRead(), guarded by
        // SOC_TEMP_SENSOR_SUPPORTED). NOT enclosure, radar or touch temperature; the driver's configured range is 10..50 C.
        chipTempC = temperatureRead();
#endif
        // BH1750 one-shot high resolution. Sample even when the LED is dark.
        Wire.beginTransmission(0x23);
        Wire.write(0x20);
        if (Wire.endTransmission() == 0) {
            vTaskDelay(pdMS_TO_TICKS(180));
            if (Wire.requestFrom(0x23, 2) == 2) {
                const unsigned high = Wire.read();
                const unsigned low = Wire.read();
                ambient = ((high << 8) | low) / 1.2f;
                ambientOkMs = clockMs();
            } else ambient = NAN;
        } else ambient = NAN;
        ++ambientSeq;
        vTaskDelay(pdMS_TO_TICKS(820));
    }
}

// Fills the static published block in place, only if the reader is not holding the mutex. Never blocks the control task and
// builds no large temporary: results are written straight into static storage.
bool publishRobust(uint64_t now) {
    if (!robustMutex || xSemaphoreTake(robustMutex, 0) != pdTRUE) return false;
    auto& w = robustPublished;
    w.bypass = robustScalars.bypass;
    w.rr = robustScalars.rr.result(now);
    w.hr = robustScalars.hr.result(now);
    const uint32_t rrSeq = robustScalars.rr.latestSeq(), hrSeq = robustScalars.hr.latestSeq();
    w.recentN[0] = static_cast<uint8_t>(robustScalars.rr.records(rrSeq > 16 ? rrSeq - 16 : 0, w.recent[0], 16));
    w.recentN[1] = static_cast<uint8_t>(robustScalars.hr.records(hrSeq > 16 ? hrSeq - 16 : 0, w.recent[1], 16));
    w.missed[0] = robustScalars.missedRr;
    w.missed[1] = robustScalars.missedHr;
    w.usLast = robustUsLast;
    w.usMax = robustUsMax;
    w.baseline[0] = robustScalars.rr.baselineMedian(); w.baseline[1] = robustScalars.rr.baselineMad();
    w.baseline[2] = robustScalars.hr.baselineMedian(); w.baseline[3] = robustScalars.hr.baselineMad();
    xSemaphoreGive(robustMutex);
    robustLastPublish = now;
    robustPublishedBypass = w.bypass;
    return true;
}

void controlTask(void*) {
    if (esp_task_wdt_add(nullptr) != ESP_OK) fatal = true;
    Snapshot current;
    LiveDiag diag;
    Command settings;
    led::AmbientEstimator ambientEstimator;
    AcquisitionTrace trace;
    uint64_t lastLog = 0, lastDrain = 0, sessionStart = 0, previousTick = 0, busySumUs = 0, iterations = 0, previousIterationUs = 0;
    uint32_t frameSequence = 0, dropped = 0, rawDropped = 0, generation = 0, luxSequence = 0;
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        const uint64_t iterationStartUs = esp_timer_get_time();
        const auto now = clockMs();
        const uint32_t loopGapMs = previousTick && now >= previousTick ? static_cast<uint32_t>(std::min<uint64_t>(now - previousTick, 0xffffffffu)) : 0;
        previousTick = now;
        if (loopGapMs > diag.maxLoopGapMs) diag.maxLoopGapMs = loopGapMs;
        diag.lastLoopGapMs = loopGapMs;
        const uint64_t iterationUs = esp_timer_get_time();
        if (previousIterationUs) {
            portENTER_CRITICAL(&renderLock);
            controlTiming.observe(timingContext(now), static_cast<uint32_t>(std::min<uint64_t>(iterationUs - previousIterationUs, 0xffffffffULL)), 20000, now, activityFlags(now));
            portEXIT_CRITICAL(&renderLock);
        }
        previousIterationUs = iterationUs;
        // Frames drained in one tick share this receive time. The actual sample time lies within
        // `uncertainty` before it and is never reconstructed.
        const uint32_t uncertainty = lastDrain && now >= lastDrain ? static_cast<uint32_t>(std::min<uint64_t>(now - lastDrain, 1000)) : 0;
        int drained = 0;
        for (; drained < 768 && uart.available(); ++drained) {
            const auto frame = radar.feed(uint8_t(uart.read()), now, uncertainty);
            if (frame.bytes && current.guide.active && settings.raw) {
                Raw raw{now, current.session, frame.sequence, frame.type, uint16_t(frame.size + 9), uncertainty, {}};
                memcpy(raw.bytes, frame.bytes, raw.size);
                if (xQueueSend(rawFrames, &raw, 0) != pdTRUE) ++rawDropped;
            }
        }
        // Data left after the byte limit means these frames' receive times can be older than the
        // stated uncertainty. Counted, never corrected.
        if (drained == 768 && uart.available()) ++radar.drainLimited;
        lastDrain = now;
        {   // Additive observational robust RR/HR pipeline: after acquisition, before and independent of control decisions.
            const uint64_t t0 = esp_timer_get_time();
            robustScalars.setBypass(device::robustBypassRequest.load());
            bool worked = false, due = false;
            if (!robustScalars.bypass) {
                robustScalars.tick(now);   // closes bins that reached their duration; the vendor cadence is not assumed to be 1 Hz
                const auto rr = radar.rawRate(), hr = radar.rawHeart();
                worked = robustScalars.feed(rr.sequence, rr.time, rr.value, std::isfinite(rr.value) && rr.value != 0, hr.sequence, hr.time, hr.value,
                                            std::isfinite(hr.value) && hr.value != 0, diag.sessionActive && !diag.continuous && diag.stage == 0);
                due = worked || now - robustLastPublish >= 200 || robustPublishedBypass;
            } else {
                due = !robustPublishedBypass;   // publish the bypassed state once; no further work while bypassed
            }
            if (due && publishRobust(now)) worked = true;
            if (worked) {
                robustUsLast = static_cast<uint32_t>(esp_timer_get_time() - t0);
                robustUsMax = std::max(robustUsMax, robustUsLast);
            }
        }
        const uint32_t sequence = ambientSeq.load();
        if (sequence != luxSequence) {
            luxSequence = sequence;
            ambientEstimator.sample(ambient.load());
        }
        const bool wasActive = current.guide.active;
        Input in;
        Command requested;
        const bool manualStart = xQueueReceive(starts, &requested, 0) == pdTRUE && !wasActive;
        const auto stop = stopRequest.exchange(0);
        in.stop = stop == 1;
        in.discomfort = stop == 2;
        // A renderer that stops running cannot be trusted to darken the LED: treat as a fatal fault.
        const bool rendererStalled = wasActive && now > renderHeartbeatMs.load() + 250;
        in.fault = fatal.load() || rendererStalled;
        const uint8_t faultCause = fatal.load() ? 1 : rendererStalled ? 2 : 0;   // 1 = fatal flag (task/RMT/transmit failure), 2 = renderer heartbeat > 250 ms
        in.previousPace = returnPace.exchange(false);
        in.presence = radar.presence(now);
        in.lux = ambientEstimator.value();
        // Start arbitration (single owner of the pending boot authorization). STOP, discomfort, owner disable,
        // fault, a manual start, a live session, confirmed absence and the 3 s deadline all cancel it and
        // outrank it. It does NOT wait for a BH1750 sample or a radar estimate: a missing lux reading selects the
        // conservative ambient floor and is reported diagnostically. See core/standalone.hpp.
        bs::standalone::StartupTick tick;
        tick.now = now;
        tick.stop = in.stop;
        tick.discomfort = in.discomfort;
        tick.fault = in.fault;
        tick.disarm = disarmRequest.exchange(false);
        tick.manualStart = manualStart;
        tick.sessionActive = wasActive;
        tick.absent = in.presence == Presence::Absent;
        const auto source = startup.decide(tick);
        if (source == bs::standalone::StartSource::Boot) {
            // The owner-approved bench profile and nothing else: fixed pace, ceiling 96 (dark fraction 0.8), continuous, guidance white/soft green,
            // no recording / raw storage / BLE / adaptation (Command defaults are all off). Config::minimum and
            // Config::dither keep their defaults: natural zero endpoint, no dithering.
            Command boot;
            boot.config.pace = startup.pace();
            // Owner directive 2026-12-09 23:12: continuous (no deadline, no absence stop), white fixed guidance follows the
            // existing open-loop 1:1 -> 2:3 -> 1:1 program at the same frequency; no adaptation, recording, Wi-Fi or BLE.
            boot.config.continuous = true;
            boot.config.exhaleOptIn = true;
            boot.config.program.enabled = boot.config.program.repeat = true;
            settings = boot;
            in.start = in.consent = true;
        } else if (source == bs::standalone::StartSource::Manual) {
            settings = requested;
            in.start = in.consent = true;
        }
        const auto radarDiag = radar.diagnostics(now);
        const auto& acq = radar.acquisition(now);   // once per control tick: persistent acquisition (initial vs maintained)
        in.signalGood = acq.established;
        auto filtered = radar.estimate(now);
        in.rate = filtered.rate;
        in.phase = filtered.phase;
        in.cycles = filtered.cycles;
        current.guide = controller.step(in, settings.config, now);
        if (source == bs::standalone::StartSource::Boot) startup.result(current.guide.reason == Reason::Started);
        standaloneOutcome = uint8_t(startup.outcome());
        trace.update(radarDiag, current.guide.signalGood);
        if (current.guide.reason == Reason::Started) {
            ++generation;
            sessionStart = now;
            diag.termination = Reason::None;
        }
        // STOP and every supervisor termination invalidate the generation here, before telemetry or
        // storage, and wake the renderer so the dark frame is written immediately.
        if (!current.guide.active) terminatedGeneration.store(generation);
        {
            const led::Snapshot snap{generation, now * 1000ULL, std::isfinite(current.guide.phase) ? current.guide.phase : 0.0,
                                     current.guide.pace, std::isfinite(current.guide.inhaleFraction) ? current.guide.inhaleFraction : .5,
                                     current.guide.startupGain, current.guide.colorMix >= .5,
                                     current.guide.active, current.guide.ambientLuma,
                                     settings.config.minimum, settings.config.dither, current.guide.stage};
            portENTER_CRITICAL(&renderLock);
            renderLatest = snap;
            portEXIT_CRITICAL(&renderLock);
            if (current.guide.active != wasActive && renderTask) xTaskNotifyGive(renderTask);   // session start or end: re-arm the renderer cadence now
        }
        if (current.guide.reason == Reason::Started) {
            sessionStartedMs = now;
            current.session = esp_random();
            if (!current.session) current.session = 1;
            current.record = settings.record;
            current.raw = settings.raw;
            current.duration = settings.config.duration;
            current.baseline = settings.config.baseline;
            current.post = settings.config.post;
            current.q = settings.config.q;
            current.authorizedPace = settings.config.pace;
            current.requestedTarget = settings.config.target;
            current.ceiling = settings.config.ceiling;
            frameSequence = dropped = rawDropped = 0;
            beatDrops = 0;
            recordingSession = settings.record ? current.session : 0;
        }
        if (wasActive && !current.guide.active) {
            recordingSession = 0;
            bleDeactivate();
            diag.termination = current.guide.reason;
            diag.terminatedAtMs = now;
            // Persistent evidence for the termination, kept until the next authorized start.
            diag.terminationElapsedMs = now - sessionStart;
            diag.terminationFault = faultCause;
            diag.terminationPresence = static_cast<uint8_t>(in.presence);
            diag.terminationPresenceAgeMs = static_cast<uint32_t>(std::min<uint64_t>(radarDiag.presenceAgeMs, 0xffffffffu));
            diag.terminationLoopGapMs = loopGapMs;
            diag.terminationRendererAgeMs = static_cast<uint32_t>(now > renderHeartbeatMs.load() ? std::min<uint64_t>(now - renderHeartbeatMs.load(), 0xffffffffu) : 0);
            diag.terminationRawGood = radarDiag.acquisitionGood;
            diag.terminationDarkIntervals = diag.darkIntervals;
        }
        current.now = now;
        current.rate = radar.rate(now);
        current.radarHeart = radar.heart(now);
        current.phase = filtered.phase;
        current.estimate = filtered.rate;
        current.distance = radar.distance(now);
        current.filtered = filtered.filtered;
        // Raw vendor displacement stays visible while it is fresh, independent of estimator validity.
        current.vendorBreath = radar.raw().any && radarDiag.waveformAgeMs <= radarDiag.gapMs ? radar.raw().breath : missing();
        current.lux = ambient.load();
        current.presence = in.presence;
        current.revision = radar.revision;
        current.malformed = radar.malformed;
        current.duplicates = radar.duplicates;
        current.gaps = radar.gaps;
        current.bleHeart = bleRate(now);
        current.dropped = dropped + beatDrops.load();
        current.rawDropped = rawDropped;
        if ((wasActive || current.guide.active) && current.record &&
            (now - lastLog >= 1000 || current.guide.reason != Reason::None ||
             current.guide.previousMode != current.guide.mode)) {
            current.sequence = ++frameSequence;
            lastLog = now;
            if (xQueueSend(observations, &current, 0) != pdTRUE) ++dropped;
        }
        // Live diagnostics.
        diag.now = now;
        diag.sessionActive = current.guide.active;
        diag.stage = current.guide.stage;
        diag.durationMs = current.guide.active ? settings.config.duration : diag.durationMs;
        diag.continuous = current.guide.active ? settings.config.continuous : diag.continuous;
        diag.baselineMs = current.guide.active ? settings.config.baseline : diag.baselineMs;
        diag.postMs = current.guide.active ? settings.config.post : diag.postMs;
        diag.minFraction = settings.config.minimum;
        diag.dither = settings.config.dither;
        if (current.guide.active || wasActive) diag.sessionElapsedMs = now - sessionStart;
        for (int i = 0; i < 3; ++i) diag.command[i] = current.guide.rgb[i];
        diag.intensity = current.guide.brightness;
        diag.cap = current.guide.brightnessCap;
        diag.ceiling = current.guide.ceilingLuma;
        diag.ambientLuma = current.guide.ambientLuma;
        diag.gain = current.guide.startupGain;
        diag.mix = current.guide.colorMix;
        diag.signalGood = current.guide.signalGood;
        diag.rawGood = radarDiag.acquisitionGood;
        diag.acq = radar.acquisitionStatus();
        diag.candidate = current.guide.signalCandidate;
        diag.blocker = radarDiag.blocker;
        diag.dwellMs = current.guide.signalDwellMs;
        diag.dwellResets = current.guide.signalDwellResets;
        diag.interruptions = trace.interruptions();
        diag.lastInterruption = trace.lastBlocker();
        portENTER_CRITICAL(&renderLock);
        diag.renderHz = renderStats.hz;
        diag.renderFrames = renderStats.frames;
        diag.renderWrites = renderStats.writes;
        diag.renderOverruns = renderStats.overruns;
        diag.renderMaxJitterUs = renderStats.maxJitterUs;
        diag.renderMaxWriteUs = renderStats.maxWriteUs;
        diag.renderFailures = renderStats.failures;
        diag.renderBlocked = renderStats.blocked;
        diag.renderLateDark = renderStats.lateDark;
        diag.renderConsecutiveFailures = renderStats.consecutiveFailures;
        memcpy(diag.written, renderStats.written, 3);
        for (size_t i = 0; i < led::darkCauseCount; ++i) diag.darkFrames[i] = renderStats.darkFrames[i];
        diag.darkIntervals = renderStats.darkIntervals;
        diag.darkLongestMs = renderStats.darkLongestMs;
        diag.lastDarkCause = renderStats.lastDarkCause;
        diag.lastDarkAtMs = renderStats.lastDarkAtMs;
        diag.requestedLevel = renderStats.requested;
        diag.levelTop = renderStats.top;
        diag.renderBusyMaxUs = renderStats.busyMaxUs;
        diag.renderBusyAvgUs = renderStats.busyAvgUs;
        portEXIT_CRITICAL(&renderLock);
        diag.cpuMhz = getCpuFrequencyMhz();
        diag.wakesControl = static_cast<uint32_t>(iterations);
        diag.wakesRender = diag.renderFrames;
        diag.wakesLux = wakesLux.load();
        diag.wakesUsb = wakesUsb.load();
        diag.wakesWeb = wakesWeb.load();
        diag.wakesBle = wakesBle.load();
        diag.heapFree = esp_get_free_heap_size();
        diag.heapMinFree = esp_get_minimum_free_heap_size();
        diag.chipTempC = chipTempC.load();
        diag.luxRaw = ambient.load();
        diag.luxEffective = ambientEstimator.value();
        diag.luxSelf = ambientEstimator.selfIllumination();
        diag.raw = radar.raw();
        diag.radar = radarDiag;
        diag.estimate = filtered;
        diag.vendorRate = current.rate;
        diag.vendorHeart = current.radarHeart;
        diag.waveformFrames = radar.waveformFrames;
        diag.presenceFrames = radar.presenceFrames;
        diag.sameTick = radar.sameTick;
        diag.nonFinite = radar.nonFinite;
        diag.estimatorResets = radar.estimatorResets;
        diag.periodsRejectedShort = radar.periodsRejectedShort;
        diag.periodsRejectedLong = radar.periodsRejectedLong;
        diag.scalarNoEstimate = radar.scalarNoEstimate;
        diag.scalarOutOfRange = radar.scalarOutOfRange;
        diag.malformed = radar.malformed;
        diag.gaps = radar.gaps;
        diag.duplicates = radar.duplicates;
        diag.drainLimited = radar.drainLimited;
        diag.revision = radar.revision;
        diag.presenceIntervalMin = radar.presenceIntervalMin;
        diag.presenceIntervalMax = radar.presenceIntervalMax;
        portENTER_CRITICAL(&latestLock);
        latest = current;
        latestDiag = diag;
        portEXIT_CRITICAL(&latestLock);
        esp_task_wdt_reset();
        const uint32_t busyUs = static_cast<uint32_t>(esp_timer_get_time() - iterationStartUs);
        busySumUs += busyUs;
        ++iterations;
        if (busyUs > diag.controlBusyMaxUs) diag.controlBusyMaxUs = busyUs;
        diag.controlBusyAvgUs = static_cast<uint32_t>(busySumUs / iterations);
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}
}

uint64_t clockMs() { return esp_timer_get_time() / 1000; }
Snapshot snapshot() {
    Snapshot copy;
    portENTER_CRITICAL(&latestLock);
    copy = latest;
    portEXIT_CRITICAL(&latestLock);
    return copy;
}
bool robustSnapshot(RobustLive& out) {
    if (!robustMutex || xSemaphoreTake(robustMutex, pdMS_TO_TICKS(20)) != pdTRUE) return false;
    out = robustPublished;
    xSemaphoreGive(robustMutex);
    return true;
}
String memoryJson() {
    struct Entry { const char* name; TaskHandle_t handle; uint32_t size; };
    const Entry tasks[] = {{"control", controlHandle, 6144}, {"led", renderTask, 4096}, {"lux", luxHandle, 3072}, {"hrs", bleTask, 6144},
                           {"usb", usbHandle, 3072}, {"web", webTask, 12288}};
    String o = "{\"heap_free\":" + String(esp_get_free_heap_size()) + ",\"heap_min_free\":" + String(esp_get_minimum_free_heap_size()) +
               ",\"heap_largest_block\":" + String(static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT))) + ",\"stacks\":[";
    bool first = true;
    for (const auto& t : tasks) {
        if (!t.handle) continue;
        o += String(first ? "" : ",") + "{\"task\":\"" + t.name + "\",\"size\":" + String(t.size) +
             ",\"min_free\":" + String(static_cast<uint32_t>(uxTaskGetStackHighWaterMark(t.handle))) + "}";
        first = false;
    }
    return o + "]}";
}
LiveDiag diagnostics() {
    LiveDiag copy;
    portENTER_CRITICAL(&latestLock);
    copy = latestDiag;
    portEXIT_CRITICAL(&latestLock);
    return copy;
}
}

namespace {
String intervalJson(const bs::led::IntervalStats& st) {
    char b[320];
    snprintf(b, sizeof(b), "{\"n\":%lu,\"hz\":%.1f,\"mean_us\":%.0f,\"p50_ms\":%lu,\"p95_ms\":%lu,\"p99_ms\":%lu,\"max_us\":%lu,\"max_at_ms\":%llu,\"max_flags\":%u,\"missed\":%lu}",
             static_cast<unsigned long>(st.count), st.meanUs() > 0 ? 1e6 / st.meanUs() : 0.0, st.meanUs(), static_cast<unsigned long>(st.percentileMs(.50)),
             static_cast<unsigned long>(st.percentileMs(.95)), static_cast<unsigned long>(st.percentileMs(.99)), static_cast<unsigned long>(st.maxUs),
             static_cast<unsigned long long>(st.worstAtMs), static_cast<unsigned>(st.worstFlags), static_cast<unsigned long>(st.missed));
    return String(b);
}
String bookJson(const bs::led::TimingBook& book) {
    static const char* const names[bs::led::timingContextCount] = {"startup", "steady", "wifi_activation", "dashboard"};
    String out = "{";
    for (size_t i = 0; i < bs::led::timingContextCount; ++i) out += String(i ? "," : "") + "\"" + names[i] + "\":" + intervalJson(book.context[i]);
    return out + "}";
}
}
String device::timingJson() {
    led::TimingBook render, control;
    portENTER_CRITICAL(&renderLock);
    render = renderExtra.timing;
    control = controlTiming;
    portEXIT_CRITICAL(&renderLock);
    return "{\"render\":" + bookJson(render) + ",\"control\":" + bookJson(control) +
           ",\"flags\":\"1 access point on, 2 HTTP in last 500 ms, 4 recording, 8 USB command in last 500 ms, 16 first 3 s of a session\"" +
           ",\"startup_window_ms\":15000,\"wifi_activation_window_ms\":3000,\"nominal_render_ms\":10,\"nominal_control_ms\":20}";
}
String device::ledLevelsJson() {
    led::CycleSummary c;
    uint32_t top = 0;
    portENTER_CRITICAL(&renderLock);
    c = renderExtra.cycle;
    top = renderStats.top;
    portEXIT_CRITICAL(&renderLock);
    char b[420];
    snprintf(b, sizeof(b), "{\"valid\":%s,\"available_codes_now\":%lu,\"available_codes_cycle\":%u,\"distinct_nonzero\":%u,\"peak_code\":%u,\"zero_plateau_ms\":%lu,\"peak_plateau_ms\":%lu,\"cycle_ms\":%lu,\"extra_reversals\":%u,\"requested_peak\":%.2f,\"transmitted_peak_rgb\":[%u,%u,%u]}",
             c.valid ? "true" : "false", static_cast<unsigned long>(top), c.availableCodes, c.distinctNonZero, c.peakCode, static_cast<unsigned long>(c.zeroPlateauMs),
             static_cast<unsigned long>(c.peakPlateauMs), static_cast<unsigned long>(c.cycleMs), c.extraReversals, c.requestedPeak, c.transmittedPeak[0], c.transmittedPeak[1], c.transmittedPeak[2]);
    return String(b);
}
String device::ledCurveJson() {
    static RenderExtra copy;   // web task only; keeps ~0.5 kB off its stack
    portENTER_CRITICAL(&renderLock);
    copy = renderExtra;
    portEXIT_CRITICAL(&renderLock);
    String out;
    out.reserve(1700);
    out = "{\"step_ms\":80,\"count\":" + String(copy.curveCount) + ",\"green\":" + String(copy.curveGreen ? "true" : "false") + ",\"level\":[";
    const size_t n = copy.curveCount, start = n < curveSamples ? 0 : copy.curveHead;
    for (size_t i = 0; i < n; ++i) out += String(i ? "," : "") + String(copy.curveLevel[(start + i) % curveSamples]);
    out += "],\"requested\":[";
    for (size_t i = 0; i < n; ++i) out += String(i ? "," : "") + String(copy.curveRequested[(start + i) % curveSamples] / 16.0, 1);
    return out + "]}";
}

String device::standaloneStatus() {
    bs::standalone::Record r;
    const auto result = standaloneStore.read(r);
    using bs::standalone::ReadResult;
    String json = "{\"profile\":" + String(benchProfile.enabled ? "true" : "false") + ",\"profilePace\":" + String(benchProfile.pace, 1);
    json += ",\"persisted\":\"" + String(result == ReadResult::Ok ? (r.enabled ? "enabled" : "disabled") : result == ReadResult::Absent ? "none" :
                                         result == ReadResult::Corrupt ? "corrupt" : "unreadable") + "\"";
    if (result == ReadResult::Ok) json += ",\"pace\":" + String(r.paceTenths / 10.0, 1);
    json += ",\"bootReason\":" + String(standaloneReason.load()) + ",\"resetClass\":" + String(standaloneReset.load());
    json += ",\"outcome\":" + String(standaloneOutcome.load()) + "}";
    return json;
}
bool device::standaloneConfigure(bool enabled, double pace, bool consent) {
    if (!enabled) disarmRequest = true;   // also cancels a still-pending boot start of this boot
    return bs::standalone::configure(standaloneStore, enabled, pace, consent);
}
bool device::standaloneClear() { return bs::standalone::clearPolicy(standaloneStore); }

void setup() {
    using namespace device;
    // No blocking LED write here: the renderer task initialises the RMT channel and sends a dark frame
    // through the bounded (4 ms timeout) transmit path before anything else can light the LED.
    // The standalone policy is decided before any task can light the LED (it is read, never consumed).
    {
        const auto reset = classifyReset();
        standaloneReset = uint8_t(reset);
        const auto decision = bs::standalone::decide(standaloneStore, reset, benchProfile);
        standaloneReason = uint8_t(decision.reason);
        if (decision.authorized()) startup.authorize(decision.pace, clockMs());
    }
    Serial.begin(115200);
    uart.setRxBufferSize(4096);
    uart.begin(115200, SERIAL_8N1, 17, 16);
    starts = xQueueCreate(1, sizeof(Command));
    observations = xQueueCreate(64, sizeof(Snapshot));
    rawFrames = xQueueCreate(24, sizeof(Raw));
    beats = xQueueCreate(16, sizeof(BeatPacket));
    // A stalled control loop reboots into an explicitly dark, unauthorized state.
    const esp_task_wdt_config_t watchdog{1000, 0, true};
    if (esp_task_wdt_reconfigure(&watchdog) != ESP_OK && esp_task_wdt_init(&watchdog) != ESP_OK)
        fatal = true;
    renderHeartbeatMs = clockMs();
    robustMutex = xSemaphoreCreateMutex();
    if (!starts || !observations || !rawFrames || !beats ||
        xTaskCreate(ledTask, "led", 4096, nullptr, 4, &renderTask) != pdPASS ||
        xTaskCreate(controlTask, "control", 6144, nullptr, 5, &controlHandle) != pdPASS) {
        Serial.println("Control initialization failed. Unplug USB.");
        return;
    }
    xTaskCreate(luxTask, "lux", 3072, nullptr, 2, &luxHandle);
    xTaskCreate(runBle, "hrs", 6144, nullptr, 2, &bleTask);
    if (xTaskCreate(usbService, "usb", 3072, nullptr, 3, &usbHandle) != pdPASS) {
        fatal = true;
        return;
    }
    xTaskCreate(runWeb, "web", 12288, nullptr, 1, &webTask);
}
void loop() { delay(1000); }
