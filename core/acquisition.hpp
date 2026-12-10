#pragma once
// Persistent acquisition tracker (ACQ-01). Separates INITIAL acquisition (evidence that a person is present and breathing
// credibly) from acquisition MAINTENANCE (green is kept while the person remains present and usable radar data keeps
// arriving). The colour represents acquisition only: not validated synchronization, calm, anxiety or medical safety. The
// physical adaptive lock is untouched; nothing here feeds the controller's decisions or any guidance timing.
//
// Pure and clock-injected: one update() per control tick, no heap, no I/O. The cycle counts and debounce times are
// EXPERIMENTAL ENGINEERING CHOICES, not clinically validated thresholds.
#include "breathe.hpp"

#include <algorithm>
#include <cmath>

namespace bs::acquisition {
constexpr uint32_t initialCycles = 2;       // credible consecutive respiratory periods for initial acquisition
constexpr uint32_t extendedCycles = 3;      // required instead when the first two are insufficient or inconsistent
constexpr double pairSpreadMax = .25;       // |p1 - p2| / mean of the two most recent periods
constexpr double tripleSpreadMax = .25;     // MAD / median of the three most recent periods
constexpr uint32_t absentConfirmMs = 4000;  // vendor "no target" must persist this long to be a confirmed departure
constexpr uint32_t lossConfirmMs = 5000;    // stale / invalid waveform or unresolved presence must persist this long to count as loss

enum class State : uint8_t {
    Searching,     // no confirmed presence episode (white)
    Establishing,  // person present, collecting initial respiratory evidence (white)
    Established,   // initial acquisition complete, maintained (green)
    Interrupted,   // established; an anomaly is inside its debounce window (still green, nothing restarted)
    Reacquiring    // same presence episode, usable data was persistently lost; evidence is rebuilt (white)
};
enum class Anomaly : uint8_t { None, Absent, PresenceUnresolved, WaveformStale, WaveformInvalid };

struct Input {
    uint64_t now = 0;
    Presence presence = Presence::Unknown;   // RadarProvider::presence(now)
    bool waveformFresh = false;              // waveform frames are arriving within the cadence-derived gap
    bool waveformFinite = true;              // the last waveform frame was finite
    uint32_t cycles = 0;                     // estimator's cumulative accepted periods (Estimate::cycles)
    uint8_t periods = 0;                     // accepted periods currently held (Estimate::periods)
    double pairSpread = missing(), tripleSpread = missing();
};

struct Status {
    State state = State::Searching;
    bool established = false;                // the colour request: green while true
    Anomaly anomaly = Anomaly::None;
    uint32_t episode = 0;                    // increments on every confirmed new presence episode
    uint32_t cyclesCounted = 0;              // credible periods collected for the current acquisition attempt
    uint32_t cyclesRequired = initialCycles; // 2, or 3 when the evidence so far is insufficient or inconsistent
    uint32_t anomalyMs = 0;                  // how long the current anomaly has lasted
    uint32_t establishedCount = 0, lossCount = 0, departureCount = 0;
    bool validatedSynchronization = false;   // always false: acquisition is not validation; the physical adaptive lock stays
};

class Tracker {
public:
    const Status& status() const { return s_; }
    void reset() { *this = Tracker(); }
    // Evidence from the current attempt is "fresh" once it was accepted after the attempt began.
    const Status& update(const Input& in) {
        const bool usable = in.waveformFresh && in.waveformFinite;
        Anomaly anomaly = Anomaly::None;
        if (in.presence == Presence::Absent) anomaly = Anomaly::Absent;
        else if (in.presence != Presence::Present) anomaly = Anomaly::PresenceUnresolved;
        else if (!in.waveformFinite) anomaly = Anomaly::WaveformInvalid;
        else if (!in.waveformFresh) anomaly = Anomaly::WaveformStale;
        // The loss debounce measures how long ANY anomaly has lasted without a clean tick in between (a stale waveform that turns
        // into unresolved presence is one continuous outage); a confirmed departure needs an uninterrupted vendor "no target".
        if (anomaly == Anomaly::None || lastAnomaly_ == Anomaly::None) anomalySince_ = in.now;
        if (anomaly != Anomaly::Absent || lastAnomaly_ != Anomaly::Absent) absentSince_ = in.now;
        lastAnomaly_ = anomaly;
        const uint64_t lasted = in.now - anomalySince_, absentFor = in.now - absentSince_;
        s_.anomaly = anomaly;
        s_.anomalyMs = anomaly == Anomaly::None ? 0 : static_cast<uint32_t>(std::min<uint64_t>(lasted, 0xffffffffu));
        if (in.cycles < base_) base_ = 0;   // the estimator restarted (gap): its counter went back
        // Confirmed departure invalidates the previous person's state. A new presence episode needs fresh initial acquisition.
        if (anomaly == Anomaly::Absent && absentFor >= absentConfirmMs && (s_.state != State::Searching || inEpisode_)) {
            if (s_.established) ++s_.departureCount;
            s_.state = State::Searching;
            s_.established = false;
            inEpisode_ = false;
            base_ = in.cycles;
            s_.cyclesCounted = 0;
            s_.cyclesRequired = initialCycles;
            return s_;
        }
        switch (s_.state) {
        case State::Searching:
            // Periods accepted while no presence episode exists never count (an empty room can produce false cycles).
            if (in.presence == Presence::Present && usable) { startEpisode(); s_.state = State::Establishing; }
            else base_ = in.cycles;
            break;
        case State::Establishing:
        case State::Reacquiring:
            collect(in, usable);
            if (in.presence == Presence::Present && usable && credible(in)) {
                s_.state = State::Established;
                s_.established = true;
                ++s_.establishedCount;
            }
            break;
        case State::Established:
        case State::Interrupted:
            if (anomaly == Anomaly::None) { s_.state = State::Established; break; }
            s_.state = State::Interrupted;
            if (lasted >= lossConfirmMs && anomaly != Anomaly::Absent) {
                // Persistent loss of usable data inside the same episode: white, evidence rebuilt from fresh periods only.
                s_.state = State::Reacquiring;
                s_.established = false;
                ++s_.lossCount;
                base_ = in.cycles;
                s_.cyclesCounted = 0;
                s_.cyclesRequired = initialCycles;
            }
            break;
        }
        return s_;
    }

private:
    void startEpisode() {
        ++s_.episode;
        inEpisode_ = true;
        s_.cyclesCounted = 0;
        s_.cyclesRequired = initialCycles;
    }
    // Periods accepted since this attempt began and still held by the estimator.
    uint32_t fresh(const Input& in) const { return std::min<uint32_t>(in.periods, in.cycles >= base_ ? in.cycles - base_ : 0); }
    void collect(const Input& in, bool usable) {
        if (!usable) return;
        const uint32_t n = fresh(in);
        s_.cyclesCounted = std::min<uint32_t>(n, extendedCycles);
        const bool pairBad = n >= 2 && !(in.pairSpread <= pairSpreadMax);
        s_.cyclesRequired = pairBad || (n >= 2 && !std::isfinite(in.pairSpread)) ? extendedCycles : initialCycles;
    }
    bool credible(const Input& in) const {
        const uint32_t n = fresh(in);
        if (n >= initialCycles && std::isfinite(in.pairSpread) && in.pairSpread <= pairSpreadMax) return true;
        return n >= extendedCycles && std::isfinite(in.tripleSpread) && in.tripleSpread <= tripleSpreadMax;
    }
    Status s_;
    uint32_t base_ = 0;
    bool inEpisode_ = false;
    Anomaly lastAnomaly_ = Anomaly::None;
    uint64_t anomalySince_ = 0, absentSince_ = 0;
};
}
