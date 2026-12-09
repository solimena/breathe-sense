#pragma once
// Shared LED model. Pure, clock-free math used by the 50 Hz controller, the
// firmware renderer task, host tests and WASM. No hardware access.
#include <array>
#include <cmath>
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
constexpr double ambientFloorFraction = .5;   // dark-room and missing-lux fraction of the ceiling
constexpr double ambientFullLux = 100;        // lux at which the ceiling is fully available
constexpr double startupSeconds = 6;          // smooth amplitude ramp after authorization
constexpr double ambientTau = 8;              // seconds, first-order filter
constexpr double ambientSlew = .05;           // max fraction change per second
constexpr uint32_t signalUpDwellMs = 8000;    // raw acquisition must hold this long before green
constexpr uint32_t signalDownDwellMs = 4000;  // raw loss must hold this long before white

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

// Colour at mix 0..1. Production: blue->green. Bench: neutral white->soft green.
Rgb palette(PaletteId id, double mix);
// Fraction of the ambient range available for a filtered illuminance. NaN (sensor failure) selects the floor.
double ambientFraction(double lux);
// Fraction 0..1 of the 8-bit palette corresponding to a gray-equivalent luminance code.
double scaleFor(const Rgb& color, double lumaCode);
// Smooth 0..1 amplitude ramp after authorization.
double startupGain(double elapsedSeconds);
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

struct Frame {
    Bytes rgb{};
    double envelope = 0, drive = 0, phase = 0;
    bool dark = true;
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
// are exactly dark. `maxAgeUs` bounds extrapolation.
class Renderer {
public:
    static constexpr uint64_t maxAgeUs = 120000;
    Frame evaluate(const Snapshot& snapshot, uint64_t nowUs);
    void reset() { quantizer_.reset(); }
private:
    Quantizer quantizer_;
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
        else renderer_.reset();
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
