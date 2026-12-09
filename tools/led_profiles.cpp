// WP-01 (ADR-006 Amendment 5): compares the build of PR #26 head 6ece14f with the 16/32/64-level candidate profiles on
// the ACTUAL quantized output of the shared controller + renderer. Prints the nominal RGB/luminance bounds and the
// optical-regression metrics, and writes CSV traces for docs/assets/led-profiles.svg. Simulated: not an optical measurement.
#include "../tests/led_curves.hpp"

#include <cstdio>
#include <fstream>

using namespace bs;

struct Profile { const char* name; double ceiling, dark; };
static const Profile profiles[] = {
    {"6ece14f (existing)", led::firmware6ece14fCeiling, led::firmware6ece14fFloor},
    {"P16", 20, .8},
    {"P32 (selected default)", 40, .8},
    {"P64", 80, .8},
};

int main(int argc, char** argv) {
    const char* csvDir = argc > 1 ? argv[1] : nullptr;
    std::printf("Nominal drive per profile (Rec.709 luma code = gray-equivalent; duty = brightest-channel code/255). White = (n,n,n), soft green = ladder of #9ED9B4. 6ece14f (existing) = the old ceiling/dark-fraction constants with the current colours.\n");
    std::printf("profile | ceiling dark | 0 lux: white codes / peak RGB / luma / duty | green codes / peak RGB / luma | 300 lux: white peak / duty | green peak\n");
    for (const auto& p : profiles) {
        const double cap0 = p.ceiling * led::ambientFraction(0, p.dark), cap300 = p.ceiling * led::ambientFraction(300, p.dark);
        const int w0 = led::scalarMaxLevel(cap0, false), g0 = led::scalarMaxLevel(cap0, true), w3 = led::scalarMaxLevel(cap300, false), g3 = led::scalarMaxLevel(cap300, true);
        std::printf("%s | %.0f %.2f | %d / (%d,%d,%d) / %.1f / %.1f%% | %d / (%d,%d,%d) / %.1f | %d / %.1f%% | %d\n", p.name, p.ceiling, p.dark, w0, w0, w0, w0, double(w0), w0 * 100.0 / 255, g0,
                    led::greenLadder.rgb[g0][0], led::greenLadder.rgb[g0][1], led::greenLadder.rgb[g0][2], led::greenLadder.lumaAt(g0), w3, w3 * 100.0 / 255, g3);
    }
    std::printf("\nProfile ambient map (white peak code at lux): lux 0 1 2 5 10 30 100 300\n");
    for (const auto& p : profiles) {
        std::printf("%s |", p.name);
        for (double lux : {0.0, 1.0, 2.0, 5.0, 10.0, 30.0, 100.0, 300.0}) std::printf(" %d", led::scalarMaxLevel(p.ceiling * led::ambientFraction(lux, p.dark), false));
        std::printf("\n");
    }
    std::printf("\nprofile | colour lux pace q | top used | dark plateau ms (predicted) | peak plateau ms | largest step | extra reversals | cycle err ms | min dwell ms | rms req-sent | rms sent-ideal | max step %% of peak\n");
    for (const auto& p : profiles)
        for (bool green : {false, true})
            for (double lux : {0.0, 1.0, 2.0, 5.0, 10.0, 30.0, 100.0, 300.0})
                for (double pace : {6.0, 8.0, 10.0, 12.0})
                    for (double q : {.5, .4}) {
                        if (q == .4 && (pace != 6.0 && pace != 12.0)) continue;
                        Config cfg;
                        cfg.pace = pace;
                        cfg.q = q;
                        cfg.exhaleOptIn = q == .4;
                        cfg.ceiling = p.ceiling;
                        cfg.ceiling = p.ceiling * p.dark;   // fixed ceiling equal to the former dark-room cap
                        curves::Options opt;
                        opt.lux = lux;
                        opt.seconds = 90 + 12 * 60.0 / pace;
                        opt.tick = [green](uint64_t, Input& in) -> uint64_t { in.signalGood = green; return 20; };
                        const auto frames = curves::run(cfg, opt);
                        const auto m = curves::analyze(frames, pace, q, 90000);
                        std::printf("%s | %s %.0f %.0f %.1f | %d %d | %.0f (%.0f) | %.0f | %d | %d | %+.0f | %.0f | %.2f | %.2f | %.1f\n", p.name, green ? "green" : "white", lux, pace, q, m.top, m.distinctCodes,
                                    m.darkPlateauMs, m.predictedDarkMs, m.peakPlateauMs, m.largestStep, m.reversals, m.cycleErrorMs, m.minDwellMs, m.rmsRequestedMinusSent, m.rmsSentMinusIdeal,
                                    m.top ? 100.0 * m.largestStep / m.top : 0.0);
                    }
    // Exponent candidates for the selected profile's dark-room cap (ideal quantized curve, 12/min 1:1, white).
    std::printf("\nperceptual exponent candidates, 12/min 1:1 (ideal cosine envelope): top exponent | dark ms | peak ms | min dwell ms | codes\n");
    for (int top : {10, 16, 32, 64})
        for (double exponent : {.5, .75, 1.0, 1.6, 2.2}) {
            int previous = -1; double dark = 0, peak = 0, dwell = 1e9, since = 0;
            std::set<int> used;
            for (int ms = 0; ms < 5000; ++ms) {
                const double e = curves::referenceEnvelope(ms / 1000.0, 12, .5);
                const int level = led::scalarLevel(e, 1, top, false, exponent, 0);
                used.insert(level);
                if (level == 0) dark += 1;
                if (level == top) peak += 1;
                if (level != previous) { if (previous > 0 && previous < top && ms - since < dwell) dwell = ms - since; since = ms; previous = level; }
            }
            std::printf("%d %.2f | %.0f | %.0f | %.0f | %zu\n", top, exponent, dark, peak, dwell > 1e8 ? 0.0 : dwell, used.size());
        }
    if (csvDir) {
        int index = 0;
        for (const auto& p : profiles) {
            for (bool green : {false, true}) {
                Config cfg;
                cfg.pace = 12;
                cfg.ceiling = p.ceiling;
                cfg.ceiling = p.ceiling * p.dark;   // fixed ceiling equal to the former dark-room cap
                curves::Options opt;
                opt.lux = 0;
                opt.seconds = 60;
                opt.tick = [green](uint64_t, Input& in) -> uint64_t { in.signalGood = green; return 20; };
                const auto frames = curves::run(cfg, opt);
                char path[512];
                std::snprintf(path, sizeof path, "%s/profile_%d_%s.csv", csvDir, index, green ? "green" : "white");
                std::ofstream out(path);
                out << "t_ms,ideal,requested,level\n";
                for (const auto& f : frames) if (f.tMs >= 30000) out << f.tMs - 30000 << ',' << f.ideal << ',' << f.requested << ',' << f.level << '\n';
            }
            ++index;
        }
    }
}
