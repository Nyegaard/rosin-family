// SPDX-License-Identifier: AGPL-3.0-or-later
#include <algorithm>
#include "Live.h"
#include <map>
#include <mutex>

namespace db
{
using namespace spice;

double Tuning::amps (double hz) const
{
    if (! works) return 0; const double x = std::clamp (place (hz), 0.0, kTable - 1.001); const int i = (int) x;
    return std::exp2 (log2amps[(size_t) i] + (x - i) * (log2amps[(size_t) i + 1] - log2amps[(size_t) i]));
}

// where the filter would sing with this current through it: SPICE's .AC analysis, looking for the peak
static double peakOf (const Batch& b, double from, double to, int points)
{
    double w[kSigs] {}; w[sOscA] = 1; std::vector<double> hz ((size_t) points); std::vector<std::complex<double>> h ((size_t) points);
    double a = std::log2 (from), z = std::log2 (to), at = 0;
    for (int round = 0; round < 3; ++round)
    {
        for (int i = 0; i < points; ++i) hz[(size_t) i] = std::exp2 (a + (z - a) * i / (points - 1)); b.response (0, w, hz.data(), points, h.data());
        int best = 0; for (int i = 1; i < points; ++i) if (std::norm (h[(size_t) i]) > std::norm (h[(size_t) best])) best = i;
        if (round == 0 && (best == 0 || best == points - 1)) return 0;
        const double step = (z - a) / (points - 1); at = a + step * best; a = at - step; z = at + step;
    }
    return std::exp2 (at);
}

Tuning tune (const std::string& text)
{
    static std::mutex m; static std::map<std::string, Tuning> known; const std::lock_guard<std::mutex> lock (m); const auto found = known.find (text); if (found != known.end()) return found->second;
    if (known.size() > 60) known.clear(); Tuning t; auto deck = read (text);
    if (deck.errors.empty() && deck.tuneHi > 0)
    {
        auto c = std::make_shared<const Circuit> (deck); Batch b (c, 0); V vars[kVars]; for (auto& x : vars) x = 0.0; vars[vRes] = 0.93; vars[vDrive] = 0.3; vars[vAmount] = vars[vTone] = 0.5;
        b.setStep (1.0 / 192000); b.refresh (vars, World {}, nullptr); V sig[kSigs]; for (auto& x : sig) x = 0.0; sig[sOne] = sig[sSupply] = sig[sAmp] = 1.0;
        constexpr int n = 72; std::vector<std::pair<double, double>> found2; double last = 0;      // log2 of pitch, log2 of current. From the top down: up there nothing else can be taken for the peak
        for (int i = deck.tuneEven ? -1 : n - 1; i >= 0; --i)
        {
            const double amps = deck.tuneLo * std::pow (deck.tuneHi / deck.tuneLo, i / (n - 1.0)); sig[sCut] = amps; b.settle (sig);
            const double f = last > 0 ? peakOf (b, last * 0.4, last * 1.2, 13) : peakOf (b, 300, 400000, 90); if (f <= 0) { if (last > 0 && last < 60) break; continue; }
            if (last <= 0) { sig[sCut] = amps / 1.5; b.settle (sig); const double lower = peakOf (b, 300, 400000, 90); if (lower <= 0 || lower > 0.9 * f || lower < 0.35 * f) continue; }      // the first one has to move with the current, or it is a bump that belongs to something else
            if (found2.empty() || std::log2 (f) < found2.back().first - 0.002) { found2.push_back ({ std::log2 (f), std::log2 (amps) }); last = f; }
        }
        std::reverse (found2.begin(), found2.end());
        if (found2.size() > 8)
        {
            t.works = true; size_t k = 0;
            for (int i = 0; i < kTable; ++i) { const double x = std::log2 (Tuning::hzAt (i)); while (k + 2 < found2.size() && found2[k + 1].first < x) ++k; const auto [x0, y0] = found2[k]; const auto [x1, y1] = found2[k + 1]; t.log2amps[(size_t) i] = (float) std::clamp (y0 + (x - x0) * (y1 - y0) / (x1 - x0), std::log2 (deck.tuneLo) - 5, std::log2 (deck.tuneHi) + 1); }
            // then by ear, as somebody with a screwdriver would: let four of them sing, listen how far off they are, and turn until it fits
            for (int go = 0; go < (deck.tuneFine ? 4 : 3); ++go)      // and once more if it was far off, then below that, where capacitors on the way pull the pitch up, and in between for those that bend there
            {
                const double sr = 192000, high[4] { 200, 900, 3200, 8500 }, deep[4] { 75, 105, 145, 200 }, between[4] { 300, 440, 620, 1600 }; const double* ask = go < 2 ? high : go == 2 ? deep : between; vars[vRes] = 1.0; b.refresh (vars, World {}, nullptr); for (int l = 0; l < 4; ++l) sig[sCut].set (l, t.amps (sr / 3.14159265358979 * std::tan (3.14159265358979 * ask[l] / sr))); sig[sAmp] = 0.5; sig[sOscA] = 0.0; b.settle (sig);
                double before[4] {}, began[4] {}, ended[4] {}, top[4] {}; int waves[4] {}; const int steps = 60000;
                for (int i = 0; i < steps; ++i)
                {
                    sig[sOscA] = i < 200 ? 1.0 : 0.0; b.step (sig); const V y = b.out(); for (int l = 0; l < 4; ++l) { const double x = y[l]; if (i > steps / 2) { top[l] = std::max (top[l], std::abs (x)); if (before[l] < 0 && x >= 0) { ended[l] = i - x / (x - before[l]); if (waves[l]++ == 0) began[l] = ended[l]; } } before[l] = x; }
                }
                std::vector<std::pair<double, double>> off; for (int l = 0; l < 4; ++l) if (top[l] > 1e-3 && waves[l] > 5) { const double x = std::log2 (sr * (waves[l] - 1) / (ended[l] - began[l]) / ask[l]); if (std::abs (x) < 1.6) off.push_back ({ std::log2 (ask[l]), x }); }
                if (go == 2) { if (off.size() < 2 || off.back().first < 7.6) break; const double rest = off.back().second; for (auto& x : off) x.second -= rest; }      // from 200 up it stays as it is
                if (go == 3) { if (off.size() < 3) break; off.insert (off.begin(), { std::log2 (200.0), 0.0 }); off.push_back ({ std::log2 (3200.0), 0.0 }); }
                if (off.size() >= 3 || go >= 2)      // what sang too high for this much current gets the current of a lower place, and the other way round
                {
                    const auto was = t.log2amps; const auto by = [&] (double x) { if (x <= off.front().first) return off.front().second; for (size_t q = 1; q < off.size(); ++q) if (x < off[q].first) return off[q - 1].second + (x - off[q - 1].first) * (off[q].second - off[q - 1].second) / (off[q].first - off[q - 1].first); return off.back().second; };
                    const double x0 = std::log2 (Tuning::hzAt (0)), each = std::log2 (Tuning::hzAt (1)) - x0; for (int i = 0; i < kTable; ++i) { const double x = x0 + each * i, at = i - by (x) / each; const int q = std::clamp ((int) std::floor (at), 0, kTable - 2); t.log2amps[(size_t) i] = (float) (was[(size_t) q] + (at - q) * (was[(size_t) q + 1] - was[(size_t) q])); }
                }
                double most = 0; for (const auto& x : off) most = std::max (most, std::abs (x.second)); if (go == 0 && (off.size() < 3 || most < 0.03)) go = 1;
            }
        }
        else { t.works = true; for (int i = 0; i < kTable; ++i) t.log2amps[(size_t) i] = (float) std::log2 (deck.tuneLo * std::pow (deck.tuneHi / deck.tuneLo, i / (kTable - 1.0))); }      // it doesn't sing, or says itself that it wants it so: spread the current evenly
    }
    return known[text] = t;
}

std::unique_ptr<Live> Live::make (const std::string& text, const std::string& edits, int board, double step, const World& world, const V* vars, std::string* problem, int batches)
{
    auto deck = read (text); const auto fail = [&] (const std::string& s) { if (problem != nullptr) *problem = s; return std::unique_ptr<Live>(); };
    if (! deck.errors.empty()) return fail ((deck.errors[0].line > 0 ? "Line " + std::to_string (deck.errors[0].line) + ": " : "") + deck.errors[0].text);
    const auto hands = Edits::from (edits); hands.apply (deck); if (hands.lines.empty()) deck.straighten(); auto live = std::make_unique<Live>();      // with something soldered in, nobody knows any more which op-amps stay away from their rails
    live->circuit = std::make_shared<const Circuit> (deck); const auto& c = *live->circuit;
    if (c.unknown == 0) return fail ("every node is held by a source, so there is nothing to work out"); if (c.unknown > 90) return fail ("that is " + std::to_string (c.unknown) + " nodes; 90 is what fits in real time, and then only just");
    live->board = board; live->tuning = tune (text); live->scales = std::make_unique<std::atomic<float>[]> (deck.parts.size()); for (size_t i = 0; i < deck.parts.size(); ++i) live->scales[i] = (float) deck.parts[i].scale;
    const auto slot = [&] (int node) { return node > 0 ? c.slot[(size_t) node] : -1; }; live->senseA = slot (deck.senseA); live->senseB = slot (deck.senseB); live->senseCut = slot (deck.senseCut); live->vcc = slot (deck.find ("vcc")); live->sup = slot (deck.find ("sup"));
    V sig[kSigs]; for (auto& x : sig) x = 0.0; sig[sOne] = sig[sSupply] = 1.0; sig[sCut] = live->tuning.amps (800); sig[sAmp] = 0.5;
    for (int i = 0; i < batches; ++i)
    {
        live->batch[i] = std::make_unique<Batch> (live->circuit, i * kLanes); auto& b = *live->batch[i]; b.setStep (deck.clock > 0 ? step * 110 / deck.clock : step); b.refresh (vars, world, live->scales.get()); b.settle (sig); b.steps = b.total = b.troubled = 0;
        for (int l = 0; l < kLanes; ++l) if (! std::isfinite (b.out()[l])) return fail ("it has no resting point: something in it goes to infinity"); live->rest[i] = std::make_unique<Batch> (b);
    }
    return live;
}
} // namespace db
