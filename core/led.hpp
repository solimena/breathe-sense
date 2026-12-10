#pragma once
// Shared LED model. Pure, clock-free math used by the 50 Hz controller, the
// firmware renderer task, host tests and WASM. No hardware access.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace bs {
namespace led {
using Rgb = std::array<double, 3>;
using Bytes = std::array<uint8_t, 3>;

// ===== The ONE place where guidance colours are defined =============================================================
// Single source of truth (ADR-006 Amendment 5, Product Owner 2026-12-09). The controller, the firmware renderer, the
// dashboard preview, the optical tests and the Virtual Lab all derive their channel ratios, luminance weights, available
// levels and ambient limits from these two constants. Changing a guidance colour means editing exactly one line below.
// White: acquisition, degradation, unknown presence. Soft green: acquisition quality only, never validated Bio-Sync.
// There is no other palette, no blue guidance state and no alternative rendering path.
constexpr uint32_t guidanceWhite = 0xFFFFFF;
constexpr uint32_t guidanceGreen = 0x20FF40;
// =====================================================================================================================

// Nominal Rec.709 luminance weights. The true WS2812 channel efficacies are
// unknown until H0 optical measurement.
constexpr Rgb lumaWeights{.2126, .7152, .0722};

// Bench comfort ceiling, expressed as the gray-equivalent 8-bit code that has the same nominal luminance as the peak
// colour. The ceiling is independent of ambient compensation and is never exceeded by it.
// ADR-006 Amendment 5 (Product Owner, 2026-12-09): the previous constants (default 10, hard bound 16, dark-room fraction
// 0.3 = 3 white / 4 green codes at 0 lux) produced only a three-state staircase. They were engineering candidates, not
// validated comfort or safety limits, and are recalibrated for resolution, not "set to maximum":
//   Product Owner correction (2026-12-09 23:12, neutral smoked diffuser): defaultCeiling 96, maxCeiling 255 (the 8-bit
//   range). Values above the former 40 are EXPERIMENTAL calibration options, not validated comfort limits.
//   darkFraction 0.8 -> about 76 white codes at 0 lux; minCeiling 4 (laboratory).
// Selected default and the 16/32/64-level candidates: see ADR-006 Amendment 5 and docs/assets/led-profiles.svg.
// Physical comfort of these values has NOT been validated.
constexpr double defaultCeiling = 96;
constexpr double minCeiling = 4;
constexpr double maxCeiling = 255;
// Ambient map. The dark-room / missing-lux / stale-lux fraction of the ceiling is a configurable "dark fraction"
// (Config::darkFraction, default below); the map reaches the full ceiling at ambientFullLux. Not a validated
// lux-to-comfort calibration; BH1750 reads ambient illuminance, not source luminance or retinal exposure.
constexpr double ambientFloorFraction = .8;   // default dark-room, missing-lux and stale-lux fraction of the ceiling
constexpr double darkFractionLow = .2, darkFractionHigh = 1;   // bounds of the configurable dark fraction
constexpr double ambientFullLux = 300;        // lux at which the ceiling is fully available
constexpr double previousFloorFraction = .5, previousFullLux = 100;   // older candidate, kept for the comparison test
constexpr double firmware6ece14fCeiling = 10, firmware6ece14fFloor = .3;   // the build of PR #26 head 6ece14f (3 white / 4 green codes at 0 lux), for comparison tests/plots
constexpr double startupSeconds = 6;          // upper bound of the smooth amplitude ramp after authorization (see startupGain)
constexpr double ambientTauUp = 8, ambientTauDown = 2;   // seconds, first-order filters (slow up, faster bounded down)
constexpr double ambientSlewUp = .02, ambientSlewDown = .25;   // max fraction change per second
constexpr double ambientTau = ambientTauUp, ambientSlew = ambientSlewUp;   // legacy names
// ACQ-01: acquisition persistence lives in acquisition::Tracker (two credible respiratory cycles to establish, debounced loss to
// release), so the controller's colour state follows its input without a second dwell. The former 8 s / 4 s dwells were
// redundant once complete cycles had been observed and would only delay or flicker the colour.
constexpr uint32_t signalUpDwellMs = 0;
constexpr uint32_t signalDownDwellMs = 0;

// Experimental scalar path (white and pure green only). The ladder code is proportional to emitted light, while
// perceived brightness grows compressively with luminance (Stevens exponent roughly 0.33-0.5), so a linear-in-light ramp is
// expected to look flat near the top and to leave the dark end quickly. LED-02 (2026-12-10) applies code = top * E^1.5, a
// moderate power law that shortens the perceived top plateau under that model. This is an engineering hypothesis: no study
// validates a luminance curve for breathing pacers, and 1.5 is not shown to be optimal. The exact-zero endpoint makes every
// exponent above 1 lengthen the contiguous dark gap at the exhale-to-inhale wrap (8/min, ceiling 96: 167 ms at 1.0, 401 ms
// at 1.5, 701 ms at 2.0), a possible pause cue, so a stronger exponent was not chosen.
constexpr double experimentalGamma = 1.5;
constexpr uint8_t minLegibleLevels = 3;
// Mandatory owner-approved requirement (supersedes the exact-dark-at-end-expiration rule of issue #20 for
// ACTIVE guidance): RGB(0,0,0) is never transmitted while a session is active. The minimum is a fraction of
// the permitted peak (the ambient-limited cap), default 10 %, configurable for physical calibration, and is
// raised to at least one transmitted code so that it stays non-zero after quantization. It never raises the
// peak. Darkness remains for STOP, every termination, inactive/stale snapshots and genuine faults.
// WITHDRAWN as a default (owner physical test, 2026-12-09, ADR-006 Amendment 4): the always-lit floor made the LED
// look lit most of the time and hid the breathing cycle. Default minimum is 0 = the natural zero endpoint. A
// non-zero floor remains only as a laboratory option (Config::minimum); labMinFraction is its calibration start.
constexpr double defaultMinFraction = 0, labMinFraction = .10, minFractionLow = .02, minFractionHigh = .5;       // fewer lit codes than this cannot show a smooth rise/fall: reported, never compensated

inline double luma(const Rgb& color) {
    return lumaWeights[0] * color[0] + lumaWeights[1] * color[1] + lumaWeights[2] * color[2];
}
inline double clamp01(double value) { return value < 0 ? 0 : value > 1 ? 1 : value; }
inline double clampCeiling(double value) {
    return std::isfinite(value) ? (value < minCeiling ? minCeiling : value > maxCeiling ? maxCeiling : value)
                                : defaultCeiling;
}

// Ambient illuminance for compensation. The BH1750 sits next to the LED and sees its light, so
// the effective ambient is the minimum of the most recent distinct samples: a breathing LED is
// near zero for part of every cycle, which bounds positive feedback. A failed newest sample makes
// the value unavailable (NaN), which selects the conservative floor. Self-illumination is
// reported as median minus minimum.
class AmbientEstimator {
public:
    static constexpr size_t window = 10;
    void sample(double lux);
    double value() const;
    double selfIllumination() const;
    size_t count() const { return count_; }
private:
    std::array<double, window> ring_{};
    size_t count_ = 0, cursor_ = 0;
    bool newestFailed_ = false;
};

// Colour ladder: for every code n = 0..255 of the BRIGHTEST channel, the 8-bit triplet that best reproduces the configured
// HEX colour at that intensity. Built at compile time (or at run time for tests) from the hex value alone:
//  * channel ratios r_i = c_i / max(c); ideal triplet n * r;
//  * candidates are the floor/ceil of each ideal channel (<= n, brightest channel exactly n);
//  * chosen to minimise the angle to the colour direction (equivalently maximise cos^2), ties by luminance error;
//  * no channel ever decreases from one code to the next, so the nominal luminance is monotone non-decreasing;
//  * n = 0 is exactly RGB(0,0,0).
// Near black the 8-bit grid cannot reproduce the hue (e.g. code 1 of a soft green cannot be a green tint): the residual is
// characterised by chromaErrorDegrees() and reported by tools/led_profiles, never hidden. No dithering is involved.
struct Ladder {
    uint32_t hex = 0;
    std::array<Bytes, 256> rgb{};
    double codeLuma = 0;   // nominal Rec.709 luminance per unit code of the brightest channel (sum of weight * ratio)
    constexpr double lumaAt(int n) const {
        return lumaWeights[0] * rgb[static_cast<size_t>(n)][0] + lumaWeights[1] * rgb[static_cast<size_t>(n)][1] +
               lumaWeights[2] * rgb[static_cast<size_t>(n)][2];
    }
    // Largest code whose transmitted triplet has nominal luminance <= cap (hard post-quantization bound).
    constexpr int maxLevel(double cap) const {
        int best = 0;
        for (int n = 1; n < 256; ++n) {
            if (lumaAt(n) <= cap + 1e-9) best = n; else break;
        }
        return best;
    }
};
constexpr Ladder buildLadder(uint32_t hex) {
    Ladder out;
    out.hex = hex;
    const int c[3] = {static_cast<int>(hex >> 16 & 255), static_cast<int>(hex >> 8 & 255), static_cast<int>(hex & 255)};
    int m = c[0] > c[1] ? c[0] : c[1];
    m = m > c[2] ? m : c[2];
    if (m == 0) return out;
    double r[3] = {double(c[0]) / m, double(c[1]) / m, double(c[2]) / m};
    out.codeLuma = lumaWeights[0] * r[0] + lumaWeights[1] * r[1] + lumaWeights[2] * r[2];
    const double rr = r[0] * r[0] + r[1] * r[1] + r[2] * r[2];
    Bytes previous{0, 0, 0};
    for (int n = 1; n < 256; ++n) {
        int lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
        for (int i = 0; i < 3; ++i) {
            const double ideal = n * r[i];
            lo[i] = static_cast<int>(ideal);
            hi[i] = lo[i] + (ideal > lo[i] + 1e-12 ? 1 : 0);
            if (hi[i] > n) hi[i] = n;
        }
        bool found = false;
        int best[3] = {0, 0, 0};
        double bestCos = -1, bestLumaError = 0;
        for (int mask = 0; mask < 8; ++mask) {
            int cand[3] = {0, 0, 0};
            bool ok = true;
            int top = 0;
            for (int i = 0; i < 3; ++i) {
                cand[i] = (mask >> i & 1) ? hi[i] : lo[i];
                if (cand[i] < previous[static_cast<size_t>(i)]) ok = false;   // channels never decrease: monotone luminance
                if (cand[i] > top) top = cand[i];
            }
            if (!ok || top != n) continue;
            const double dot = cand[0] * r[0] + cand[1] * r[1] + cand[2] * r[2];
            const double norm = double(cand[0]) * cand[0] + double(cand[1]) * cand[1] + double(cand[2]) * cand[2];
            const double cosSquared = dot * dot / (norm * rr);
            const double lumaError = lumaWeights[0] * cand[0] + lumaWeights[1] * cand[1] + lumaWeights[2] * cand[2] - n * out.codeLuma;
            const double absError = lumaError < 0 ? -lumaError : lumaError;
            if (!found || cosSquared > bestCos + 1e-12 || (cosSquared > bestCos - 1e-12 && absError < bestLumaError)) {
                found = true;
                bestCos = cosSquared;
                bestLumaError = absError;
                for (int i = 0; i < 3; ++i) best[i] = cand[i];
            }
        }
        if (!found) {   // monotonicity forced above every candidate: keep the previous channels, raise the brightest
            for (int i = 0; i < 3; ++i) best[i] = previous[static_cast<size_t>(i)] > lo[i] ? previous[static_cast<size_t>(i)] : lo[i];
            int top = best[0] > best[1] ? best[0] : best[1];
            top = top > best[2] ? top : best[2];
            if (top < n) { for (int i = 0; i < 3; ++i) if (r[i] == 1) best[i] = n; }
        }
        for (int i = 0; i < 3; ++i) { out.rgb[static_cast<size_t>(n)][static_cast<size_t>(i)] = static_cast<uint8_t>(best[i]); previous[static_cast<size_t>(i)] = static_cast<uint8_t>(best[i]); }
    }
    return out;
}
inline constexpr Ladder whiteLadder = buildLadder(guidanceWhite);
inline constexpr Ladder greenLadder = buildLadder(guidanceGreen);
inline const Ladder& ladderFor(bool green) { return green ? greenLadder : whiteLadder; }
// Angle in degrees between ladder.rgb[n] and the configured colour direction (0 = exact hue). Characterisation only.
inline double chromaErrorDegrees(const Ladder& ladder, int n) {
    if (n <= 0 || n > 255) return 0;
    const int c[3] = {static_cast<int>(ladder.hex >> 16 & 255), static_cast<int>(ladder.hex >> 8 & 255), static_cast<int>(ladder.hex & 255)};
    double dot = 0, a = 0, b = 0;
    for (size_t i = 0; i < 3; ++i) { dot += ladder.rgb[static_cast<size_t>(n)][i] * double(c[i]); a += double(ladder.rgb[static_cast<size_t>(n)][i]) * ladder.rgb[static_cast<size_t>(n)][i]; b += double(c[i]) * c[i]; }
    if (a == 0 || b == 0) return 0;
    const double cosine = std::min(1.0, dot / std::sqrt(a * b));
    return std::acos(cosine) * 180 / 3.14159265358979323846;
}

// Scalar guidance output. lumaCap is the tightest of hard ceiling, ambient cap and user comfort limit; the largest code is
// the largest ladder entry whose NOMINAL luminance is <= lumaCap, checked on the quantized triplet, so the transmitted
// luminance can never exceed the cap. Exactly zero at envelope 0.
inline double scalarWeight(bool green) { return ladderFor(green).codeLuma; }
inline int scalarMaxLevel(const Ladder& ladder, double lumaCap) {
    if (!std::isfinite(lumaCap) || lumaCap <= 0) return 0;
    return ladder.maxLevel(lumaCap);
}
inline int scalarMaxLevel(double lumaCap, bool green) { return scalarMaxLevel(ladderFor(green), lumaCap); }
// Continuous (fractional) target in ladder codes. minFraction > 0 (laboratory) selects frac = m + (1 - m) * gain * E^gamma
// and a floor of one code; 0 reaches exact zero. The target never exceeds `top`.
inline double scalarTarget(const Ladder& ladder, double envelope, double gain, double lumaCap, double exponent = experimentalGamma,
                           double minFraction = 0) {
    const int top = scalarMaxLevel(ladder, lumaCap);
    if (top == 0) return 0;
    const double e = envelope > 0 ? (envelope > 1 ? 1 : envelope) : 0, g = gain > 0 ? (gain > 1 ? 1 : gain) : 0;
    const double m = std::isfinite(minFraction) && minFraction > 0 ? (minFraction > minFractionHigh ? minFractionHigh : minFraction) : 0;
    double x = top * (m + (1 - m) * g * (e > 0 ? std::pow(e, exponent) : 0));
    if (m > 0 && x < 1) x = 1;
    return x > top ? top : x;
}
inline double scalarTarget(double envelope, double gain, double lumaCap, bool green, double exponent = experimentalGamma, double minFraction = 0) {
    return scalarTarget(ladderFor(green), envelope, gain, lumaCap, exponent, minFraction);
}
inline int scalarLevel(const Ladder& ladder, double envelope, double gain, double lumaCap, double exponent = experimentalGamma,
                       double minFraction = 0) {
    const int top = scalarMaxLevel(ladder, lumaCap);
    if (top == 0) return 0;
    if (minFraction <= 0 && (!(envelope > 0) || !(gain > 0))) return 0;
    const int n = static_cast<int>(std::floor(scalarTarget(ladder, envelope, gain, lumaCap, exponent, minFraction) + .5));
    return n < 0 ? 0 : n > top ? top : n;
}
inline int scalarLevel(double envelope, double gain, double lumaCap, bool green, double exponent = experimentalGamma, double minFraction = 0) {
    return scalarLevel(ladderFor(green), envelope, gain, lumaCap, exponent, minFraction);
}
inline Bytes scalarRgb(const Ladder& ladder, int level) { return ladder.rgb[static_cast<size_t>(level < 0 ? 0 : level > 255 ? 255 : level)]; }
inline Bytes scalarRgb(bool green, int level) { return scalarRgb(ladderFor(green), level); }

// Fraction of the ambient range available for a filtered illuminance. NaN (sensor failure) selects the floor.
double ambientFraction(double lux, double floorFraction = ambientFloorFraction);
inline double clampDarkFraction(double v) { return std::isfinite(v) ? (v < darkFractionLow ? darkFractionLow : v > darkFractionHigh ? darkFractionHigh : v) : ambientFloorFraction; }
// Smooth 0..1 amplitude ramp after authorization over startupSeconds (legacy, kept for the comparison tests).
double startupGain(double elapsedSeconds);
// Startup ramp bounded to the FIRST INHALATION: the gain reaches 1 exactly at the first peak, so the first peak is the
// intended peak and no amplitude growth is ever added to an exhalation (the old 6 s ramp shifted the first peak into
// the exhalation and made cycle 2 look like an extra inhalation). Monotone, so E*gain has a single maximum.
double startupGain(double elapsedSeconds, double inhaleSeconds);
// Everything the renderer needs. Evaluated at 50 Hz by the controller and at the renderer rate by
// firmware between snapshots. `generation` increments on start and on every termination.
struct Snapshot {
    uint32_t generation = 0;
    uint64_t timeUs = 0;
    double phase = 0, pace = NAN, inhale = .5;
    double gain = 1;
    bool green = false;              // guidance colour of this cycle (false = white, true = guidanceGreen)
    bool active = false;
    double lumaLimit = maxCeiling;   // ambient-limited ceiling in gray-equivalent code; hard post-quantization bound
    double minFraction = 0;          // always-lit minimum as a fraction of the permitted peak (0 = legacy exact dark)
    bool dither = false;             // laboratory A/B only: renderer-level first-order accumulation between adjacent codes
    uint8_t stage = 1;               // controller stage: 0 baseline, 1 guidance, 2 post-session (dark by design)
};

// WS2812 wire encoding, explicit GRB. One symbol is level 1 for `high` then level 0 for `low`, in
// 0.1 us ticks at the 10 MHz RMT clock. Timings equal the pinned Arduino-ESP32 3.3.9 rgbLedWriteOrdered
// (T1H 0.8/T1L 0.4, T0H 0.4/T0L 0.8 us), which is reproduced here only so that a bounded-timeout
// transmit can be used; the host test pins the channel order and bit patterns.
struct Symbol { uint8_t high, low; };
inline std::array<Symbol, 24> encodeGrb(const Bytes& rgb) {
    const uint8_t wire[3] = {rgb[1], rgb[0], rgb[2]};
    std::array<Symbol, 24> out{};
    for (size_t channel = 0, i = 0; channel < 3; ++channel)
        for (int bit = 0; bit < 8; ++bit, ++i) out[i] = (wire[channel] >> (7 - bit) & 1) ? Symbol{8, 4} : Symbol{4, 8};
    return out;
}

// Why a frame is dark. Everything except None is a deliberate or fault-class darkness; none occurs
// during healthy active guidance with a minimum fraction configured.
// Expected darkness (not a fault): Envelope = the natural end-expiration zero, Quantization = the envelope is above
// zero but below half a code (the dark plateau of a low ceiling), Stage = baseline/post stage without guidance,
// Terminated = the dark frame that follows STOP/termination. Unexpected: Stale, InvalidInput, ZeroCap.
enum class DarkCause : uint8_t { None, Inactive, Stale, InvalidInput, Envelope, ZeroCap, Terminated, Quantization, Stage };
constexpr size_t darkCauseCount = 9;
inline bool expectedDark(DarkCause cause) {
    return cause == DarkCause::Envelope || cause == DarkCause::Quantization || cause == DarkCause::Stage ||
           cause == DarkCause::Terminated || cause == DarkCause::None;
}
inline const char* darkCauseName(DarkCause cause) {
    switch (cause) {
    case DarkCause::None: return "lit";
    case DarkCause::Inactive: return "no session";
    case DarkCause::Stale: return "stale snapshot (controller not updating within 120 ms)";
    case DarkCause::InvalidInput: return "invalid guide input (non-finite phase or pace)";
    case DarkCause::Envelope: return "normal end-expiration zero";
    case DarkCause::Quantization: return "quantization plateau (envelope above zero but below half a code)";
    case DarkCause::Stage: return "baseline or post-session stage (no guidance by design)";
    case DarkCause::ZeroCap: return "ambient cap below one code";
    case DarkCause::Terminated: return "generation terminated (STOP or termination)";
    }
    return "?";
}
struct Frame {
    Bytes rgb{};
    double envelope = 0, drive = 0, phase = 0;
    double requested = 0;    // fractional target in transmitted codes before quantization / accumulation
    int top = 0;             // transmitted codes available under the current cap
    bool dark = true, green = false;
    DarkCause cause = DarkCause::Inactive;
};

// Records dark frames while a session is authorized, by cause. Expected darkness (the natural end-expiration
// zero, quantization plateaus, baseline/post stages, the frame after STOP) is counted per cause in `frames` but
// never opens an "unexpected dark interval"; only Stale, InvalidInput and ZeroCap do. `intervals`,
// `longestMs`, `lastCause` and `lastAtUs` therefore describe unexpected darkness only. Shared by the firmware
// renderer task and the host tests.
struct DarkLog {
    uint32_t frames[darkCauseCount]{};
    uint32_t intervals = 0, longestMs = 0;
    uint8_t lastCause = 0;
    uint64_t lastAtUs = 0;
    void observe(bool sessionActive, const Frame& frame, uint64_t nowUs) {
        if (!sessionActive || !frame.dark) { open_ = false; return; }
        const size_t cause = static_cast<size_t>(frame.cause);
        if (cause < darkCauseCount) ++frames[cause];
        if (expectedDark(frame.cause)) { open_ = false; return; }
        lastCause = static_cast<uint8_t>(cause);
        lastAtUs = nowUs;
        if (!open_) { open_ = true; startUs_ = nowUs; ++intervals; }
        const uint32_t ms = static_cast<uint32_t>((nowUs - startUs_) / 1000);
        if (ms > longestMs) longestMs = ms;
    }
private:
    bool open_ = false;
    uint64_t startUs_ = 0;
};

// Bounded frame-interval statistics (no allocation, fixed size): 1 ms bins for 0..31 ms, then [32,48), [48,80), [80,160),
// >=160 ms. Percentiles are the lower edge of the bin holding the quantile (exact to 1 ms below 32 ms). `missed` counts
// the frame slots lost by intervals longer than 1.5 nominal periods. Shared by the firmware renderer/control tasks and
// the host tests.
class IntervalStats {
public:
    static constexpr size_t bins = 36;
    uint32_t hist[bins]{};
    uint32_t count = 0, missed = 0, maxUs = 0;
    uint64_t sumUs = 0, worstAtMs = 0;
    uint8_t worstFlags = 0;
    static size_t binOf(uint32_t ms) { return ms < 32 ? ms : ms < 48 ? 32 : ms < 80 ? 33 : ms < 160 ? 34 : 35; }
    static uint32_t binLowerMs(size_t bin) { return bin < 32 ? uint32_t(bin) : bin == 32 ? 32 : bin == 33 ? 48 : bin == 34 ? 80 : 160; }
    void observe(uint32_t intervalUs, uint32_t nominalUs, uint64_t atMs, uint8_t flags) {
        ++hist[binOf(intervalUs / 1000)];
        ++count;
        sumUs += intervalUs;
        if (nominalUs && intervalUs > nominalUs + nominalUs / 2) missed += std::max<uint32_t>(1, (intervalUs + nominalUs / 2) / nominalUs - 1);
        if (intervalUs > maxUs) { maxUs = intervalUs; worstAtMs = atMs; worstFlags = flags; }
    }
    uint32_t percentileMs(double q) const {
        if (!count) return 0;
        const uint32_t need = static_cast<uint32_t>(std::ceil(q * count));
        uint32_t seen = 0;
        for (size_t b = 0; b < bins; ++b) {
            seen += hist[b];
            if (seen >= std::max<uint32_t>(1, need)) return binLowerMs(b);
        }
        return maxUs / 1000;
    }
    double meanUs() const { return count ? double(sumUs) / count : 0; }
};
// What the system was doing when an interval was measured. Startup = the first 15 s after boot; WifiActivation = the 3 s
// after the access point was started; Dashboard = access point enabled (clients may poll); Steady = none of those.
enum class TimingContext : uint8_t { Startup, Steady, WifiActivation, Dashboard };
constexpr size_t timingContextCount = 4;
struct TimingBook {
    IntervalStats context[timingContextCount];
    void observe(TimingContext c, uint32_t intervalUs, uint32_t nominalUs, uint64_t atMs, uint8_t flags) {
        context[static_cast<size_t>(c)].observe(intervalUs, nominalUs, atMs, flags);
    }
};
inline TimingContext timingContextFor(uint64_t uptimeMs, bool wifiEnabled, uint64_t wifiStartedMs) {
    if (uptimeMs < 15000) return TimingContext::Startup;
    if (wifiEnabled && uptimeMs >= wifiStartedMs && uptimeMs - wifiStartedMs < 3000) return TimingContext::WifiActivation;
    return wifiEnabled ? TimingContext::Dashboard : TimingContext::Steady;
}

// Per-breathing-cycle summary of the ACTUAL transmitted codes (the renderer's frames, not the ideal envelope): number of
// distinct non-zero codes, the largest code, the longest zero plateau and the longest plateau at the cycle's largest
// code, the cycle duration and the direction reversals beyond the single rise/fall. A cycle closes when the frame phase
// wraps. `last` is the most recent COMPLETED cycle; the first (possibly partial) cycle of a session is still complete
// because a session starts at phase 0. Fixed size, no allocation.
struct CycleSummary {
    bool valid = false;
    uint16_t distinctNonZero = 0, peakCode = 0, availableCodes = 0, extraReversals = 0;
    uint32_t zeroPlateauMs = 0, peakPlateauMs = 0, cycleMs = 0;
    uint8_t requestedRgb[3]{}, transmittedPeak[3]{};
    double requestedPeak = 0;
};
class CycleTracker {
public:
    CycleSummary last;
    void reset() { *this = CycleTracker(); }
    void observe(bool active, const Frame& frame, uint64_t nowUs) {
        if (!active) { if (running_) reset(); return; }
        const int code = std::max({frame.rgb[0], frame.rgb[1], frame.rgb[2]});
        if (running_ && frame.phase + 3.0 < prevPhase_) close(nowUs);   // phase wrapped: the cycle ended
        if (!running_) { begin(nowUs); }
        const uint32_t dt = prevUs_ && nowUs > prevUs_ ? static_cast<uint32_t>(std::min<uint64_t>(nowUs - prevUs_, 1000000)) / 1000 : 0;
        // time is attributed to the code that was displayed during the interval that just ended
        if (dt) {
            zeroRun_ = prevCode_ == 0 ? zeroRun_ + dt : 0;
            if (zeroRun_ > zeroLongest_) zeroLongest_ = zeroRun_;
            if (prevCode_ == maxCode_ && maxCode_ > 0) { peakRun_ += dt; if (peakRun_ > peakLongest_) peakLongest_ = peakRun_; }
            else peakRun_ = 0;
        }
        if (code > maxCode_) { maxCode_ = code; peakRun_ = 0; peakLongest_ = 0; }
        if (code > 0) seen_[code >> 6] |= uint64_t(1) << (code & 63);
        if (code != prevCode_ && prevCode_ >= 0) {
            const int dir = code > prevCode_ ? 1 : -1;
            if (lastDir_ != 0 && dir != lastDir_) ++changes_;
            lastDir_ = dir;
        }
        if (frame.top > availableCodes_) availableCodes_ = frame.top;
        if (code == maxCode_) { reqPeak_ = frame.requested; for (int i = 0; i < 3; ++i) peakRgb_[i] = frame.rgb[i]; }
        prevCode_ = code; prevUs_ = nowUs; prevPhase_ = frame.phase;
    }
private:
    bool running_ = false;
    int prevCode_ = -1, maxCode_ = 0, lastDir_ = 0, availableCodes_ = 0;
    uint32_t zeroRun_ = 0, zeroLongest_ = 0, peakRun_ = 0, peakLongest_ = 0, changes_ = 0;
    uint64_t prevUs_ = 0, startUs_ = 0, seen_[4]{};
    double prevPhase_ = 0, reqPeak_ = 0;
    uint8_t peakRgb_[3]{};
    void begin(uint64_t nowUs) {
        // The zero plateau straddles the cycle boundary (end of exhalation + start of the next inhalation): the running
        // zero is carried into the new cycle so the plateau is measured whole.
        running_ = true; startUs_ = nowUs; maxCode_ = 0; lastDir_ = 0; changes_ = 0; zeroLongest_ = zeroRun_; peakRun_ = peakLongest_ = 0;
        for (auto& w : seen_) w = 0;
        availableCodes_ = 0;
    }
    void close(uint64_t nowUs) {
        CycleSummary c;
        c.valid = true;
        uint16_t n = 0;
        for (auto w : seen_) for (; w; w &= w - 1) ++n;
        c.distinctNonZero = n;
        c.peakCode = static_cast<uint16_t>(maxCode_);
        c.availableCodes = static_cast<uint16_t>(availableCodes_);
        c.extraReversals = static_cast<uint16_t>(changes_ > 1 ? changes_ - 1 : 0);   // rise->fall is one change; more are reversals
        c.zeroPlateauMs = zeroLongest_;
        c.peakPlateauMs = peakLongest_;
        c.cycleMs = static_cast<uint32_t>((nowUs - startUs_) / 1000);
        c.requestedPeak = reqPeak_;
        for (int i = 0; i < 3; ++i) c.transmittedPeak[i] = peakRgb_[i];
        last = c;
        running_ = false;
    }
};

// Invalidates in-flight or delayed snapshots of terminated sessions. The controller calls
// terminate(generation) before any other termination work; a snapshot of that generation or an
// older one can then never produce light, however late it arrives.
class Gate {
public:
    bool allow(const Snapshot& snapshot) const { return snapshot.active && snapshot.generation > terminated_; }
    void terminate(uint32_t generation) { if (generation > terminated_) terminated_ = generation; }
    uint32_t terminated() const { return terminated_; }
private:
    uint32_t terminated_ = 0;
};

// Renderer evaluation. Extrapolates phase within a bounded age only; stale or inactive snapshots
// are exactly dark. `maxAgeUs` bounds extrapolation. A snapshot stamped up to `skewUs` AFTER the renderer's own
// clock reading is a publish/read ordering artefact (the control task preempts the renderer between its clock read
// and its snapshot read), not staleness: it is evaluated at age 0 instead of producing a dark frame.
class Renderer {
public:
    static constexpr uint64_t maxAgeUs = 120000, skewUs = 10000;
    Frame evaluate(const Snapshot& snapshot, uint64_t nowUs);
    void reset() { accumulator_ = .5; }
    // Colour ladders (default: the two guidance constants). Tests substitute ladders built from other HEX values to
    // demonstrate that nothing here depends on a particular colour.
    void setGuidance(const Ladder* white, const Ladder* green) { white_ = white ? white : &whiteLadder; green_ = green ? green : &greenLadder; }
private:
    const Ladder* white_ = &whiteLadder;
    const Ladder* green_ = &greenLadder;
    double accumulator_ = .5;   // first-order error diffusion state, reset whenever the output goes dark
};

// The renderer's transport step, shared by firmware and host tests so the real decision path is
// what gets tested. `terminated()` returns the newest terminated generation and is read before
// evaluation, again immediately before the transmit, and again after it. `write(rgb)` transmits
// one frame. If a termination arrives after the last pre-send check, the frame that was already
// handed to the driver cannot be recalled: it is followed at once by a dark frame, and the event
// is counted in `lateDark`. The exposure is bounded by one transmission plus scheduling
// latency and is NOT verified on hardware.
class Transport {
public:
    struct Result {
        bool wrote = false, lateDark = false, blocked = false, failed = false;
        Frame frame;
    };
    template <class Write, class Terminated>
    Result step(const Snapshot& snapshot, uint64_t nowUs, Write&& write, Terminated&& terminated) {
        Result result;
        const bool permitted = snapshot.active && snapshot.generation > terminated();
        if (permitted) result.frame = renderer_.evaluate(snapshot, nowUs);
        else {
            renderer_.reset();
            if (snapshot.active) result.frame.cause = DarkCause::Terminated;
        }
        const uint64_t refresh = result.frame.dark ? darkRefreshUs : litRefreshUs;
        const bool changed = !haveLast_ || result.frame.rgb != last_;
        if (!changed && nowUs - lastWriteUs_ < refresh) return result;
        // Last chance before the transmit: a lit frame of a terminated generation is replaced.
        if (!result.frame.dark && snapshot.generation <= terminated()) {
            result.frame = Frame{};
            renderer_.reset();
            result.blocked = true;
            ++blocked_;
        }
        // write() returns false on a transmit error or timeout. The LED state is then unknown, so the
        // next step is forced to transmit again (dark if the session ended).
        if (send(write, result.frame.rgb, nowUs)) result.wrote = true;
        else result.failed = true;
        if (!result.frame.dark && snapshot.generation <= terminated()) {
            renderer_.reset();
            result.lateDark = true;
            result.frame = Frame{};
            ++lateDark_;
            if (!send(write, Bytes{}, nowUs)) result.failed = true;
        }
        return result;
    }
    void forceRefresh() { haveLast_ = false; }
    uint32_t failures() const { return failures_; }
    uint32_t consecutiveFailures() const { return consecutive_; }
    uint32_t writes() const { return writes_; }
    uint32_t blocked() const { return blocked_; }
    uint32_t lateDark() const { return lateDark_; }
    const Bytes& last() const { return last_; }
    static constexpr uint64_t darkRefreshUs = 100000, litRefreshUs = 250000;
private:
    template <class Write>
    bool send(Write&& write, const Bytes& rgb, uint64_t nowUs) {
        if (write(rgb)) {
            last_ = rgb;
            haveLast_ = true;
            lastWriteUs_ = nowUs;
            consecutive_ = 0;
            ++writes_;
            return true;
        }
        haveLast_ = false;
        ++failures_;
        ++consecutive_;
        return false;
    }
    Renderer renderer_;
    Bytes last_{};
    bool haveLast_ = false;
    uint64_t lastWriteUs_ = 0;
    uint32_t writes_ = 0, blocked_ = 0, lateDark_ = 0, failures_ = 0, consecutive_ = 0;
};
}
}
