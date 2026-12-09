#include "breathe.hpp"
#include "lab.hpp"
#include "led.hpp"
#include "radar.hpp"
#include "storage_policy.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>

#define CHECK(condition) do { if (!(condition)) { std::cerr << __LINE__ << ": " #condition "\n"; std::exit(1); } } while (false)

using namespace bs;

void hrs() {
    HrsMeasurement measurement;
    auto parse = [&](std::initializer_list<uint8_t> data) {
        return parseHrs(data.begin(), data.size(), measurement);
    };
    CHECK(parse({0, 75}) && measurement.hr == 75 && measurement.count == 0);
    CHECK(parse({1, 44, 1}) && measurement.hr == 300);
    CHECK(parse({16, 75, 0, 4, 0, 3}) && measurement.count == 2);
    CHECK(HrsMeasurement::rrMs(measurement.rr[0]) == 1000);
    CHECK(HrsMeasurement::rrMs(measurement.rr[1]) == 750);
    CHECK(parse({24, 75, 1, 0, 0, 4}) && measurement.energy == 1);
    CHECK(parse({6, 75}) && measurement.contactSupported && measurement.contactDetected);
    CHECK(parse({4, 75}) && measurement.contactSupported && !measurement.contactDetected);
    CHECK(!parse({16, 75, 0}) && !parse({16, 75}) && !parse({16, 75, 0, 0}));
    CHECK(!parse({1, 75}) && !parse({8, 75, 0}) && !parse({0, 75, 0}));
    CHECK(!parse({0xe0, 75}));
    HeartRateProvider peer;
    const uint8_t raw[] = {0, 75};
    CHECK(!peer.packet(raw, 2, 0));
    peer.connect();
    CHECK(peer.packet(raw, 2, 10) && peer.rate(5009).valid());
    CHECK(peer.rate(5010).quality == Quality::Stale);
    peer.disconnect();
    CHECK(peer.rate(5010).quality == Quality::Missing);
    std::cout << "S11 S12 HRS vectors, stale and disconnect\n";
}

void radar() {
    RadarProvider parser;
    auto frame = [&](uint16_t type, std::vector<uint8_t> payload, uint64_t time, bool valid = true) {
        std::vector<uint8_t> bytes{1, 0, 2, 0, uint8_t(payload.size()), uint8_t(type >> 8), uint8_t(type)};
        uint8_t header = 255, tail = 255;
        for (auto b : bytes) header ^= b;
        bytes.push_back(header);
        for (auto b : payload) { tail ^= b; bytes.push_back(b); }
        bytes.push_back(valid ? tail : tail ^ 1);
        RadarFrame result;
        for (auto b : bytes) result = parser.feed(b, time);
        return result;
    };
    CHECK(frame(0xf09, {1}, 100).bytes && parser.presence(100) == Presence::Present);
    CHECK(frame(0xa14, {0, 0, 96, 65}, 200).bytes && parser.rate(200).value == 14);
    CHECK(parser.rate(200).quality == Quality::Unverified);
    CHECK(!frame(0xa14, {0, 0, 0, 0}, 250, false).bytes);
    CHECK(frame(0xa13, {0}, 300).bytes && parser.malformed == 2);
    CHECK(parser.rate(6000).quality == Quality::Stale);
    CHECK(parser.presence(6000) == Presence::Unknown);
    CHECK(frame(0xf09, {0, 0}, 6100).bytes && parser.presence(6100) == Presence::Absent);
}

void supervisor() {
    Config cfg;
    Input in;
    SessionController locked{false};
    for (uint64_t t = 0; t < 20000; t += 50)
        CHECK(!locked.step(in, cfg, t).active);
    in.start = in.consent = true;
    CHECK(locked.step(in, cfg, 20000).reason == Reason::InvalidConfig);
    cfg.pace = -12;
    CHECK(locked.step(in, cfg, 20050).reason == Reason::InvalidConfig);
    cfg.pace = 12;
    cfg.adaptive = true;
    CHECK(locked.step(in, cfg, 20100).reason == Reason::InvalidConfig);
    cfg.adaptive = false;
    cfg.q = .4;
    CHECK(locked.step(in, cfg, 20150).reason == Reason::InvalidConfig);
    cfg.exhaleOptIn = true;
    CHECK(locked.step(in, cfg, 20200).mode == Mode::Manual);
    in = {};
    CHECK(locked.step(in, cfg, 20250).active);
    in.presence = Presence::Absent;
    for (uint64_t t = 20300; t < 22300; t += 50) CHECK(locked.step(in, cfg, t).active);
    CHECK(locked.step(in, cfg, 22300).reason == Reason::Absence);
    in = {};
    CHECK(!locked.step(in, cfg, 22350).active);
    CHECK(!SessionController(false).step(in, cfg, 0).active);
    CHECK(std::abs(envelope(pi, .5) - 1) < 1e-12);
    CHECK(std::abs(envelope(.4 * tau, .4) - 1) < 1e-12);
    CHECK(envelope(0, .4) == 0 && envelope(tau, .5) == 0);
    CHECK(envelope(.39 * tau, .4) < 1 && envelope(.41 * tau, .4) < 1);
    std::array<Reason, 4> reasons{Reason::Stop, Reason::Discomfort, Reason::Fault, Reason::Deadline};
    for (auto reason : reasons) {
        SessionController controller(true);
        cfg.duration = 1000;
        cfg.adaptive = true;
        in = {};
        in.start = in.consent = true;
        CHECK(controller.step(in, cfg, 0).active);
        in = {};
        for (uint64_t t = 50; t < 1000; t += 50) CHECK(controller.step(in, cfg, t).active);
        in.stop = reason == Reason::Stop;
        in.discomfort = reason == Reason::Discomfort;
        in.fault = reason == Reason::Fault;
        const auto out = controller.step(in, cfg, 1000);
        CHECK(out.reason == reason && !out.active && out.brightness == 0);
    }
    std::cout << "S01 S06 S09 S10 S15 S17 authorization, priority, absence, fallback and envelope\n";
}

void convergence() {
    // Continuous validated phase reference for controller-specific convergence tests.
    SessionController control(true);
    Input in;
    in.presence = Presence::Present;
    in.start = in.consent = true;
    Config cfg;
    cfg.pace = 22;
    cfg.adaptive = true;
    cfg.duration = 600000;
    auto out = control.step(in, cfg, 0);
    double phase = 0;
    double pace = 22;
    uint64_t lastStep = 0;
    unsigned steps = 0;
    // Two sessions cover the 20 steps while respecting the per-session absolute deadline.
    for (int session = 0; session < 2; ++session) {
        if (session) {
            in.start = in.consent = true;
            cfg.pace = pace;
            out = control.step(in, cfg, 600050);
            phase = 0;
            in.cycles = 0;
        }
        const uint64_t base = session ? 600050 : 0;
        for (uint64_t t = base + 50; t < base + 600000; t += 50) {
            in.start = in.consent = false;
            in.comfort = t % 1000 == 0;
            const double next = phase + tau * .05 * (std::isfinite(out.pace) ? out.pace : pace) / 60;
            if (next >= tau) ++in.cycles;
            phase = std::fmod(next, tau);
            in.rate = {out.pace, Quality::Valid};
            in.phase = {phase, Quality::Valid};
            out = control.step(in, cfg, t);
            CHECK(out.target >= cfg.target && out.pace >= cfg.target);
            if (out.reason == Reason::Step) {
                CHECK(out.target == pace - .5);
                CHECK(!lastStep || t - lastStep >= 30000);
                pace = out.target;
                lastStep = t;
                ++steps;
            }
        }
        in = {};
        in.presence = Presence::Present;
        control.step(in, cfg, base + 600000);
    }
    CHECK(pace == 12 && steps == 20);
    std::cout << "S02 bounded convergence to 12 across two authorized sessions (absolute deadline respected)\n";
}

void dwellAfterUnlock() {
    SessionController controller(true);
    Config cfg;
    cfg.pace = 14;
    cfg.adaptive = true;
    Input in;
    in.presence = Presence::Present;
    in.rate = {cfg.pace, Quality::Valid};
    uint64_t lockedAt = 0, recoveredAt = 0;
    double phase = 0;
    constexpr uint64_t unlockAt = 40000;
    constexpr uint64_t tickMs = 20;
    for (uint64_t t = 0; t <= 100000; t += tickMs) {
        in.start = in.consent = t == 0;
        in.comfort = true;
        phase += t ? tau * cfg.pace * tickMs / 60000 : 0;
        in.cycles = static_cast<uint32_t>(phase / tau);
        in.phase = {wrap(phase + (t == unlockAt ? pi / 2 : 0)), Quality::Valid};
        const auto out = controller.step(in, cfg, t);
        if (t == unlockAt) {
            CHECK(lockedAt && t - lockedAt < cfg.dwell);
            CHECK(out.reason == Reason::Unlocked && !out.closedLoop);
        }
        if (out.closedLoop && !lockedAt) lockedAt = t;
        if (t > unlockAt && out.closedLoop && !recoveredAt) recoveredAt = t;
        if (out.reason == Reason::Step) {
            CHECK(recoveredAt && t - recoveredAt >= cfg.dwell);
            CHECK(out.target == cfg.pace - cfg.step);
            return;
        }
        CHECK(out.target == cfg.pace);
    }
    CHECK(false); // Stable lock and comfort must eventually authorize a step.
}

void nominalLedTiming() {
    constexpr double nominalRates[]{6, 8, 12, 14, 20};
    constexpr double ratios[]{.5, .4};
    constexpr double lightLevels[]{0, 40, 20000};
    constexpr uint64_t tickMs = 20;
    for (double lux : lightLevels) {
        for (double pace : nominalRates) {
            for (double ratio : ratios) {
                SessionController controller(false);
                Config cfg;
                cfg.pace = pace;
                cfg.q = ratio;
                cfg.exhaleOptIn = ratio == .4;
                Input in;
                in.lux = lux;
                auto period = 60000 / pace;
                uint64_t lastCrossing = 0, firstPeak = 0;
                unsigned measuredCycles = 0;
                double previousPhase = 0, peakError = 1;
                for (uint64_t t = 0; t < 6 * period; t += tickMs) {
                    in.start = in.consent = t == 0;
                    const auto out = controller.step(in, cfg, t);
                    CHECK(out.mode == Mode::Manual && out.brightness <= out.brightnessCap);
                    if (out.phase < previousPhase) {
                        if (lastCrossing) {
                            CHECK(std::abs(double(t - lastCrossing) - period) <= tickMs + 1e-7);
                            ++measuredCycles;
                        }
                        lastCrossing = t;
                    }
                    if (previousPhase < tau * ratio && out.phase >= tau * ratio) {
                        if (!firstPeak) firstPeak = t;
                        peakError = std::min(peakError, std::abs(out.brightnessCap - out.brightness));
                        if (t >= 8000) CHECK(out.rgb[2] > out.rgb[1]); // blue at peak once the startup ramp is complete
                    }
                    previousPhase = out.phase;
                }
                CHECK(measuredCycles >= 4);
                CHECK(std::abs(double(firstPeak) - period * ratio) <= tickMs + 1e-7);
                CHECK(peakError < .001);
                in.stop = true;
                const auto off = controller.step(in, cfg, uint64_t(6 * period));
                CHECK(!off.active && off.brightness == 0 && off.brightnessCap == 0);
            }
        }
    }
}


// ---- radar acquisition, timing and slow-rate observation -----------------------------------------
struct Feeder {
    RadarProvider parser;
    uint32_t uncertainty = 20;
    RadarFrame frame(uint16_t type, std::vector<uint8_t> payload, uint64_t time, bool valid = true) {
        std::vector<uint8_t> bytes{1, 0, 2, 0, uint8_t(payload.size()), uint8_t(type >> 8), uint8_t(type)};
        uint8_t header = 255, tail = 255;
        for (auto b : bytes) header ^= b;
        bytes.push_back(header);
        for (auto b : payload) { tail ^= b; bytes.push_back(b); }
        bytes.push_back(valid ? tail : tail ^ 1);
        RadarFrame result;
        for (auto b : bytes) result = parser.feed(b, time, uncertainty);
        return result;
    }
    static std::vector<uint8_t> floats(std::initializer_list<float> values) {
        std::vector<uint8_t> out;
        for (float value : values) {
            uint8_t b[4];
            std::memcpy(b, &value, 4);
            out.insert(out.end(), b, b + 4);
        }
        return out;
    }
    RadarFrame wave(double breath, uint64_t time) { return frame(0xa13, floats({0.f, float(breath), 0.f}), time); }
    RadarFrame present(bool value, uint64_t time) { return frame(0xf09, {uint8_t(value)}, time); }
};

void radarTiming() {
    // Several frames drained in one control tick keep one receive time and a stated uncertainty.
    // The second sample stays visible in raw diagnostics and is counted; no time is invented.
    Feeder f;
    CHECK(f.present(true, 1000).bytes);
    f.wave(.25, 1020);
    const auto first = f.parser.raw();
    f.wave(.75, 1020);
    const auto second = f.parser.raw();
    CHECK(first.rxMs == 1020 && second.rxMs == 1020 && second.uncertaintyMs == 20);
    CHECK(second.breath == .75f && second.sequence == first.sequence + 1);
    CHECK(f.parser.sameTick == 1 && f.parser.waveformFrames == 2);
    f.wave(1.0, 1040);
    CHECK(f.parser.sameTick == 1 && f.parser.raw().rxMs == 1040);

    // Never received data is distinct from stale, invalid, absent, ambiguous and warming up.
    Feeder none;
    CHECK(none.parser.diagnostics(500).signal == Signal::NoData && !none.parser.raw().any);
    Feeder invalid;
    invalid.present(true, 10);
    invalid.frame(0xa13, Feeder::floats({0.f, NAN, 0.f}), 100);
    CHECK(invalid.parser.diagnostics(120).signal == Signal::Invalid && invalid.parser.nonFinite == 1);
    Feeder ambiguous;
    ambiguous.wave(.1, 100);
    auto d = ambiguous.parser.diagnostics(120);
    CHECK(d.signal == Signal::AmbiguousPresence && std::isfinite(ambiguous.parser.raw().breath));
    ambiguous.present(true, 130);
    ambiguous.wave(.2, 140);
    CHECK(ambiguous.parser.diagnostics(150).signal == Signal::WarmingUp);
    CHECK(ambiguous.parser.diagnostics(140 + ambiguous.parser.diagnostics(140).gapMs + 1).signal == Signal::Stale);
    ambiguous.present(false, 200);
    CHECK(ambiguous.parser.diagnostics(210).signal == Signal::Absent);
    CHECK(ambiguous.parser.estimate(210).rate.quality == Quality::Invalid);
    // Vendor 0 is missing, in-domain slow rates are observed, nonsense is invalid.
    Feeder scalars;
    scalars.frame(0xa14, Feeder::floats({0.f}), 10);
    CHECK(scalars.parser.rate(10).quality == Quality::Missing && scalars.parser.scalarNoEstimate == 1);
    scalars.frame(0xa14, Feeder::floats({4.f}), 20);
    CHECK(scalars.parser.rate(20).quality == Quality::Unverified && scalars.parser.rate(20).value == 4);
    scalars.frame(0xa14, Feeder::floats({2.f}), 30);
    CHECK(scalars.parser.rate(30).quality == Quality::Invalid && scalars.parser.scalarOutOfRange == 1);
    std::cout << "radar timing: receive time, uncertainty, same-tick samples and explicit signal states\n";
}

// Feeds a synthetic vendor breathing waveform at `hz` frames/s through the real parser.
struct Waveform {
    Feeder feeder;
    uint64_t t = 0;
    double phase = 0;
    void run(double rate, double seconds, double hz, double drift = 0, double noise = 0, bool jitter = false,
             uint64_t presenceEvery = 0) {
        std::mt19937 rng(7);
        const uint64_t end = t + uint64_t(seconds * 1000);
        const uint64_t step = uint64_t(1000 / hz);
        while (t < end) {
            t += step;
            if (!presenceEvery) { if (t - step == 0 || t < 2 * step) feeder.present(true, t); }
            else if (t % presenceEvery < step) feeder.present(true, t);
            double r = rate;
            if (jitter) r *= 1 + .2 * std::sin(t / 7000.0);
            phase += tau * r / 60 * step / 1000.0;
            const double n = noise ? noise * (double(rng() % 2001) / 1000 - 1) : 0;
            feeder.wave(std::sin(phase) + drift * t / 1000.0 + n, t);
        }
    }
};

void slowObservation() {
    for (double rate : {4.0, 4.5, 5.0, 6.0, 12.0, 15.0}) {
        Waveform w;
        w.run(rate, 160, 10);
        const auto e = w.feeder.parser.estimate(w.t);
        CHECK(std::isfinite(e.rate.value) && std::abs(e.rate.value - rate) < .35);
        CHECK(e.rate.quality == Quality::Unverified && e.cycles >= 3);   // hardware is never marked Valid
        const auto d = w.feeder.parser.diagnostics(w.t);
        CHECK(d.signal == (rate < specifiedRateMin ? Signal::UnsupportedRange : Signal::Unverified));
        CHECK(d.acquisitionGood);
    }
    // Drift, noise and irregular breathing: slow rates still observed within tolerance, honestly.
    for (double rate : {4.0, 4.5}) {
        Waveform w;
        w.run(rate, 200, 10, .01, .05, true);
        const auto e = w.feeder.parser.estimate(w.t);
        CHECK(std::isfinite(e.rate.value) && std::abs(e.rate.value - rate) < 1.2);
        CHECK(std::isfinite(e.periodSpread));
    }
    // Excessive drift removes the zero crossings: no invented rate.
    Waveform lost;
    lost.run(4.0, 160, 10, .3);
    const auto e = lost.feeder.parser.estimate(lost.t);
    CHECK(!std::isfinite(e.rate.value) || e.cycles < 3);
    // Rates beyond the observation domain are not reported as measurements.
    Waveform slow;
    slow.run(2.0, 200, 10);
    CHECK(!std::isfinite(slow.feeder.parser.estimate(slow.t).rate.value));
    // Missing samples: a 3 s interruption yields Stale, then warm-up, then a fresh estimate. No bridge.
    Waveform gap;
    gap.run(6.0, 60, 10);
    const auto resets = gap.feeder.parser.gaps;
    gap.t += 3000;
    CHECK(gap.feeder.parser.diagnostics(gap.t).signal == Signal::Stale);
    CHECK(gap.feeder.parser.estimate(gap.t).rate.quality == Quality::Stale);
    gap.run(6.0, 1, 10, 0, 0, false, 500);
    CHECK(gap.feeder.parser.gaps == resets + 1);
    CHECK(gap.feeder.parser.diagnostics(gap.t).signal == Signal::WarmingUp);
    gap.run(6.0, 60, 10);
    CHECK(std::abs(gap.feeder.parser.estimate(gap.t).rate.value - 6) < .35);
    // Controller range gating is unchanged: 4/min is never accepted as a valid closed-loop input.
    SessionController controller(true);
    Config cfg;
    cfg.pace = 12;
    cfg.adaptive = true;
    Input in;
    in.presence = Presence::Present;
    in.start = in.consent = true;
    controller.step(in, cfg, 0);
    in.start = false;
    in.rate = {4, Quality::Valid};
    in.phase = {0, Quality::Valid};
    for (uint64_t time = 20; time < 60000; time += 20) CHECK(!controller.step(in, cfg, time).closedLoop);
    std::cout << "slow observation: 4, 4.5, 5, 6, 12 and 15/min observed; drift, noise, irregularity, gaps\n";
}

void presenceAndRawDiagnostics() {
    // Event-driven presence: one Present message, then waveform for 40 s. The strict presence goes
    // Unknown after 5 s, but the stationary subject keeps its estimator, raw samples and acquisition.
    Waveform w;
    w.run(12, 40, 10);
    const auto d = w.feeder.parser.diagnostics(w.t);
    CHECK(w.feeder.parser.presence(w.t) == Presence::Unknown);
    CHECK(d.presentLatched && d.signal == Signal::Unverified && d.acquisitionGood);
    CHECK(w.feeder.parser.estimatorResets == 0 && w.feeder.parser.gaps == 0);
    CHECK(std::isfinite(w.feeder.parser.raw().breath) && w.feeder.parser.raw().rxMs == w.t);
    CHECK(std::abs(w.feeder.parser.estimate(w.t).rate.value - 12) < .3);
    // A confirmed absent message is distinct and not latched.
    w.feeder.present(false, w.t + 20);
    CHECK(w.feeder.parser.diagnostics(w.t + 40).signal == Signal::Absent && !w.feeder.parser.diagnostics(w.t + 40).acquisitionGood);
    // Multi-target interference makes presence ambiguous.
    Waveform multi;
    multi.run(12, 30, 10);
    multi.feeder.frame(0xa04, {2, 0, 0, 0}, multi.t + 10);
    CHECK(multi.feeder.parser.diagnostics(multi.t + 20).signal == Signal::AmbiguousPresence);
    CHECK(!multi.feeder.parser.diagnostics(multi.t + 20).acquisitionGood);
    // Link loss expires both the strict presence and the latch.
    CHECK(w.feeder.parser.presence(w.t + 6000) != Presence::Present);
    // Raw samples stay visible even while the estimator is warming up or presence is unknown.
    Feeder raw;
    raw.wave(.5, 100);
    CHECK(std::isfinite(raw.parser.raw().breath) && raw.parser.diagnostics(110).signal == Signal::AmbiguousPresence);
    std::cout << "presence: event-driven latch, absent, multi-target and raw diagnostics independent of validity\n";
}

// ---- LED -------------------------------------------------------------------------------------------
double bytesLuma(const std::array<uint8_t, 3>& rgb) {
    return led::lumaWeights[0] * rgb[0] + led::lumaWeights[1] * rgb[1] + led::lumaWeights[2] * rgb[2];
}
bool dark(const std::array<uint8_t, 3>& rgb) { return !rgb[0] && !rgb[1] && !rgb[2]; }

struct Session {
    SessionController controller{false};
    Config cfg;
    Input in;
    uint64_t t = 0;
    Output out;
    explicit Session(double pace = 14, led::PaletteId palette = led::PaletteId::Production, double ceiling = led::defaultCeiling) {
        cfg.pace = pace;
        cfg.palette = palette;
        cfg.ceiling = ceiling;
        in.lux = 40;
        in.start = in.consent = true;
        out = controller.step(in, cfg, 0);
        in.start = in.consent = false;
    }
    Output tick(uint64_t ms = 20) { t += ms; return out = controller.step(in, cfg, t); }
};

void ledCeilingAndAmbient() {
    for (auto palette : {led::PaletteId::Production, led::PaletteId::BenchGreenWhite}) {
        for (double ceiling : {4.0, 8.0, 10.0, 16.0}) {
            for (double lux : {0.0, 31.0, 100.0, 20000.0, double(NAN)}) {
                Session s(14, palette, ceiling);
                s.in.lux = lux;
                double peak = 0;
                for (int i = 0; i < 4000; ++i) {
                    const auto o = s.tick();
                    peak = std::max(peak, bytesLuma(o.rgb));
                    CHECK(o.brightness <= o.brightnessCap + 1e-12 && o.ambientLuma <= ceiling + 1e-12);
                    CHECK(std::max({o.rgb[0], o.rgb[1], o.rgb[2]}) <= 21);   // far below the previous peak of ~36 at 31 lux
                }
                CHECK(peak <= ceiling + .75);
                if (!std::isfinite(lux)) CHECK(peak <= ceiling * led::ambientFloorFraction + .75);   // missing lux: conservative floor
            }
        }
    }
    // A sudden ambient step never jumps the amplitude: bounded slew per control tick.
    Session s(14, led::PaletteId::BenchGreenWhite);
    s.in.lux = 0;
    for (int i = 0; i < 1500; ++i) s.tick();
    double previous = s.out.ambientLuma, worst = 0;
    s.in.lux = 20000;
    for (int i = 0; i < 2500; ++i) {
        const auto o = s.tick();
        worst = std::max(worst, std::abs(o.ambientLuma - previous));
        previous = o.ambientLuma;
    }
    CHECK(worst <= led::defaultCeiling * led::ambientSlew * .02 + 1e-9);
    CHECK(previous <= led::defaultCeiling + 1e-12);   // ambient compensation never overrides the ceiling
    // Sensor failure afterwards falls back gradually, not abruptly.
    s.in.lux = NAN;
    worst = 0;
    for (int i = 0; i < 1000; ++i) {
        const auto o = s.tick();
        worst = std::max(worst, std::abs(o.ambientLuma - previous));
        previous = o.ambientLuma;
    }
    CHECK(worst <= led::defaultCeiling * led::ambientSlew * .02 + 1e-9);
    // Invalid configured ceilings are refused and bounded.
    Config bad;
    bad.pace = 12;
    bad.ceiling = led::maxCeiling + 1;
    CHECK(!bad.valid());
    bad.ceiling = NAN;
    CHECK(!bad.valid());
    std::cout << "LED ceiling, lux failure and sudden ambient change bounded\n";
}

void ambientEstimator() {
    led::AmbientEstimator a;
    CHECK(!std::isfinite(a.value()));
    for (double lux : {30.0, 34.0, 31.0, 38.0, 30.5}) a.sample(lux);   // LED breathing adds up to ~8 lux in this synthetic series
    CHECK(a.value() == 30 && a.selfIllumination() == 1.0);
    a.sample(NAN);   // sensor failure: unavailable immediately, never a stale value
    CHECK(!std::isfinite(a.value()) && !std::isfinite(a.selfIllumination()));
    a.sample(40);
    CHECK(a.value() == 30);
    for (int i = 0; i < 20; ++i) a.sample(100);
    CHECK(a.value() == 100 && a.count() == led::AmbientEstimator::window);
    std::cout << "ambient estimator: minimum of recent samples, failure is unavailable\n";
}

void ledShape() {
    // Smooth startup: dark first frame, gain ramps, no bright initial frame.
    {
        Session s(14, led::PaletteId::BenchGreenWhite);
        CHECK(dark(s.out.rgb) && s.out.startupGain == 0);
        double first = 0;
        for (int i = 0; i < 50; ++i) first = std::max(first, bytesLuma(s.tick().rgb));
        CHECK(first <= 1.0);
        double previousPeak = 0;
        for (int cycle = 0; cycle < 4; ++cycle) {
            double peak = 0;
            for (int i = 0; i < 215; ++i) peak = std::max(peak, bytesLuma(s.tick().rgb));
            CHECK(peak + 1e-9 >= previousPeak);   // peak never decreases while the ramp completes
            previousPeak = peak;
        }
    }
    // Zero at every phase boundary and uninterrupted cycles without new authorization.
    for (double pace : {6.0, 14.0, 20.0}) {
        Session s(pace, led::PaletteId::BenchGreenWhite);
        for (int i = 0; i < 400; ++i) s.tick();
        unsigned wraps = 0;
        double previous = s.out.phase;
        for (int i = 0; i < int(8 * 3000 / 20 * 14 / pace); ++i) {
            const auto o = s.tick();
            CHECK(o.active && o.reason != Reason::Started);
            if (o.phase < previous) {
                ++wraps;
                CHECK(dark(o.rgb) && o.brightness <= .002 * o.brightnessCap + 1e-12);
            }
            previous = o.phase;
        }
        CHECK(wraps >= 6);
    }
    // Quantization comparison and monotonicity. 200 Hz evaluation from 50 Hz snapshots.
    std::cout << "ceiling pace  codes(G) maxLumaStep%  plainMaxStep%  darkFraction%  monotone\n";
    for (double ceiling : {6.0, 8.0, 10.0, 12.0, 16.0}) {
        for (double pace : {6.0, 14.0}) {
            Session s(pace, led::PaletteId::BenchGreenWhite, ceiling);
            s.in.lux = 20000;
            for (int i = 0; i < 2500; ++i) s.tick();
            led::Renderer renderer;
            led::Quantizer plain;
            double peakLuma = 0, maxStep = 0, plainStep = 0, previousJoint = 0, previousPlain = 0;
            std::array<bool, 256> seen{};
            unsigned darkTicks = 0, total = 0;
            std::array<uint8_t, 3> last{};
            bool monotone = true;
            const double period = 60000.0 / pace;
            for (int i = 0; i < int(period / 5); ++i) {
                const auto o = s.tick(5);
                led::Snapshot snap{1, s.t * 1000, o.phase, o.pace, o.inhaleFraction, o.brightnessCap, o.startupGain, o.colorMix, o.palette, true};
                const auto f = renderer.evaluate(snap, snap.timeUs);
                const bool rising = o.phase / tau < o.inhaleFraction;
                for (int c = 0; c < 3; ++c)
                    if (i && (rising ? f.rgb[c] < last[c] : f.rgb[c] > last[c]) && o.phase / tau != 0 &&
                        std::abs(double(f.rgb[c]) - last[c]) > 0) monotone = false;
                const auto target = led::palette(o.palette, o.colorMix);
                const auto plainRgb = led::roundBytes({target[0] * o.brightness, target[1] * o.brightness, target[2] * o.brightness});
                const double y = bytesLuma(f.rgb), yp = bytesLuma(plainRgb);
                peakLuma = std::max(peakLuma, y);
                if (i) {
                    maxStep = std::max(maxStep, std::abs(y - previousJoint));
                    plainStep = std::max(plainStep, std::abs(yp - previousPlain));
                }
                previousJoint = y;
                previousPlain = yp;
                seen[f.rgb[1]] = true;
                darkTicks += dark(f.rgb);
                ++total;
                last = f.rgb;
            }
            unsigned codes = 0;
            for (bool b : seen) codes += b;
            std::printf("%6.0f %4.0f  %7u  %12.1f  %12.1f  %12.1f  %s\n", ceiling, pace, codes,
                        100 * maxStep / peakLuma, 100 * plainStep / peakLuma, 100.0 * darkTicks / total, monotone ? "yes" : "NO");
            CHECK(monotone);
            CHECK(maxStep <= plainStep + 1e-9);   // joint quantization never has a larger luminance step than rounding
        }
    }
    std::cout << "LED zero at every phase boundary, continuity, startup ramp, quantization comparison\n";
}

void ledPalette() {
    // White while uncertain, soft green after debounced acquisition, white again after sustained loss.
    Session s(14, led::PaletteId::BenchGreenWhite);
    s.in.lux = 20000;
    auto peakColour = [&](double seconds) {
        std::array<uint8_t, 3> best{};
        for (int i = 0; i < int(seconds * 50); ++i) {
            const auto o = s.tick();
            if (bytesLuma(o.rgb) > bytesLuma(best)) best = o.rgb;
        }
        return best;
    };
    peakColour(20);
    const auto white = peakColour(5);
    CHECK(std::abs(int(white[0]) - int(white[1])) <= 1 && std::abs(int(white[1]) - int(white[2])) <= 1 && white[1] >= 8);
    // Flapping acquisition never turns green.
    for (int i = 0; i < 2000; ++i) {
        s.in.signalGood = (i / 50) % 2 == 0;   // 1 s good, 1 s bad
        CHECK(!s.tick().signalGood);
    }
    // Sustained acquisition: green after the 8 s debounce and slew, with bounded colour rate.
    s.in.signalGood = true;
    double previousMix = s.out.colorMix, worst = 0;
    std::array<uint8_t, 3> green{};
    for (int i = 0; i < 50 * 30; ++i) {
        const auto o = s.tick();
        worst = std::max(worst, std::abs(o.colorMix - previousMix));
        previousMix = o.colorMix;
        if (i > 50 * 20 && bytesLuma(o.rgb) > bytesLuma(green)) green = o.rgb;
    }
    CHECK(worst <= .02 / 3 + 1e-9 && s.out.colorMix == 1 && s.out.signalGood);
    CHECK(green[1] > green[0] && green[1] > green[2]);   // soft green dominates once acquired
    // Temporary loss shorter than the hysteresis keeps green; the envelope and pace never change.
    const double pace = s.out.pace;
    s.in.signalGood = false;
    for (int i = 0; i < 50 * 3; ++i) { const auto o = s.tick(); CHECK(o.signalGood && o.pace == pace && o.active); }
    s.in.signalGood = true;
    for (int i = 0; i < 50 * 5; ++i) CHECK(s.tick().signalGood);
    // Sustained loss: guidance continues unchanged while the colour fades back to white.
    s.in.signalGood = false;
    double phasePrev = s.out.phase;
    for (int i = 0; i < 50 * 12; ++i) {
        const auto o = s.tick();
        CHECK(o.active && o.pace == pace);
        const double advance = wrap(o.phase - phasePrev);
        CHECK(std::abs(advance - tau * pace / 60 * .02) < 1e-9);
        phasePrev = o.phase;
    }
    CHECK(s.out.colorMix == 0 && !s.out.signalGood);
    // Production palette ignores the acquisition candidate entirely.
    Session production(14, led::PaletteId::Production);
    production.in.signalGood = true;
    for (int i = 0; i < 50 * 30; ++i) CHECK(production.tick().colorMix == 0);
    std::cout << "LED white/green hysteresis, smooth hue transition and continuous guidance\n";
}

void ledStop() {
    // STOP at peak brightness and in the middle of a hue transition: immediately dark, nothing relights.
    for (int variant = 0; variant < 2; ++variant) {
        Session s(14, led::PaletteId::BenchGreenWhite);
        s.in.lux = 20000;
        s.in.signalGood = true;
        led::Renderer renderer;
        led::Gate gate;
        uint32_t generation = 1;
        led::Snapshot stale;
        bool found = false;
        for (int i = 0; i < 20000 && !found; ++i) {
            const auto o = s.tick();
            const led::Snapshot snap{generation, s.t * 1000, o.phase, o.pace, o.inhaleFraction, o.brightnessCap, o.startupGain,
                                     o.colorMix, o.palette, o.active};
            if (!gate.allow(snap)) continue;
            renderer.evaluate(snap, snap.timeUs);
            stale = snap;
            found = variant == 0 ? o.brightness >= .98 * o.brightnessCap && o.startupGain == 1
                                 : o.colorMix > .3 && o.colorMix < .7 && bytesLuma(o.rgb) > 1;
        }
        CHECK(found);
        s.in.stop = true;
        const auto o = s.tick();
        CHECK(!o.active && dark(o.rgb) && o.brightness == 0 && o.reason == Reason::Stop);
        gate.terminate(generation);
        // A delayed in-flight frame from before STOP can never light again.
        CHECK(!gate.allow(stale));
        CHECK(dark(renderer.evaluate({generation, stale.timeUs, stale.phase, stale.pace, stale.inhale, stale.scale, stale.gain, stale.mix,
                                      stale.palette, false}, stale.timeUs + 1000).rgb));
        // A new authorization uses a new generation and starts dark.
        s.in = {};
        s.in.start = s.in.consent = true;
        const auto restart = s.tick();
        CHECK(restart.reason == Reason::Started && dark(restart.rgb));
        CHECK(gate.allow({generation + 1, s.t * 1000, 0, 14, .5, restart.brightnessCap, 0, 0, restart.palette, true}));
    }
    // Stale or inactive snapshots are exactly dark: bounded extrapolation age.
    led::Renderer renderer;
    const led::Snapshot live{1, 1000000, pi, 14, .5, .05, 1, 1, led::PaletteId::BenchGreenWhite, true};
    CHECK(!dark(renderer.evaluate(live, 1000000).rgb));
    CHECK(dark(renderer.evaluate(live, 1000000 + led::Renderer::maxAgeUs + 1).rgb));
    CHECK(dark(renderer.evaluate(live, 999999).rgb));
    led::Snapshot off = live;
    off.active = false;
    CHECK(dark(renderer.evaluate(off, 1000000).rgb));
    // Every termination reason darkens within the accepted step.
    for (auto reason : {Reason::Stop, Reason::Discomfort, Reason::Fault, Reason::Absence, Reason::Deadline}) {
        Session s(14, led::PaletteId::BenchGreenWhite);
        s.cfg.duration = 600000;
        for (int i = 0; i < 400; ++i) s.tick();
        s.in.stop = reason == Reason::Stop;
        s.in.discomfort = reason == Reason::Discomfort;
        s.in.fault = reason == Reason::Fault;
        if (reason == Reason::Absence) { s.in.presence = Presence::Absent; for (int i = 0; i < 101; ++i) s.tick(); }
        else if (reason == Reason::Deadline) { for (int i = 0; i < 30000; ++i) s.tick(); }
        const auto o = s.tick();
        CHECK(!o.active && dark(o.rgb));
    }
    std::cout << "LED STOP at peak and during transitions, generation invalidation, stale frames and termination\n";
}

void rendererParity() {
    // The renderer evaluated at snapshot time reproduces the controller's own 50 Hz output, and
    // higher-rate extrapolation stays continuous (no phase jump between snapshots).
    for (auto palette : {led::PaletteId::Production, led::PaletteId::BenchGreenWhite}) {
        Session s(14, palette);
        led::Renderer exact, fast;
        double lastLuma = 0;
        for (int i = 0; i < 6000; ++i) {
            const auto o = s.tick();
            const led::Snapshot snap{1, s.t * 1000, o.phase, o.pace, o.inhaleFraction, o.brightnessCap, o.startupGain,
                                     o.colorMix, o.palette, o.active};
            CHECK(exact.evaluate(snap, snap.timeUs).rgb == o.rgb);
            for (uint64_t offset : {5000, 10000, 15000}) {
                const auto f = fast.evaluate(snap, snap.timeUs + offset);
                const double y = bytesLuma(f.rgb);
                CHECK(std::abs(y - lastLuma) <= 2.0);   // 200 Hz sub-steps; never a jump
                lastLuma = y;
            }
        }
    }
    std::cout << "LED renderer reproduces controller output; 200 Hz extrapolation continuous\n";
}

void synthetic() {
    using M = Mode;
    Config cfg;
    cfg.pace = 14;
    cfg.adaptive = true;
    cfg.duration = 180000;
    Lab lab(713);
    LabInput in;
    in.heart = 153;
    const double* out = nullptr;
    for (unsigned i = 0; i < 260; ++i) {
        out = lab.tick(in, cfg, 100);
        CHECK(out[1] == double(M::Idle));
    }
    CHECK(std::abs(out[6] - 14) < .4);
    in.control.start = in.control.consent = true;
    out = lab.tick(in, cfg, 100);
    CHECK(out[18]);
    in.control = {};
    unsigned locked = 0;
    bool green = false;
    for (unsigned i = 0; i < 420; ++i) {
        out = lab.tick(in, cfg, 100);
        locked += out[17] != 0;
        green |= out[17] && out[15] > out[16];
        CHECK(out[5] == 14);
    }
    CHECK(locked > 100);
    CHECK(green);
    // Dropout during inhale, transient recovery, then stable reacquisition.
    while (out[4] > 1.2 || out[4] < .4) out = lab.tick(in, cfg, 100);
    double previous = out[4];
    in.drop = true;
    out = lab.tick(in, cfg, 100);
    CHECK(!out[17] && out[3] == 14 && out[6] != out[6]);
    CHECK(wrap(out[4] - previous) > 0 && wrap(out[4] - previous) < .2);
    for (unsigned i = 0; i < 25; ++i) out = lab.tick(in, cfg, 100);
    CHECK(out[1] == double(M::Fallback));
    for (unsigned i = 0; i < 80; ++i) {
        in.drop = i % 2;
        out = lab.tick(in, cfg, 100);
        CHECK(!out[17] && out[5] == 14);
    }
    in.drop = false;
    in.ble = false;
    for (unsigned i = 0; i < 100; ++i) {
        out = lab.tick(in, cfg, 100);
        CHECK(!out[17] && !std::isfinite(out[9]));
    }
    for (unsigned i = 0; i < 350; ++i) out = lab.tick(in, cfg, 100);
    CHECK(out[17]);
    in.follows = false;
    in.rate = 20;
    for (unsigned i = 0; i < 350; ++i) {
        out = lab.tick(in, cfg, 100);
        CHECK(out[5] == 14);
    }
    in.invert = true;
    in.motion = .8;
    in.drift = .3;
    out = lab.tick(in, cfg, 100);
    CHECK(!out[17] && out[5] == 14);
    in.control.stop = true;
    out = lab.tick(in, cfg, 100);
    CHECK(out[1] == 0 && out[13] == 0);
    std::cout << "S03 S04 S05 S07 S08 S11 S14 S16 synthetic sensing/control\n";
}

void randomized() {
    SessionController ctrl(true);
    Config cfg;
    cfg.pace = 14;
    cfg.adaptive = true;
    std::mt19937 rng(521);
    uint64_t t = 0;
    for (unsigned i = 0; i < 50000; ++i) {
        Input in;
        t += 50;
        in.start = rng() % 97 == 0;
        in.consent = rng() % 2;
        in.stop = rng() % 103 == 0;
        in.discomfort = rng() % 113 == 0;
        in.fault = rng() % 311 == 0;
        in.presence = static_cast<Presence>(rng() % 3);
        in.rate = {double(rng() % 50), static_cast<Quality>(rng() % 5)};
        in.phase = {double(rng() % 50), static_cast<Quality>(rng() % 5)};
        const auto out = ctrl.step(in, cfg, t);
        CHECK(!out.active || !std::isfinite(out.pace) || (out.pace >= 6 && out.pace <= 30));
        CHECK(!out.closedLoop || (in.rate.valid() && in.phase.valid() && in.presence == Presence::Present));
        CHECK(!(in.stop || in.discomfort || in.fault) || (!out.active && out.brightness == 0));
    }
    CHECK(ctrl.step({}, cfg, 0).mode == Mode::Idle);
}

int main() {
    hrs();
    radar();
    supervisor();
    convergence();
    dwellAfterUnlock();
    nominalLedTiming();
    radarTiming();
    slowObservation();
    presenceAndRawDiagnostics();
    ledCeilingAndAmbient();
    ambientEstimator();
    ledShape();
    ledPalette();
    ledStop();
    rendererParity();
    synthetic();
    randomized();
    constexpr auto free = StoragePolicy::samples + StoragePolicy::raw + StoragePolicy::beats + StoragePolicy::reserve;
    CHECK(StoragePolicy::admit(4, free));
    CHECK(!StoragePolicy::admit(5, free));
    CHECK(!StoragePolicy::admit(0, free - 1));
    CHECK(StoragePolicy::append(99, 1, 100, StoragePolicy::reserve));
    CHECK(!StoragePolicy::append(99, 2, 100, StoragePolicy::reserve));
    CHECK(!StoragePolicy::append(0, 1, 100, StoragePolicy::reserve - 1));
    std::cout << "S13 shared storage admission and full-file policy\n";
}
