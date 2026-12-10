#include "lab.hpp"
#include <new>

namespace {
bs::Lab lab{1};
double input[24]{};  // [17] obsolete palette selector (read and ignored: one guidance palette, ADR-006 Amendment 5), [18] comfort ceiling code (0 default)
}
extern "C" {
void lab_reset(unsigned seed) { lab.~Lab(); new (&lab) bs::Lab(seed ? seed : 1); }
double* lab_input() { return input; }
// Additive robust-scalar export (RR block, HR block, then bypass, window ms, algorithm, RR/HR baseline medians, threshold).
const double* lab_robust() { return lab.robust(); }
unsigned lab_robust_size() { return 2 * bs::robust::packedFields + 7; }
void lab_robust_bypass(unsigned on) { lab.setRobustBypass(on != 0); }
const double* lab_step(unsigned delta) {
    bs::LabInput in;
    bs::Config cfg;
    in.rate = input[0];
    in.heart = input[1];
    in.lag = input[2];
    in.noise = input[3];
    in.motion = input[4];
    in.drift = input[5];
    in.lux = input[6];
    const auto flags = static_cast<unsigned>(input[7]);
    in.follows = flags & 1;
    in.quality = flags & 2;
    in.drop = flags & 4;
    in.invert = flags & 8;
    in.ble = flags & 16;
    in.malformed = flags & 32;
    in.multibody = flags & 64;
    in.presence = static_cast<bs::Presence>(static_cast<unsigned>(input[8]));
    const auto command = static_cast<unsigned>(input[9]);
    in.control.start = command & 1;
    in.control.consent = command & 2;
    in.control.stop = command & 4;
    in.control.discomfort = command & 8;
    in.control.comfort = command & 16;
    in.control.fault = command & 32;
    in.control.previousPace = command & 64;
    in.control.timingResearch = command & 128;
    if ((command & 768) == 256) in.control.timingRequest = .4;
    if ((command & 768) == 512) in.control.timingRequest = .5;
    cfg.pace = input[10];
    cfg.target = input[11];
    cfg.q = input[12];
    cfg.exhaleOptIn = cfg.q == .4;
    cfg.duration = static_cast<unsigned>(input[13]);
    cfg.baseline = static_cast<unsigned>(input[14]);
    cfg.post = static_cast<unsigned>(input[15]);
    cfg.adaptive = input[16];
    if (input[18] > 0) cfg.ceiling = input[18];
    // Research-only open-loop timing program (issue #24): preauthorized by the explicit input, never measurement-driven.
    if (input[19] >= 1) {
        cfg.program.enabled = true;
        cfg.exhaleOptIn = true;
        if (input[20] >= 1) cfg.program.balancedCycles = static_cast<uint32_t>(input[20]);
        if (input[21] >= 1) cfg.program.exhaleCycles = static_cast<uint32_t>(input[21]);
        cfg.program.repeat = input[22] >= 1;
        in.control.returnTiming = input[23] >= 1;
    }
    return lab.tick(in, cfg, delta);
}
}
