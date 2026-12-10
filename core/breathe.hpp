#pragma once

#include <array>
#include <cmath>
#include <cstdint>

#include "led.hpp"

namespace bs {
constexpr double pi = 3.14159265358979323846;
constexpr double tau = 2 * pi;
inline double missing() { return NAN; }
inline double wrap(double radians) { return std::remainder(radians, tau); }

// Measurement domain (breaths/min). The specified range stays 5-35 for controller gating and the
// physical guide floor. The observation domain is extended downward so slow spontaneous breathing
// (4 and 4.5/min, 15 and 13.3 s cycles) can be observed and explicitly labelled unverified.
constexpr double specifiedRateMin = 5, observedRateMin = 3, observedRateMax = 35;

enum class Quality { Missing, Unverified, Valid, Invalid, Stale };
enum class Presence { Unknown, Present, Absent };
enum class Mode { Idle, Observe, Manual, Acquire, Adapt, Hold, Fallback, Recover, Autonomous };
enum class Reason {
    None, Started, Stage, Locked, Step, Dropout, Stable, Unlocked, Stop,
    Discomfort, Deadline, Absence, Fault, Clock, Comfort, InvalidConfig
};

struct Metric {
    double value = missing();
    Quality quality = Quality::Missing;
    bool valid() const { return quality == Quality::Valid && std::isfinite(value); }
};

// Held accepted respiratory periods older than this (measured to the crossing that closed them) are discarded.
constexpr uint64_t maxEvidenceAgeMs = 60000;

struct Estimate {
    Metric rate, phase;
    double filtered = missing();
    double cycleSeconds = missing();
    double periodSpread = missing();   // median absolute deviation / median of recent cycle lengths
    uint32_t cycles = 0;
    // Acquisition evidence (ACQ-01). Observational: it never authorizes control or adaptation. `periods` is the number of
    // accepted respiratory periods currently held (max 5); pairSpread is |p1-p2| / mean of the two most recent held periods and
    // tripleSpread the median absolute deviation / median of the three most recent (missing when fewer are held).
    uint8_t periods = 0;
    double pairSpread = missing(), tripleSpread = missing(), lastPeriodSeconds = missing();
    uint64_t acceptedEndMs = 0;   // time of the crossing that closed the newest accepted period (0 = none)
};
// Instantaneous estimator acquisition test used only to choose the bench colour. It never
// authorizes control, adaptation or any claim of validated phase.
inline bool signalAcquired(const Estimate& e, double spreadMax = .25) {
    return std::isfinite(e.rate.value) && e.rate.quality != Quality::Invalid &&
           e.rate.quality != Quality::Stale && e.rate.quality != Quality::Missing &&
           e.rate.value >= observedRateMin && e.rate.value <= observedRateMax && e.cycles >= 3 &&
           std::isfinite(e.periodSpread) && e.periodSpread <= spreadMax;
}

class RespiratoryEstimator {
public:
    Estimate step(uint64_t now, double displacement, bool usable, bool calibrated);
    // Counters survive reset(): they are diagnostics of WHY cycles were not accepted. A rejected period no longer clears the held
    // accepted periods (ACQ-01): they are kept while younger than maxEvidenceAgeMs and only published while the newest accepted
    // period is fresh (see step()).
    void reset() { const auto gap = gap_, shortCount = rejectedShort_, longCount = rejectedLong_; *this = {}; gap_ = gap; rejectedShort_ = shortCount; rejectedLong_ = longCount; }
    uint32_t rejectedShort() const { return rejectedShort_; }   // period shorter than the fastest supported rate (false crossings)
    uint32_t rejectedLong() const { return rejectedLong_; }     // period longer than the slowest supported rate (missed crossing)
    // Gap beyond which consecutive samples are not bridged. Chosen from measured frame cadence.
    void setGap(uint32_t ms) { gap_ = ms < 200 ? 200 : ms; }
    uint32_t gap() const { return gap_; }
private:
    uint32_t gap_ = 700, rejectedShort_ = 0, rejectedLong_ = 0;
    uint64_t last_ = 0, crossing_ = 0;
    double drift_ = 0, filtered_ = 0;
    bool initialized_ = false, armed_ = false;
    std::array<double, 5> periods_{};
    std::array<uint64_t, 5> ends_{};   // crossing time that closed each held period
    uint64_t acceptedEnd_ = 0;
    uint32_t cycles_ = 0;
    size_t count_ = 0, cursor_ = 0;
};

struct Config {
    double pace = missing(), target = 12, min = 6, max = 30;
    double step = .5, rateTolerance = 1, phaseTolerance = pi / 4, q = .5;
    uint32_t duration = 300000, baseline = 0, post = 0;
    uint32_t dwell = 30000, recovery = 10000, loss = 2000;
    bool adaptive = false, exhaleOptIn = false;
    // Continuous standalone guidance (owner directive 2026-12-09 23:12): no deadline, never ended by absence, missing
    // data or unreliable acquisition. Fixed guidance only (never adaptive). STOP, discomfort, faults and clock faults still end it.
    bool continuous = false;
    // Bench optical profile. Production keeps the binding blue/green policy. The ceiling is a
    // gray-equivalent luminance code bounded independently of ambient compensation.
    double ceiling = led::defaultCeiling;
    // LABORATORY options (bench palette), both off by default after the owner rejected always-lit guidance
    // (ADR-006 Amendment 4): `minimum` is an optional floor as a fraction of the permitted peak (0 = natural zero
    // endpoint, otherwise labMinFraction-style 0.02..0.5), `dither` the renderer's temporal accumulation A/B.
    double minimum = led::defaultMinFraction;
    bool dither = false;
    // Research-only open-loop timing program (issue #24, ADR-004 research): a preauthorized,
    // deterministic 1:1 -> 2:3 -> 1:1 schedule at a CONSTANT frequency. Complete-cycle counts, not
    // a response to any measurement. Needs exhaleOptIn and a controller built with research
    // permission; the physical firmware controller refuses it (InvalidConfig).
    struct TimingProgram {
        bool enabled = false, repeat = false;
        uint32_t balancedCycles = 6, exhaleCycles = 6;   // synthetic comparison candidates, not a dose
    } program;
    bool valid() const;
};

struct Input {
    bool timingResearch = false;
    double timingRequest = missing();
    Metric rate, phase;
    Presence presence = Presence::Unknown;
    uint32_t cycles = 0;
    double lux = missing();
    bool start = false, consent = false, stop = false, discomfort = false;
    bool fault = false, comfort = false, previousPace = false;
    bool signalGood = false;   // instantaneous acquisition candidate; debounced in the controller
    bool returnTiming = false; // research program: ramp back to the accepted 1:1 timing at <= .02 per cycle
};

struct Output {
    Mode mode = Mode::Idle;
    Mode previousMode = Mode::Idle;
    Reason reason = Reason::None;
    double pace = missing(), phase = missing(), target = missing();
    double previousTarget = missing(), error = missing(), brightness = 0;
    double brightnessCap = 0;
    double colorMix = 0, ceilingLuma = 0, ambientLuma = 0, startupGain = 0;
    bool signalGood = false;   // debounced acquisition quality (colour only; not validation)
    // Debounce evidence: the raw instantaneous candidate, how long it has held its value, and how
    // many times it was lost before the up-dwell completed.
    bool signalCandidate = false;
    // Experimental scalar path: requested and actual palette (the actual one changes only at a cycle
    // boundary, at exact dark), the transmitted level and the number of lit codes available.
    bool paletteRequestedGreen = false, paletteActualGreen = false, palettePending = false, legible = false;
    uint32_t levelsAvailable = 0, level = 0;
    double levelTarget = 0;   // fractional target in transmitted codes (requested), before quantization
    // Research timing program stage (0 none, 1 balanced, 2 ramp to 2:3, 3 2:3, 4 ramp back, 5 returned/done) and completed cycles.
    uint8_t programStage = 0;
    uint32_t programCycles = 0;
    uint32_t signalDwellMs = 0, signalDwellResets = 0;
    double inhaleFraction = missing(), requestedTiming = missing(), acceptedTiming = missing();
    std::array<uint8_t, 3> rgb{};
    bool active = false, closedLoop = false;
    // Stage values match the data contract: before, during, after.
    uint8_t stage = 0;
};

double envelope(double phase, double q);

class SessionController {
public:
    explicit SessionController(bool adaptiveAllowed, bool researchAllowed = false)
        : adaptiveAllowed_(adaptiveAllowed), researchAllowed_(researchAllowed) {}
    Output step(const Input& input, const Config& config, uint64_t now);
    // Colour ladders (default: the guidance constants in core/led.hpp). Tests may substitute ladders of other HEX colours.
    void setGuidance(const led::Ladder* white, const led::Ladder* green) { white_ = white ? white : &led::whiteLadder; green_ = green ? green : &led::greenLadder; }
private:
    const bool adaptiveAllowed_, researchAllowed_;
    bool timingResearch_ = false;
    double timing_ = .5, requestedTiming_ = .5, lastTimingRequest_ = .5;
    Config config_;
    Mode mode_ = Mode::Idle;
    uint64_t last_ = 0, start_ = 0, absent_ = 0, valid_ = 0, invalid_ = 0, dwell_ = 0;
    uint32_t recoveryCycles_ = 0;
    bool ticked_ = false, absenceSeen_ = false, validSeen_ = false, invalidSeen_ = false;
    bool dwelling_ = false, active_ = false, comfort_ = false, recovering_ = false;
    double phase_ = 0, pace_ = 0, goal_ = 0, accepted_ = 0, previousAccepted_ = 0;
    double capApplied_ = 0;   // ambient-limited cap in effect: raised only at cycle boundaries, lowered at once
    bool capValid_ = false;
    uint64_t candidateSince_ = 0;
    uint32_t dwellResets_ = 0;
    bool paletteGreen_ = false, programActive_ = false, programReturn_ = false;
    uint8_t programStage_ = 0;
    uint32_t programStageCycles_ = 0, programCycles_ = 0, programStep_ = 0;
    bool candidate_ = false, good_ = false;
    const led::Ladder* white_ = &led::whiteLadder;
    const led::Ladder* green_ = &led::greenLadder;
};

struct HrsMeasurement {
    uint16_t hr = 0, energy = 0;
    bool contactSupported = false, contactDetected = false, hasEnergy = false;
    std::array<uint16_t, 126> rr{};
    size_t count = 0;
    static double rrMs(uint16_t raw) { return 1000.0 * raw / 1024; }
};
bool parseHrs(const uint8_t* data, size_t length, HrsMeasurement& output);

class HeartRateProvider {
public:
    void connect() { connected_ = true; seen_ = false; }
    void disconnect() { connected_ = false; seen_ = false; }
    bool packet(const uint8_t* bytes, size_t size, uint64_t now);
    Metric rate(uint64_t now, uint32_t expiry = 5000) const;
    const HrsMeasurement& measurement() const { return data_; }
    uint64_t received() const { return received_; }
    bool fresh(uint64_t now, uint32_t expiry = 5000) const;
private:
    bool connected_ = false, seen_ = false;
    uint64_t received_ = 0;
    HrsMeasurement data_;
};
}
