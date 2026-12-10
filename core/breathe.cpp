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
    if (!initialized_ || now < last_ || now - last_ > gap_) {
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
            if (seconds >= 60.0 / observedRateMax && seconds <= 60.0 / observedRateMin) {
                periods_[cursor_] = seconds;
                ends_[cursor_] = crossing;
                cursor_ = (cursor_ + 1) % periods_.size();
                count_ = std::min(count_ + 1, periods_.size());
                ++cycles_;
                acceptedEnd_ = crossing;
                out.cycleSeconds = seconds;
            } else {
                // A rejected period (a false or a missed crossing) says nothing about the periods already accepted: they stay
                // held. Freshness is enforced below from the newest accepted period, so nothing stale is published.
                if (seconds < 60.0 / observedRateMax) ++rejectedShort_; else ++rejectedLong_;
            }
        }
        crossing_ = crossing;
    }
    out.cycles = cycles_;
    // Evidence older than maxEvidenceAgeMs is discarded (oldest first) so held periods never outlive their relevance.
    while (count_ > 0) {
        const size_t oldest = (cursor_ + periods_.size() - count_) % periods_.size();
        if (now - ends_[oldest] <= maxEvidenceAgeMs) break;
        --count_;
    }
    out.periods = static_cast<uint8_t>(count_);
    out.acceptedEndMs = count_ ? acceptedEnd_ : 0;
    if (count_ >= 1) out.lastPeriodSeconds = periods_[(cursor_ + periods_.size() - 1) % periods_.size()];
    if (count_ >= 2) {
        const double a = periods_[(cursor_ + periods_.size() - 1) % periods_.size()], b = periods_[(cursor_ + periods_.size() - 2) % periods_.size()];
        out.pairSpread = std::abs(a - b) / ((a + b) / 2);
    }
    if (count_ >= 3) {
        const double a = periods_[(cursor_ + periods_.size() - 1) % periods_.size()], b = periods_[(cursor_ + periods_.size() - 2) % periods_.size()],
                     c = periods_[(cursor_ + periods_.size() - 3) % periods_.size()];
        const double hi = std::max({a, b, c}), lo = std::min({a, b, c}), mid = a + b + c - hi - lo;
        const double d0 = std::abs(a - mid), d1 = std::abs(b - mid), d2 = std::abs(c - mid);
        const double dh = std::max({d0, d1, d2}), dl = std::min({d0, d1, d2}), dm = d0 + d1 + d2 - dh - dl;
        out.tripleSpread = dm / mid;
    }
    if (count_ < 3 || !acceptedEnd_ || now - acceptedEnd_ > 22000) return out;
    std::array<double, 5> held{};
    for (size_t i = 0; i < count_; ++i) held[i] = periods_[(cursor_ + periods_.size() - count_ + i) % periods_.size()];
    for (size_t i = count_; i < held.size(); ++i) held[i] = std::numeric_limits<double>::infinity();
    auto sorted = held;
    std::sort(sorted.begin(), sorted.end());
    const double period = (sorted[(count_ - 1) / 2] + sorted[count_ / 2]) / 2;
    {
        std::array<double, 5> deviation{};
        for (size_t i = 0; i < count_; ++i) deviation[i] = std::abs(sorted[i] - period);
        for (size_t i = count_; i < deviation.size(); ++i) deviation[i] = std::numeric_limits<double>::infinity();
        std::sort(deviation.begin(), deviation.end());
        out.periodSpread = (deviation[(count_ - 1) / 2] + deviation[count_ / 2]) / 2 / period;
    }
    if ((now - acceptedEnd_) / 1000.0 > 1.35 * period) return out;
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
           std::isfinite(ceiling) && ceiling >= led::minCeiling && ceiling <= led::maxCeiling &&
           std::isfinite(minimum) && (minimum == 0 || (minimum >= led::minFractionLow && minimum <= led::minFractionHigh)) &&
           (q == .5 || (q == .4 && exhaleOptIn)) && (continuous ? !adaptive && baseline == 0 && post == 0 : duration > 0 && duration <= 600000) &&
           (continuous || uint64_t(baseline) + post < duration) && dwell >= 30000 && recovery >= 10000 &&
           loss > 0 && loss <= 2000 &&
           (!program.enabled || (exhaleOptIn && q == .5 && program.balancedCycles >= 1 && program.balancedCycles <= 120 &&
                                 program.exhaleCycles >= 1 && program.exhaleCycles <= 120));
}

// Optical breathing envelope (owner directive 2026-12-10): predominantly LINEAR in brightness with short smooth endpoint
// transitions, replacing the cosine curve whose flat top read as a breath-hold invitation. Each half-cycle is a
// trapezoidal-velocity ramp: the slope rises over the first `envelopeEdge` of the half-cycle, stays constant, and falls
// over the last `envelopeEdge`, so the brightness (and its slope) is continuous, monotone, exactly 0 at the cycle
// boundary and exactly 1 at the peak, with one peak per cycle and no hold. Shared by firmware, Virtual Lab (WASM) and tests.
namespace {
constexpr double envelopeEdge = .05;
double smoothRamp(double s) {
    const double w = envelopeEdge, v = 1 / (1 - w);
    if (s <= 0) return 0;
    if (s >= 1) return 1;
    if (s < w) return v * s * s / (2 * w);
    if (s > 1 - w) return 1 - v * (1 - s) * (1 - s) / (2 * w);
    return v * (w / 2 + s - w);
}
}
double envelope(double radians, double q) {
    double p = std::fmod(radians / tau, 1.0);
    if (p < 0) p += 1;
    if (p < q) return smoothRamp(p / q);
    return 1 - smoothRamp((p - q) / (1 - q));
}

Output SessionController::step(const Input& in, const Config& cfg, uint64_t now) {
    Output out;
    out.previousMode = mode_;
    out.previousTarget = active_ ? goal_ : missing();
    const bool clockFault = ticked_ && (now < last_ || (active_ && now - last_ > 500));
    // Phase integrates the FULL monotonic elapsed time between ticks. The former min(0.1, dt) discarded every
    // millisecond of a late tick beyond 100 ms and so silently slowed a valid fixed cycle under scheduling jitter
    // (confirmed defect, ADR-006 Amendment 4). Gaps beyond 500 ms while active are a clock fault (above), so the
    // bound below only guards non-active ticks and cannot hide lost time in an active session.
    const double dt = ticked_ && !clockFault ? std::min(0.5, (now - last_) / 1000.0) : 0;
    last_ = now;
    ticked_ = true;

    if (in.presence != Presence::Absent) absenceSeen_ = false;
    else if (!absenceSeen_ || clockFault) {
        absenceSeen_ = true;
        absent_ = now;
    }
    const bool absence = absenceSeen_ && now - absent_ >= 2000 && !(active_ && config_.continuous);
    const auto elapsed = active_ && now >= start_ ? now - start_ : uint64_t{0};
    Reason stop = Reason::None;
    if (in.stop) stop = Reason::Stop;
    else if (in.discomfort) stop = Reason::Discomfort;
    else if (in.fault) stop = Reason::Fault;
    else if (clockFault) stop = Reason::Clock;
    else if (absence) stop = Reason::Absence;
    else if (active_ && !config_.continuous && elapsed >= config_.duration) stop = Reason::Deadline;
    if (stop != Reason::None) {
        if (active_ || in.start) out.reason = stop;
        active_ = false;
        mode_ = Mode::Idle;
        candidate_ = good_ = false;
        paletteGreen_ = false;
        programActive_ = false;
        programStage_ = 0;
        return out;
    }

    if (!active_ && in.start) {
        if (!in.consent || !cfg.valid() || (cfg.adaptive && !adaptiveAllowed_) || (cfg.program.enabled && !researchAllowed_ && !cfg.continuous)) {
            out.reason = Reason::InvalidConfig;
            return out;
        }
        config_ = cfg;
        programActive_ = (researchAllowed_ || cfg.continuous) && cfg.program.enabled;
        timingResearch_ = researchAllowed_ && cfg.adaptive && in.timingResearch && !programActive_;
        programStage_ = programActive_ ? 1 : 0;
        programStageCycles_ = programCycles_ = programStep_ = 0;
        programReturn_ = false;
        paletteGreen_ = false;
        timing_ = requestedTiming_ = lastTimingRequest_ = cfg.q;
        active_ = true;
        start_ = now;
        phase_ = 0;
        capValid_ = false;
        candidate_ = good_ = false;
        candidateSince_ = now;
        dwellResets_ = 0;
        pace_ = goal_ = accepted_ = previousAccepted_ = cfg.pace;
        validSeen_ = invalidSeen_ = dwelling_ = comfort_ = recovering_ = false;
        mode_ = cfg.baseline ? Mode::Observe : (cfg.adaptive ? Mode::Acquire : Mode::Manual);
        out.reason = Reason::Started;
    }
    if (!active_) return out;
    out.active = true;
    out.mode = mode_;
    if (elapsed < config_.baseline) return out;
    if (!config_.continuous && elapsed >= config_.duration - config_.post) {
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
    if (programActive_ && in.returnTiming && !programReturn_) {
        programReturn_ = true;   // cancel: only ever ramp back toward the accepted 1:1 timing
        if (programStage_ <= 3) programStage_ = programStep_ ? 4 : 5;
        programStageCycles_ = 0;
    }
    if (boundary && programActive_) {
        // Cycle-boundary only: the phase is exactly zero where every q gives envelope zero, so the
        // period (constant frequency), phase and envelope stay continuous. Ramp <= .02 per cycle.
        ++programCycles_;
        ++programStageCycles_;
        const auto& program = config_.program;
        const auto q = [&] { timing_ = programStep_ >= 5 ? .4 : .5 - .02 * programStep_; };
        switch (programStage_) {
        case 1:
            if (programStageCycles_ >= program.balancedCycles) { programStage_ = 2; programStageCycles_ = 0; }
            break;
        case 2:
            ++programStep_;
            q();
            if (programStep_ >= 5) { programStage_ = 3; programStageCycles_ = 0; }
            break;
        case 3:
            if (programStageCycles_ >= program.exhaleCycles) { programStage_ = 4; programStageCycles_ = 0; }
            break;
        case 4:
            --programStep_;
            q();
            if (programStep_ == 0) {
                timing_ = .5;
                programStage_ = program.repeat && !programReturn_ ? 1 : 5;
                programStageCycles_ = 0;
            }
            break;
        default: break;
        }
    }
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
    // Colour follows debounced acquisition quality (white <-> guidanceGreen), switching only at the cycle boundary.
    // Continuing guidance during signal loss never changes the envelope, only the colour.
    if (in.signalGood != candidate_) {
        if (candidate_ && !good_) ++dwellResets_;
        candidate_ = in.signalGood;
        candidateSince_ = now;
    }
    if (!good_ && candidate_ && now - candidateSince_ >= led::signalUpDwellMs) good_ = true;
    if (good_ && !candidate_ && now - candidateSince_ >= led::signalDownDwellMs) good_ = false;
    out.signalCandidate = candidate_;
    out.signalDwellMs = static_cast<uint32_t>(std::min<uint64_t>(now - candidateSince_, 0xffffffffu));
    out.signalDwellResets = dwellResets_;
    // Fixed brightness (owner directive 2026-12-09 23:27): the peak is the configured ceiling. Ambient light (BH1750)
    // is diagnostic only and never influences the transmitted RGB. STOP, discomfort and faults end the session above.
    const double ceiling = led::clampCeiling(config_.ceiling);
    capApplied_ = ceiling;
    capValid_ = true;
    const double lumaCode = capApplied_;
    // Startup ramp: bounded to the first inhalation so the first peak is the intended peak (see led::startupGain).
    const double gain = led::startupGain(double(elapsed - config_.baseline) / 1000, 60.0 / pace_ * timing_);
    out.ceilingLuma = ceiling;
    out.ambientLuma = lumaCode;
    out.startupGain = gain;
    out.signalGood = good_;
    out.programStage = programStage_;
    out.programCycles = programCycles_;
    const double env = envelope(phase_, timing_);
    // White while acquisition is unreliable or unknown, guidanceGreen once reliable. The requested colour follows the
    // debounced acquisition state; the actual colour changes only at a natural cycle boundary (exact dark), so no cycle
    // is reset or held and no crossfade exists. After a quality loss white resumes no later than the next end-expiration
    // (<= one period, up to 10 s at 6/min) after the 4 s loss debounce. STOP and every termination are handled above and
    // never wait for a boundary.
    {
        if (boundary) paletteGreen_ = good_;
        out.paletteRequestedGreen = good_;
        out.paletteActualGreen = paletteGreen_;
        out.palettePending = good_ != paletteGreen_;
        const led::Ladder& ladder = paletteGreen_ ? *green_ : *white_;
        const int top = led::scalarMaxLevel(ladder, lumaCode);
        const int level = led::scalarLevel(ladder, env, gain, lumaCode, led::experimentalGamma, config_.minimum);
        out.levelTarget = led::scalarTarget(ladder, env, gain, lumaCode, led::experimentalGamma, config_.minimum);
        out.levelsAvailable = static_cast<uint32_t>(top);
        out.legible = top >= led::minLegibleLevels;
        out.level = static_cast<uint32_t>(level);
        out.colorMix = paletteGreen_ ? 1 : 0;
        out.brightnessCap = ladder.codeLuma > 0 ? lumaCode / ladder.codeLuma / 255 : 0;
        out.brightness = level / 255.0;
        out.rgb = led::scalarRgb(ladder, level);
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
