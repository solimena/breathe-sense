#pragma once
#include <Arduino.h>
#include <atomic>
#include "breathe.hpp"
#include "led.hpp"
#include "radar.hpp"
#include "robust.hpp"

namespace device {
using namespace bs;
uint64_t clockMs();

struct Command {
    Config config;
    bool record = false, raw = false;
};
struct Snapshot {
    uint64_t now = 0;
    uint32_t session = 0, sequence = 0, dropped = 0, rawDropped = 0, revision = 0;
    uint32_t malformed = 0, duplicates = 0, gaps = 0;
    Output guide;
    Metric rate, radarHeart, bleHeart, phase, estimate, distance;
    Presence presence = Presence::Unknown;
    double filtered = missing(), vendorBreath = missing(), lux = missing();
    bool record = false, raw = false;
    uint32_t duration = 0, baseline = 0, post = 0;
    double q = .5, authorizedPace = missing(), requestedTarget = missing();
    double ceiling = led::defaultCeiling;
};
// Live engineering diagnostics. Kept out of the queued Snapshot so storage queues stay small.
struct LiveDiag {
    uint64_t now = 0, sessionElapsedMs = 0, terminatedAtMs = 0;
    bool sessionActive = false;
    Reason termination = Reason::None;   // persists until the next authorized start
    uint8_t stage = 0;                   // 0 baseline (observe, dark by design), 1 guidance, 2 post (autonomous, dark by design)
    uint32_t durationMs = 0, baselineMs = 0, postMs = 0;
    bool continuous = false;
    // Context of the last termination, kept until the next start: elapsed time, fault cause (1 fatal flag,
    // 2 renderer heartbeat), presence state (0 unknown, 1 present, 2 absent) and its age, control-loop gap,
    // renderer heartbeat age, raw acquisition, dark intervals seen before it.
    uint64_t terminationElapsedMs = 0;
    uint8_t terminationFault = 0, terminationPresence = 0;
    uint32_t terminationPresenceAgeMs = 0, terminationLoopGapMs = 0, terminationRendererAgeMs = 0, terminationDarkIntervals = 0;
    bool terminationRawGood = false;
    uint32_t maxLoopGapMs = 0, lastLoopGapMs = 0;
    // Dark frames while a session was authorized, by led::DarkCause index, and the newest requested level.
    uint32_t darkFrames[led::darkCauseCount]{}, darkIntervals = 0, darkLongestMs = 0;
    uint8_t lastDarkCause = 0;
    uint64_t lastDarkAtMs = 0;
    double requestedLevel = 0, minFraction = 0;
    uint32_t levelTop = 0;
    bool dither = false;
    // Software power / scheduling measurements (NOT electrical or thermal measurements). Wall time per loop iteration
    // includes preemption by higher-priority tasks. Wakes are loop iterations since boot.
    uint32_t cpuMhz = 0, controlBusyMaxUs = 0, controlBusyAvgUs = 0, renderBusyMaxUs = 0, renderBusyAvgUs = 0;
    uint32_t wakesControl = 0, wakesRender = 0, wakesLux = 0, wakesUsb = 0, wakesWeb = 0, wakesBle = 0;
    uint32_t heapFree = 0, heapMinFree = 0;
    double chipTempC = missing();   // ESP32-C6 internal die temperature: NOT enclosure, radar or touch temperature
    // LED command (controller 50 Hz), renderer statistics and actual bytes last written.
    uint8_t command[3]{}, written[3]{};
    double intensity = 0, cap = 0, ceiling = 0, ambientLuma = 0, gain = 0, mix = 0;
    bool signalGood = false;   // debounced acquisition (colour state)
    // Acquisition evidence: raw instantaneous quality, the debounce state and the first blocker.
    bool rawGood = false, candidate = false;
    Blocker blocker = Blocker::NoData, lastInterruption = Blocker::None;
    uint32_t dwellMs = 0, dwellResets = 0, interruptions = 0;
    uint32_t renderHz = 0, renderFrames = 0, renderWrites = 0, renderOverruns = 0, renderMaxJitterUs = 0,
             renderMaxWriteUs = 0, renderFailures = 0, renderBlocked = 0, renderLateDark = 0, renderConsecutiveFailures = 0,
             drainLimited = 0;
    // Ambient light: raw sample, effective (minimum of recent samples) and estimated self-illumination.
    double luxRaw = missing(), luxEffective = missing(), luxSelf = missing();
    // Radar acquisition.
    RawSample raw;
    Diagnostics radar;
    Estimate estimate;
    Metric vendorRate, vendorHeart;
    uint32_t waveformFrames = 0, presenceFrames = 0, sameTick = 0, nonFinite = 0, estimatorResets = 0, periodsRejectedShort = 0, periodsRejectedLong = 0,
             scalarNoEstimate = 0, scalarOutOfRange = 0, malformed = 0, gaps = 0, duplicates = 0, revision = 0;
    uint64_t presenceIntervalMin = 0, presenceIntervalMax = 0;
};
// Robust RR/HR results (about 1.9 kB). Deliberately NOT part of LiveDiag: LiveDiag lives on the control task's 6 kB stack and is
// copied by value into the web (12 kB) and USB (3 kB) tasks. This block is published from static storage under a mutex.
// Memory budget guards (compile time, so CI fails on regression). LiveDiag was 672 bytes at 62a900d (host build) and is copied by
// value on small task stacks; the robust block must never be added to it again.
static_assert(sizeof(LiveDiag) <= 1024, "LiveDiag is copied by value on 3-6 kB task stacks: keep it small, publish large blocks from static storage");
static_assert(sizeof(bs::robust::Scalars) <= 8192, "bounded robust state");
struct RobustLive {
    bs::robust::Result rr, hr;
    bs::robust::Record recent[2][16];
    uint8_t recentN[2] = {0, 0};
    bool bypass = false;
    uint32_t usLast = 0, usMax = 0, missed[2] = {0, 0};
    float baseline[4] = {NAN, NAN, NAN, NAN};   // RR median, RR MAD, HR median, HR MAD of the pre-guidance baseline stage
};
struct Raw {
    uint64_t now;
    uint32_t session, sequence;
    uint16_t type, size;
    uint32_t uncertainty;
    uint8_t bytes[521];
};
struct BeatPacket {
    uint64_t now = 0;
    uint32_t session = 0;
    HrsMeasurement measurement;
};
extern QueueHandle_t starts, observations, rawFrames, beats;
extern std::atomic<unsigned> stopRequest;
extern std::atomic<bool> returnPace;
extern std::atomic<uint32_t> recordingSession, beatDrops;
Snapshot snapshot();
LiveDiag diagnostics();
bool robustSnapshot(RobustLive& out);   // copies the last published block under its mutex; false if it could not be taken in time
String memoryJson();                    // heap and per-task stack high-water marks (bytes still free at the deepest point so far)
extern std::atomic<unsigned> renderRequest;   // 0 none; 50/100/200 sets the renderer cadence (bench, inactive only)
extern std::atomic<bool> benchRequest;
// Recurring standalone USB startup (owner-approved, ADR-007). A persistent policy: the compiled-in bench profile starts a
// bounded fixed-guidance session after every deliberate power-on; the owner can disable it (persistently) or change the
// pace through the authenticated local API or the USB console. Nothing here is required for ordinary use.
String standaloneStatus();
bool standaloneConfigure(bool enabled, double pace, bool consent);
bool standaloneClear();
extern TaskHandle_t webTask, bleTask, ingestTask;
extern std::atomic<uint32_t> wakesUsb, wakesWeb, wakesBle;
extern std::atomic<bool> robustBypassRequest;   // diagnostic bypass (USB `robust off|on`, /api/v1/robust); non-persistent, default on
extern std::atomic<uint32_t> wifiStartedMs, httpActiveUntilMs, usbActiveUntilMs;   // WP-01 activity context for timing attribution
String timingJson();      // frame-interval statistics per context (startup / steady / wifi_activation / dashboard)
String ledLevelsJson();   // native levels, last completed cycle summary
String ledCurveJson();    // decimated transmitted vs requested code curve of the last ~13 s
void runWeb(void*);
void usbService(void*);
void runBle(void*);
Metric bleRate(uint64_t now);
void bleDeactivate();
bool scanBle();
bool selectBle(unsigned id);
String bleStatus();
void runIngest(void*);
bool ingestCommand(const char* text);   // enroll | cancel | forget | enable | disable
String ingestStatus();
String ingestBeats();                 // empty on memory pressure
void ingestPrintStatus();
}
