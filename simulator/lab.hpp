#pragma once
#include "breathe.hpp"

namespace bs {
constexpr unsigned labFields = 31;
struct LabInput {
    double rate = 14, heart = 75, lag = 8, noise = .015, motion = 0, drift = .02;
    double lux = 40;
    bool follows = true, quality = true, drop = false, invert = false, ble = true;
    bool malformed = false, multibody = false;
    Presence presence = Presence::Present;
    Input control;
};
class Lab {
public:
    explicit Lab(uint32_t seed) : seed_(seed) {}
    const double* tick(const LabInput& control, const Config& cfg, uint32_t delta);
private:
    double noise();
    uint32_t seed_;
    uint64_t now_ = 0, lastBeat_ = 0;
    double phase_ = 0, rate_ = 14, beat_ = 0;
    bool wasBle_ = false, first_ = true;
    HeartRateProvider hrs_;
    RespiratoryEstimator estimator_;
    SessionController controller_{true, true};
    Output output_;
    std::array<double, labFields> values_{};
};
}
