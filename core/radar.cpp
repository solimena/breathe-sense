#include "radar.hpp"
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

RadarFrame RadarProvider::feed(uint8_t byte, uint64_t now) {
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
    const auto scalar = [now](float value, double low, double high) -> Timed {
        if (!std::isfinite(value) || value < low || value > high)
            return {{missing(), Quality::Invalid}, now};
        return {{value, Quality::Unverified}, now};
    };
    switch (type) {
    case 0x0a13:
        if (length != 12) { ++malformed; break; }
        total = float32(data);
        breath = float32(data + 4);
        cardiac = float32(data + 8);
        if (now != lastPhase_) {
            estimate_ = estimator_.step(now, breath, presence(now) == Presence::Present, false);
            if (lastPhase_ && now - lastPhase_ > 700) ++gaps;
            lastPhase_ = now;
        }
        break;
    case 0x0a14:
        if (length == 4) rate_ = scalar(float32(data), 5, 35);
        else ++malformed;
        break;
    case 0x0a15:
        if (length == 4) heart_ = scalar(float32(data), 20, 250);
        else ++malformed;
        break;
    case 0x0a16:
        if (length == 8) distance_ = scalar(le32(data) ? float32(data + 4) : NAN, 0, 2000);
        else ++malformed;
        break;
    case 0x0f09:
        if ((length == 1 || (length == 2 && data[1] == 0)) && data[0] <= 1) {
            lastPresence_ = now;
            presenceSeen_ = true;
            present_ = data[0];
        } else ++malformed;
        break;
    case 0x0a04:
        if (length >= 4) { targets = le32(data); lastTargets_ = now; }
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
    if (!presenceSeen_ || now - lastPresence_ > 5000 ||
        (present_ && now - lastTargets_ <= 5000 && targets > 1)) return Presence::Unknown;
    return present_ ? Presence::Present : Presence::Absent;
}
Estimate RadarProvider::estimate(uint64_t now) const {
    if (!lastPhase_) return {};
    if (now - lastPhase_ > 700 || presence(now) != Presence::Present) {
        Estimate stale;
        stale.phase.quality = stale.rate.quality = Quality::Stale;
        return stale;
    }
    return estimate_;
}
}
