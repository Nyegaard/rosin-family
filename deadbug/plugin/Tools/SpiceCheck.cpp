// SPDX-License-Identifier: AGPL-3.0-or-later
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <intrin.h>
#undef near
#undef far
// The solver against itself done with care, and against ngspice.
// Usage: SpiceCheck stop [part of]             every sound as it ships, against the same with the solver never stopping early
//        SpiceCheck ngspice <ngspice_con.exe> <work folder> [part of]
#include "../Source/Engine.h"
#include "../Source/Presets.h"
#include <algorithm>
#include <complex>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
using namespace spice; using namespace db;

struct Rig
{
    double sr = 48000; int preset; std::unique_ptr<Engine> own { std::make_unique<Engine>() }; Engine& e { *own }; Values v; Clock clock; std::vector<float> l, r; Live* live = nullptr; Live* pedal = nullptr;
    Rig (int which, const std::function<void (Values&)>& change, double close, int finer = 1) : preset (which), v (valuesOf (which))
    {
        if (change) change (v); e.finer = finer; e.prepare (sr, v); V k[kVars]; Engine::knobs (v, k); std::string why; const auto careful = [&] (Live& x, int n) { if (close > 0) for (int b = 0; b < n; ++b) { x.batch[b]->close = close; x.batch[b]->most = 60; } };
        auto x = Live::make ((int) v[BoardP] == kOwn ? ownText (presets()[(size_t) which].deck) : deckText ((int) v[BoardP]), presets()[(size_t) which].solder, (int) v[BoardP], e.step (v), Engine::world (v), k, &why); if (x == nullptr) { std::printf ("%s\n", why.c_str()); return; } careful (*x, kBatches); live = x.get(); e.insert (std::move (x));
        if (v[PedalP] > 0.5f) { auto p = Live::make (pedalText ((int) v[PedalP]), "", 0, e.step (v), Engine::world (v), k, &why, 1); careful (*p, 1); pedal = p.get(); e.insertPedal (std::move (p), (int) v[PedalP]); }
    }
    void run (double seconds) { int n = (int) (seconds * sr); while (n > 0) { const int m = std::min (n, 256); const size_t at = l.size(); l.resize (at + (size_t) m); r.resize (at + (size_t) m); e.ready (v, clock); e.render (l.data() + at, r.data() + at, m, v, clock); clock.beat += m * clock.bpm / 60 / sr; n -= m; } }
    void play (int phrase, double beats)
    {
        struct Until { double at; int note; }; std::vector<Until> until; const int many = (int) (64 * sr / 48000); const double step = many * clock.bpm / 60 / sr; clock.running = false;
        for (double b = 0; b < beats; b += step)
        {
            for (size_t i = 0; i < until.size();) if (until[i].at < b + step) { e.noteOff (until[i].note); until.erase (until.begin() + (long) i); } else ++i;
            for (const auto& n : phraseOf (phrase)) { const double at = n.at + 16 * std::ceil ((b - n.at) / 16 - 1e-9); if (at >= b && at < b + step) { e.noteOn (n.note, n.vel); until.push_back ({ at + n.len, n.note }); } }
            if (const float w = wheelAt (phrase, b); w >= 0) e.wheel (w); run ((many + 0.5) / sr);
        }
    }
};
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }
struct Off { double all = -200, worst = -200, at = 0; };
static Off apart (const std::vector<float>& a, const std::vector<float>& b, double sr)      // overall, and the worst hundredth of a second
{
    Off o; double e = 0, s = 0; for (size_t i = 0; i < a.size(); ++i) { e += (a[i] - b[i]) * (a[i] - b[i]); s += b[i] * b[i]; } o.all = 10 * std::log10 ((e + 1e-20) / (s + 1e-20)); const double usual = s / (double) a.size();
    const size_t w = (size_t) (sr / 100); for (size_t i = 0; i + w <= a.size(); i += w) { double x = 0, y = 0; for (size_t k = i; k < i + w; ++k) { x += (a[k] - b[k]) * (a[k] - b[k]); y += b[k] * b[k]; } const double d = 10 * std::log10 ((x + 1e-20) / (std::max (y, usual * (double) w * 0.05) + 1e-20)); if (d > o.worst) { o.worst = d; o.at = (double) i / sr; } } return o;
}

static void stop (int part, int of)
{
    std::printf ("what stopping early adds to the sound, against never stopping early: whole, and the worst hundredth of a second\n");
    for (int i = part; i < (int) presets().size(); i += of)
    {
        const auto go = [&] (double close, const std::function<void (Values&)>& change) { auto q = std::make_unique<Rig> (i, change, close); q->play (presets()[(size_t) i].phrase, 8); return q; };
        const auto dry = [] (Values& v) { v[Room] = 0; v[Echo] = 0; }; const auto a = go (0, dry), b = go (1e-11, dry); const auto o = apart (a->l, b->l, 48000);
        const auto open = [] (Values& v) { v[Room] = 0; v[Echo] = 0; v[Octave] += 2; v[Cutoff] = std::min (20000.f, v[Cutoff] * 4); v[Res] = std::max (v[Res], 0.9f); }; const auto c = go (0, open), d = go (1e-11, open); const auto p = apart (c->l, d->l, 48000);
        std::printf ("%-26s %6.1f %6.1f dB at %.2f s   two octaves up, open, resonant: %6.1f %6.1f dB   unsettled %d and %d, smoke %d\n", presets()[(size_t) i].name, o.all, o.worst, o.at, p.all, p.worst, a->live->batch[0]->troubled + a->live->batch[1]->troubled, c->live->batch[0]->troubled + c->live->batch[1]->troubled, (int) a->e.seen.smoke.load() + (int) c->e.seen.smoke.load()); std::fflush (stdout);
    }
}

// ================================================================== ngspice
struct Case { std::string name, text; double hz, seconds; double cut = 0; std::vector<std::pair<int, double>> knob; double level = 0.64, second = 0, cutHz = 0, kick = 1; double step = 1 / 96000.0; int harmonics = 0; };
static std::string str (double x) { char b[40]; std::snprintf (b, sizeof b, "%.12g", x); return b; }
static int partials (const Case& c) { return c.harmonics > 0 ? c.harmonics : std::max (1, (int) (12000 / c.hz)); }
static double saw (const Case& c, double t) { double y = 0; const int n = partials (c); for (int k = 1; k <= n; ++k) y += std::sin (6.283185307179586 * k * c.hz * t) / k * (0.5 + 0.5 * std::cos (3.14159265358979 * k / (n + 1))); return -y * 0.6366197723675814; }
static void setVars (const Case& c, V* vars) { for (int i = 0; i < kVars; ++i) vars[i] = 0.0; vars[vAmount] = vars[vTone] = 0.5; for (auto& [k, x] : c.knob) vars[k] = x; }

// the same circuit, part for part, the way ngspice wants it. charge: with the junctions' own capacitance, which the synth leaves out below 20 pF
static std::string netlist (const Case& c, const std::string& data, bool charge, double most, bool gently = false)
{
    const Deck d = read (c.text); V vars[kVars]; setVars (c, vars); std::ostringstream o; o << "deadbug\n"; const auto n = [&] (int i) { return i == 0 ? std::string ("0") : "n" + std::to_string (i); }; std::map<std::string, bool> models; int id = 0;
    // the saw: a crowd of sines, so that both sides get a curve without corners
    const int count = partials (c); for (int k = 1; k <= count; ++k) o << "Isaw" << k << " 0 saw SIN(0 " << str (-1000 * 0.6366197723675814 / k * (0.5 + 0.5 * std::cos (3.14159265358979 * k / (count + 1)))) << " " << str (k * c.hz) << ")\n"; o << "Rsaw saw 0 1m\n";
    const auto extra = [&] (const std::string& a, const std::string& b, double f) { if (f >= 2e-11) o << "Cx" << ++id << " " << a << " " << b << " " << str (f) << "\n"; };
    for (const auto& p : d.parts)
    {
        const double x = p.value.at (vars) * p.scale; const std::string i = std::to_string (++id), a = n (p.n[0]), b = n (p.n[1]); const auto q = [&] (size_t k) { return n (p.n[k]); }; const Model* m = p.model.empty() ? nullptr : d.model (p.model);
        const auto signal = [&]() -> std::string { switch (p.sig) { case sOscA: case sIn: return "v(saw)*" + str (x * c.level); case sCut: return str (x * c.cut); case sKey: return str (x * c.kick) + "*exp(-time*1000)"; case sOscB: return c.second > 0 ? str (x) + "*sin(6.283185307179586*time*" + str (c.second) + ")" : "0"; case sSub: case sNoise: case sLfo: case sHum: return "0"; default: return str (x); } };
        switch (p.kind)
        {
            case 'R': o << "R" << i << " " << a << " " << b << " " << str (std::max (x, 1e-3)) << "\n"; break;
            case 'C': o << "C" << i << " " << a << " " << b << " " << str (x) << "\n"; break;
            case 'L': o << "L" << i << " " << a << " " << b << " " << str (x) << "\n"; break;
            case 'V': if (signal().find_first_of ("(*") == std::string::npos) o << "V" << i << " " << a << " " << b << " " << signal() << "\n"; else o << "B" << i << " " << a << " " << b << " V=" << signal() << "\n"; break;
            case 'I': if (signal().find_first_of ("(*") == std::string::npos) o << "I" << i << " " << a << " " << b << " " << signal() << "\n"; else o << "B" << i << " " << a << " " << b << " I=" << signal() << "\n"; break;
            case 'E': o << "B" << i << " y" << i << " " << b << " V="; if (p.lim > 0) o << str (p.lim) << "*tanh(" << str (x / p.lim) << "*(v(" << q (2) << ")-v(" << q (3) << ")))\n"; else o << str (x) << "*(v(" << q (2) << ")-v(" << q (3) << "))\n"; o << "R" << i << " y" << i << " " << a << " " << str (p.ro) << "\n"; break;
            case 'G': o << "B" << i << " " << a << " " << b << " I="; if (p.lim > 0) o << str (p.lim) << "*tanh(" << str (x / p.lim) << "*(v(" << q (2) << ")-v(" << q (3) << ")))\n"; else o << str (x) << "*(v(" << q (2) << ")-v(" << q (3) << "))\n"; break;
            case 'D': case 'Q': case 'J': case 'M':
            {
                const std::string name = "M" + std::to_string ((int) std::hash<std::string>{} (p.model) & 0xffffff); if (! models[name]) { models[name] = true; o << ".model " << name << " " << m->type << "("; for (auto& [k, y] : m->p) if (k != "LED" && (charge || k[0] != 'C')) o << k << "=" << str (y) << " "; o << (p.kind == 'M' ? "LEVEL=1" : "") << ")\n"; }
                o << p.kind << i; const size_t pins = p.kind == 'D' ? 2 : p.kind == 'M' ? 4 : 3; for (size_t k = 0; k < pins; ++k) o << " " << (k < p.n.size() ? q (k) : q (2)); o << " " << name << (p.kind == 'M' ? " W=" + str (m->get ("W", 1) * 1e-4) + " L=" + str (m->get ("L", 1) * 1e-4) : "") << "\n";
                if (! charge) { if (p.kind == 'Q') { extra (q (1), q (2), m->get ("CJE", 0)); extra (q (1), a, m->get ("CJC", 0)); } else if (p.kind == 'D') extra (a, b, m->get ("CJO", 0)); else { extra (q (1), q (2), m->get ("CGS", 0)); extra (q (1), a, m->get ("CGD", 0)); } } break;
            }
            case 'T':
            {
                const double mu = m->get ("MU", 100), ex = m->get ("EX", 1.4), kg = m->get ("KG1", 1060), kp = m->get ("KP", 600), kvb = m->get ("KVB", 300), rgi = m->get ("RGI", 2000); const std::string k = q (2);
                o << "Be" << i << " e" << i << " 0 V=max(v(" << a << ")-v(" << k << "),0.01)\nBu" << i << " u" << i << " 0 V=" << str (kp) << "*(" << str (1 / mu) << "+(v(" << b << ")-v(" << k << "))/sqrt(" << str (kvb) << "+v(e" << i << ")*v(e" << i << ")))\n";
                o << "Bs" << i << " s" << i << " 0 V=v(u" << i << ")>30 ? v(u" << i << ") : ln(1+exp(max(v(u" << i << "),-60)))\nBp" << i << " " << a << " " << k << " I=" << str (2 / kg) << "*pow(max(v(e" << i << ")/" << str (kp) << "*v(s" << i << "),1e-30)," << str (ex) << ")\n";
                o << "Bg" << i << " " << b << " " << k << " I=" << str (0.1 / rgi) << "*((v(" << b << ")-v(" << k << "))>3 ? 10*(v(" << b << ")-v(" << k << ")) : ln(1+exp(10*max(v(" << b << ")-v(" << k << "),-6))))\n"; break;
            }
            case 'U':
            {   // one pole, then the rails, then its own resistance; the pole stops a little beyond the rails
                const double w = 6.283185307 * m->get ("GBW", 3e6), head = m->get ("HEAD", 1.5), slew = m->get ("SLEW", 0); const std::string diff = "(v(" + b + ")-v(" + q (2) + "))", mid = "((v(" + q (3) + ")+v(" + q (4) + "))/2)", sw = "((v(" + q (3) + ")-v(" + q (4) + "))/2-" + str (head) + ")";
                o << "Bx" << i << " 0 x" << i << " I=" << (slew > 0 ? str (slew * 1e-6) + "*tanh(" + diff + "*" + str (w / slew) + ")" : str (w * 1e-6) + "*" + diff) << "\nCx" << i << "o x" << i << " 0 1u\nBl" << i << " x" << i << " 0 I=1e3*(max(v(x" << i << ")-" << mid << "-4*" << sw << ",0)+min(v(x" << i << ")-" << mid << "+4*" << sw << ",0))\n";
                o << "By" << i << " y" << i << " 0 V=" << mid << "+" << sw << "*tanh((v(x" << i << ")-" << mid << ")/" << sw << ")\nRy" << i << " y" << i << " " << a << " " << str (m->get ("RO", 100)) << "\n"; break;
            }
            case 'O':
            {   // two exponentials in the bias pin, a tanh between the inputs, and each half gives in at its own supply
                const double vt = 8.617333262e-5 * 300.15, is = m->get ("IS", 6e-15), nj = m->get ("N", 2), head = m->get ("HEAD", 0.5); const std::string t = "tanh((v(" + b + ")-v(" + q (2) + "))*" + str (0.5 / vt) + ")";
                const auto half = [&] (const std::string& x) { return "(" + x + ">0 ? tanh(5*" + x + ") : 5*" + x + ")"; }; const std::string up = "(v(" + q (5) + ")-" + str (head) + "-v(" + a + "))", down = "(v(" + a + ")-v(" + q (4) + ")-" + str (head) + ")";
                o << "Db" << i << " " << q (3) << " eb" << i << " OB" << i << "\nVb" << i << " eb" << i << " " << q (4) << " 0\n.model OB" << i << " D(IS=" << str (is) << " N=" << str (nj) << ")\n";
                o << "Bo" << i << " 0 " << a << " I=i(Vb" << i << ")*((0.5+0.5*" << t << ")*" << half (up) << "-(0.5-0.5*" << t << ")*" << half (down) << ")\n"; break;
            }
            case 'N':
            {   // a diode and its mirror at +, a base at -, a current source into a capacitor, the rails
                const double vt = 8.617333262e-5 * 300.15, is = m->get ("IS", 1e-14), bf = m->get ("BF", 80), iq = m->get ("IQ", 2e-6), cc = m->get ("C", 4e-12); const std::string e = q (4 - 1), vn = "(v(" + q (2) + ")-v(" + e + "))", hi = "(v(" + q (4) + ")-" + str (m->get ("HEAD", 0.8)) + ")", lo = "(v(" + e + ")+" + str (m->get ("LOW", 0.1)) + ")", mid = "((" + hi + "+" + lo + ")/2)", sw = "((" + hi + "-" + lo + ")/2)";
                o << "Dp" << i << " " << b << " ep" << i << " NP" << i << "\nVp" << i << " ep" << i << " " << e << " 0\n.model NP" << i << " D(IS=" << str (is) << ")\nBm" << i << " " << q (2) << " " << e << " I=(i(Vp" << i << ")+" << str (is) << ")*max(1-exp(max(" << vn << ",-0.2)*" << str (-1 / vt) << "),-1)\n";
                o << "Dn" << i << " " << q (2) << " en" << i << " NN" << i << "\nVn" << i << " en" << i << " " << e << " 0\n.model NN" << i << " D(IS=" << str (is / bf) << ")\nBx" << i << " 0 x" << i << " I=" << str (iq) << "-" << str (bf) << "*i(Vn" << i << ")-" << str (iq / vt / m->get ("GAIN", 2800)) << "*(v(x" << i << ")-" << mid << ")\nCx" << i << "o x" << i << " 0 " << str (cc) << "\n";
                o << "Bl" << i << " x" << i << " 0 I=1e-1*(max(v(x" << i << ")-" << mid << "-4*" << sw << ",0)+min(v(x" << i << ")-" << mid << "+4*" << sw << ",0))\nBy" << i << " y" << i << " 0 V=" << mid << "+" << sw << "*tanh((v(x" << i << ")-" << mid << ")/" << sw << ")\nRy" << i << " y" << i << " " << a << " " << str (m->get ("RO", 100)) << "\n"; break;
            }
            default: std::printf ("no idea what %c is\n", p.kind);
        }
    }
    if (d.clock > 0 || gently)      // a board with more than one place to rest, or one ngspice can't find: start both in the same one
    {
        auto k = std::make_shared<const Circuit> (d); Batch b (k, 0); V sig[kSigs]; for (auto& x : sig) x = 0.0; sig[sOne] = sig[sSupply] = sig[sAmp] = sig[sKey] = 1.0; sig[sCut] = c.cut; b.close = 1e-9; b.most = 60; b.setStep (c.step); b.refresh (vars, World {}, nullptr); b.settle (sig); for (size_t i = 1; i < d.nodes.size(); ++i) o << ".nodeset v(" << n ((int) i) << ")=" << str (b.node ((int) i)[0]) << "\n";
    }
    o << ".options reltol=" << (d.clock > 0 ? "1e-6" : "1e-5") << " abstol=1e-13 vntol=1e-8 itl1=500 temp=27 " << (gently ? "method=gear cshunt=1e-14 itl4=200" : "method=trap itl4=100") << "\n.tran " << str (most) << " " << str (c.seconds) << " 0 " << str (most) << "\n.control\nset numdgt=11\nset wr_singlescale\nrun\nlet yy=" << (d.outN == 0 ? "v(" + n (d.outP) + ")" : "v(" + n (d.outP) + ")-v(" + n (d.outN) + ")") << "\nwrdata " << data << " yy\nquit\n.endc\n.end\n"; return o.str();
}
struct Wave { std::vector<double> t, y; };
static double read (const Wave& w, double t, size_t& i)      // a curve through four points
{
    while (i + 3 < w.t.size() && w.t[i + 2] < t) ++i; const size_t a = std::min (i, w.t.size() - 4); double s = 0; for (size_t j = a; j < a + 4; ++j) { double l = 1; for (size_t k = a; k < a + 4; ++k) if (k != j) l *= (t - w.t[k]) / (w.t[j] - w.t[k]); s += l * w.y[j]; } return s;
}
static Wave ngspice (const Case& c, const std::string& exe, const std::string& folder, bool charge, double most)
{
    const std::string base = folder + "/" + c.name + (charge ? "-charge" : ""), data = base + ".data"; Wave w;
    for (const bool gently : { false, true })      // where its trapezoids get stuck ("timestep too small"), once more with Gear's method and 10 fF from every node to ground. Half a run is no run
    {
        std::ofstream (base + ".cir") << netlist (c, data, charge, most, gently); std::remove (data.c_str()); const std::string line = "\"\"" + exe + "\" -b \"" + base + ".cir\" > \"" + base + ".log\" 2>&1\""; std::system (line.c_str());
        w = {}; std::ifstream in (data); double t, y; while (in >> t >> y) if (w.t.empty() || t > w.t.back() + 1e-15) { w.t.push_back (t); w.y.push_back (y); }
        if (w.t.size() >= 100 && w.t.back() > c.seconds * 0.99) { if (gently) std::printf ("(Gear)  "); return w; }
    }
    std::printf ("ngspice got to %.2f of %.0f ms: see %s.log\n", w.t.empty() ? 0.0 : w.t.back() * 1000, c.seconds * 1000, base.c_str()); return {};
}
static Wave ours (const Case& c, double step, double close = 0, int* troubled = nullptr)
{
    auto k = std::make_shared<const Circuit> (spice::read (c.text)); Batch b (k, 0); V vars[kVars], sig[kSigs]; setVars (c, vars); for (auto& x : sig) x = 0.0; sig[sOne] = sig[sSupply] = sig[sAmp] = 1.0; sig[sCut] = c.cutHz > 0 ? tune (c.text).amps (std::tan (3.14159265358979 * c.cutHz * step) / (3.14159265358979 * step)) : c.cut; sig[sKey] = 1.0; b.setStep (step); b.refresh (vars, World {}, nullptr); if (close > 0) { b.close = close; b.most = 60; } b.settle (sig); b.setStep (step * 2); b.setStep (step); b.refresh (vars, World {}, nullptr);
    Wave w; const double gain = k->deck.outGain; w.t.push_back (0); w.y.push_back (b.out()[0] / gain); const int n = (int) (c.seconds / step); const int had = b.troubled; for (int i = 1; i <= n; ++i) { const double t = i * step; sig[sOscA] = sig[sIn] = saw (c, t) * c.level; sig[sOscB] = c.second > 0 ? std::sin (6.283185307179586 * t * c.second) : 0.0; sig[sKey] = std::exp (-t * 1000); b.step (sig); w.t.push_back (t); w.y.push_back (b.out()[0] / gain); } if (troubled) *troubled = b.troubled - had; return w;
}
// how far apart two waves are, in dB under the second one's loudness, from a moment on
static double between (const Wave& a, const Wave& b, double from, double to, double grid)
{
    size_t i = 0, k = 0; double e = 0, s = 0, m = 0; std::vector<double> x, y; for (double t = from; t < to; t += grid) { x.push_back (read (a, t, i)); y.push_back (read (b, t, k)); } for (double q : y) m += q / (double) y.size(); double ma = 0; for (double q : x) ma += q / (double) x.size(); for (size_t j = 0; j < x.size(); ++j) { const double p = x[j] - ma, q = y[j] - m; e += (p - q) * (p - q); s += q * q; } return 10 * std::log10 (e / (s + 1e-30) + 1e-30);
}
void fft (std::vector<std::complex<double>>& x);
// the loudness of the tone colour in thirds of an octave, over a stretch of time
static std::vector<double> thirds (const Wave& w, double from, double to, double low, int bands)
{
    const size_t N = 65536; std::vector<std::complex<double>> x (N); size_t i = 0; const double dt = (to - from) / N; double m = 0; for (size_t k = 0; k < N; ++k) { x[k] = read (w, from + (double) k * dt, i); m += x[k].real() / N; } for (size_t k = 0; k < N; ++k) x[k] = (x[k] - m) * (0.5 - 0.5 * std::cos (6.283185307179586 * (double) k / N)); fft (x); std::vector<double> out ((size_t) bands, 1e-20); for (size_t k = 1; k < N / 2; ++k) { const double b = 3 * std::log2 ((double) k / (to - from) / low); if (b >= 0 && b < bands) out[(size_t) b] += std::norm (x[k]); } for (auto& y : out) y = 10 * std::log10 (y); return out;
}
static double colour (const Wave& a, const Wave& b, double from, double to, double low, int bands, double* mean = nullptr) { const auto x = thirds (a, from, to, low, bands), y = thirds (b, from, to, low, bands); const double top = *std::max_element (y.begin(), y.end()); double worst = 0, sum = 0; int n = 0; for (size_t k = 0; k < x.size(); ++k) if (y[k] > top - 45) { const double d = std::abs (x[k] - y[k]); worst = std::max (worst, d); sum += d; ++n; } if (mean) *mean = sum / std::max (1, n); return worst; }
static void chaos (const std::string& exe, const std::string& folder, int part, int of)      // the same weather? against ngspice, and ngspice against itself after a nudge of a thousandth
{
    int at = 0; for (double cut : { 0.3, 0.45, 0.6, 0.85, 1.0 }) { if (at++ % of != part) continue; Case c; c.text = deckText (4); c.name = "Chaos-" + std::to_string ((int) std::lround (cut * 100)); c.hz = 500; c.level = 0; c.seconds = 0.08; c.harmonics = 1; c.knob = { { vRes, 0.9 }, { vDrive, 0.5 }, { vCut, cut } }; c.step = 261.6 / 96000 / 2960; const auto n = ngspice (c, exe, folder, false, 1.5e-7); const auto w = ours (c, c.step); c.kick = 1.001; c.name += "-nudged"; const auto m = ngspice (c, exe, folder, false, 1.5e-7); if (n.t.size() < 100 || m.t.size() < 100) continue; double a, b; const double x = colour (w, n, 0.005, 0.079, 200, 20, &a), y = colour (m, n, 0.005, 0.079, 200, 20, &b); std::printf ("cut %.2f: Deadbug against ngspice: thirds of an octave differ by %.1f dB on average, %.1f at most.   ngspice against itself, nudged: %.1f and %.1f\n", cut, a, x, b, y); std::fflush (stdout); }
}
static std::vector<Case> three (const std::string& text, const std::string& name)      // a filter board: quiet and low, driven, and close to singing
{
    std::vector<Case> all; for (int k = 0; k < 3; ++k) { Case c; c.text = text; c.name = name + "-" + "abc"[k]; c.hz = k == 0 ? 110 : k == 1 ? 220 : 880; c.seconds = 0.05; c.cutHz = k == 0 ? 800 : k == 1 ? 2500 : 6000; c.cut = tune (c.text).amps (c.cutHz); c.knob = { { vRes, k == 0 ? 0.3 : k == 1 ? 0.7 : 0.94 }, { vDrive, k == 0 ? 0.4 : k == 1 ? 0.8 : 0.45 }, { vShape, k == 1 ? 0.3 : 0.0 } }; if (const auto d = spice::read (text); d.clock > 0) { c.cutHz = 0; c.cut = 1e-5; c.level = 0; c.seconds = 0.2; c.step = d.longest; } all.push_back (c); } return all;
}
static std::vector<Case> cases()
{
    std::vector<Case> all; for (int b = 0; b < kBoards; ++b) if (b != kOwn && b != 4) for (auto& c : three (deckText (b), aboutBoard (b).name)) all.push_back (c);
    const char* pedals[] { "", "Fuzz", "GreenDrive", "Valve", "Phases" }; for (int p = 1; p < 5; ++p) { Case c; c.text = pedalText (p); c.name = pedals[p]; c.hz = 220; c.seconds = 0.05; c.level = 0.3; all.push_back (c); }
    for (int i = 0; i < (int) presets().size(); ++i) if ((int) valuesOf (i)[BoardP] == kOwn) { Case c; c.text = ownText (presets()[(size_t) i].deck); c.name = "Own-" + std::to_string (i); c.hz = 110; c.seconds = 0.05; const auto t = tune (c.text); c.cut = t.works ? t.amps (1200) : 1e-5; c.knob = { { vRes, 0.4 }, { vDrive, 0.4 }, { vShape, 0.3 }, { vCut, 0.65 } }; c.second = 310; all.push_back (c); }
    for (double cut : { 0.0, 0.2, 0.3, 0.45, 0.6, 0.85 }) { Case c; c.text = deckText (4); c.name = "Unrest-" + std::to_string ((int) std::lround (cut * 100)); c.hz = 500; c.level = 0; c.seconds = 0.02; c.knob = { { vRes, 0.9 }, { vDrive, 0.5 }, { vCut, cut } }; c.step = 130.8 / 96000 / 2960; c.harmonics = 1; all.push_back (c); }
    return all;
}
static std::vector<Case> shelf()      // every part in the bin, in the stage it is made for
{
    std::vector<Case> all; for (const auto& m : bin())
    {
        Case c; c.name = "Bin-" + m.name; c.hz = 220; c.seconds = 0.05; c.level = 0.5; const auto& t = m.type; const bool up = t == "PNP" || t == "PJF" || t == "PMOS"; const std::string rail = up ? "-12" : "12", n = m.name; std::string s = "Bin\nVin in 0 OSCA 1\n";
        if (t == "D") s = "Bin\nVin in 0 OSCA 24\nR1 in a 1k\nD1 a 0 " + n + "\nC1 a 0 1n\n.out a 0 1\n";
        else if (t == "NPN" || t == "PNP") s += "Vs vs 0 " + rail + "\nCin in b 1u\nR1 vs b 100k\nR2 b 0 22k\nR3 e 0 1k\nR4 vs c 4.7k\nCe e 0 10u\nQ1 c b e " + n + "\n.out c 0 1\n";
        else if (t == "NJF" || t == "PJF") s += "Vs vs 0 " + rail + "\nCin in g 1u\nR1 g 0 1meg\nR2 s 0 1k\nR3 vs d 3.3k\nJ1 d g s " + n + "\n.out d 0 1\n";
        else if (t == "NMOS" || t == "PMOS") s += "Vs vs 0 " + rail + "\nCin in g 1u\nR1 vs g 1meg\nR2 g 0 680k\nR3 s 0 1k\nR4 vs d 3.3k\nM1 d g s s " + n + "\n.out d 0 1\n";
        else if (t == "TRIODE") s += "Vs vs 0 250\nCin in g 1u\nR1 g 0 1meg\nR2 k 0 1.5k\nR3 vs a 100k\nX1 a g k " + n + "\n.out a 0 1\n";
        else if (t == "OTA") s += "Vp vp 0 12\nVn vn 0 -12\nR1 in a 1k\nR2 a 0 220\nR3 vp b 47k\nX1 a 0 b vp vn o " + n + "\nRl o 0 47k\nCl o 0 1n\n.out o 0 1\n";      // loud enough for its tanh, and for the rails to stop it
        else if (t == "NORTON") s += "Vp vp 0 12\nVn vn 0 -12\nCin in a 1u\nR1 a m 47k\nR2 o m 470k\nR3 vp q 910k\nX1 q m vp vn o " + n + "\nRl o 0 10k\n.out o 0 1\n";
        else s += "Vp vp 0 12\nVn vn 0 -12\nR1 q 0 1k\nR2 o q 47k\nX1 in q vp vn o " + n + "\n.out o 0 1\n";
        c.text = s + ".end\n"; all.push_back (c);
    }
    return all;
}
static std::string fileToRun;
static void compare (const std::string& exe, const std::string& folder, int part, int of, bool parts = false)
{
    auto all = parts ? shelf() : cases(); if (! fileToRun.empty()) { std::ifstream in (fileToRun, std::ios::binary); std::stringstream ss; ss << in.rdbuf(); auto name = fileToRun.substr (fileToRun.find_last_of ("/\\") + 1); all = three (ss.str(), name.substr (0, name.find ('.'))); } for (int i = part; i < (int) all.size(); i += of)
    {
        const auto& c = all[(size_t) i]; const bool swing = c.name.rfind ("Unrest", 0) == 0; const double most = swing ? 1e-7 : 1 / 768000.0; const Wave n = ngspice (c, exe, folder, false, most); if (n.t.size() < 100) continue; const double from = swing ? 0 : 0.01, to = c.seconds * 0.98, grid = swing ? 1e-6 : 1 / 48000.0;
        int bad = 0; const Wave fine = ours (c, c.step / 16, 1e-9), four = ours (c, c.step / 2), two = ours (c, c.step, 0, &bad); double rms = 0; { size_t k = 0; int m = 0; for (double t = from; t < to; t += grid, ++m) { const double y = read (n, t, k); rms += y * y; } rms = std::sqrt (rms / m); }
        std::printf ("%-13s sixteen times finer %6.1f dB   fine %6.1f   normal %6.1f   ", c.name.c_str(), between (fine, n, from, to, grid), between (four, n, from, to, grid), between (two, n, from, to, grid));
        if (swing) { double lo[2] { 99, 99 }, hi[2] { -99, -99 }; for (size_t k = n.t.size() / 2; k < n.t.size(); ++k) { lo[0] = std::min (lo[0], n.y[k]); hi[0] = std::max (hi[0], n.y[k]); } for (size_t k = two.t.size() / 2; k < two.t.size(); ++k) { lo[1] = std::min (lo[1], two.y[k]); hi[1] = std::max (hi[1], two.y[k]); } std::printf ("first 2 ms %6.1f   ngspice swings %.3f to %.3f, Deadbug %.3f to %.3f", between (two, n, 0, 0.002, grid), lo[0], hi[0], lo[1], hi[1]); }
        else std::printf ("tone colour at most %.2f dB off   ", colour (two, n, from, to, 80, 21)); if (! swing) { const Wave j = ngspice (c, exe, folder, true, most); if (j.t.size() > 100) std::printf ("left out: the junctions' own capacitance %6.1f dB", between (n, j, from, to, grid)); }
        std::printf ("   unsettled %d   (%.3f V)\n", bad, rms); std::fflush (stdout);
    }
}

// ================================================================== is there time enough
static void hurry (int block, bool alone, bool heavy)       // every sound in blocks, as a host asks for them: the share of the time there is for each
{
    SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); if (auto* ask = (HANDLE (WINAPI*) (LPCWSTR, LPDWORD)) (void*) GetProcAddress (LoadLibraryW (L"avrt.dll"), "AvSetMmThreadCharacteristicsW")) { DWORD task = 0; std::printf (ask (L"Pro Audio", &task) != nullptr ? "at the priority a host plays with\n" : "no audio priority\n"); }
    LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency (&f); ULONG64 c0, c1; QueryPerformanceCounter (&t0); QueryThreadCycleTime (GetCurrentThread(), &c0); do QueryPerformanceCounter (&t1); while (t1.QuadPart - t0.QuadPart < f.QuadPart / 10); const unsigned long long tsc0 = __rdtsc(); QueryPerformanceCounter (&t0); do QueryPerformanceCounter (&t1); while (t1.QuadPart - t0.QuadPart < f.QuadPart / 10); const double hz = (double) (__rdtsc() - tsc0) / 0.1;
    std::printf ("blocks of %d at 48 kHz, share of the time there is: usual, one in twenty, worst (own processor time); on the clock: worst, and how many came too late\n", block);
    for (int i = 0; i < (int) presets().size(); ++i)
    {
        if (heavy) { const std::string n = presets()[(size_t) i].name; if (n != "Hothouse" && n != "Chapel Organ" && n != "Rubber Band" && n != "Bounce House" && n != "Crossed Wires" && n != "Orange Box Keys") continue; }
        Rig q (i, nullptr, 0); q.e.alone = alone; struct Until { double at; int note; }; std::vector<Until> until; const double step = block * q.clock.bpm / 60 / q.sr; q.clock.running = false; std::vector<double> own, wall; std::vector<float> l ((size_t) block), r ((size_t) block); const int phrase = presets()[(size_t) i].phrase;
        for (double b = 0; b < 8; b += step)
        {
            for (size_t k = 0; k < until.size();) if (until[k].at < b + step) { q.e.noteOff (until[k].note); until.erase (until.begin() + (long) k); } else ++k;
            for (const auto& n : phraseOf (phrase)) { const double at = n.at + 16 * std::ceil ((b - n.at) / 16 - 1e-9); if (at >= b && at < b + step) { q.e.noteOn (n.note, n.vel); until.push_back ({ at + n.len, n.note }); } }
            QueryThreadCycleTime (GetCurrentThread(), &c0); QueryPerformanceCounter (&t0); q.e.ready (q.v, q.clock); q.e.render (l.data(), r.data(), block, q.v, q.clock); QueryPerformanceCounter (&t1); QueryThreadCycleTime (GetCurrentThread(), &c1); const double has = block / q.sr; own.push_back ((double) (c1 - c0) / hz / has); wall.push_back ((double) (t1.QuadPart - t0.QuadPart) / (double) f.QuadPart / has); q.clock.beat += step;
        }
        std::sort (own.begin(), own.end()); std::sort (wall.begin(), wall.end()); int late = 0; for (double x : wall) late += x > 1; std::printf ("%-26s %4.0f%% %4.0f%% %4.0f%%     %5.0f%%  %d of %d\n", presets()[(size_t) i].name, 100 * own[own.size() / 2], 100 * own[own.size() * 19 / 20], 100 * own.back(), 100 * wall.back(), late, (int) wall.size()); std::fflush (stdout);
    }
}

// a phrase against the same one solved at 768 kHz: where the steps can be heard
static void lowpass (std::vector<float>& x, double cut, bool high) { const int n = 64; std::vector<double> h (2 * n + 1); double s = 0; for (int i = -n; i <= n; ++i) { const double w = 0.42 + 0.5 * std::cos (3.14159265358979 * i / (n + 1)) + 0.08 * std::cos (6.283185307 * i / (n + 1)); h[(size_t) (i + n)] = w * (i == 0 ? 2 * cut : std::sin (6.283185307179586 * cut * i) / (3.14159265358979 * i)); s += h[(size_t) (i + n)]; } std::vector<float> y (x.size()); for (size_t k = 0; k < x.size(); ++k) { double a = 0; for (int i = -n; i <= n; ++i) if ((long long) k + i >= 0 && k + (size_t) i < x.size()) a += h[(size_t) (i + n)] / s * x[(size_t) ((long long) k + i)]; y[k] = (float) (high ? x[k] - a : a); } x = y; }
static void top (const std::string& name, double transpose)
{
    int i = 0; while (i < (int) presets().size() - 1 && name != presets()[(size_t) i].name) ++i; const auto go = [&] (int finer, float fine) { Rig q (i, [&] (Values& v) { v[Quality] = fine; v[Room] = v[Echo] = v[Chorus] = 0; v[Tolerance] = 0; v[Octave] += (float) transpose; }, finer > 1 ? 1e-9 : 0, finer); q.e.steady = true; q.play (presets()[(size_t) i].phrase, 8); return q.l; };
    const auto a = go (1, 0), b = go (1, 1), r = go (8, 1);
    for (double cut : { 0.0, 4000.0 }) { auto x = a, y = b, z = r; if (cut > 0) for (auto* p : { &x, &y, &z }) lowpass (*p, cut / 48000, true); const auto n = apart (x, z, 48000), f = apart (y, z, 48000); double e = 0, all = 0; for (float q : z) e += q * q; for (float q : r) all += q * q; std::printf ("%-14s %+.0f oct  %-13s %6.1f dB of the sound   normal steps %6.1f dB, worst %6.1f at %.3f s   fine %6.1f, worst %6.1f at %.3f\n", name.c_str(), transpose, cut > 0 ? "above 4 kHz" : "everything", 10 * std::log10 (e / all), n.all, n.worst, n.at, f.all, f.worst, f.at); } std::fflush (stdout);
}
void fft (std::vector<std::complex<double>>& x) { const size_t n = x.size(); for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (x[i], x[j]); } for (size_t m = 2; m <= n; m <<= 1) { const auto w = std::polar (1.0, -6.283185307179586 / (double) m); for (size_t i = 0; i < n; i += m) { std::complex<double> z = 1; for (size_t k = 0; k < m / 2; ++k) { const auto a = x[i + k], b = x[i + k + m / 2] * z; x[i + k] = a + b; x[i + k + m / 2] = a - b; z *= w; } } } }
// one held note: what is not a multiple of half its pitch, against all of it
static void noise (int part, int of)
{
    std::printf ("one held note, C2 C3 C4 C5 C6: everything that is no part of the tone, dB under the whole; at 48 kHz, and the same with fine steps\n");
    for (int i = part; i < (int) presets().size(); i += of)
    {
        std::printf ("%-26s", presets()[(size_t) i].name); for (int fine = 0; fine < 2; ++fine) { for (int note : { 36, 48, 60, 72, 84 })
        {
            Rig q (i, [&] (Values& v) { v[Quality] = (float) fine; v[Room] = v[Echo] = v[Chorus] = 0; v[LfoPitch] = v[LfoCut] = v[LfoWidth] = v[LfoBend] = 0; v[SustainA] = std::max (v[SustainA], 0.8f); v[NoiseP] = 0; if (v[Mode] > 2.5f) v[Mode] = 1; }, 0); q.e.noteOn (note, 0.9f); q.run (2.6); const size_t N = 65536, from = q.l.size() - N; std::vector<std::complex<double>> x (N); for (size_t k = 0; k < N; ++k) { const double p = 6.283185307179586 * (double) k / N; x[k] = (double) q.l[from + k] * (0.35875 - 0.48829 * std::cos (p) + 0.14128 * std::cos (2 * p) - 0.01168 * std::cos (3 * p)); } fft (x);
            const double f0 = 440 * std::exp2 ((note - 69) / 12.0 + q.v[Octave]); double in = 1e-30, out = 1e-30; for (size_t k = 30; k < N / 2 * 5 / 6; ++k) { const double f = (double) k * 48000 / N, m = f / (f0 * 0.5), off = std::abs (m - std::round (m)) * f0 * 0.5; const bool tone = off < 6 + f * 0.012; (tone ? in : out) += std::norm (x[k]); } std::printf (" %5.0f", 10 * std::log10 (out / (in + out)));
        } std::printf (fine ? "\n" : "   |"); } std::fflush (stdout);
    }
}

// Resonance and Cutoff turned up: what isn't part of the tone, with the steps as they are, fine, and eight times finer; and how hard the last stage has to hold back
static double strange (const std::vector<float>& l, double f0) { const size_t N = 32768, from = l.size() - N; std::vector<std::complex<double>> x (N); for (size_t k = 0; k < N; ++k) { const double p = 6.283185307179586 * (double) k / N; x[k] = (double) l[from + k] * (0.35875 - 0.48829 * std::cos (p) + 0.14128 * std::cos (2 * p) - 0.01168 * std::cos (3 * p)); } fft (x); double in = 1e-30, out = 1e-30; for (size_t k = 15; k < N / 2 * 5 / 6; ++k) { const double f = (double) k * 48000 / N, m = f / f0, off = std::abs (m - std::round (m)) * f0; (off < 9 ? in : out) += std::norm (x[k]); } return 10 * std::log10 (out / (in + out)); }
static void corner (const std::string& name)
{
    int i = 0; while (i < (int) presets().size() - 1 && name != presets()[(size_t) i].name) ++i; std::printf ("%s: Resonance, Cutoff, note; strange tones with normal, fine and very fine steps; loudest peak before the last stage, and how much of the time that is above 0.8\n", name.c_str());
    for (double res : { 0.94, 1.0, 1.1 }) for (double cut : { 330.0, 2000.0, 8000.0, 20000.0 }) for (int note : { 36, 60 })
    {
        std::printf ("%4.2f %6.0f Hz %d ", res, cut, note); for (int go = 0; go < 3; ++go) { const auto make = [&] (float volume) { Rig q (i, [&] (Values& v) { v[Quality] = go > 0 ? 1.f : 0.f; v[Room] = v[Echo] = v[Chorus] = 0; v[Tolerance] = 0; v[Res] = (float) res; v[Cutoff] = (float) cut; v[EnvCut] = v[Track] = v[VelCut] = 0; v[SustainA] = 1; v[FineB] = 0; v[Volume] += volume; }, 0, go == 2 ? 4 : 1); q.e.steady = true; q.e.noteOn (note, 0.9f); q.run (1.0); return q.l; };
            const auto l = make (-20); std::printf (" %6.1f", strange (l, 440 * std::exp2 ((note - 69) / 12.0))); if (go == 0) { double p = 0; int over = 0; for (float x : l) { p = std::max (p, 10.0 * std::abs (x)); over += 10.0 * std::abs (x) > 0.8; } std::printf (" (peak %4.2f, %4.1f%%)", p, 100.0 * over / (double) l.size()); } } std::printf ("\n"); std::fflush (stdout);
    }
}

// short bursts of treble in a phrase: when, how strong against the sound around them, and which note event is nearest
static void bursts (const std::string& name)
{
    int i = 0; while (i < (int) presets().size() - 1 && name != presets()[(size_t) i].name) ++i; std::printf ("%s\n", name.c_str()); const int phrase = presets()[(size_t) i].phrase; std::vector<std::pair<double, std::string>> events; for (int bar = 0; bar < 1; ++bar) for (const auto& n : phraseOf (phrase)) { events.push_back ({ n.at / 2, "on " + std::to_string (n.note) }); events.push_back ({ (n.at + n.len) / 2, "off " + std::to_string (n.note) }); }
    for (int go = 0; go < 2; ++go)
    {
        Rig q (i, [&] (Values& v) { v[Room] = v[Echo] = v[Chorus] = 0; }, 0, go == 1 ? 8 : 1); q.play (phrase, 8); auto x = q.l; lowpass (x, 5000 / 48000.0, true); double usual = 0; for (float y : q.l) usual += y * y; usual = std::sqrt (usual / (double) q.l.size()); struct Hit { double t, p, near2; }; std::vector<Hit> hits; const int w = 96; std::vector<double> e; for (size_t k = 0; k + w < x.size(); k += w) { double p = 0; for (int m = 0; m < w; ++m) p += x[k + (size_t) m] * x[k + (size_t) m]; e.push_back (std::sqrt (p / w)); }
        for (size_t k = 5; k + 6 < e.size(); ++k) { double around = 1e-9; for (int m = -5; m <= 5; ++m) if (std::abs (m) > 1) around += e[(size_t) ((int) k + m)] / 8; if (e[k] >= e[k - 1] && e[k] >= e[k + 1]) hits.push_back ({ (double) k * w / 48000, 20 * std::log10 (e[k] / usual), 20 * std::log10 (e[k] / around) }); }
        std::sort (hits.begin(), hits.end(), [] (auto& a, auto& b) { return a.p + a.near2 > b.p + b.near2; }); std::printf (go == 0 ? "  as it ships\n" : "  with very fine steps\n"); for (int h = 0; h < 8 && h < (int) hits.size(); ++h) { double best = 9; std::string who; for (auto& [t, n] : events) if (std::abs (t - hits[(size_t) h].t) < std::abs (best)) { best = hits[(size_t) h].t - t; who = n; } std::printf ("    %6.3f s: treble %5.1f dB under the sound, sticking out %4.1f dB; %5.1f ms from %s\n", hits[(size_t) h].t, -hits[(size_t) h].p, hits[(size_t) h].near2, best * 1000, who.c_str()); }
    }
    std::fflush (stdout);
}

#ifdef SPICE_CLOCK
namespace spice { extern unsigned long long clockLoad, clockSolve, clockMiss, clockStep; }
static void where()      // where the time goes, in clock ticks for one step of four voices
{
    for (int i : { 0, 7, 10, 13, 16, 17, 19 }) { Rig q (i, nullptr, 0); q.e.alone = true; q.run (0.05); spice::clockLoad = spice::clockSolve = spice::clockMiss = 0; for (int n : { 48, 55, 60, 64, 67, 72, 76, 79 }) q.e.noteOn (n, 0.8f); q.live->batch[0]->total = q.live->batch[0]->steps = 0; q.run (0.02); spice::clockLoad = spice::clockSolve = spice::clockMiss = 0; const auto t = __rdtsc(); q.run (1.0); const double all = (double) (__rdtsc() - t), steps = 96000.0 * (q.v[Mode] < 0.5f || q.v[Mode] > 2.5f ? (q.v[Mode] > 2.5f ? 1 : 2) : 1); const auto& c = *q.live->circuit; std::printf ("%-22s %6.0f a step: curves %5.0f  solving %5.0f  near enough? %5.0f  the rest %5.0f     %d unknown, %d straight, %d places, %d updates\n", presets()[(size_t) i].name, all / steps, spice::clockLoad / steps, spice::clockSolve / steps, spice::clockMiss / steps, (all - spice::clockLoad - spice::clockSolve - spice::clockMiss) / steps, c.unknown, c.straight, c.nPos, (int) c.updates.size()); }
}
#endif
static void unrest()       // the chaotic board at every pitch: how often a step isn't solved, and how far it swings against sixteen times finer steps
{
    for (double cut : { 0.0, 0.3, 0.6, 1.0 }) for (double hz : { 65.0, 262.0, 1047.0, 2093.0, 4186.0 })
    {
        Case c; c.text = deckText (4); c.name = "u"; c.hz = 500; c.level = 0; c.harmonics = 1; c.seconds = 0.03; c.knob = { { vRes, 0.9 }, { vDrive, 0.5 }, { vCut, cut } }; std::printf ("cut %.1f  %5.0f Hz", cut, hz);
        for (int fine : { 1, 2, 32 }) { int bad = 0; const double step = std::clamp (hz / 96000 / 2960, 1e-9, 4e-5) / std::min (16.0, std::ceil (hz / 96000 / 2960 / 2.5e-6)) / fine; const auto w = ours (c, step, 0, &bad); double lo = 99, hi = -99; for (size_t k = w.t.size() / 3; k < w.t.size(); ++k) { lo = std::min (lo, w.y[k]); hi = std::max (hi, w.y[k]); } std::printf ("   %5.1f%% unsolved, %6.2f to %5.2f", 100.0 * bad / (double) w.t.size(), lo, hi); } std::printf ("\n"); std::fflush (stdout);
    }
}
static void tick()        // a gentler opening of the Rubber sounds' filter
{
    for (const char* name : { "Rubber Band", "Bounce House", "Rubber Burning" }) { int i = 0; while (std::string (name) != presets()[(size_t) i].name) ++i; std::printf ("%-16s treble in the five sharpest moments, dB under the sound:", name); for (double ms : { 2.0, 4.0, 6.0, 10.0 }) { Rig q (i, [&] (Values& v) { v[Room] = v[Echo] = v[Chorus] = 0; v[AttackF] = (float) (ms / 1000); }, 0); q.play (presets()[(size_t) i].phrase, 8); auto x = q.l; lowpass (x, 5000 / 48000.0, true); double usual = 0; for (float y : q.l) usual += y * y; usual = std::sqrt (usual / (double) q.l.size()); std::vector<double> e; for (size_t k = 0; k + 96 < x.size(); k += 96) { double p = 0; for (size_t m = 0; m < 96; ++m) p += x[k + m] * x[k + m]; e.push_back (20 * std::log10 (std::sqrt (p / 96) / usual + 1e-9)); } std::sort (e.begin(), e.end(), std::greater<>()); std::printf ("   %4.0f ms: %5.1f", ms, -(e[0] + e[1] + e[2] + e[3] + e[4]) / 5); } std::printf ("\n"); std::fflush (stdout); }
}

int main (int argc, char** argv)
{
    spice::noTinyNumbers(); const std::string what = argc > 1 ? argv[1] : "stop"; if (what == "stop") stop (argc > 2 ? std::atoi (argv[2]) : 0, argc > 3 ? std::atoi (argv[3]) : 1);
    if (what == "file" && argc > 4) { fileToRun = argv[4]; compare (argv[2], argv[3], argc > 5 ? std::atoi (argv[5]) : 0, argc > 6 ? std::atoi (argv[6]) : 1); }
    if (what == "bin" && argc > 3) compare (argv[2], argv[3], argc > 4 ? std::atoi (argv[4]) : 0, argc > 5 ? std::atoi (argv[5]) : 1, true);
    if (what == "ngspice" && argc > 3) compare (argv[2], argv[3], argc > 4 ? std::atoi (argv[4]) : 0, argc > 5 ? std::atoi (argv[5]) : 1); 
#ifdef SPICE_CLOCK
    if (what == "where") where();
#endif
    if (what == "top") for (int i = 3; i < argc; ++i) top (argv[2], std::atof (argv[i]));
    if (what == "corner") corner (argv[2]);
    if (what == "bursts") for (int i = 2; i < argc; ++i) bursts (argv[i]);
    if (what == "unrest") unrest();
    if (what == "tick") tick();
    if (what == "dump" && argc > 3) for (const auto& c : cases()) if (c.name == argv[2]) { const auto w = ours (c, c.step / 16, 1e-9); std::ofstream o (argv[3]); for (size_t k = 0; k < w.t.size(); k += 4) o << str (w.t[k]) << " " << str (w.y[k]) << "\n"; }
    if (what == "rest") for (const auto& c : cases()) if (c.name == argv[2]) { auto k = std::make_shared<const Circuit> (spice::read (c.text)); Batch b (k, 0); V vars[kVars], sig[kSigs]; setVars (c, vars); for (auto& x : sig) x = 0.0; sig[sOne] = sig[sSupply] = sig[sAmp] = sig[sKey] = 1.0; sig[sCut] = c.cut; b.close = 1e-9; b.most = 60; b.setStep (c.step); b.refresh (vars, World {}, nullptr); b.settle (sig); for (size_t i = 1; i < k->deck.nodes.size(); ++i) std::printf ("n%d %s %.6f\n", (int) i, k->deck.nodes[i].c_str(), b.node ((int) i)[0]); }
    if (what == "chaos" && argc > 3) chaos (argv[2], argv[3], argc > 4 ? std::atoi (argv[4]) : 0, argc > 5 ? std::atoi (argv[5]) : 1);
    if (what == "noise") noise (argc > 2 ? std::atoi (argv[2]) : 0, argc > 3 ? std::atoi (argv[3]) : 1);
    if (what == "time") hurry (argc > 2 ? std::atoi (argv[2]) : 256, argc > 3 && std::string (argv[3]).find ("alone") != std::string::npos, argc > 3 && std::string (argv[3]).find ("heavy") != std::string::npos); return 0;
}
