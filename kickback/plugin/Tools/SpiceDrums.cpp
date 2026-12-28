// SPDX-License-Identifier: AGPL-3.0-or-later
// The drums against ngspice, the free modern SPICE: the same parts, the same hit, the same hiss, and how far apart what comes out is.
// Usage: SpiceDrums <ngspice_con.exe> <work folder> [<drum>...], a drum being bd for the TR-808's, bd6 and bd9 for those of the TR-606 and the TR-909     WHOLE=1: with every op-amp solved as an op-amp, also those the plugin takes for plain amplifiers
#include "../Source/Engine.h"
#include "../../../deadbug/plugin/Tools/Netlist.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
using namespace kb; using namespace spice;

// LEAD=1.5: so many seconds before the hit, for what takes long to find its balance
static const double kStep = 1 / 96000.0, kHit = std::getenv ("LEAD") != nullptr ? std::atof (std::getenv ("LEAD")) : 0.05, kLong = kHit + 0.3; static constexpr double kSquares[6] { 205.4, 369.7, 304.4, 522.7, 540.0, 800.0 };
// hiss that is the same on both sides: a crowd of tones. Pitch and size of each
static std::vector<std::pair<double, double>> tones (bool dark) { std::vector<std::pair<double, double>> v; const int n = 40; double sum = 0; for (int i = 0; i < n; ++i) { const double f = dark ? 20 * std::pow (30, (i + 0.37 * ((i * 7) % 5)) / n) : 150 * std::pow (60, (i + 0.41 * ((i * 11) % 7) / 3) / n), a = std::sqrt (f); v.push_back ({ f, a }); sum += a * a / 2; } for (auto& x : v) x.second *= (dark ? 0.02 : 0.13) / std::sqrt (sum); return v; }
static double at (const std::vector<std::pair<double, double>>& v, double t) { double s = 0; for (const auto& [f, a] : v) s += a * std::sin (6.283185307179586 * f * t); return s; }
static double pitches[6]; static double strike = 1e-3, apart = 0; static int strikes = 1;      // of the deck at hand
static bool high (int q, long long step) { const double ph = pitches[q] * (double) step * kStep; return ph - std::floor (ph) < 0.5; }      // one place in time for both: a corner takes one step of ours to turn
static bool down (long long step, bool last = false) { for (int k = last && apart > 0 ? strikes : 0; k < (last && apart > 0 ? strikes + 1 : strikes); ++k) if (const long long from = std::llround ((kHit + k * apart) / kStep); step >= from && step < from + std::llround (strike / kStep)) return true; return false; }      // last: KEY2

static std::string netlist (const Deck& d, const V* vars, double volts, const std::string& data, int gently)
{
    using nets::str; std::ostringstream o; o << "kickback\n"; for (int dark = 0; dark < 2; ++dark) { const char* name = dark ? "dark" : "hiss"; int i = 0; for (const auto& [f, a] : tones (dark)) o << "I" << name << i++ << " 0 " << name << " SIN(0 " << str (1000 * a) << " " << str (f) << ")\n"; o << "R" << name << " " << name << " 0 1m\n"; }
    const long long steps = std::llround (kLong / kStep); for (int second = 0; second < 2; ++second) { o << (second ? "Vkey2 key2 0 PWL(0 " : "Vkey key 0 PWL(0 ") << str (volts); bool was = false; for (long long s = 1; s <= steps; ++s) if (const bool now = down (s, second != 0); now != was) { o << "\n+ " << str ((double) (s - 1) * kStep) << " " << str (was ? 0 : volts) << " " << str ((double) s * kStep) << " " << str (now ? 0 : volts); was = now; } o << ")\n"; }
    for (int q = 0; q < 6; ++q) { bool used = false; for (const auto& p : d.parts) used = used || p.sig == sSq1 + q; if (! used) continue; o << "Vsq" << q << " sq" << q << " 0 PWL(0 0.5\n+ " << str (kStep) << " " << (high (q, 1) ? 1 : 0); for (long long s = 2; s <= steps; ++s) if (high (q, s) != high (q, s - 1)) o << "\n+ " << str ((double) (s - 1) * kStep) << " " << (high (q, s - 1) ? 1 : 0) << " " << str ((double) s * kStep) << " " << (high (q, s) ? 1 : 0); o << ")\n"; }
    nets::parts (o, d, vars, false, [&] (const Part& p, double x) -> std::string { switch (p.sig) { case sKey: return "v(key)*" + str (x); case sKey2: return "v(key2)*" + str (x); case sAccent: return str (x * volts); case sTrig: return "(1-v(key)/" + str (volts) + ")*" + str (x); case sNoise: case sWhite: return "v(hiss)*" + str (x); case sPink: return "v(dark)*" + str (x); case sChoke: return "0"; default: return p.sig >= sSq1 && p.sig <= sSq6 ? "v(sq" + std::to_string (p.sig - sSq1) + ")*" + str (x) : str (x); } });
    if (gently) { int i = 0; for (const auto& p : d.parts) if (p.kind == 'E' && p.lim > 0) o << "Cslow" << i++ << " " << nets::node (p.n[0]) << " 0 5n\n"; }
    // where ours rests is a good place for ngspice to begin looking. A circuit with an oscillator, or one that has to be switched on for a while, has no rest to look for, so there it is where ngspice begins
    const bool rest = d.flips.empty() && d.warm <= 0 && gently < 2; { auto k = std::make_shared<const Circuit> (d); Batch b (k, 0); V sig[kSigs]; for (auto& x : sig) x = 0.0; sig[sOne] = sig[sSupply] = 1.0; sig[sAccent] = sig[sKey] = sig[sKey2] = volts; for (int q = sSq1; q <= sSq6; ++q) sig[q] = 0.5; b.close = 1e-9; b.most = 60; b.setStep (kStep); b.refresh (vars, World {}, nullptr); b.settle (sig); for (size_t i = 1; i < d.nodes.size(); ++i) o << (rest ? ".nodeset v(" : ".ic v(") << nets::node ((int) i) << ")=" << str (b.node ((int) i)[0]) << "\n"; }
    o << ".options reltol=1e-4 abstol=1e-12 vntol=1e-7 itl1=500 temp=27 " << (gently ? "method=gear itl4=200" : "method=trap itl4=100") << "\n.tran " << str (kStep / 4) << " " << str (kLong) << " 0 " << str (kStep / 4) << (rest ? "" : " uic") << "\n.control\nset numdgt=11\nset wr_singlescale\nrun\nlet yy=v(" << nets::node (d.outP) << ")\nwrdata " << data << " yy\nquit\n.endc\n.end\n"; return o.str();
}
static std::vector<double> mine (Deck d, const V* vars, double volts, int finer)
{
    if (std::getenv ("WHOLE") == nullptr) d.straighten(); auto k = std::make_shared<const Circuit> (d); Batch b (k, 0); V sig[kSigs]; for (auto& x : sig) x = 0.0; sig[sOne] = sig[sSupply] = 1.0; sig[sAccent] = sig[sKey] = sig[sKey2] = volts; for (int q = sSq1; q <= sSq6; ++q) sig[q] = 0.5; const auto hiss = tones (false), dark = tones (true); b.setStep (kStep / finer); b.refresh (vars, World {}, nullptr); b.settle (sig);
    const long long steps = std::llround (kLong / kStep); std::vector<double> y { b.node (d.outP)[0] }; const auto mix = [] (double a, double c, double f) { return a + (c - a) * f; };
    for (long long s = 1; s <= steps; ++s) for (int f = 1; f <= finer; ++f)
    {
        const double r = (double) f / finer, t = ((double) s - 1 + r) * kStep; sig[sKey] = mix (down (s - 1) ? 0 : volts, down (s) ? 0 : volts, r); for (int q = 0; q < 6; ++q) sig[sSq1 + q] = mix (s == 1 ? 0.5 : high (q, s - 1) ? 1 : 0, high (q, s) ? 1 : 0, r); sig[sKey2] = mix (down (s - 1, true) ? 0 : volts, down (s, true) ? 0 : volts, r); sig[sTrig] = 1.0 - sig[sKey] / volts; sig[sNoise] = sig[sWhite] = at (hiss, t); sig[sPink] = at (dark, t); b.step (sig); if (f == finer) y.push_back (b.node (d.outP)[0]);
    }
    return y;
}

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("SpiceDrums <ngspice_con.exe> <work folder> [<drum>...]\n"); return 2; } noTinyNumbers(); int bad = 0; std::printf ("%-12s %34s   %s\n", "", "how far from ngspice, hit to end", "loudest");
    for (int i = 0; i < kDrums; ++i) for (const auto& of : circuits (i))
    {
        const std::string which = of.id[0] == '8' ? std::string() : "@" + std::string (of.id), plan = planOf (i, which); bool wanted = argc < 4; for (int a = 3; a < argc; ++a) wanted = wanted || plan == argv[a]; if (! wanted) continue;
        const Deck d = read (deckText (i, which)); strike = d.strike; strikes = d.strikes; apart = d.apart; for (int q = 0; q < 6; ++q) pitches[q] = d.metal[(size_t) q] > 0 ? d.metal[(size_t) q] : kSquares[q]; V vars[kVars]; Values v = defaults(); Engine::knobs (v, i, vars); const double volts = 8; const std::string base = std::string (argv[2]) + "/" + plan, data = base + ".data"; std::printf ("%-12s", (std::string (drum (i).name) + (which.empty() ? "" : " " + std::string (of.id))).c_str()); std::vector<std::vector<double>> theirs;
        for (int gently = 0; gently < 3 && theirs.empty(); ++gently)      // ngspice gives up on the hand clap's comparators unless they take a tenth of a microsecond to turn over, and on the UDS's oscillator unless it begins where ours does
        {
            std::ofstream (base + ".cir") << netlist (d, vars, volts, data, gently); std::remove (data.c_str()); std::system (("\"\"" + std::string (argv[1]) + "\" -b \"" + base + ".cir\" > \"" + base + ".log\" 2>&1\"").c_str()); std::ifstream f (data); std::vector<double> t, y; double a, b; while (f >> a >> b) { t.push_back (a); y.push_back (b); }
            if (t.size() < 5 || t.back() < kLong - 2 * kStep) { std::printf (" (ngspice gave up at %.2f ms%s)", t.empty() ? 0.0 : (t.back() - kHit) * 1000, gently == 0 ? ", asked again gently" : gently == 1 ? ", asked once more" : ""); continue; } std::vector<double> z; size_t at = 0; for (long long s = 0; s * kStep <= kLong - kStep && true; ++s) { const double when = (double) s * kStep; while (at + 2 < t.size() && t[at + 1] < when) ++at; const double span = t[at + 1] - t[at]; z.push_back (span > 0 ? y[at] + (y[at + 1] - y[at]) * std::clamp ((when - t[at]) / span, 0.0, 1.0) : y[at]); } theirs.push_back (z);
        }
        if (theirs.empty()) { std::printf ("\n"); ++bad; continue; }
        for (int finer : { 1, 8 })
        {
            const auto y = mine (d, vars, volts, finer); { std::ofstream f (base + (finer == 1 ? ".ours" : ".finer")); for (double x : y) f << x << "\n"; } const size_t from = (size_t) (kHit / kStep) - 10, to = std::min (y.size(), theirs[0].size()); double e = 0, s = 0, m1 = 0, m2 = 0; for (size_t q = from; q < to; ++q) { m1 += y[q]; m2 += theirs[0][q]; } m1 /= (double) (to - from); m2 /= (double) (to - from); double p1 = 0, p2 = 0, s1 = 0; for (size_t q = from; q < to; ++q) { const double a = y[q] - m1, b = theirs[0][q] - m2; e += (a - b) * (a - b); s += b * b; s1 += a * a; p1 = std::max (p1, std::abs (a)); p2 = std::max (p2, std::abs (b)); }
            const double off = 10 * std::log10 (e / s); std::printf ("  %s %6.1f dB, loudness %+5.2f dB", finer == 1 ? "as it plays" : "finer steps", off, 10 * std::log10 (s1 / s)); if (finer == 1) std::printf (" (%.3f and %.3f V)", p1, p2); if (finer > 1 && std::abs (10 * std::log10 (s1 / s)) > 0.5) ++bad;
        }
        std::printf ("\n"); std::fflush (stdout);
    }
    return bad ? 1 : 0;
}
