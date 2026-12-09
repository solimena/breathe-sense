#include "device.hpp"
#include "radar.hpp"
#include <algorithm>
#include <Wire.h>
#include <esp32-hal-rmt.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>
#include <esp_system.h>
#include "standalone_nvs.hpp"

namespace device {
QueueHandle_t starts, observations, rawFrames, beats;
std::atomic<unsigned> stopRequest{0};
std::atomic<bool> returnPace{false};
std::atomic<uint32_t> recordingSession{0}, beatDrops{0};
std::atomic<unsigned> renderRequest{0};
std::atomic<bool> benchRequest{false};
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
SessionController controller(false);

// ---- standalone one-shot autostart (issue #23) ------------------------------------------------------
// Evaluated once in setup(), before any task can light the LED. The reset reason classifies the boot
// but never proves intent: an eligible cold boot cannot be told apart from power restoration.
NvsStandaloneStore standaloneStore;
// Build identity (32-bit FNV-1a of the compile date/time stamp plus an optional BS_BUILD_ID define). A
// different build stamp never consumes an arm. Limitations, stated rather than hidden: two builds with
// an identical stamp are treated as compatible, and an incremental build that does not recompile this
// file keeps the old stamp; CI builds from a clean tree, and records carry a schema version for migration.
constexpr uint32_t fnv1a(const char* text, uint32_t hash = 2166136261u) {
    return *text ? fnv1a(text + 1, (hash ^ static_cast<uint8_t>(*text)) * 16777619u) : hash;
}
#ifndef BS_BUILD_ID
#define BS_BUILD_ID ""
#endif
constexpr uint32_t firmwareId() { return fnv1a(BS_BUILD_ID, fnv1a(__DATE__ " " __TIME__)); }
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
std::atomic<uint8_t> standaloneReason{uint8_t(bs::standalone::BootReason::NotArmed)};
std::atomic<uint8_t> standaloneReset{uint8_t(bs::standalone::ResetClass::Unknown)};
std::atomic<uint8_t> standaloneOutcome{uint8_t(bs::standalone::StartupOutcome::None)};
std::atomic<bool> disarmRequest{false};
std::atomic<uint64_t> ambientOkMs{0};   // clockMs() of the newest successful BH1750 sample, 0 = none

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
};
RenderStats renderStats;   // only ever replaced as a whole under renderLock, so readers see one coherent set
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
    uint64_t next = esp_timer_get_time(), previousWake = 0;
    for (;;) {
        const unsigned requested = renderRequest.exchange(0);
        if (requested == 50 || requested == 100 || requested == 200) stats.hz = requested;
        const uint64_t period = 1000000ULL / stats.hz;
        const uint64_t now = esp_timer_get_time();
        bool notified = false;
        if (next > now) {
            const TickType_t ticks = pdMS_TO_TICKS((next - now + 999) / 1000);
            notified = ulTaskNotifyTake(pdTRUE, ticks ? ticks : 1) > 0;
        }
        const uint64_t t0 = esp_timer_get_time();
        renderHeartbeatMs = t0 / 1000;
        if (!notified) {
            if (previousWake) {
                const int64_t interval = static_cast<int64_t>(t0 - previousWake);
                const uint32_t jitter = static_cast<uint32_t>(interval > static_cast<int64_t>(period) ? interval - period : period - interval);
                if (jitter > stats.maxJitterUs) stats.maxJitterUs = jitter;
            }
            previousWake = t0;
            next += period;
            if (static_cast<int64_t>(t0 - next) > static_cast<int64_t>(period)) {
                ++stats.overruns;
                next = t0 + period;
            }
        }
        portENTER_CRITICAL(&renderLock);
        snap = renderLatest;
        portEXIT_CRITICAL(&renderLock);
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
        // One coherent publication per loop iteration.
        portENTER_CRITICAL(&renderLock);
        renderStats = stats;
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

void controlTask(void*) {
    if (esp_task_wdt_add(nullptr) != ESP_OK) fatal = true;
    Snapshot current;
    LiveDiag diag;
    Command settings;
    led::AmbientEstimator ambientEstimator;
    AcquisitionTrace trace;
    uint64_t lastLog = 0, lastDrain = 0, sessionStart = 0, previousTick = 0;
    uint32_t frameSequence = 0, dropped = 0, rawDropped = 0, generation = 0, luxSequence = 0;
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        const auto now = clockMs();
        const uint32_t loopGapMs = previousTick && now >= previousTick ? static_cast<uint32_t>(std::min<uint64_t>(now - previousTick, 0xffffffffu)) : 0;
        previousTick = now;
        if (loopGapMs > diag.maxLoopGapMs) diag.maxLoopGapMs = loopGapMs;
        diag.lastLoopGapMs = loopGapMs;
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
        // Start arbitration (single owner of the pending boot authorization). STOP, discomfort, disarm,
        // fault, a manual start, a live session, confirmed absence and the 3 s deadline all cancel it and
        // outrank it; it starts only on a fresh, finite BH1750 sample. See core/standalone.hpp.
        const uint64_t luxOk = ambientOkMs.load();
        bs::standalone::StartupTick tick;
        tick.now = now;
        tick.stop = in.stop;
        tick.discomfort = in.discomfort;
        tick.fault = in.fault;
        tick.disarm = disarmRequest.exchange(false);
        tick.manualStart = manualStart;
        tick.sessionActive = wasActive;
        tick.absent = in.presence == Presence::Absent;
        tick.luxValid = luxOk != 0 && std::isfinite(ambient.load()) && std::isfinite(in.lux);
        tick.luxAgeMs = luxOk && now >= luxOk ? now - luxOk : UINT64_MAX;
        const auto source = startup.decide(tick);
        if (source == bs::standalone::StartSource::Boot) {
            Command boot;
            boot.config.pace = startup.pace();
            boot.config.palette = led::PaletteId::BenchGreenWhite;
            settings = boot;
            in.start = in.consent = true;
        } else if (source == bs::standalone::StartSource::Manual) {
            settings = requested;
            in.start = in.consent = true;
        }
        const auto radarDiag = radar.diagnostics(now);
        in.signalGood = radarDiag.acquisitionGood;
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
                                     current.guide.brightnessCap, current.guide.startupGain, current.guide.colorMix,
                                     current.guide.palette, current.guide.active, current.guide.ambientLuma,
                                     settings.config.minimum, settings.config.dither};
            portENTER_CRITICAL(&renderLock);
            renderLatest = snap;
            portEXIT_CRITICAL(&renderLock);
            if (!current.guide.active && wasActive && renderTask) xTaskNotifyGive(renderTask);
        }
        if (current.guide.reason == Reason::Started) {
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
            current.palette = settings.config.palette;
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
        diag.palette = static_cast<uint8_t>(current.guide.palette);
        diag.signalGood = current.guide.signalGood;
        diag.rawGood = radarDiag.acquisitionGood;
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
        portEXIT_CRITICAL(&renderLock);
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
LiveDiag diagnostics() {
    LiveDiag copy;
    portENTER_CRITICAL(&latestLock);
    copy = latestDiag;
    portEXIT_CRITICAL(&latestLock);
    return copy;
}
}

String device::standaloneStatus() {
    bs::standalone::Record r;
    const auto result = standaloneStore.read(r);
    String json = "{\"armed\":";
    json += result == bs::standalone::ReadResult::Ok ? "true" : "false";
    if (result == bs::standalone::ReadResult::Ok) json += ",\"pace\":" + String(r.paceTenths / 10.0, 1);
    json += ",\"bootReason\":" + String(standaloneReason.load()) + ",\"resetClass\":" + String(standaloneReset.load());
    json += ",\"outcome\":" + String(standaloneOutcome.load()) + "}";
    return json;
}
bool device::standaloneArm(double pace, bool consent) { return bs::standalone::arm(standaloneStore, pace, firmwareId(), consent); }
bool device::standaloneDisarm() {
    disarmRequest = true;   // cancels a consumed, still pending boot authorization as well as the persisted arm
    return bs::standalone::disarm(standaloneStore);
}

void setup() {
    using namespace device;
    // No blocking LED write here: the renderer task initialises the RMT channel and sends a dark frame
    // through the bounded (4 ms timeout) transmit path before anything else can light the LED.
    // Consume-before-light: the persisted arm is decided, erased and verified gone before any task runs.
    {
        const auto reset = classifyReset();
        standaloneReset = uint8_t(reset);
        const auto decision = bs::standalone::decide(standaloneStore, reset, firmwareId());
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
    if (!starts || !observations || !rawFrames || !beats ||
        xTaskCreate(ledTask, "led", 3072, nullptr, 4, &renderTask) != pdPASS ||
        xTaskCreate(controlTask, "control", 6144, nullptr, 5, nullptr) != pdPASS) {
        Serial.println("Control initialization failed. Unplug USB.");
        return;
    }
    xTaskCreate(luxTask, "lux", 3072, nullptr, 2, nullptr);
    xTaskCreate(runBle, "hrs", 6144, nullptr, 2, nullptr);
    if (xTaskCreate(usbService, "usb", 3072, nullptr, 3, nullptr) != pdPASS) {
        fatal = true;
        return;
    }
    xTaskCreate(runWeb, "web", 12288, nullptr, 1, nullptr);
}
void loop() { delay(1000); }
