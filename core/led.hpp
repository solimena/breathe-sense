#pragma once
// Shared LED model. Pure, clock-free math used by the 50 Hz controller, the
// firmware renderer task, host tests and WASM. No hardware access.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace bs {
namespace led {
using Rgb = std::array<double, 3>;
using Bytes = std::array<uint8_t, 3>;

enum class PaletteId : uint8_t {
    Production = 0,   // binding policy: blue fixed guidance, green on validated lock
    BenchGreenWhite   // owner-requested, isolated bench mode pending approval
};

// Perceptual mapping exponent applied to the cosine envelope. Candidate 1.6 (previous build: 2.2).
// Chosen from quantization arithmetic: higher exponents lengthen the dark plateau at a low ceiling
// (about 32% of a cycle at 2.2, 12-14% at 1.0) without reducing the largest code step. Candidate,
// evaluated in tests/contract.cpp (monotonicity, steps, dark plateaus); not
// validated against real optical output.
#ifndef BS_LED_GAMMA
#define BS_LED_GAMMA 1.6
#endif
constexpr double gamma = BS_LED_GAMMA;
// Nominal Rec.709 luminance weights. The true WS2812 channel efficacies are
// unknown until H0 optical measurement.
constexpr Rgb lumaWeights{.2126, .7152, .0722};

// Conservative bench comfort ceiling, expressed as the gray-equivalent 8-bit
// code that has the same nominal luminance as the peak colour. The ceiling is
// independent of ambient compensation and is never exceeded by it.
constexpr double defaultCeiling = 10;
constexpr double minCeiling = 4;
constexpr double maxCeiling = 16;     // hard bound; the previous physical build reached code ~36 at 31 lux
// Ambient map candidates (issue #20 addendum). The previous map (floor 0.5, full at 100 lux) still
// allowed code 5 at ceiling 10 in a dark room. The current candidate lowers the dark/missing-lux
// floor to 0.3 and reaches the full ceiling only at 300 lux; it is below the previous map at every
// lux and never above 1. Not a validated lux-to-comfort calibration; BH1750 reads ambient
// illuminance, not source luminance or retinal exposure.
constexpr double ambientFloorFraction = .3;   // dark-room, missing-lux and stale-lux fraction of the ceiling
constexpr double ambientFullLux = 300;        // lux at which the ceiling is fully available
constexpr double previousFloorFraction = .5, previousFullLux = 100;   // previous candidate, kept for the comparison test
constexpr double startupSeconds = 6;          // upper bound of the smooth amplitude ramp after authorization (see startupGain)
constexpr double ambientTauUp = 8, ambientTauDown = 2;   // seconds, first-order filters (slow up, faster bounded down)
constexpr double ambientSlewUp = .02, ambientSlewDown = .25;   // max fraction change per second
constexpr double ambientTau = ambientTauUp, ambientSlew = ambientSlewUp;   // legacy names
constexpr uint32_t signalUpDwellMs = 8000;    // raw acquisition must hold this long before green
constexpr uint32_t signalDownDwellMs = 4000;  // raw loss must hold this long before white

// Experimental scalar path (white and pure green only). Cosine-power envelope exponent 0.75 is the
// initial engineering candidate (issue #20): zero slope at the dark endpoint (E ~ x^2 gives
// E^0.75 ~ x^1.5), short dark plateau. 1.0 is the reference, 1.6 the earlier baseline. No evidence
// establishes an optimal exponent; physical comparison is pending.
constexpr double experimentalGamma = .75;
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

constexpr Rgb white{245, 245, 245};           // appearance reference #F5F5F5, not a calibrated drive
constexpr Rgb softGreen{143, 217, 170};       // appearance reference #8FD9AA, not a calibrated drive
constexpr Rgb prodBlue{155, 191, 221};
constexpr Rgb prodGreen{158, 217, 180};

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

// Scalar experimental output. weight is the nominal Rec.709 luma weight of the channel set
// (white 1, pure green 0.7152); lumaCap is the tightest of hard ceiling, ambient cap and the
// user-selected comfort limit. The largest code is floor(lumaCap / weight) and is applied AFTER
// rounding, so the transmitted nominal luma can never exceed the cap. Exactly zero at envelope 0.
inline double scalarWeight(bool green) { return green ? lumaWeights[1] : 1.0; }
inline int scalarMaxLevel(double lumaCap, bool green) {
    if (!std::isfinite(lumaCap) || lumaCap <= 0) return 0;
    const double n = std::floor(lumaCap / scalarWeight(green) + 1e-9);
    return n > 255 ? 255 : static_cast<int>(n);
}
// Continuous (fractional) target in transmitted codes. minFraction > 0 selects the always-lit mapping
// frac = m + (1 - m) * gain * E^gamma (continuous, >= m, <= 1) and a hard floor of one code; 0 selects the
// legacy mapping that reaches exact zero. The target never exceeds `top`, the hard luma bound.
inline double scalarTarget(double envelope, double gain, double lumaCap, bool green, double exponent = experimentalGamma,
                           double minFraction = 0) {
    const int top = scalarMaxLevel(lumaCap, green);
    if (top == 0) return 0;
    const double e = envelope > 0 ? (envelope > 1 ? 1 : envelope) : 0, g = gain > 0 ? (gain > 1 ? 1 : gain) : 0;
    const double m = std::isfinite(minFraction) && minFraction > 0 ? (minFraction > minFractionHigh ? minFractionHigh : minFraction) : 0;
    double x = top * (m + (1 - m) * g * (e > 0 ? std::pow(e, exponent) : 0));
    if (m > 0 && x < 1) x = 1;
    return x > top ? top : x;
}
inline int scalarLevel(double envelope, double gain, double lumaCap, bool green, double exponent = experimentalGamma,
                       double minFraction = 0) {
    const int top = scalarMaxLevel(lumaCap, green);
    if (top == 0) return 0;
    if (minFraction <= 0 && (!(envelope > 0) || !(gain > 0))) return 0;
    const int n = static_cast<int>(std::floor(scalarTarget(envelope, gain, lumaCap, green, exponent, minFraction) + .5));
    return n < 0 ? 0 : n > top ? top : n;
}
inline std::array<uint8_t, 3> scalarRgb(bool green, int level) {
    const uint8_t n = static_cast<uint8_t>(level < 0 ? 0 : level > 255 ? 255 : level);
    return green ? std::array<uint8_t, 3>{0, n, 0} : std::array<uint8_t, 3>{n, n, n};
}

// Colour at mix 0..1. Production: blue->green. Bench: neutral white->soft green.
Rgb palette(PaletteId id, double mix);
// Fraction of the ambient range available for a filtered illuminance. NaN (sensor failure) selects the floor.
double ambientFraction(double lux);
// Fraction 0..1 of the 8-bit palette corresponding to a gray-equivalent luminance code.
double scaleFor(const Rgb& color, double lumaCode);
// Smooth 0..1 amplitude ramp after authorization over startupSeconds (legacy, kept for the comparison tests).
double startupGain(double elapsedSeconds);
// Startup ramp bounded to the FIRST INHALATION: the gain reaches 1 exactly at the first peak, so the first peak is the
// intended peak and no amplitude growth is ever added to an exhalation (the old 6 s ramp shifted the first peak into
// the exhalation and made cycle 2 look like an extra inhalation). Monotone, so E*gain has a single maximum.
double startupGain(double elapsedSeconds, double inhaleSeconds);
// Perceptual mapping of the envelope: gamma power law, exactly 0 at env 0.
double perceptual(double envelope);

// Hue-preserving 8-bit quantizer. Deterministic, no temporal dithering. Searches the integer
// triplets near the target, admits only those within hueToleranceDegrees of the target colour (or
// exact black), and picks the smallest luminance error plus a small hue penalty. While
// direction != 0 the output luminance is monotone with the envelope direction.
class Quantizer {
public:
    // lumaLimit is a hard bound on the nominal luminance of the transmitted bytes, applied after
    // quantization (candidates above it are rejected; the all-floor candidate always satisfies it
    // for a target within the limit). It is also clamped to maxCeiling regardless of the caller.
    Bytes step(const Rgb& target, int direction, double lumaLimit = maxCeiling);
    void reset() { previous_ = {}; previousLuma_ = 0; valid_ = false; }
    // Maximum angle between the transmitted triplet and the target colour in RGB space. Candidate
    // value, not photometrically validated: it bounds hue error in code space only.
    static constexpr double hueToleranceDegrees = 6;
    static constexpr double hueCos2 = .98907;   // cos(6 deg)^2
    static constexpr double hueWeight = 300;    // cost of residual angle against luminance error
private:
    Bytes previous_{};
    double previousLuma_ = 0;
    bool valid_ = false;
};
Bytes roundBytes(const Rgb& target);

// Everything the renderer needs. Evaluated at 50 Hz by the controller and at the renderer rate by
// firmware between snapshots. `generation` increments on start and on every termination.
struct Snapshot {
    uint32_t generation = 0;
    uint64_t timeUs = 0;
    double phase = 0, pace = NAN, inhale = .5;
    double scale = 0, gain = 1, mix = 0;
    PaletteId palette = PaletteId::Production;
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
    bool dark = true;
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
    void reset() { quantizer_.reset(); accumulator_ = .5; }
private:
    Quantizer quantizer_;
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
