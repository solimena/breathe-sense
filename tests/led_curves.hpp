#pragma once
// Deterministic replay of the ACTUAL controller + renderer path (50 Hz SessionController, latest-wins snapshot, Renderer
// extrapolated at the renderer rate) and the curve metrics reported for physical acceptance. Shared by tests/contract.cpp
// and tools/led_curves.cpp. Pure host code: no hardware, no optical claim.
#include "breathe.hpp"
#include "led.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>
#include <vector>

namespace bs::curves {

struct Frame {
    double tMs = 0, ideal = 0, requested = 0, gain = 0;
    int level = 0, top = 0;
    std::array<uint8_t, 3> rgb{};
    bool green = false;
    led::DarkCause cause = led::DarkCause::None;
};

struct Options {
    double lux = 500, seconds = 60;
    unsigned renderHz = 100;
    // Called before every controller tick (time in ms) to vary the input; returns the next tick interval in ms.
    std::function<uint64_t(uint64_t, Input&)> tick;
    // Optional colour ladders (default: the guidance constants): used to show the renderer is colour-independent.
    const led::Ladder* white = nullptr;
    const led::Ladder* green = nullptr;
};

// ideal: the reference model E(t) of the directive, evaluated from elapsed time and the authorized pace only.
inline double referenceEnvelope(double tSeconds, double pace, double q) {
    const double period = 60.0 / pace;
    return envelope(2 * 3.14159265358979323846 * std::fmod(tSeconds, period) / period, q);   // the shared implementation
}
// Quantization-only plateau of the reference curve per cycle: time where round(top * E^gamma) is 0 (dark) or == top (peak).
inline double referencePlateauMs(int top, double pace, double q, bool atPeak) {
    const double period = 60.0 / pace;
    int n = 0;
    for (int i = 0; i < 60000; ++i) {
        const double e = referenceEnvelope(period * (i + .5) / 60000, pace, q);
        const int level = static_cast<int>(std::floor(top * std::pow(e, led::experimentalGamma) + .5));
        if (atPeak ? level >= top : level <= 0) ++n;
    }
    return period * 1000.0 * n / 60000;
}

inline std::vector<Frame> run(Config cfg, const Options& opt, std::vector<Output>* controllerOut = nullptr) {
    cfg.duration = 600000;   // the longest authorizable session: the replay measures the curve, not the deadline
    SessionController controller{false};
    controller.setGuidance(opt.white, opt.green);
    Input in;
    in.lux = opt.lux;
    in.start = in.consent = true;
    uint64_t t = 0;
    Output o = controller.step(in, cfg, t);
    in.start = in.consent = false;
    led::Renderer renderer;
    renderer.setGuidance(opt.white, opt.green);
    std::vector<Frame> frames;
    const double renderPeriodUs = 1e6 / opt.renderHz;
    double nextRenderUs = 0;
    led::Snapshot snap{1, 0, o.phase, o.pace, o.inhaleFraction, o.startupGain, o.colorMix >= .5, o.active,
                       o.ambientLuma, cfg.minimum, cfg.dither, o.stage};
    const uint64_t endMs = static_cast<uint64_t>(opt.seconds * 1000);
    uint64_t nextTick = 20;
    while (t < endMs) {
        // Render every frame due before the next controller tick using the snapshot published by the previous tick.
        while (nextRenderUs < nextTick * 1000.0 && nextRenderUs <= endMs * 1000.0) {
            const uint64_t nowUs = static_cast<uint64_t>(nextRenderUs);
            const auto f = renderer.evaluate(snap, nowUs);
            Frame fr;
            fr.tMs = nowUs / 1000.0;
            fr.ideal = referenceEnvelope(fr.tMs / 1000.0, cfg.pace, cfg.q);
            fr.requested = f.requested;
            fr.gain = snap.gain;
            fr.level = std::max({f.rgb[0], f.rgb[1], f.rgb[2]});
            fr.top = f.top;
            fr.rgb = f.rgb;
            fr.green = f.green;
            fr.cause = f.cause;
            frames.push_back(fr);
            nextRenderUs += renderPeriodUs;
        }
        t = nextTick;
        if (opt.tick) nextTick = t + opt.tick(t, in); else nextTick = t + 20;
        o = controller.step(in, cfg, t);
        if (controllerOut) controllerOut->push_back(o);
        snap = led::Snapshot{1, t * 1000, std::isfinite(o.phase) ? o.phase : 0.0, o.pace, std::isfinite(o.inhaleFraction) ? o.inhaleFraction : .5,
                             o.startupGain, o.colorMix >= .5, o.active, o.ambientLuma, cfg.minimum, cfg.dither, o.stage};
    }
    return frames;
}

struct Metrics {
    int top = 0, distinctCodes = 0;           // lit codes available / lit codes actually used
    double darkPlateauMs = 0, peakPlateauMs = 0;   // mean run length of level==0 / level==max
    double predictedDarkMs = 0;               // analytic end-expiration + start-inhalation dark time of the quantized reference
    int largestStep = 0;
    int cycles = 0, reversals = 0;            // reversals beyond the 2 natural sign changes per cycle
    double cycleMs = 0, cycleErrorMs = 0;     // mean rising-edge spacing and its error against 60000/pace
    double minDwellMs = 0, transitionsPerSecond = 0;   // shortest dwell at a non-zero, non-peak code; code changes per second
    double effectiveModulationHz = 0;         // 1 / (2 * minDwell): the fastest brightness alternation produced
    double rmsRequestedMinusSent = 0, maxRequestedMinusSent = 0;   // codes
    double rmsSentMinusIdeal = 0;             // codes, against round(top * ideal^0.75) of the reference model
    unsigned darkFramesUnexpected = 0;
};

// Analyses frames from `fromMs` (after the startup cycles). `pace` in breaths/min.
inline Metrics analyze(const std::vector<Frame>& frames, double pace, double q, double fromMs) {
    Metrics m;
    std::vector<const Frame*> use;
    for (const auto& f : frames) if (f.tMs >= fromMs) use.push_back(&f);
    if (use.size() < 4) return m;
    std::set<int> codes;
    int peak = 0;
    for (auto* f : use) { peak = std::max(peak, f->level); m.top = std::max(m.top, f->top); if (f->level > 0) codes.insert(f->level); }
    m.distinctCodes = static_cast<int>(codes.size());
    const double dt = (use.back()->tMs - use.front()->tMs) / double(use.size() - 1);
    // Runs.
    double darkSum = 0, peakSum = 0; unsigned darkRuns = 0, peakRuns = 0;
    std::vector<double> rising;
    int previousDir = 0, signChanges = 0;
    double requestedSq = 0, idealSq = 0; unsigned changes = 0;
    double dwell = 1e18, dwellStart = use[0]->tMs; int dwellLevel = use[0]->level;
    for (size_t i = 0; i < use.size(); ++i) {
        const Frame& f = *use[i];
        const double sent = f.level, req = f.requested - sent;
        requestedSq += req * req;
        m.maxRequestedMinusSent = std::max(m.maxRequestedMinusSent, std::abs(req));
        const double idealLevel = std::floor(f.top * std::pow(std::max(0.0, f.ideal), led::experimentalGamma) + .5);
        idealSq += (sent - idealLevel) * (sent - idealLevel);
        if (!led::expectedDark(f.cause)) ++m.darkFramesUnexpected;
        if (i == 0) continue;
        const Frame& p = *use[i - 1];
        const int step = f.level - p.level;
        m.largestStep = std::max(m.largestStep, std::abs(step));
        if (step) {
            ++changes;
            const int dir = step > 0 ? 1 : -1;
            if (previousDir && dir != previousDir) ++signChanges;
            previousDir = dir;
            const double held = f.tMs - dwellStart;
            if (dwellLevel > 0 && dwellLevel < peak && held < dwell) dwell = held;
            dwellStart = f.tMs;
            dwellLevel = f.level;
        }
        if (p.level == 0 && f.level > 0) rising.push_back(f.tMs);
    }
    // Plateaus.
    for (size_t i = 0; i < use.size();) {
        size_t j = i;
        while (j < use.size() && use[j]->level == use[i]->level) ++j;
        const double len = (j - i) * dt;
        const bool interior = i > 0 && j < use.size();
        if (interior && use[i]->level == 0) { darkSum += len; ++darkRuns; }
        if (interior && use[i]->level == peak && peak > 0) { peakSum += len; ++peakRuns; }
        i = j;
    }
    m.darkPlateauMs = darkRuns ? darkSum / darkRuns : 0;
    m.peakPlateauMs = peakRuns ? peakSum / peakRuns : 0;
    m.cycles = static_cast<int>(rising.size()) - 1;
    if (rising.size() >= 2) {
        m.cycleMs = (rising.back() - rising.front()) / double(rising.size() - 1);
        m.cycleErrorMs = m.cycleMs - 60000.0 / pace;
    }
    // Natural sign changes: down->up at the zero endpoint and up->down at the peak, i.e. 2 per rising edge in the window
    // (a window may start mid-fall and end mid-rise). A genuine extra reversal adds two more changes (up-down).
    m.reversals = std::max(0, signChanges - 2 * static_cast<int>(std::max<size_t>(1, rising.size())));
    m.minDwellMs = dwell > 1e17 ? 0 : dwell;
    m.effectiveModulationHz = m.minDwellMs > 0 ? 500.0 / m.minDwellMs : 0;
    m.transitionsPerSecond = changes / ((use.back()->tMs - use.front()->tMs) / 1000.0);
    m.rmsRequestedMinusSent = std::sqrt(requestedSq / use.size());
    m.rmsSentMinusIdeal = std::sqrt(idealSq / use.size());
    // Dark time of the quantized reference curve (numeric, from the shared envelope).
    if (m.top > 0) m.predictedDarkMs = referencePlateauMs(m.top, pace, q, false);
    return m;
}
}
