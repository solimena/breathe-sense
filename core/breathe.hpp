#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace bs {
constexpr double pi = 3.14159265358979323846;
constexpr double tau = 2 * pi;
inline double missing() { return NAN; }
inline double wrap(double radians) { return std::remainder(radians, tau); }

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

struct Estimate {
    Metric rate, phase;
    double filtered = missing();
    double cycleSeconds = missing();
    uint32_t cycles = 0;
};

class RespiratoryEstimator {
public:
    Estimate step(uint64_t now, double displacement, bool usable, bool calibrated);
    void reset() { *this = {}; }
private:
    uint64_t last_ = 0, crossing_ = 0;
    double drift_ = 0, filtered_ = 0;
    bool initialized_ = false, armed_ = false;
    std::array<double, 5> periods_{};
    uint32_t cycles_ = 0;
    size_t count_ = 0, cursor_ = 0;
};

struct Config {
    double pace = missing(), target = 12, min = 6, max = 30;
    double step = .5, rateTolerance = 1, phaseTolerance = pi / 4, q = .5;
    uint32_t duration = 300000, baseline = 0, post = 0;
    uint32_t dwell = 30000, recovery = 10000, loss = 2000;
    bool adaptive = false, exhaleOptIn = false;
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
};

struct Output {
    Mode mode = Mode::Idle;
    Mode previousMode = Mode::Idle;
    Reason reason = Reason::None;
    double pace = missing(), phase = missing(), target = missing();
    double previousTarget = missing(), error = missing(), brightness = 0;
    double brightnessCap = 0;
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
    double color_ = 0, lux_ = 10;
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
