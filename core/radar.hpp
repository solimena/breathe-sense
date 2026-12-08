#pragma once
#include "breathe.hpp"

namespace bs {
struct RadarFrame {
    uint16_t id = 0, type = 0, size = 0;
    const uint8_t* bytes = nullptr;
    uint64_t received = 0;
    uint32_t sequence = 0;
};

// Seeed UART frame, bounded independently of declared packet length.
class RadarProvider {
public:
    RadarFrame feed(uint8_t byte, uint64_t now);
    Metric rate(uint64_t now) const;
    Metric heart(uint64_t now) const;
    Metric distance(uint64_t now) const;
    Presence presence(uint64_t now) const;
    Estimate estimate(uint64_t now) const;
    double total = missing(), breath = missing(), cardiac = missing();
    uint32_t revision = 0, malformed = 0, duplicates = 0, gaps = 0;
    uint32_t targets = 0;
private:
    struct Timed { Metric value; uint64_t time = 0; };
    static Metric fresh(Timed sample, uint64_t now, uint64_t maxAge);
    std::array<uint8_t, 521> buffer_{};
    size_t size_ = 0, expected_ = 0;
    uint64_t lastByte_ = 0, lastPhase_ = 0, lastPresence_ = 0, lastTargets_ = 0;
    uint16_t lastId_ = 0, lastType_ = 0;
    uint32_t sequence_ = 0;
    bool presenceSeen_ = false, present_ = false;
    Timed rate_, heart_, distance_;
    RespiratoryEstimator estimator_;
    Estimate estimate_;
};
}
