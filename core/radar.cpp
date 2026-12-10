#include "radar.hpp"
#include <algorithm>
#include <cstring>

namespace bs {
namespace {
uint8_t checksum(const uint8_t* bytes, size_t size) {
    uint8_t value = 255;
    for (size_t i = 0; i < size; ++i) value ^= bytes[i];
    return value;
}
uint16_t be16(const uint8_t* p) { return uint16_t(p[0]) << 8 | p[1]; }
uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
float float32(const uint8_t* p) {
    const auto bits = le32(p);
    float value;
    static_assert(sizeof(value) == sizeof(bits));
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
}

RadarFrame RadarProvider::feed(uint8_t byte, uint64_t now, uint32_t uncertaintyMs) {
    uncertainty_ = uncertaintyMs;
    if (size_ && now - lastByte_ > 100) {
        ++gaps;
        size_ = 0;
    }
    lastByte_ = now;
    if (!size_ && byte != 1) return {};
    buffer_[size_++] = byte;
    if (size_ == 8) {
        expected_ = 9 + be16(buffer_.data() + 3);
        if (expected_ > buffer_.size() || checksum(buffer_.data(), 7) != buffer_[7]) {
            ++malformed;
            size_ = 0;
        }
    }
    if (size_ < 9 || size_ != expected_) return {};
    size_ = 0;
    const auto length = be16(buffer_.data() + 3);
    const auto id = be16(buffer_.data() + 1);
    const auto type = be16(buffer_.data() + 5);
    const auto* data = buffer_.data() + 8;
    if (checksum(data, length) != data[length]) {
        ++malformed;
        return {};
    }
    if (sequence_ && id == lastId_ && type == lastType_) {
        // Vendor IDs are opaque. Count repeated IDs; continue accepting fresh payloads.
        ++duplicates;
    }
    lastId_ = id;
    lastType_ = type;
    lastFrame_ = now;
    // Vendor firmware reports 0 when it has no estimate; that is missing, not a measurement.
    const auto scalar = [this, now](float value, double low, double high) -> Timed {
        if (std::isfinite(value) && value == 0) {
            ++scalarNoEstimate;
            return {{missing(), Quality::Missing}, now};
        }
        if (!std::isfinite(value) || value < low || value > high) {
            ++scalarOutOfRange;
            return {{missing(), Quality::Invalid}, now};
        }
        return {{value, Quality::Unverified}, now};
    };
    switch (type) {
    case 0x0a13:
        if (length != 12) { ++malformed; break; }
        total = float32(data);
        breath = float32(data + 4);
        cardiac = float32(data + 8);
        ++waveformFrames;
        raw_ = {total, breath, cardiac, now, uncertainty_, ++waveSeq_, true};
        lastWaveFinite_ = std::isfinite(breath);
        if (!lastWaveFinite_) {
            // A non-finite sample is not a measurement and breaks continuity: the cycle history
            // and published estimate are discarded, never carried through the invalid frame.
            ++nonFinite;
            estimator_.reset();
            estimate_ = {};
            estimate_.phase.quality = estimate_.rate.quality = Quality::Invalid;
            ++estimatorResets;
        } else if (lastPhase_ && now == lastPhase_) {
            ++sameTick;
        } else {
            lastWave_ = now;
            if (lastPhase_ && now - lastPhase_ > gapMs()) ++gaps;
            if (!windowStart_) windowStart_ = now;
            ++windowCount_;
            if (now - windowStart_ >= 2000) {
                hz_ = windowCount_ * 1000.0 / double(now - windowStart_);
                windowCount_ = 0;
                windowStart_ = now;
                const double gap = 6000.0 / std::max(hz_, 1.0);
                estimator_.setGap(static_cast<uint32_t>(std::clamp(gap, 700.0, 3000.0)));
            }
            const bool usable = presence(now) != Presence::Absent;
            estimate_ = estimator_.step(now, breath, usable, false);
            periodsRejectedShort = estimator_.rejectedShort();
            periodsRejectedLong = estimator_.rejectedLong();
            if (!usable) ++estimatorResets;
            lastPhase_ = now;
        }
        break;
    case 0x0a14:
        if (length == 4) { rateRaw_ = float32(data); rate_ = scalar(rateRaw_, observedRateMin, observedRateMax); ++rateSeq_; }
        else ++malformed;
        break;
    case 0x0a15:
        if (length == 4) { heartRaw_ = float32(data); heart_ = scalar(heartRaw_, 20, 250); ++heartSeq_; }
        else ++malformed;
        break;
    case 0x0a16:
        if (length == 8) distance_ = scalar(le32(data) ? float32(data + 4) : NAN, 0, 2000);
        else ++malformed;
        break;
    case 0x0f09:
        if ((length == 1 || (length == 2 && data[1] == 0)) && data[0] <= 1) {
            if (presenceSeen_) {
                const uint64_t interval = now - lastPresence_;
                if (!presenceIntervalMin || interval < presenceIntervalMin) presenceIntervalMin = interval;
                if (interval > presenceIntervalMax) presenceIntervalMax = interval;
            }
            ++presenceFrames;
            lastPresence_ = now;
            presenceSeen_ = true;
            present_ = data[0];
            if (!present_) multiAmbiguous_ = false;
        } else ++malformed;
        break;
    case 0x0a04:
        if (length >= 4) {
            targets = le32(data);
            lastTargets_ = now;
            // More than one target is ambiguous until a later report says otherwise; it does not
            // silently expire. Single-target evidence or an explicit Absent report clears it.
            multiAmbiguous_ = targets > 1;
        }
        else ++malformed;
        break;
    case 0xffff:
        if (length == 4) revision = le32(data);
        else ++malformed;
        break;
    }
    return {id, type, length, buffer_.data(), now, ++sequence_};
}

Metric RadarProvider::fresh(Timed sample, uint64_t now, uint64_t maxAge) {
    if (sample.value.quality != Quality::Missing && now - sample.time > maxAge)
        return {missing(), Quality::Stale};
    return sample.value;
}
Metric RadarProvider::rate(uint64_t now) const {
    return presence(now) == Presence::Absent ? Metric{missing(), Quality::Invalid} : fresh(rate_, now, 5000);
}
Metric RadarProvider::heart(uint64_t now) const {
    return presence(now) == Presence::Absent ? Metric{missing(), Quality::Invalid} : fresh(heart_, now, 5000);
}
Metric RadarProvider::distance(uint64_t now) const { return fresh(distance_, now, 5000); }
Presence RadarProvider::presence(uint64_t now) const {
    if (!presenceSeen_ || now - lastPresence_ > 5000 || (present_ && multiAmbiguous_)) return Presence::Unknown;
    return present_ ? Presence::Present : Presence::Absent;
}
// The estimator runs on every integrated sample regardless of presence messages. Presence only
// gates the quality label: the controller still requires Valid, which hardware never produces.
Estimate RadarProvider::estimate(uint64_t now) const {
    if (!lastPhase_ && lastWaveFinite_) return {};
    if (!lastWaveFinite_) {
        Estimate invalid;
        invalid.phase.quality = invalid.rate.quality = Quality::Invalid;
        return invalid;
    }
    if (now - lastPhase_ > gapMs()) {
        Estimate stale;
        stale.phase.quality = stale.rate.quality = Quality::Stale;
        return stale;
    }
    if (presence(now) == Presence::Absent) {
        Estimate invalid;
        invalid.phase.quality = invalid.rate.quality = Quality::Invalid;
        return invalid;
    }
    return estimate_;
}

Diagnostics RadarProvider::diagnostics(uint64_t now) const {
    Diagnostics d;
    d.gapMs = gapMs();
    d.waveformHz = hz_;
    d.presenceSeen = presenceSeen_;
    d.presenceFresh = presence(now) == Presence::Present;
    d.multiTarget = present_ && multiAmbiguous_;
    d.targetEvidenceAgeMs = lastTargets_ ? now - lastTargets_ : 0;
    d.waveformAgeMs = raw_.any ? now - raw_.rxMs : 0;
    d.presenceAgeMs = presenceSeen_ ? now - lastPresence_ : 0;
    d.frameAgeMs = lastFrame_ ? now - lastFrame_ : 0;
    const auto e = estimate(now);
    d.cycles = e.cycles;
    d.periodSpread = e.periodSpread;
    const auto state = presence(now);
    if (!raw_.any) d.signal = Signal::NoData;
    else if (d.waveformAgeMs > gapMs()) d.signal = Signal::Stale;
    else if (!lastWaveFinite_) d.signal = Signal::Invalid;
    else if (state == Presence::Absent) d.signal = Signal::Absent;
    else if (state == Presence::Unknown) d.signal = Signal::AmbiguousPresence;
    else if (e.cycles < 3 || !std::isfinite(e.rate.value)) d.signal = Signal::WarmingUp;
    else if (e.rate.value < specifiedRateMin || e.rate.value > observedRateMax) d.signal = Signal::UnsupportedRange;
    else d.signal = e.rate.quality == Quality::Valid ? Signal::Ok : Signal::Unverified;
    // Blockers: same order, but presence is split into its distinct causes and the estimate into
    // warm-up, missing rate, out-of-domain rate and irregular period spread.
    if (!raw_.any) d.blocker = Blocker::NoData;
    else if (d.waveformAgeMs > gapMs()) d.blocker = Blocker::Stale;
    else if (!lastWaveFinite_) d.blocker = Blocker::NonFinite;
    else if (state == Presence::Absent) d.blocker = Blocker::Absent;
    else if (present_ && multiAmbiguous_) d.blocker = Blocker::MultiTarget;
    else if (!presenceSeen_) d.blocker = Blocker::PresenceNeverReported;
    else if (state == Presence::Unknown) d.blocker = Blocker::PresenceExpired;
    else if (e.cycles < 3) d.blocker = Blocker::Warming;
    else if (!std::isfinite(e.rate.value)) d.blocker = Blocker::RateMissing;
    else if (e.rate.value < observedRateMin || e.rate.value > observedRateMax) d.blocker = Blocker::RateOutOfDomain;
    else if (!std::isfinite(e.periodSpread) || e.periodSpread > .25) d.blocker = Blocker::Irregular;
    else d.blocker = Blocker::None;
    d.acquisitionGood = d.blocker == Blocker::None && signalAcquired(e);
    return d;
}

const acquisition::Status& RadarProvider::acquisition(uint64_t now) {
    acquisition::Input in;
    in.now = now;
    in.presence = presence(now);
    in.waveformFresh = raw_.any && now - raw_.rxMs <= gapMs();
    in.waveformFinite = lastWaveFinite_;
    in.cycles = estimate_.cycles;
    in.periods = estimate_.periods;
    in.pairSpread = estimate_.pairSpread;
    in.tripleSpread = estimate_.tripleSpread;
    return tracker_.update(in);
}
}
