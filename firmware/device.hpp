#pragma once
#include <Arduino.h>
#include <atomic>
#include "breathe.hpp"
#include "radar.hpp"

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
    led::PaletteId palette = led::PaletteId::Production;
    double ceiling = led::defaultCeiling;
};
// Live engineering diagnostics. Kept out of the queued Snapshot so storage queues stay small.
struct LiveDiag {
    uint64_t now = 0, sessionElapsedMs = 0, terminatedAtMs = 0;
    bool sessionActive = false;
    Reason termination = Reason::None;   // persists until the next authorized start
    // LED command (controller 50 Hz), renderer statistics and actual bytes last written.
    uint8_t command[3]{}, written[3]{};
    double intensity = 0, cap = 0, ceiling = 0, ambientLuma = 0, gain = 0, mix = 0;
    uint8_t palette = 0;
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
    uint32_t waveformFrames = 0, presenceFrames = 0, sameTick = 0, nonFinite = 0, estimatorResets = 0,
             scalarNoEstimate = 0, scalarOutOfRange = 0, malformed = 0, gaps = 0, duplicates = 0, revision = 0;
    uint64_t presenceIntervalMin = 0, presenceIntervalMax = 0;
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
extern std::atomic<unsigned> renderRequest;   // 0 none; 50/100/200 sets the renderer cadence (bench, inactive only)
extern std::atomic<bool> benchRequest;
// Standalone one-shot autostart (issue #23). Armed only through the authenticated local API; consumed
// and verified at an eligible cold boot before any output.
String standaloneStatus();
bool standaloneArm(double pace, bool consent);
bool standaloneDisarm();
void runWeb(void*);
void usbService(void*);
void runBle(void*);
Metric bleRate(uint64_t now);
void bleDeactivate();
bool scanBle();
bool selectBle(unsigned id);
String bleStatus();
}
