// Deterministic LED curve report: replays the real controller + renderer and prints the acceptance metrics for the
// failed (always-lit + dithering) and corrected (natural zero endpoint, no dithering) renderers, plus CSV traces used for
// docs/assets/led-curves.svg. Software evidence only; no optical measurement.
#include "../tests/led_curves.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>

using namespace bs;

int main(int argc, char** argv) {
    const char* csvDir = argc > 1 ? argv[1] : nullptr;
    struct Variant { const char* name; double minimum; bool dither; };
    const Variant variants[] = {{"failed: always-lit 10% + dither (head 6865f2f)", .10, true}, {"corrected: zero endpoint, no dither", 0, false},
                                {"lab A/B: zero endpoint + dither", 0, true}};
    std::printf("variant | ceiling lux pace q Hz | top codes used | dark plateau ms (predicted) | peak plateau ms | largest step | extra reversals | cycle ms (err) | min dwell ms | modulation Hz | rms req-sent | rms sent-ideal\n");
    for (const auto& v : variants)
        for (double ceiling : {10.0, 16.0})
            for (double lux : {0.0, 500.0})
                for (double pace : {6.0, 8.0, 12.0})
                    for (double q : {.5, .4}) {
                        if (q == .4 && pace != 6.0) continue;
                        for (unsigned hz : {50u, 100u, 200u}) {
                            if (hz != 100u && !(ceiling == 10 && lux == 0 && pace == 12 && q == .5)) continue;
                            Config cfg;
                            cfg.pace = pace;
                            cfg.q = q;
                            cfg.exhaleOptIn = q == .4;
                            cfg.ceiling = ceiling;
                            cfg.darkFraction = led::firmware6ece14fFloor;   // the historical comparison keeps the 6865f2f/6ece14f dark fraction
                            cfg.minimum = v.minimum;
                            cfg.dither = v.dither;
                            curves::Options opt;
                            opt.lux = lux;
                            opt.seconds = 20 * 60.0 / pace + 60.0 / pace;   // 20 cycles after the startup cycle
                            opt.renderHz = hz;
                            // 500 lux needs the slow ambient rise to settle: start from the settled cap by a long warm-up.
                            if (lux > 100) opt.seconds += 240;
                            const auto frames = curves::run(cfg, opt);
                            const double from = (lux > 100 ? 240.0 : 0.0) * 1000 + 2 * 60000.0 / pace;
                            const auto m = curves::analyze(frames, pace, q, from);
                            std::printf("%s | %.0f %.0f %.0f %.1f %u | %d %d | %.0f (%.0f) | %.0f | %d | %d | %.0f (%+.0f) | %.0f | %.1f | %.2f | %.2f\n", v.name, ceiling, lux, pace, q, hz, m.top,
                                        m.distinctCodes, m.darkPlateauMs, m.predictedDarkMs, m.peakPlateauMs, m.largestStep, m.reversals, m.cycleMs, m.cycleErrorMs, m.minDwellMs,
                                        m.effectiveModulationHz, m.rmsRequestedMinusSent, m.rmsSentMinusIdeal);
                        }
                    }
    // Perceptual candidates on the ideal quantized curve (no controller, 1 ms resolution, 12/min 1:1 white): which exponent
    // gives the shortest dark/peak plateaus and finest steps at each number of available codes.
    std::printf("\nperceptual exponent candidates (12/min 1:1, ideal cosine envelope, white scalar codes)\ntop exponent | dark ms | peak ms | min dwell ms | codes\n");
    for (int top : {3, 4, 10, 16})
        for (double exponent : {.5, .75, 1.0, 1.6, 2.2}) {
            int previous = -1; double dark = 0, peak = 0, dwell = 1e9, since = 0, darkRun = 0;
            std::set<int> used;
            for (int ms = 0; ms < 5000; ++ms) {
                const double e = curves::referenceEnvelope(ms / 1000.0, 12, .5);
                const int level = led::scalarLevel(e, 1, top, false, exponent, 0);
                used.insert(level);
                if (level == 0) dark += 1;
                if (level == top) peak += 1;
                if (level != previous) { if (previous > 0 && previous < top && ms - since < dwell) dwell = ms - since; since = ms; previous = level; }
            }
            (void)darkRun;
            std::printf("%d %.2f | %.0f | %.0f | %.0f | %zu\n", top, exponent, dark, peak, dwell > 1e8 ? 0.0 : dwell, used.size());
        }
    if (csvDir) {
        for (const auto& v : variants) {
            for (double lux : {0.0, 500.0}) {
                Config cfg;
                cfg.pace = 12;
                cfg.ceiling = led::firmware6ece14fCeiling;
                cfg.darkFraction = led::firmware6ece14fFloor;
                cfg.minimum = v.minimum;
                cfg.dither = v.dither;
                curves::Options opt;
                opt.lux = lux;
                opt.seconds = (lux > 100 ? 240 : 0) + 30;
                opt.renderHz = 100;
                const auto frames = curves::run(cfg, opt);
                char path[512];
                std::snprintf(path, sizeof path, "%s/curve_%s_lux%.0f.csv", csvDir, v.minimum > 0 ? "failed" : v.dither ? "dither" : "corrected", lux);
                std::ofstream out(path);
                out << "t_ms,ideal,requested,level,r,g,b,gain\n";
                const double from = (lux > 100 ? 240 : 0) * 1000.0;
                for (const auto& f : frames)
                    if (f.tMs >= from) out << f.tMs - from << ',' << f.ideal << ',' << f.requested << ',' << f.level << ',' << int(f.rgb[0]) << ',' << int(f.rgb[1]) << ',' << int(f.rgb[2]) << ',' << f.gain << '\n';
            }
        }
    }
}
