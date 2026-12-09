#include "led.hpp"

#include "breathe.hpp"

#include <algorithm>

namespace bs {
namespace led {
void AmbientEstimator::sample(double lux) {
    newestFailed_ = !std::isfinite(lux) || lux < 0;
    if (newestFailed_) return;
    ring_[cursor_] = lux;
    cursor_ = (cursor_ + 1) % window;
    count_ = std::min(count_ + 1, window);
}
double AmbientEstimator::value() const {
    if (newestFailed_ || !count_) return NAN;
    double low = ring_[0];
    for (size_t i = 1; i < count_; ++i) low = std::min(low, ring_[i]);
    return low;
}
double AmbientEstimator::selfIllumination() const {
    if (newestFailed_ || count_ < 3) return NAN;
    std::array<double, window> sorted = ring_;
    std::sort(sorted.begin(), sorted.begin() + count_);
    return (sorted[(count_ - 1) / 2] + sorted[count_ / 2]) / 2 - sorted[0];
}

double ambientFraction(double lux, double floorFraction) {
    const double floor = clampDarkFraction(floorFraction);
    if (!std::isfinite(lux) || lux < 0) return floor;
    const double position = clamp01(std::log1p(lux) / std::log1p(ambientFullLux));
    return floor + (1 - floor) * position;
}

double startupGain(double elapsedSeconds) {
    const double t = clamp01(elapsedSeconds / startupSeconds);
    return t * t * (3 - 2 * t);
}

double startupGain(double elapsedSeconds, double inhaleSeconds) {
    if (!(inhaleSeconds > 0) || !std::isfinite(inhaleSeconds)) return 1;
    const double t = clamp01(elapsedSeconds / std::min(inhaleSeconds, startupSeconds));
    return t * t * (3 - 2 * t);
}

Frame Renderer::evaluate(const Snapshot& s, uint64_t nowUs) {
    Frame out;
    const bool early = nowUs < s.timeUs;   // snapshot stamped after the renderer's clock reading (publish/read ordering)
    const bool fresh = early ? s.timeUs - nowUs <= skewUs : nowUs - s.timeUs <= maxAgeUs;
    if (!s.active || !fresh || !std::isfinite(s.pace) || s.pace <= 0 || !std::isfinite(s.phase)) {
        accumulator_ = .5;
        out.cause = !s.active ? DarkCause::Inactive : !fresh ? DarkCause::Stale
                    : s.stage != 1 ? DarkCause::Stage : DarkCause::InvalidInput;
        return out;
    }
    const double seconds = early ? 0 : double(nowUs - s.timeUs) / 1e6;
    double phase = s.phase + tau * s.pace / 60 * seconds;
    // Extrapolation across a cycle boundary wraps instead of clamping: a clamp inserted up to one controller
    // period (20 ms) of artificial dark/hold at every end-expiration. The wrapped phase uses the previous
    // snapshot's colour and timing for at most that interval, where the envelope is below one code anyway; the
    // controller commits colour and timing changes at the boundary of its own tick.
    if (phase >= tau) phase = std::fmod(phase, tau);
    if (phase < 0) phase += tau;
    out.phase = phase;
    out.envelope = envelope(phase, s.inhale);
    const Ladder& ladder = s.green ? *green_ : *white_;
    const double cap = std::min(s.lumaLimit, maxCeiling);
    out.green = s.green;
    out.top = scalarMaxLevel(ladder, cap);
    out.requested = scalarTarget(ladder, out.envelope, s.gain, cap, experimentalGamma, s.minFraction);
    int level;
    if (s.dither && out.top > 0) {
        // Laboratory A/B only. First-order accumulation between the two adjacent codes: the mean over frames
        // equals the fractional target, the value never leaves [floor(x), ceil(x)] and never exceeds the cap.
        const double v = out.requested + accumulator_;
        level = std::min(out.top, static_cast<int>(std::floor(v)));
        accumulator_ = v - level;
        if (accumulator_ >= 1) accumulator_ = .999999;   // clipped at the cap
    } else {
        level = scalarLevel(ladder, out.envelope, s.gain, cap, experimentalGamma, s.minFraction);
        accumulator_ = .5;
    }
    if (s.minFraction > 0 && out.top > 0 && level < 1) level = 1;   // laboratory floor only
    out.rgb = scalarRgb(ladder, level);
    out.drive = level / 255.0;
    out.dark = level == 0;
    out.cause = level != 0 ? DarkCause::None
                : out.top == 0 ? DarkCause::ZeroCap
                : out.envelope <= 1e-9 ? DarkCause::Envelope : DarkCause::Quantization;
    return out;
}
}
}
