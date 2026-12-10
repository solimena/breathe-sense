#pragma once
#include "robust.hpp"
#include "acquisition.hpp"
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
    // Additive, observational robust-scalar results from the SAME shared C++ pipeline the firmware runs. The simulated vendor
    // scalars use a separate generator, so existing lab outputs and parity columns are unchanged.
    const double* robust() const { return robustValues_.data(); }
    void setRobustBypass(bool on) { scalars_.setBypass(on); }
private:
    double noise();
    uint32_t seed_;
    uint64_t now_ = 0, lastBeat_ = 0;
    double phase_ = 0, rate_ = 14, beat_ = 0;
    bool wasBle_ = false, first_ = true;
    HeartRateProvider hrs_;
    RespiratoryEstimator estimator_;
    acquisition::Tracker tracker_;
    SessionController controller_{true, true};
    Output output_;
    std::array<double, labFields> values_{};
    robust::Scalars scalars_;
    uint32_t robustSeed_ = 0x9e3779b9u, robustNext_ = 1000, robustSeq_ = 0, scalarSeq_ = 0;
    uint64_t scalarTime_ = 0;
    double scalarRr_ = 0, scalarHr_ = 0;
    std::array<double, 2 * robust::packedFields + 7> robustValues_{};
    double robustNoise();
};
}
