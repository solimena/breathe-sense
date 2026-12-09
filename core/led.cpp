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

double startupGain(double elapsedSeconds, double inhaleSeconds) {
    if (!(inhaleSeconds > 0) || !std::isfinite(inhaleSeconds)) return 1;
    const double t = clamp01(elapsedSeconds / std::min(inhaleSeconds, startupSeconds));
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
    Rgb ref{};
    for (size_t c = 0; c < 3; ++c) ref[c] = std::isfinite(target[c]) ? std::clamp(target[c], 0.0, 255.0) : 0.0;
    const double refNorm2 = ref[0] * ref[0] + ref[1] * ref[1] + ref[2] * ref[2];
    Bytes best{};
    // A target of exactly zero is always exactly dark.
    if (refNorm2 == 0) {
        previous_ = best;
        previousLuma_ = 0;
        valid_ = true;
        return best;
    }
    const double wanted = luma(ref);
    // Colour fidelity first. A candidate is admissible only if its direction in RGB lies within
    // hueTolerance of the target colour, so no single-channel (red/blue/green-only) or other
    // off-palette triplet can ever be transmitted. Exact black is always admissible: when no
    // hue-preserving code is near the target the output is dark, which lengthens the dark plateau
    // and makes the first lit step larger instead of hiding the cost behind a wrong hue.
    // Pass 0 also keeps the luminance monotone with the envelope direction; pass 1 drops that
    // cosmetic rule if nothing fits. The luminance limit and the hue bound are never dropped.
    double bestCost = INFINITY;
    for (int pass = 0; pass < 2 && !std::isfinite(bestCost); ++pass) {
        const auto monotone = [&](double y) {
            if (pass > 0 || !valid_) return true;
            if (direction > 0) return !(y < previousLuma_ - 1e-9 && wanted >= previousLuma_ - 1);
            if (direction < 0) return !(y > previousLuma_ + 1e-9 && wanted <= previousLuma_ + 1);
            return true;
        };
        if (monotone(0)) {
            bestCost = wanted * wanted;
            best = {};
        }
        int low[3], high[3];
        for (size_t c = 0; c < 3; ++c) {
            low[c] = std::max(0, static_cast<int>(std::floor(ref[c])) - 1);
            high[c] = std::min(255, static_cast<int>(std::floor(ref[c])) + 2);
        }
        for (int r = low[0]; r <= high[0]; ++r)
            for (int g = low[1]; g <= high[1]; ++g)
                for (int b = low[2]; b <= high[2]; ++b) {
                    const double norm2 = double(r) * r + double(g) * g + double(b) * b;
                    if (norm2 == 0) continue;
                    const double dot = r * ref[0] + g * ref[1] + b * ref[2];
                    const double cos2 = dot * dot / (norm2 * refNorm2);
                    if (dot <= 0 || cos2 < hueCos2) continue;
                    const double y = luma({double(r), double(g), double(b)});
                    if (y > limit + 1e-9 || !monotone(y)) continue;
                    const double cost = (y - wanted) * (y - wanted) + hueWeight * (1 - cos2);
                    if (cost < bestCost) {
                        bestCost = cost;
                        best = {static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)};
                    }
                }
    }
    if (!std::isfinite(bestCost)) best = {};
    previous_ = best;
    previousLuma_ = luma({double(best[0]), double(best[1]), double(best[2])});
    valid_ = true;
    return best;
}

Frame Renderer::evaluate(const Snapshot& s, uint64_t nowUs) {
    Frame out;
    const bool early = nowUs < s.timeUs;   // snapshot stamped after the renderer's clock reading (publish/read ordering)
    const bool fresh = early ? s.timeUs - nowUs <= skewUs : nowUs - s.timeUs <= maxAgeUs;
    if (!s.active || !fresh || !std::isfinite(s.pace) || s.pace <= 0 || !std::isfinite(s.phase)) {
        quantizer_.reset();
        accumulator_ = .5;
        out.cause = !s.active ? DarkCause::Inactive : !fresh ? DarkCause::Stale
                    : s.stage != 1 ? DarkCause::Stage : DarkCause::InvalidInput;
        return out;
    }
    const double seconds = early ? 0 : double(nowUs - s.timeUs) / 1e6;
    double phase = s.phase + tau * s.pace / 60 * seconds;
    // Extrapolation across a cycle boundary wraps instead of clamping: a clamp inserted up to one controller
    // period (20 ms) of artificial dark/hold at every end-expiration. The wrapped phase uses the previous
    // snapshot's palette and timing for at most that interval, where the envelope is below one code anyway; the
    // controller commits palette and timing changes at the boundary of its own tick.
    if (phase >= tau) phase = std::fmod(phase, tau);
    if (phase < 0) phase += tau;
    out.phase = phase;
    out.envelope = envelope(phase, s.inhale);
    if (s.palette == PaletteId::BenchGreenWhite) {
        const bool green = s.mix >= .5;
        const double cap = std::min(s.lumaLimit, maxCeiling);
        out.top = scalarMaxLevel(cap, green);
        out.requested = scalarTarget(out.envelope, s.gain, cap, green, experimentalGamma, s.minFraction);
        int level;
        if (s.dither && out.top > 0) {
            // Laboratory A/B only. First-order accumulation between the two adjacent codes: the mean over frames
            // equals the fractional target, the value never leaves [floor(x), ceil(x)] and never exceeds the cap.
            const double v = out.requested + accumulator_;
            level = std::min(out.top, static_cast<int>(std::floor(v)));
            accumulator_ = v - level;
            if (accumulator_ >= 1) accumulator_ = .999999;   // clipped at the cap
        } else {
            level = scalarLevel(out.envelope, s.gain, cap, green, experimentalGamma, s.minFraction);
            accumulator_ = .5;
        }
        if (s.minFraction > 0 && out.top > 0 && level < 1) level = 1;   // laboratory floor only
        out.rgb = scalarRgb(green, level);
        out.drive = level / 255.0;
        out.dark = level == 0;
        out.cause = level != 0 ? DarkCause::None
                    : out.top == 0 ? DarkCause::ZeroCap
                    : out.envelope <= 1e-9 ? DarkCause::Envelope : DarkCause::Quantization;
        return out;
    }
    out.drive = s.scale * clamp01(s.gain) * perceptual(out.envelope);
    const Rgb color = palette(s.palette, s.mix);
    const Rgb target{color[0] * out.drive, color[1] * out.drive, color[2] * out.drive};
    const int direction = phase / tau < s.inhale ? 1 : -1;
    out.rgb = quantizer_.step(target, direction, s.lumaLimit);
    out.dark = out.rgb[0] == 0 && out.rgb[1] == 0 && out.rgb[2] == 0;
    out.cause = !out.dark ? DarkCause::None : out.envelope <= 1e-9 ? DarkCause::Envelope : DarkCause::Quantization;
    return out;
}
}
}
