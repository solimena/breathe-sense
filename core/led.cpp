#include "led.hpp"

#include "breathe.hpp"

#include <algorithm>

namespace bs {
namespace led {
namespace {
Rgb lerp(const Rgb& a, const Rgb& b, double t) {
    return {a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t};
}
}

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

Rgb palette(PaletteId id, double mix) {
    mix = clamp01(std::isfinite(mix) ? mix : 0);
    return id == PaletteId::BenchGreenWhite ? lerp(white, softGreen, mix) : lerp(prodBlue, prodGreen, mix);
}

double ambientFraction(double lux) {
    if (!std::isfinite(lux) || lux < 0) return ambientFloorFraction;
    const double position = clamp01(std::log1p(lux) / std::log1p(ambientFullLux));
    return ambientFloorFraction + (1 - ambientFloorFraction) * position;
}

double scaleFor(const Rgb& color, double lumaCode) {
    const double y = luma(color);
    return y > 0 ? clamp01(lumaCode / y) : 0;
}

double startupGain(double elapsedSeconds) {
    const double t = clamp01(elapsedSeconds / startupSeconds);
    return t * t * (3 - 2 * t);
}

double perceptual(double envelope) {
    return envelope <= 0 ? 0 : std::pow(std::min(1.0, envelope), gamma);
}

Bytes roundBytes(const Rgb& target) {
    Bytes out{};
    for (size_t c = 0; c < 3; ++c)
        out[c] = static_cast<uint8_t>(std::clamp(std::floor(target[c] + .5), 0.0, 255.0));
    return out;
}

Bytes Quantizer::step(const Rgb& target, int direction, double lumaLimit) {
    const double limit = std::isfinite(lumaLimit) ? std::min(lumaLimit, maxCeiling) : maxCeiling;
    Rgb clipped{};
    for (size_t c = 0; c < 3; ++c) clipped[c] = std::clamp(target[c], 0.0, 255.0);
    Bytes best{};
    double bestCost = INFINITY;
    // Pass 0 honours the cosmetic monotone constraint; pass 1 (only when pass 0 finds nothing)
    // drops it. The luminance limit is never dropped.
    for (int pass = 0; pass < 2 && !std::isfinite(bestCost); ++pass)
    for (unsigned mask = 0; mask < 8; ++mask) {
        Bytes candidate{};
        bool allowed = true;
        double error[3];
        for (size_t c = 0; c < 3; ++c) {
            const double low = std::floor(clipped[c]);
            const double value = (mask >> c & 1) && low < 255 && clipped[c] > low ? low + 1 : low;
            candidate[c] = static_cast<uint8_t>(value);
            error[c] = value - clipped[c];
            // The monotone constraint relaxes only when the target itself moved against the
            // envelope direction by more than one code (a hue crossfade), never for rounding.
            if (pass == 0 && valid_ && direction > 0 && candidate[c] < previous_[c] && clipped[c] >= previous_[c] - 1) allowed = false;
            if (pass == 0 && valid_ && direction < 0 && candidate[c] > previous_[c] && clipped[c] <= previous_[c] + 1) allowed = false;
        }
        if (!allowed) continue;
        if (luma({double(candidate[0]), double(candidate[1]), double(candidate[2])}) > limit + 1e-9) continue;
        const double ey = lumaWeights[0] * error[0] + lumaWeights[1] * error[1] + lumaWeights[2] * error[2];
        const double chroma = (error[0] - ey) * (error[0] - ey) + (error[1] - ey) * (error[1] - ey) +
                              (error[2] - ey) * (error[2] - ey);
        const double cost = ey * ey + chromaPenalty * chroma;
        if (cost < bestCost) {
            bestCost = cost;
            best = candidate;
        }
    }
    // No candidate satisfies the limit (target above the limit, which callers must not produce):
    // scale the floor candidate down until it does, ending in exact dark.
    if (!std::isfinite(bestCost)) {
        best = {static_cast<uint8_t>(clipped[0]), static_cast<uint8_t>(clipped[1]), static_cast<uint8_t>(clipped[2])};
        while (luma({double(best[0]), double(best[1]), double(best[2])}) > limit + 1e-9 && (best[0] | best[1] | best[2]))
            for (auto& channel : best) channel = static_cast<uint8_t>(channel * 3 / 4);
    }
    // A target of exactly zero is always exactly dark.
    if (clipped[0] == 0 && clipped[1] == 0 && clipped[2] == 0) best = {};
    previous_ = best;
    valid_ = true;
    return best;
}

Frame Renderer::evaluate(const Snapshot& s, uint64_t nowUs) {
    Frame out;
    const bool fresh = nowUs >= s.timeUs && nowUs - s.timeUs <= maxAgeUs;
    if (!s.active || !fresh || !std::isfinite(s.pace) || s.pace <= 0 || !std::isfinite(s.phase)) {
        quantizer_.reset();
        return out;
    }
    const double seconds = double(nowUs - s.timeUs) / 1e6;
    double phase = std::fmod(s.phase + tau * s.pace / 60 * seconds, tau);
    if (phase < 0) phase += tau;
    out.phase = phase;
    out.envelope = envelope(phase, s.inhale);
    out.drive = s.scale * clamp01(s.gain) * perceptual(out.envelope);
    const Rgb color = palette(s.palette, s.mix);
    const Rgb target{color[0] * out.drive, color[1] * out.drive, color[2] * out.drive};
    const int direction = phase / tau < s.inhale ? 1 : -1;
    out.rgb = quantizer_.step(target, direction, s.lumaLimit);
    out.dark = out.rgb[0] == 0 && out.rgb[1] == 0 && out.rgb[2] == 0;
    return out;
}
}
}
