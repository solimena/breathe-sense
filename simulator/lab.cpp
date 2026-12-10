#include "lab.hpp"

#include <algorithm>

namespace bs {
double Lab::noise() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return seed_ / 2147483648.0 - 1;
}

double Lab::robustNoise() {
    robustSeed_ ^= robustSeed_ << 13;
    robustSeed_ ^= robustSeed_ >> 17;
    robustSeed_ ^= robustSeed_ << 5;
    return robustSeed_ / 2147483648.0 - 1;
}

const double* Lab::tick(const LabInput& ctl, const Config& config, uint32_t delta) {
    now_ += delta;
    const auto seconds = now_ / 1000.0;
    const auto dt = delta / 1000.0;
    if (first_) {
        rate_ = ctl.rate;
        first_ = false;
    }
    const double target = ctl.follows && std::isfinite(output_.pace) ? output_.pace : ctl.rate;
    rate_ = std::clamp(rate_ + (target - rate_) * -std::expm1(-dt / std::max(.2, ctl.lag)), 4.0, 35.0);
    phase_ = wrap(phase_ + tau * rate_ * dt / 60);
    const double interference = ctl.multibody ? .65 * std::sin(seconds * 2.23) : 0;
    const double raw = (ctl.invert ? -1 : 1) * std::sin(phase_) + ctl.drift * seconds +
                       ctl.motion * std::sin(seconds * 7.2) + ctl.noise * noise() + interference;
    const bool valid = ctl.quality && !ctl.drop && ctl.presence == Presence::Present &&
                       ctl.motion < .6 && !ctl.multibody;
    const auto estimate = estimator_.step(now_, raw, valid, !ctl.invert);
    if (ctl.ble && !wasBle_) { hrs_.connect(); lastBeat_ = 0; }
    if (!ctl.ble && wasBle_) hrs_.disconnect();
    wasBle_ = ctl.ble;
    beat_ += dt * (ctl.heart + 1.4 * std::sin(phase_) + noise()) / 60;
    if (beat_ >= 1) {
        beat_ -= 1;
        const auto rr = lastBeat_ ? std::lround((now_ - lastBeat_) * 1.024) : 0;
        const uint8_t packet[] = {uint8_t(rr ? 16 : 0), uint8_t(ctl.heart),
                                  uint8_t(rr), uint8_t(rr >> 8)};
        hrs_.packet(packet, ctl.malformed ? 1 : (rr ? 4 : 2), now_);
        lastBeat_ = now_;
    }

    Input in = ctl.control;
    in.rate = estimate.rate;
    in.phase = estimate.phase;
    in.cycles = estimate.cycles;
    {   // persistent acquisition (ACQ-01), same tracker as the firmware; `drop` models a waveform outage
        acquisition::Input a;
        a.now = now_; a.presence = ctl.presence; a.waveformFresh = !ctl.drop; a.cycles = estimate.cycles; a.periods = estimate.periods;
        a.pairSpread = estimate.pairSpread; a.tripleSpread = estimate.tripleSpread;
        in.signalGood = tracker_.update(a).established;
    }
    in.lux = ctl.lux;
    in.presence = ctl.presence;
    output_ = controller_.step(in, config, now_);
    const auto hr = hrs_.rate(now_);
    values_ = {
        double(now_), double(output_.mode), double(output_.reason), output_.pace, output_.phase,
        output_.target, estimate.rate.valid() ? estimate.rate.value : missing(),
        estimate.phase.valid() ? estimate.phase.value : missing(), ctl.heart,
        hr.valid() ? hr.value : missing(), ctl.drop ? missing() : raw, estimate.filtered,
        output_.error, output_.brightness, double(output_.rgb[0]), double(output_.rgb[1]),
        double(output_.rgb[2]), double(output_.closedLoop), double(output_.active),
        double(output_.stage), double(estimate.phase.quality), double(hr.quality),
        hrs_.fresh(now_) && hrs_.measurement().count ? HrsMeasurement::rrMs(hrs_.measurement().rr[0]) : missing(),
        estimate.cycleSeconds, double(output_.previousMode), output_.previousTarget, rate_, output_.brightnessCap, output_.inhaleFraction,
        output_.requestedTiming, output_.acceptedTiming
    };
    // Simulated vendor RR/HR scalar once per second (assumed cadence), with motion-driven artifacts and dropouts.
    // Artifacts are explicit in the simulation so the pipeline's flags can be inspected; nothing here feeds the controller.
    while (now_ >= robustNext_) {
        robustNext_ += 1000;
        const bool artifact = ctl.motion >= .6 && robustNoise() > 0;
        const bool present = ctl.presence == Presence::Present && !ctl.drop;
        ++robustSeq_;
        scalarSeq_ = robustSeq_;
        scalarRr_ = present ? rate_ + .25 * robustNoise() + (artifact ? 8 : 0) : 0;
        scalarHr_ = present ? ctl.heart + 1.0 * robustNoise() + (artifact ? 30 : 0) : 0;
        scalarTime_ = now_;
    }
    scalars_.tick(now_);
    scalars_.feed(scalarSeq_, scalarTime_, scalarRr_, scalarRr_ > 0, scalarSeq_, scalarTime_, scalarHr_, scalarHr_ > 0, false);
    robust::pack(scalars_.rr, now_, robustValues_.data());
    robust::pack(scalars_.hr, now_, robustValues_.data() + robust::packedFields);
    robustValues_[2 * robust::packedFields] = scalars_.bypass;
    robustValues_[2 * robust::packedFields + 1] = scalars_.rr.params().windowMs;
    robustValues_[2 * robust::packedFields + 2] = double(uint8_t(scalars_.rr.params().selected));
    robustValues_[2 * robust::packedFields + 3] = scalars_.rr.baselineMedian();
    robustValues_[2 * robust::packedFields + 4] = scalars_.hr.baselineMedian();
    robustValues_[2 * robust::packedFields + 5] = scalars_.rr.params().threshold;
    robustValues_[2 * robust::packedFields + 6] = scalars_.rr.params().binMs;
    return values_.data();
}
}
