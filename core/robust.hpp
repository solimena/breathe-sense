#pragma once
// Robust scalar processing for the vendor respiratory rate (RR) and heart rate (HR): an additive, OBSERVATIONAL pipeline.
// It never feeds the controller, acquisition quality, LED or guidance; the original vendor observations are preserved
// in every record and nothing is overwritten or fabricated. Candidates are those of docs/algorithms/SIGNAL_PROCESSING.md
// section A: rolling arithmetic mean (comparison reference), rolling median, and a causal Hampel identifier (median/MAD)
// with timestamp-aware change detection and recovery to a sustained new level. All state is fixed-size (no heap).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>

namespace bs {
class RadarProvider;
namespace robust {
constexpr size_t windowCapacity = 32;   // accepted observations kept per window (about 20 s at the vendor's ~1 Hz scalar cadence)
constexpr size_t historyCapacity = 32;  // per-observation records kept for telemetry and charts
constexpr size_t pendingCapacity = 8;
constexpr uint32_t minSpanMs = 3000;   // an estimate needs observations spanning at least this long (a burst is not a window)

enum class Algorithm : uint8_t { Mean, Median, Hampel };
enum class Status : uint8_t { Bypassed, WarmingUp, Ok, Stale, InsufficientCoverage };
enum Flag : uint8_t { Suspicious = 1, Replaced = 2, LevelChange = 4, RapidChange = 8, OutOfDomain = 16, OutOfOrder = 32 };

// Per-metric parameters. epsilon is the scale floor of the Hampel score (documented from the vendor value resolution, not a
// medical threshold); maxSlopePerS is the timestamp-aware rate-of-change limit used only to FLAG a sample as suspicious.
struct Params {
    const char* name;
    double domainLo, domainHi, epsilon, maxSlopePerS;
    uint32_t windowMs, staleMs;
    uint8_t minCount, persist;
    double threshold, minCoverage;
    Algorithm selected;
    bool recovery;
};
// Selected experimental defaults: see docs/algorithms/ROBUST_SCALAR_BENCHMARK.md (tools/robust_benchmark.cpp).
constexpr Params respiratoryParams() { return {"RR", 5, 35, .5, 1.5, 20000, 5000, 4, 4, 4.5, .6, Algorithm::Hampel, true}; }
constexpr Params cardiacParams() { return {"HR", 20, 250, 1.0, 12, 20000, 5000, 4, 4, 4.5, .6, Algorithm::Hampel, true}; }

// One record per actual vendor observation. `original` is the vendor value exactly as received (NaN if not finite).
struct Record {
    uint32_t seq = 0;
    uint64_t timeMs = 0;
    float original = NAN, mean = NAN, median = NAN, hampel = NAN, reference = NAN, mad = NAN, coverage = 0;
    uint8_t flags = 0, count = 0;
};

struct Result {
    Status status = Status::WarmingUp;
    Algorithm selectedAlgorithm = Algorithm::Median;
    double selected = NAN, mean = NAN, median = NAN, hampel = NAN;   // derived estimates; NaN = unavailable (never zero)
    double reference = NAN, mad = NAN;                               // rolling observed reference (median) and scaled MAD of accepted samples
    double original = NAN;                                           // latest original vendor value
    uint64_t originalTimeMs = 0, ageMs = 0;
    uint32_t windowMs = 0, observations = 0, suspiciousTotal = 0, outOfDomainTotal = 0, outOfOrderTotal = 0, levelChanges = 0, seq = 0;
    uint8_t count = 0, cleanCount = 0, lastFlags = 0;
    double coverage = 0;
};

namespace detail {
struct Sample { uint64_t t = 0; float v = 0; };
// Sorts `a` in place (insertion sort) and returns the median. No stack temporaries: callers own the buffer.
inline float median(float* a, size_t n) {
    if (!n) return NAN;
    for (size_t i = 1; i < n; ++i) {
        const float x = a[i];
        size_t j = i;
        while (j && a[j - 1] > x) { a[j] = a[j - 1]; --j; }
        a[j] = x;
    }
    return n % 2 ? a[n / 2] : .5f * (a[n / 2 - 1] + a[n / 2]);
}
}

class Pipeline {
public:
    explicit Pipeline(Params p = respiratoryParams()) : p_(p) {}
    const Params& params() const { return p_; }
    // Call once per ACTUAL new vendor observation (never for repeated snapshots). `valid` is false for missing data.
    void observe(uint64_t timeMs, double value, bool valid = true);
    // Latest result with status/age evaluated at `now` (cheap: no sorting).
    Result result(uint64_t now) const;
    // Records with seq > since, oldest first, at most `max`; returns the number copied.
    size_t records(uint32_t since, Record* out, size_t max) const;
    uint32_t latestSeq() const { return seq_; }
    // In place: never builds a Pipeline temporary (about 3 kB) on the caller's stack.
    void reset() {
        all_.clear(); clean_.clear(); pendingN_ = 0; histHead_ = histCount_ = 0;
        seq_ = observations_ = suspicious_ = outOfDomain_ = outOfOrder_ = levelChanges_ = 0;
        lastT_ = supportedT_ = 0; haveLast_ = haveSupported_ = false; supported_ = NAN; latest_ = Result();
        baselineCount_ = 0; baselineDone_ = false;
    }
    // Pre-guidance baseline (explicitly separate from the rolling reference): accumulate accepted values only while a
    // session is in its baseline stage. Continuous standalone sessions have none and never wait for one.
    void baselineAccumulate(float value) { if (baselineCount_ < windowCapacity) baseline_[baselineCount_++] = value; }
    void baselineClear() { baselineCount_ = 0; baselineDone_ = false; }
    void baselineFinish() { baselineDone_ = baselineCount_ >= p_.minCount; }
    bool baselineEstablished() const { return baselineDone_; }
    size_t baselineCount() const { return baselineCount_; }
    float baselineMedian() const { if (!baselineDone_) return NAN; float a[windowCapacity]; for (size_t i = 0; i < baselineCount_; ++i) a[i] = baseline_[i]; return detail::median(a, baselineCount_); }
    float baselineMad() const;

private:
    struct Ring {
        std::array<detail::Sample, windowCapacity> s{};
        size_t head = 0, n = 0;   // oldest at head
        void clear() { head = n = 0; }
        void push(uint64_t t, float v) {
            if (n == windowCapacity) { head = (head + 1) % windowCapacity; --n; }
            s[(head + n++) % windowCapacity] = {t, v};
        }
        void expire(uint64_t now, uint32_t windowMs) { while (n && now - s[head].t > windowMs) { head = (head + 1) % windowCapacity; --n; } }
        const detail::Sample& at(size_t i) const { return s[(head + i) % windowCapacity]; }
        size_t size() const { return n; }
        size_t copy(float* out) const { for (size_t i = 0; i < n; ++i) out[i] = at(i).v; return n; }
        float mean() const { double sum = 0; for (size_t i = 0; i < n; ++i) sum += at(i).v; return n ? float(sum / n) : NAN; }
        float med() const { float a[windowCapacity]; return detail::median(a, copy(a)); }
        // scaled MAD about the median m (1.4826 Gaussian consistency factor)
        float scaledMad(float m) const {
            float d[windowCapacity];
            for (size_t i = 0; i < n; ++i) d[i] = std::fabs(at(i).v - m);
            return 1.4826f * detail::median(d, n);
        }
        double covered(uint32_t capMs) const {   // time covered without gaps larger than capMs
            double c = 0;
            for (size_t i = 1; i < n; ++i) c += std::min<uint64_t>(at(i).t - at(i - 1).t, capMs);
            return c;
        }
    };
    void push(const Record& r) {
        history_[(histHead_ + histCount_) % historyCapacity] = r;
        if (histCount_ == historyCapacity) histHead_ = (histHead_ + 1) % historyCapacity; else ++histCount_;
    }
    Params p_;
    Ring all_, clean_;            // all in-domain observations (mean / median) and observations not flagged suspicious (Hampel)
    std::array<detail::Sample, pendingCapacity> pending_{};
    size_t pendingN_ = 0;
    std::array<Record, historyCapacity> history_{};
    size_t histHead_ = 0, histCount_ = 0;
    uint32_t seq_ = 0, observations_ = 0, suspicious_ = 0, outOfDomain_ = 0, outOfOrder_ = 0, levelChanges_ = 0;
    uint64_t lastT_ = 0, supportedT_ = 0;
    bool haveLast_ = false, haveSupported_ = false;
    float supported_ = NAN;
    Result latest_;
    std::array<float, windowCapacity> baseline_{};
    size_t baselineCount_ = 0;
    bool baselineDone_ = false;
};

inline float Pipeline::baselineMad() const {
    if (!baselineDone_) return NAN;
    const float m = baselineMedian();
    float d[windowCapacity];
    for (size_t i = 0; i < baselineCount_; ++i) d[i] = std::fabs(baseline_[i] - m);
    return 1.4826f * detail::median(d, baselineCount_);
}

inline void Pipeline::observe(uint64_t t, double value, bool valid) {
    Record r;
    r.seq = ++seq_;
    r.timeMs = t;
    r.original = std::isfinite(value) ? float(value) : NAN;
    ++observations_;
    if (haveLast_ && t <= lastT_) {   // duplicate or out-of-order timestamp: recorded, never processed, no invented time
        ++outOfOrder_;
        r.flags = OutOfOrder;
        push(r);
        latest_.lastFlags = r.flags;
        latest_.seq = r.seq;
        return;
    }
    haveLast_ = true;
    lastT_ = t;
    if (!valid || !std::isfinite(value) || value < p_.domainLo || value > p_.domainHi) {
        ++outOfDomain_;
        r.flags = OutOfDomain;   // the original is kept in the record; it does not enter any window
        push(r);
        latest_.lastFlags = r.flags;
        latest_.seq = r.seq;
        latest_.original = r.original;
        latest_.originalTimeMs = t;
        return;
    }
    // A gap longer than the window expires all history (no held value is carried forward as fresh).
    if (all_.size() && t - all_.at(all_.size() - 1).t > p_.windowMs) { all_.clear(); clean_.clear(); pendingN_ = 0; haveSupported_ = false; }
    all_.expire(t, p_.windowMs);
    clean_.expire(t, p_.windowMs);
    const float v = float(value);
    bool suspicious = false, rapid = false;
    float m = NAN, scale = NAN;
    if (clean_.size() >= p_.minCount) {
        m = clean_.med();
        scale = std::max(clean_.scaledMad(m), float(p_.epsilon));   // zero MAD / flat signal -> the documented floor
        suspicious = std::fabs(v - m) / scale > p_.threshold;
    }
    if (haveSupported_ && t > supportedT_)   // timestamp-aware: slope against the last supported value, never a per-sample jump limit
        rapid = std::fabs(double(v) - supported_) / ((t - supportedT_) / 1000.0) > p_.maxSlopePerS;
    all_.push(t, v);   // the comparison mean and median use every in-domain observation
    uint8_t flags = 0;
    if (rapid) flags |= RapidChange;
    if (suspicious) {
        ++suspicious_;
        flags |= Suspicious;
        if (pendingN_ == pendingCapacity) { for (size_t i = 1; i < pendingN_; ++i) pending_[i - 1] = pending_[i]; --pendingN_; }
        pending_[pendingN_++] = {t, v};
        // Recovery: persistent agreeing evidence on one side of the reference establishes a possible NEW level.
        if (p_.recovery && pendingN_ >= p_.persist) {
            float tail[pendingCapacity];
            for (size_t i = 0; i < p_.persist; ++i) tail[i] = pending_[pendingN_ - p_.persist + i].v;
            const float pm = detail::median(tail, p_.persist);
            bool agree = true;
            for (size_t i = 0; i < p_.persist; ++i) {
                if (std::fabs(tail[i] - pm) > p_.threshold * scale || (tail[i] - m) * (pm - m) <= 0) agree = false;
            }
            if (agree) {
                clean_.clear();
                for (size_t i = pendingN_ - p_.persist; i < pendingN_; ++i) clean_.push(pending_[i].t, pending_[i].v);
                pendingN_ = 0;
                ++levelChanges_;
                flags |= LevelChange;
                flags &= uint8_t(~Suspicious);   // the sample belongs to the new level: no longer rejected
                supported_ = pm;
                supportedT_ = t;
                haveSupported_ = true;
            }
        }
    } else {
        pendingN_ = 0;   // isolated or short clustered spikes resolve and are dropped from consideration
        clean_.push(t, v);
        supported_ = v;
        supportedT_ = t;
        haveSupported_ = true;
    }
    // Derived estimates. The Hampel estimate is the mean of the accepted samples; outliers never enter it.
    const bool enough = all_.size() >= p_.minCount;
    const bool cleanEnough = clean_.size() >= p_.minCount;
    r.flags = flags;
    r.count = uint8_t(all_.size());
    const double covered = all_.covered(p_.staleMs);
    const double span = all_.size() > 1 ? double(all_.at(all_.size() - 1).t - all_.at(0).t) : 0;
    r.coverage = float(std::min(1.0, covered / p_.windowMs));   // reported: fraction of the window actually observed (gaps > staleMs excluded)
    const bool coverageOk = span >= minSpanMs && covered / span >= p_.minCoverage;   // gating: enough span and continuity within it
    r.mean = enough && coverageOk ? all_.mean() : NAN;
    r.median = enough && coverageOk ? all_.med() : NAN;
    r.hampel = cleanEnough && coverageOk ? clean_.mean() : NAN;
    if (cleanEnough) {
        r.reference = clean_.med();
        r.mad = clean_.scaledMad(r.reference);
    }
    push(r);
    latest_.original = r.original;
    latest_.originalTimeMs = t;
    latest_.mean = r.mean; latest_.median = r.median; latest_.hampel = r.hampel;
    latest_.reference = r.reference; latest_.mad = r.mad;
    latest_.count = r.count; latest_.cleanCount = uint8_t(clean_.size()); latest_.coverage = r.coverage;
    latest_.lastFlags = r.flags;
    latest_.seq = r.seq;
    latest_.selectedAlgorithm = p_.selected;
    latest_.selected = p_.selected == Algorithm::Mean ? r.mean : p_.selected == Algorithm::Median ? r.median : r.hampel;
}

inline Result Pipeline::result(uint64_t now) const {
    Result r = latest_;
    r.windowMs = p_.windowMs;
    r.observations = observations_;
    r.suspiciousTotal = suspicious_;
    r.outOfDomainTotal = outOfDomain_;
    r.outOfOrderTotal = outOfOrder_;
    r.levelChanges = levelChanges_;
    r.selectedAlgorithm = p_.selected;
    if (!haveLast_ || !all_.size()) { r.status = Status::WarmingUp; r.selected = r.mean = r.median = r.hampel = NAN; r.ageMs = 0; return r; }
    r.ageMs = now >= latest_.originalTimeMs ? now - latest_.originalTimeMs : 0;
    if (now >= lastT_ && now - lastT_ > p_.staleMs) { r.status = Status::Stale; r.selected = r.mean = r.median = r.hampel = NAN; return r; }
    if (std::isnan(r.selected)) r.status = all_.size() >= p_.minCount ? Status::InsufficientCoverage : Status::WarmingUp;
    else r.status = Status::Ok;
    return r;
}

inline size_t Pipeline::records(uint32_t since, Record* out, size_t max) const {
    size_t n = 0;
    for (size_t i = 0; i < histCount_ && n < max; ++i) {
        const Record& rec = history_[(histHead_ + i) % historyCapacity];
        if (rec.seq > since) out[n++] = rec;
    }
    return n;
}

// Fixed-layout export of the latest result for the WASM ABI (double precision, NaN = unavailable).
constexpr size_t packedFields = 16;
inline void pack(const Pipeline& p, uint64_t now, double* o) {
    const Result r = p.result(now);
    const double v[packedFields] = {double(r.seq), double(r.originalTimeMs), r.original, r.mean, r.median, r.hampel, r.selected, r.reference,
                                    r.mad, double(r.count), r.coverage, double(uint8_t(r.status)), double(r.lastFlags), double(r.observations),
                                    double(r.suspiciousTotal), double(r.levelChanges)};
    for (size_t i = 0; i < packedFields; ++i) o[i] = v[i];
}

// RR + HR together with the diagnostic bypass (non-persistent; default on).
class Scalars {
public:
    Pipeline rr{respiratoryParams()}, hr{cardiacParams()};
    bool bypass = false;
    void setBypass(bool on) { if (on && !bypass) { rr.reset(); hr.reset(); rrSeq_ = hrSeq_ = 0; missedRr = missedHr = 0; } bypass = on; }
    // Feed each metric only when the provider's observation counter advanced (never for repeated snapshots).
    // `baselineStage` is true only during an explicit pre-guidance baseline stage; continuous standalone has none.
    // At most ONE metric is processed per call so the worst-case work of a single control pass stays small; the other is
    // picked up on the next pass (its observation counter still differs). If the provider's counter jumped by more than
    // one, the skipped observations are counted in `missed*` (never silently lost).
    bool feed(uint32_t rrSeq, uint64_t rrT, double rrV, bool rrValid, uint32_t hrSeq, uint64_t hrT, double hrV, bool hrValid, bool baselineStage) {
        if (bypass) return false;
        bool any = false;
        if (rrSeq != rrSeq_) {
            if (rrSeq > rrSeq_ + 1 && rrSeq_) missedRr += rrSeq - rrSeq_ - 1;
            rrSeq_ = rrSeq; rr.observe(rrT, rrV, rrValid); any = true;
            if (baselineStage && rrValid && !(rr.result(rrT).lastFlags & Suspicious)) rr.baselineAccumulate(float(rrV));
        } else if (hrSeq != hrSeq_) {
            if (hrSeq > hrSeq_ + 1 && hrSeq_) missedHr += hrSeq - hrSeq_ - 1;
            hrSeq_ = hrSeq; hr.observe(hrT, hrV, hrValid); any = true;
            if (baselineStage && hrValid && !(hr.result(hrT).lastFlags & Suspicious)) hr.baselineAccumulate(float(hrV));
        }
        if (baselineStage && !wasBaseline_) { rr.baselineClear(); hr.baselineClear(); }
        if (!baselineStage && wasBaseline_) { rr.baselineFinish(); hr.baselineFinish(); }
        wasBaseline_ = baselineStage;
        return any;
    }
    uint32_t missedRr = 0, missedHr = 0;
private:
    uint32_t rrSeq_ = 0, hrSeq_ = 0;
    bool wasBaseline_ = false;
};
}
}
