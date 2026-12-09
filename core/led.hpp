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

// Joint, monotonic 8-bit quantizer. Deterministic, no temporal dithering. Chooses among the 8
// floor/ceil neighbours the triple with the smallest weighted luminance error plus a penalised
// chroma error. While direction != 0 each channel is constrained to be monotone with the
// previous output, so a fixed-envelope half-cycle cannot step backwards.
class Quantizer {
public:
    Bytes step(const Rgb& target, int direction);
    void reset() { previous_ = {}; valid_ = false; }
    static constexpr double chromaPenalty = .15;
private:
    Bytes previous_{};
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
};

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
}
}
