// Focused comparative benchmark of the robust scalar candidates (docs/algorithms/SIGNAL_PROCESSING.md section A,
// docs/validation/VALIDATION_PLAN.md "Comparative signal-processing benchmark"). Synthetic, seeded, ground truth known.
// Development seeds 1-5 were used to choose thresholds; held-out seeds 101-105 are reported. The benchmark stream is 1 Hz (one observation per time bin);
// since ACQ-01 the pipeline aggregates by time, so higher packet rates reduce to this case (tests/contract.cpp, robust temporal coverage). Nothing here is physical accuracy evidence.
#include "../core/robust.hpp"
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
using namespace bs::robust;

struct Rng { uint32_t s; double u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 4294967296.0; } double n() { double a = 0; for (int i = 0; i < 6; ++i) a += u(); return (a - 3) * 1.41421356; } };
struct Obs { uint64_t t; double v; bool valid; double truth; bool artifact; bool afterStep; };
struct Scenario { const char* name; bool artifactScenario, stepScenario; double stepAt; double newLevel; };
struct Metric { const char* name; double level, sigma, spike, tol; Params base; };

std::vector<Obs> generate(const Metric& m, int scenario, uint32_t seed) {
    Rng rng{seed * 2654435761u + 12345u * (scenario + 1)};
    std::vector<Obs> out;
    uint64_t t = 1000;
    const bool isRr = m.level < 30;
    const double hi = m.level * (isRr ? 2.0 : 1.5);   // step target
    for (int i = 0; i < 300; ++i) {
        double jitter = scenario == 6 ? (rng.u() - .5) * 600 : 0;
        t += uint64_t(1000 + jitter);
        double truth = m.level;
        bool art = false, valid = true, after = false;
        if (scenario == 3) truth = i >= 150 ? hi : m.level, after = i >= 150;
        if (scenario == 4) truth = m.level + (hi - m.level) * std::min(1.0, std::max(0.0, (i - 100) / 100.0));
        if (scenario == 5) truth = i >= 150 ? hi + (isRr ? 6 : 20) : m.level, after = i >= 150;   // large genuine step
        double v = truth + m.sigma * rng.n();
        if (scenario == 1 && rng.u() < .04) { v += (rng.u() < .5 ? 1 : -1) * m.spike; art = true; }
        if (scenario == 2 && i % 40 >= 20 && i % 40 < 23) { v += m.spike; art = true; }
        if (scenario == 6 && rng.u() < .15) valid = false;
        if (scenario == 7) v += isRr ? 4 : 10;   // persistent additive bias: smoothing cannot remove it
        if (!valid) continue;   // dropped observation: no sample exists (missing, not zero)
        out.push_back({t, v, true, truth, art, after});
    }
    return out;
}

struct Score { double sse = 0, sae = 0, signed_ = 0; int n = 0, total = 0, tp = 0, fp = 0, fn = 0, stepFalse = 0, stepN = 0; double delaySum = 0; int delayN = 0, delayMiss = 0; };

void run(const Metric& m, const char* label, Params p, std::function<double(const Record&, const Pipeline&)> pick, uint32_t seedLo, uint32_t seedHi, bool detail) {
    static const char* names[] = {"constant", "isolated spikes", "clustered spikes", "genuine step", "ramp", "large step", "dropouts/jitter", "additive bias"};
    Score all[8];
    for (uint32_t seed = seedLo; seed <= seedHi; ++seed)
        for (int sc = 0; sc < 8; ++sc) {
            Pipeline pipe(p);
            const auto data = generate(m, sc, seed);
            Score& S = all[sc];
            uint32_t seenSeq = 0;
            int settled = 0;
            double stepStart = 0;
            for (const auto& o : data) {
                pipe.observe(o.t, o.v, true);
                pipe.tick(o.t + p.binMs);   // the benchmark stream is 1 Hz: one observation per 1 s time bin, closed at once
                Record r;
                pipe.records(seenSeq, &r, 1);
                // records() returns oldest first with seq > since; fetch the newest one
                Record all32[historyCapacity];
                const size_t k = pipe.records(0, all32, historyCapacity);
                r = all32[k - 1];
                seenSeq = r.seq;
                ++S.total;
                const double est = pick(r, pipe);
                if (std::isfinite(est)) { const double e = est - o.truth; S.sse += e * e; S.sae += std::fabs(e); S.signed_ += e; ++S.n; }
                const bool flagged = r.flags & Suspicious;
                if (o.artifact && flagged) ++S.tp; else if (!o.artifact && flagged) ++S.fp; else if (o.artifact) ++S.fn;
                if (sc == 3 || sc == 5) {
                    if (o.afterStep) {
                        if (stepStart == 0) stepStart = o.t;
                        if (o.t - stepStart < 20000) { ++S.stepN; if (flagged) ++S.stepFalse; }
                        if (std::isfinite(est) && std::fabs(est - o.truth) <= m.tol) { if (++settled == 3 && S.delayN >= 0) { S.delaySum += (o.t - stepStart) / 1000.0 - 2; ++S.delayN; settled = -1000; } }
                        else if (settled > 0) settled = 0;
                    }
                }
            }
            if ((sc == 3 || sc == 5) && settled >= 0) ++S.delayMiss;
        }
    if (detail) {
        std::printf("| %s | %s |", m.name, label);
        // artifact scenarios RMSE (2,3,6), genuine-change MAE (3,4,5), constant MAE, coverage, precision/recall, delay, false rejection
        double a = 0, an = 0, g = 0, gn = 0, tot = 0, avail = 0; int tp = 0, fp = 0, fn = 0, sf = 0, sn = 0, dn = 0, dm = 0; double ds = 0;
        for (int sc = 0; sc < 8; ++sc) {
            if (sc == 1 || sc == 2 || sc == 6) { a += all[sc].sse; an += all[sc].n; }
            if (sc >= 3 && sc <= 5) { g += all[sc].sae; gn += all[sc].n; }
            tot += all[sc].total; avail += all[sc].n; tp += all[sc].tp; fp += all[sc].fp; fn += all[sc].fn; sf += all[sc].stepFalse; sn += all[sc].stepN;
            dn += all[sc].delayN; ds += all[sc].delaySum; dm += all[sc].delayMiss;
        }
        std::printf(" %.2f | %.2f | %.0f%% | ", std::sqrt(a / std::max(1.0, an)), g / std::max(1.0, gn), 100 * avail / tot);
        if (tp + fp + fn) std::printf("%.2f / %.2f | ", tp / std::max(1.0, double(tp + fp)), tp / std::max(1.0, double(tp + fn))); else std::printf("- | ");
        std::printf("%.1f s (%d missed) | %.0f%% |\n", dn ? ds / dn : NAN, dm, sn ? 100.0 * sf / sn : 0.0);
        (void)names;
    }
}

int main() {
    const Metric metrics[] = {{"RR", 12, .35, 9, 1.5, respiratoryParams()}, {"HR", 70, 1.2, 35, 5, cardiacParams()}};
    for (int held = 0; held < 2; ++held) {
        std::printf("\n### %s seeds %s\n\n| Metric | Method | RMSE on artifact scenarios | MAE on genuine changes | Own coverage | Artifact precision / recall | Genuine-step delay | Genuine-step samples flagged |\n|---|---|---|---|---|---|---|---|\n",
                    held ? "Held-out" : "Development", held ? "101-105" : "1-5");
        for (const auto& m : metrics) {
            const uint32_t lo = held ? 101 : 1, hi = held ? 105 : 5;
            auto pick = [](Algorithm a) { return [a](const Record& r, const Pipeline&) { return double(a == Algorithm::Mean ? r.mean : a == Algorithm::Median ? r.median : r.hampel); }; };
            Params p = m.base;
            run(m, "raw vendor value", p, [](const Record& r, const Pipeline&) { return double(r.original); }, lo, hi, true);
            run(m, "rolling mean 20 s", p, pick(Algorithm::Mean), lo, hi, true);
            run(m, "rolling median 20 s", p, pick(Algorithm::Median), lo, hi, true);
            Params h3 = p; h3.threshold = 3.0; h3.recovery = true;
            run(m, "Hampel 3.0 + change recovery", h3, pick(Algorithm::Hampel), lo, hi, true);
            Params h45 = p; h45.threshold = 4.5;
            run(m, "Hampel 4.5 + change recovery", h45, pick(Algorithm::Hampel), lo, hi, true);
            Params hn = p; hn.recovery = false;
            run(m, "Hampel 3.0 without recovery", hn, pick(Algorithm::Hampel), lo, hi, true);
        }
    }
    // Cost: host time per observation (not a Cortex/RISC-V figure) and the fixed memory of one RR + HR pair.
    Scalars s;
    const auto t0 = std::chrono::steady_clock::now();
    Rng rng{7};
    uint64_t t = 0;
    const int N = 200000;
    for (int i = 0; i < N; ++i) { t += 1000; s.rr.observe(t, 12 + .3 * rng.n(), true); s.hr.observe(t, 70 + rng.n(), true); }
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / N;
    std::printf("\nHost cost: %.2f us per (RR + HR) observation pair; fixed state: sizeof(Scalars) = %zu bytes.\n", us, sizeof(Scalars));
    return 0;
}
