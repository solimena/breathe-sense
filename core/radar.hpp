#pragma once
#include "acquisition.hpp"
#include "breathe.hpp"

namespace bs {
struct RadarFrame {
    uint16_t id = 0, type = 0, size = 0;
    const uint8_t* bytes = nullptr;
    uint64_t received = 0;
    uint32_t sequence = 0;
};

// Why a measurement is unavailable or limited. Ordered by precedence; independent of whether a raw
// received sample remains visible in engineering diagnostics.
enum class Signal : uint8_t {
    NoData,            // no waveform frame received since start
    Stale,             // last waveform frame older than the cadence-derived gap
    Invalid,           // last waveform frame not finite or malformed frames dominate
    Absent,            // vendor reported no target
    AmbiguousPresence, // no presence report yet, or more than one target
    WarmingUp,         // estimator has fewer than three accepted cycles
    UnsupportedRange,  // estimated rate outside the specified 5-35/min range (observed, unverified)
    Unverified,        // estimate available; phase and rate not validated against a reference
    Ok                 // reserved for a validated calibration
};

// Raw vendor waveform sample. rxMs is the control-tick time at which the bytes were drained from
// the UART buffer. The actual sample time is unknown: it lies within uncertaintyMs before rxMs and
// is never reconstructed. Several frames drained in one tick share rxMs.
struct RawSample {
    double total = missing(), breath = missing(), cardiac = missing();
    uint64_t rxMs = 0;
    uint32_t uncertaintyMs = 0, sequence = 0;
    bool any = false;
};

// The first reason raw acquisition is not available, in precedence order. None means every
// instantaneous criterion holds (this is raw quality, before any debounce dwell).
enum class Blocker : uint8_t {
    None, NoData, Stale, NonFinite, Absent, MultiTarget, PresenceNeverReported, PresenceExpired,
    Warming, RateMissing, RateOutOfDomain, Irregular
};

struct Diagnostics {
    Signal signal = Signal::NoData;
    Blocker blocker = Blocker::NoData;
    uint32_t cycles = 0;
    double periodSpread = missing();
    bool acquisitionGood = false;   // raw (instantaneous) acquisition: blocker == None
    uint64_t waveformAgeMs = 0, presenceAgeMs = 0, frameAgeMs = 0;
    double waveformHz = missing();
    // presenceFresh: the controller's own presence() is Present (a report within 5 s and no unresolved
    // multi-target evidence). Event-driven presence that has expired is ambiguous, not absent.
    bool presenceSeen = false, presenceFresh = false, multiTarget = false;
    uint64_t targetEvidenceAgeMs = 0;
    uint32_t gapMs = 0;
};

// Counts how often raw acquisition was lost before the debounce dwell completed, and why. Used by
// firmware diagnostics and host tests; it never feeds back into any decision.
class AcquisitionTrace {
public:
    void update(const Diagnostics& d, bool debounced) {
        if (previous_ && !d.acquisitionGood && !debounced) {
            ++interruptions_;
            lastBlocker_ = d.blocker;
        }
        previous_ = d.acquisitionGood;
    }
    uint32_t interruptions() const { return interruptions_; }
    Blocker lastBlocker() const { return lastBlocker_; }
private:
    bool previous_ = false;
    uint32_t interruptions_ = 0;
    Blocker lastBlocker_ = Blocker::None;
};

// Seeed UART frame, bounded independently of declared packet length.
class RadarProvider {
public:
    // now is the receive time of the drain tick; uncertaintyMs is the interval since the previous
    // drain, i.e. the bound on how long before `now` the bytes may have arrived.
    RadarFrame feed(uint8_t byte, uint64_t now, uint32_t uncertaintyMs = 0);
    Metric rate(uint64_t now) const;
    Metric heart(uint64_t now) const;
    Metric distance(uint64_t now) const;
    // Additive (robust scalar pipeline): the last decoded vendor scalar exactly as received, its receive time and a counter
    // that advances once per decoded frame. No freshness, presence or range gating; existing accessors are unchanged.
    struct RawScalar { double value = missing(); Quality quality = Quality::Missing; uint64_t time = 0; uint32_t sequence = 0; };
    RawScalar rawRate() const { return {rateRaw_, rate_.value.quality, rate_.time, rateSeq_}; }
    RawScalar rawHeart() const { return {heartRaw_, heart_.value.quality, heart_.time, heartSeq_}; }
    Presence presence(uint64_t now) const;
    Estimate estimate(uint64_t now) const;
    Diagnostics diagnostics(uint64_t now) const;
    // Persistent acquisition (ACQ-01): call exactly once per control tick. Advances the tracker with the provider's presence,
    // waveform freshness and the estimator's evidence and returns its status. `established` is the colour request.
    const acquisition::Status& acquisition(uint64_t now);
    const acquisition::Status& acquisitionStatus() const { return tracker_.status(); }
    const RawSample& raw() const { return raw_; }
    double total = missing(), breath = missing(), cardiac = missing();
    uint32_t revision = 0, malformed = 0, duplicates = 0, gaps = 0;
    uint32_t targets = 0;
    // Counters. sameTick counts valid waveform frames that share a receive time with the previous
    // integrated sample: they stay in raw(), but are not integrated because no later distinct
    // time exists for them and none is invented.
    // drainLimited: control ticks that stopped draining at the byte limit with data left in the UART
    // buffer. Receive times of the frames of such a tick can be older than the stated uncertainty.
    uint32_t drainLimited = 0;
    uint32_t waveformFrames = 0, presenceFrames = 0, sameTick = 0, nonFinite = 0, estimatorResets = 0, periodsRejectedShort = 0, periodsRejectedLong = 0;
    uint32_t scalarNoEstimate = 0, scalarOutOfRange = 0;
    uint64_t presenceIntervalMin = 0, presenceIntervalMax = 0;
private:
    struct Timed { Metric value; uint64_t time = 0; };
    static Metric fresh(Timed sample, uint64_t now, uint64_t maxAge);
    std::array<uint8_t, 521> buffer_{};
    size_t size_ = 0, expected_ = 0;
    uint64_t lastByte_ = 0, lastPhase_ = 0, lastPresence_ = 0, lastTargets_ = 0, lastFrame_ = 0;
    uint64_t windowStart_ = 0, lastWave_ = 0;
    uint32_t windowCount_ = 0, uncertainty_ = 0, waveSeq_ = 0;
    double hz_ = missing();
    bool lastWaveFinite_ = true;
    RawSample raw_;
    uint16_t lastId_ = 0, lastType_ = 0;
    uint32_t sequence_ = 0;
    bool presenceSeen_ = false, present_ = false, multiAmbiguous_ = false;
    Timed rate_, heart_, distance_;
    uint32_t rateSeq_ = 0, heartSeq_ = 0;
    double rateRaw_ = missing(), heartRaw_ = missing();   // vendor values exactly as decoded (including 0 and out-of-range)
    uint32_t gapMs() const { return estimator_.gap(); }
    RespiratoryEstimator estimator_;
    Estimate estimate_;
    acquisition::Tracker tracker_;
};
}
