#include "breathe.hpp"

#include <algorithm>
#include <limits>

namespace bs {
Estimate RespiratoryEstimator::step(uint64_t now, double raw, bool usable, bool calibrated) {
    Estimate out;
    if (initialized_ && now == last_) return out;
    if (!usable || !std::isfinite(raw)) {
        reset();
        out.rate.quality = out.phase.quality = Quality::Invalid;
        return out;
    }
    if (!initialized_ || now < last_ || now - last_ > 700) {
        reset();
        initialized_ = true;
        last_ = now;
        drift_ = raw;
        out.filtered = 0;
        return out;
    }

    const auto dt = (now - last_) / 1000.0;
    last_ = now;
    drift_ += (raw - drift_) * -std::expm1(-dt / 12);
    const double previous = filtered_;
    filtered_ += (raw - drift_ - filtered_) * -std::expm1(-dt / .18);
    out.filtered = filtered_;
    if (filtered_ < -.025) armed_ = true;
    if (armed_ && previous < 0 && filtered_ >= 0) {
        armed_ = false;
        const auto offset = static_cast<uint64_t>(1000 * dt * filtered_ / (filtered_ - previous));
        const auto crossing = now - offset;
        if (crossing_ && crossing > crossing_) {
            const double seconds = (crossing - crossing_) / 1000.0;
            if (seconds >= 60.0 / 35 && seconds <= 12) {
                periods_[cursor_] = seconds;
                cursor_ = (cursor_ + 1) % periods_.size();
                count_ = std::min(count_ + 1, periods_.size());
                ++cycles_;
                out.cycleSeconds = seconds;
            } else {
                count_ = cursor_ = 0;
            }
        }
        crossing_ = crossing;
    }
    out.cycles = cycles_;
    if (count_ < 3 || now - crossing_ > 12500) return out;
    auto sorted = periods_;
    for (size_t i = count_; i < sorted.size(); ++i) sorted[i] = std::numeric_limits<double>::infinity();
    std::sort(sorted.begin(), sorted.end());
    const double period = (sorted[(count_ - 1) / 2] + sorted[count_ / 2]) / 2;
    if ((now - crossing_) / 1000.0 > 1.35 * period) return out;
    out.rate = {60 / period, calibrated ? Quality::Valid : Quality::Unverified};
    // Positive-going crossing is the synthetic calibration reference.
    out.phase = {wrap(tau * (now - crossing_) / (1000 * period)),
                 calibrated ? Quality::Valid : Quality::Unverified};
    return out;
}

bool Config::valid() const {
    return std::isfinite(pace) && std::isfinite(target) && std::isfinite(min) &&
           std::isfinite(max) && min >= 6 && max <= 30 && min <= pace && pace <= max &&
           min <= target && target <= max && step > 0 && step <= .5 &&
           rateTolerance > 0 && rateTolerance <= 1 && phaseTolerance > 0 && phaseTolerance <= pi / 4 &&
           (q == .5 || (q == .4 && exhaleOptIn)) && duration > 0 && duration <= 600000 &&
           uint64_t(baseline) + post < duration && dwell >= 30000 && recovery >= 10000 &&
           loss > 0 && loss <= 2000;
}

double envelope(double radians, double q) {
    double p = std::fmod(radians / tau, 1.0);
    if (p < 0) p += 1;
    if (p < q) return (1 - std::cos(pi * p / q)) / 2;
    return (1 + std::cos(pi * (p - q) / (1 - q))) / 2;
}

Output SessionController::step(const Input& in, const Config& cfg, uint64_t now) {
    Output out;
    out.previousMode = mode_;
    out.previousTarget = active_ ? goal_ : missing();
    const bool clockFault = ticked_ && (now < last_ || (active_ && now - last_ > 500));
    const double dt = ticked_ && !clockFault ? std::min(0.1, (now - last_) / 1000.0) : 0;
    last_ = now;
    ticked_ = true;

    if (in.presence != Presence::Absent) absenceSeen_ = false;
    else if (!absenceSeen_ || clockFault) {
        absenceSeen_ = true;
        absent_ = now;
    }
    const bool absence = absenceSeen_ && now - absent_ >= 2000;
    const auto elapsed = active_ && now >= start_ ? now - start_ : uint64_t{0};
    Reason stop = Reason::None;
    if (in.stop) stop = Reason::Stop;
    else if (in.discomfort) stop = Reason::Discomfort;
    else if (in.fault) stop = Reason::Fault;
    else if (clockFault) stop = Reason::Clock;
    else if (absence) stop = Reason::Absence;
    else if (active_ && elapsed >= config_.duration) stop = Reason::Deadline;
    if (stop != Reason::None) {
        if (active_ || in.start) out.reason = stop;
        active_ = false;
        mode_ = Mode::Idle;
        return out;
    }

    if (!active_ && in.start) {
        if (!in.consent || !cfg.valid() || (cfg.adaptive && !adaptiveAllowed_)) {
            out.reason = Reason::InvalidConfig;
            return out;
        }
        config_ = cfg;
        timingResearch_ = researchAllowed_ && cfg.adaptive && in.timingResearch;
        timing_ = requestedTiming_ = lastTimingRequest_ = cfg.q;
        active_ = true;
        start_ = now;
        phase_ = color_ = 0;
        pace_ = goal_ = accepted_ = previousAccepted_ = cfg.pace;
        validSeen_ = invalidSeen_ = dwelling_ = comfort_ = recovering_ = false;
        mode_ = cfg.baseline ? Mode::Observe : (cfg.adaptive ? Mode::Acquire : Mode::Manual);
        out.reason = Reason::Started;
    }
    if (!active_) return out;
    out.active = true;
    out.mode = mode_;
    if (elapsed < config_.baseline) return out;
    if (elapsed >= config_.duration - config_.post) {
        out.stage = 2;
        mode_ = out.mode = Mode::Autonomous;
        if (out.previousMode != mode_) out.reason = Reason::Stage;
        return out;
    }
    out.stage = 1;
    if (mode_ == Mode::Observe) {
        mode_ = config_.adaptive ? Mode::Acquire : Mode::Manual;
        out.reason = Reason::Stage;
    }
    const bool valid = in.rate.valid() && in.phase.valid() && in.rate.value >= 5 &&
                       in.rate.value <= 35 && in.presence == Presence::Present;
    bool locked = mode_ == Mode::Adapt || mode_ == Mode::Hold;
    if (in.comfort) {
        comfort_ = true;
        if (accepted_ != goal_) previousAccepted_ = accepted_;
        accepted_ = goal_;
        out.reason = Reason::Comfort;
    }
    if (in.previousPace) {
        goal_ = previousAccepted_;
        comfort_ = false;
        dwelling_ = false;
        out.reason = Reason::Comfort;
    }
    if (config_.adaptive) {
        if (!valid) {
            if (!invalidSeen_) {
                invalidSeen_ = true;
                invalid_ = now;
                goal_ = accepted_;
                comfort_ = false;
            }
            locked = validSeen_ = dwelling_ = false;
            recovering_ = true;
            mode_ = now - invalid_ >= config_.loss ? Mode::Fallback : Mode::Recover;
            if (out.previousMode != mode_ && out.reason == Reason::None) out.reason = Reason::Dropout;
        } else {
            invalidSeen_ = false;
            if (!validSeen_ || in.cycles < recoveryCycles_) {
                validSeen_ = true;
                valid_ = now;
                recoveryCycles_ = in.cycles;
            }
            if (recovering_ && !locked) mode_ = Mode::Recover;
        }
    }

    if (timingResearch_ && in.comfort && (in.timingRequest == .4 || in.timingRequest == .5))
        lastTimingRequest_ = in.timingRequest;
    const double oldPhase = phase_;
    pace_ += std::clamp(goal_ - pace_, -dt * .25, dt * .25);
    const double advance = dt * pace_ * tau / 60;
    phase_ += advance;
    if (config_.adaptive && valid) {
        out.error = wrap(in.phase.value - phase_);
        if (locked && std::abs(out.error) > config_.phaseTolerance) {
            locked = dwelling_ = false;
            recovering_ = true;
            valid_ = now;
            recoveryCycles_ = in.cycles;
            mode_ = Mode::Recover;
            out.reason = Reason::Unlocked;
        }
        if (!locked) {
            phase_ += std::clamp(out.error, -.1 * advance, .1 * advance);
            out.error = wrap(in.phase.value - phase_);
            const bool recovered = in.cycles - recoveryCycles_ >= 3 && now - valid_ >= config_.recovery;
            if (recovered && std::abs(out.error) <= config_.phaseTolerance) {
                locked = true;
                recovering_ = false;
                out.reason = Reason::Locked;
            }
        }
    }
    const bool boundary = phase_ >= tau && oldPhase < tau;
    if (boundary) phase_ -= tau;
    if (locked && valid) {
        const bool stable = std::abs(in.rate.value - pace_) <= config_.rateTolerance &&
                            std::abs(pace_ - goal_) < .001;
        if (!stable) dwelling_ = false;
        else if (!dwelling_) {
            dwelling_ = true;
            dwell_ = now;
        }
        mode_ = Mode::Hold;
        if (timingResearch_ && stable && now - dwell_ >= config_.dwell && in.comfort &&
            (in.timingRequest == .4 || in.timingRequest == .5)) {
            requestedTiming_ = in.timingRequest;
            out.reason = Reason::Comfort;
        }
        if (timingResearch_ && !stable) requestedTiming_ = timing_;
        if (timingResearch_ && stable && boundary)
            timing_ += std::clamp(requestedTiming_ - timing_, -.02, .02);
        if (!timingResearch_ && stable && boundary && comfort_ && now - dwell_ >= config_.dwell && goal_ > config_.target) {
            goal_ = std::max({config_.min, config_.target, goal_ - config_.step});
            comfort_ = dwelling_ = false;
            mode_ = Mode::Adapt;
            out.reason = Reason::Step;
        }
    }
    if (timingResearch_ && !locked) requestedTiming_ = timing_;
    out.inhaleFraction = timing_;
    if (timingResearch_) {
        out.requestedTiming = lastTimingRequest_;
        out.acceptedTiming = requestedTiming_;
    }
    // Invalid phase immediately selects blue. Fade to green only after validated lock.
    color_ = locked ? std::min(1.0, color_ + dt / 2) : 0;
    const double ambient = std::isfinite(in.lux) && in.lux >= 0 ? in.lux : 10;
    lux_ += (ambient - lux_) * -std::expm1(-dt / 8);
    const double cap = std::clamp(.07 + .027 * std::log1p(lux_), .07, .45);
    out.brightnessCap = cap;
    out.brightness = cap * std::pow(envelope(phase_, timing_), 2.2);
    constexpr int blue[] = {155, 191, 221};
    constexpr int green[] = {158, 217, 180};
    for (size_t channel = 0; channel < 3; ++channel) {
        out.rgb[channel] = std::lround(out.brightness *
                                     (blue[channel] + color_ * (green[channel] - blue[channel])));
    }
    out.mode = mode_;
    out.closedLoop = locked;
    out.pace = pace_;
    out.phase = phase_;
    out.target = goal_;
    return out;
}

bool parseHrs(const uint8_t* data, size_t length, HrsMeasurement& output) {
    if (!data || length < 2 || (data[0] & 0xe0)) return false;
    const uint8_t flags = data[0];
    HrsMeasurement parsed;
    size_t pos = 1;
    auto read16 = [&](uint16_t& value) {
        if (length - pos < 2) return false;
        value = uint16_t(data[pos]) | uint16_t(data[pos + 1]) << 8;
        pos += 2;
        return true;
    };
    if (flags & 1) {
        if (!read16(parsed.hr)) return false;
    } else parsed.hr = data[pos++];
    parsed.contactSupported = flags & 4;
    parsed.contactDetected = parsed.contactSupported && (flags & 2);
    parsed.hasEnergy = flags & 8;
    if (parsed.hasEnergy && !read16(parsed.energy)) return false;
    if (flags & 16) {
        const auto left = length - pos;
        if (!left || left % 2 || left / 2 > parsed.rr.size()) return false;
        while (pos < length) {
            if (!read16(parsed.rr[parsed.count]) || !parsed.rr[parsed.count]) return false;
            ++parsed.count;
        }
    } else if (pos != length) return false;
    output = parsed;
    return true;
}

bool HeartRateProvider::packet(const uint8_t* bytes, size_t size, uint64_t now) {
    if (!connected_ || (seen_ && now < received_) || !parseHrs(bytes, size, data_)) return false;
    received_ = now;
    seen_ = true;
    return true;
}

bool HeartRateProvider::fresh(uint64_t now, uint32_t expiry) const {
    return connected_ && seen_ && now >= received_ && now - received_ < expiry;
}

Metric HeartRateProvider::rate(uint64_t now, uint32_t expiry) const {
    if (!connected_ || !seen_) return {};
    if (!fresh(now, expiry)) return {missing(), Quality::Stale};
    const bool valid = data_.hr >= 20 && data_.hr <= 250 &&
                       (!data_.contactSupported || data_.contactDetected);
    return {double(data_.hr), valid ? Quality::Valid : Quality::Invalid};
}
}
