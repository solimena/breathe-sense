#include "breathe.hpp"
#include "lab.hpp"
#include "radar.hpp"
#include "storage_policy.hpp"

#include <array>
#include <cstdlib>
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
