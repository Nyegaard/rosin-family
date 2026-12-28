// SPDX-License-Identifier: AGPL-3.0-or-later
#ifdef _WIN32
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
 #undef near
 #undef far
#endif
#include <ctime>
// Offline check of the solver and the engine, without JUCE.
// Usage: RenderTest [sums] [tuning] [clean] [bends] [rest] [hiss] [wild] [speed] [cost <part> <of> <sound>] [vary <sound> <key> <knob> <value>...] [levels <part> <of>] [demo <folder> <part> <of>]     no words: everything but the last two
#include "../Source/Engine.h"
#include "../Source/Presets.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <clocale>
#include <limits>
#include <locale>
#include <random>
using namespace spice; using namespace db;

static int fails = 0;
static void check (bool ok, const char* form, auto... x) { std::printf (ok ? "ok    " : "FAIL  "); std::printf (form, x...); std::printf ("\n"); std::fflush (stdout); fails += ok ? 0 : 1; }
static bool near (double a, double b, double rel) { return std::abs (a - b) <= rel * std::max (std::abs (a), std::abs (b)) + 1e-12; }

// ---------------------------------------------------------------- the solver by itself
struct Bench
{
    std::shared_ptr<const Circuit> c; std::unique_ptr<Batch> b; V sig[kSigs], vars[kVars]; double h;
    Bench (const std::string& text, double step, World w = {}) : h (step)
    {
        auto d = read ("test\n" + text + "\n"); for (auto& e : d.errors) { std::printf ("line %d: %s\n", e.line, e.text.c_str()); ++fails; } c = std::make_shared<const Circuit> (d); b = std::make_unique<Batch> (c, 0); for (auto& x : sig) x = 0.0; for (auto& x : vars) x = 0.5; sig[sOne] = sig[sSupply] = 1.0; b->setStep (h); b->refresh (vars, w, nullptr);
    }
    double at (const char* node) const { return b->node (c->deck.find (node))[0]; }
    void straight() { b->theta = 0.5; b->setStep (h * 2); b->setStep (h); b->refresh (vars, World {}, nullptr); }      // the plain trapezoid
    void rest() { b->settle (sig); }
    void go (int n) { for (int i = 0; i < n; ++i) b->step (sig); }
};
static double solve (const std::function<double (double)>& f, double a, double b) { double fa = f (a); for (int i = 0; i < 200; ++i) { const double m = 0.5 * (a + b), y = f (m); if ((y > 0) == (fa > 0)) { a = m; fa = y; } else b = m; } return 0.5 * (a + b); }

static void sums()
{
    const double vt = 8.617333262e-5 * 300.15; double x;
    check (number ("4k7", x) && near (x, 4700, 1e-9) && number ("22nF", x) && near (x, 22e-9, 1e-9) && number ("1MEG", x) && x == 1e6 && number ("1M", x) && near (x, 1e-3, 1e-9) && number ("2.2uF", x) && near (x, 2.2e-6, 1e-9), "numbers the way SPICE writes them: 1M is a thousandth, 1MEG a million");
    { Bench q ("V1 a 0 10\nR1 a b 1k\nR2 b 0 3k\n.out b 0 1", 1e-5); q.go (1); check (near (q.at ("b"), 7.5, 1e-7), "two resistors: %.6f V, by hand 7.5", q.at ("b")); }
    { Bench q ("V1 a 0 5\nR1 a b 1k\nC1 b 0 1u\n.out b 0 1", 1 / 192000.0); q.go (192); const double t = 192 / 192000.0, want = 5 * (1 - std::exp (-t / 1e-3)); check (near (q.at ("b"), want, 3e-3), "a capacitor filling up: %.4f V after a millisecond, by hand %.4f", q.at ("b"), want); }
    {   // a coil and a capacitor ringing
        Bench q ("I1 0 a OSCA 1m\nL1 a 0 10m\nC1 a 0 100n\nR1 a 0 20k\n.out a 0 1", 1 / 384000.0); q.straight(); q.sig[sOscA] = 1.0; q.go (1); q.sig[sOscA] = 0.0; double last = 0; std::vector<double> cross; for (int i = 0; i < 8000; ++i) { q.go (1); const double y = q.at ("a"); if (last < 0 && y >= 0) cross.push_back (i - y / (y - last)); last = y; } const double f = 384000.0 * (double) (cross.size() - 1) / (cross.back() - cross.front()), a = 1 / (2 * 20e3 * 100e-9), w0 = 1 / std::sqrt (1e-9), want = std::sqrt (w0 * w0 - a * a) / 6.283185307; check (near (f, want, 1e-3), "a coil and a capacitor ring at %.1f Hz, by hand %.1f", f, want);
    }
    for (double e : { 0.3, 0.7, 5.0, 100.0 }) { Bench q ("V1 a 0 " + std::to_string (e) + "\nR1 a b 1k\nD1 b 0 1N4148\n.out b 0 1", 1e-5); q.rest(); const double want = solve ([&] (double v) { return (e - v) / 1000 - 2.52e-9 * (std::exp (v / (1.752 * vt)) - 1); }, 0, 2); check (near (q.at ("b"), want, 1e-4), "a diode on %.1f V through 1k: %.5f V, by halving %.5f", e, q.at ("b"), want); }
    {   // a pair of transistors turns a voltage into tanh
        double worst = 0; for (double v : { 0.005, 0.02, 0.06, 0.15 }) { Bench q ("V1 vcc 0 12\nV2 vee 0 -12\nV3 in 0 " + std::to_string (v) + "\nQ1 a in e PLAIN\nQ2 b 0 e PLAIN\nI1 e vee 1m\nR1 vcc a 1k\nR2 vcc b 1k\n.model PLAIN NPN(IS=1e-15 BF=1e6)\n.out b a 1", 1e-5); q.rest(); worst = std::max (worst, std::abs (q.at ("b") - q.at ("a") - std::tanh (v / (2 * vt)))); } check (worst < 1e-3, "a pair of transistors is a tanh: at most %.2g V off", worst);
    }
    { Bench q ("V1 p 0 250\nV2 g 0 -2\nR1 k 0 0.01\nX1 p g k 12AX7\n.out k 0 1", 1e-5); q.rest(); const double ma = q.at ("k") / 0.01 * 1000; check (ma > 0.9 && ma < 1.5, "a 12AX7 on 250 V with -2 V on the grid: %.2f mA, the data sheet says 1.2", ma); Bench r ("V1 p 0 250\nV2 g 0 -1.9\nR1 k 0 0.01\nX1 p g k 12AX7\n.out k 0 1", 1e-5); r.rest(); const double gm = (r.at ("k") / 0.01 * 1000 - ma) / 0.1; check (gm > 1.2 && gm < 2.1, "and it gains %.2f mA for a volt; the data sheet says 1.6", gm); }
    { Bench q ("V1 vcc 0 15\nV2 vee 0 -15\nV3 in 0 0.5\nR1 in n 1k\nR2 n o 10k\nX1 0 n vcc vee o TL072\nR3 o 0 10k\n.out o 0 1", 1 / 192000.0); q.rest(); check (near (q.at ("o"), -5, 2e-3), "an op-amp turning 0.5 V into %.4f, by hand -5", q.at ("o")); Bench r ("V1 vcc 0 15\nV2 vee 0 -15\nV3 in 0 4\nR1 in n 1k\nR2 n o 10k\nX1 0 n vcc vee o TL072\nR3 o 0 10k\n.out o 0 1", 1 / 192000.0); r.rest(); check (r.at ("o") < -12.5 && r.at ("o") > -13.6, "and stopping at its rail: %.2f V", r.at ("o")); }
    { Bench q ("V1 d 0 10\nR1 s 0 0.01\nJ1 d 0 s 2N5952\n.out s 0 1", 1e-5); q.rest(); const double want = 1.6e-3 * 2.2 * 2.2 * (1 + 4e-3 * 10); check (near (q.at ("s") / 0.01, want, 2e-2), "a field-effect transistor with its gate at zero: %.2f mA, by hand %.2f", q.at ("s") / 0.01 * 1000, want * 1000); }
    { Bench q ("V1 in 0 -20\nR1 in a 1k\nD1 a 0 ZENER5V1\n.out a 0 1", 1e-5); q.rest(); check (std::abs (q.at ("a") + 5.13) < 0.15, "a 5.1 V zener holds at %.2f V", -q.at ("a")); }
    {   // the ladder: where theory puts the cutoff
        auto deck = read (deckText (0)); double worst = 0; const auto t = tune (deckText (0)); for (double f : { 100.0, 1000.0, 5000.0 }) { const double want = f * 25.132741 * vt * 22e-9; worst = std::max (worst, std::abs (t.amps (f) / want - 1)); } check (worst < 0.12, "the ladder opens where the formula f = I / (8 pi Vt C) says, within %.0f%%", worst * 100);
    }
    {   // .AC against actually playing it
        Bench q (std::string (deckText (0)).substr (std::string (deckText (0)).find ('\n')), 1 / 384000.0); q.vars[vRes] = 0.6; q.vars[vDrive] = 0.1; q.b->refresh (q.vars, World {}, nullptr); q.sig[sCut] = 14e-6; q.sig[sAmp] = 0.5; q.rest(); double weights[kSigs] {}; weights[sOscA] = 1; double worst = 0;
        for (double f : { 100.0, 600.0, 1000.0, 1500.0 }) { std::complex<double> h; q.b->response (0, weights, &f, 1, &h); double c = 0, s = 0; const int n = (int) (384000 / f) * 20; for (int i = -n; i < n; ++i) { q.sig[sOscA] = 0.002 * std::sin (6.283185307 * f * i / 384000.0); q.b->step (q.sig); if (i >= 0) { const double y = q.b->out()[0]; c += y * std::cos (6.283185307 * f * i / 384000.0); s += y * std::sin (6.283185307 * f * i / 384000.0); } } worst = std::max (worst, std::abs (20 * std::log10 (2 * std::hypot (c, s) / n / 0.002 / std::abs (h)))); } check (worst < 0.15, "the drawn curve is what a tone meets on its way: at most %.3f dB apart", worst);
    }
    {   // finer steps, better answer: the trapezoid's error falls with the square
        const auto run = [] (int per) { Bench q ("V1 a 0 OSCA 3\nR1 a b 2.2k\nC1 b 0 10n\nD1 b 0 1N4148\nD2 0 b 1N4148\n.out b 0 1", 1.0 / (48000 * per)); q.straight(); q.b->close = 1e-9; std::vector<double> y; for (int i = 0; i < 4800 * per; ++i) { q.sig[sOscA] = std::sin (6.283185307 * 500 * (i + 1) / (48000.0 * per)); q.go (1); if (i % per == per - 1) y.push_back (q.at ("b")); } return y; };
        const auto fine = run (64); const auto off = [&] (int per) { const auto y = run (per); double e = 0; for (size_t i = 0; i < y.size(); ++i) e += (y[i] - fine[i]) * (y[i] - fine[i]); return std::sqrt (e / (double) y.size()); }; const double a = off (2), b = off (4); check (a / b > 3 && a < 2e-3, "clipping diodes at twice and four times 48 kHz: %.2g and %.2g V off the exact answer", a, b);
    }
    {   // how much the shortcut in Newton's method costs: near enough against as good as it gets
        double worst = -200; for (int board = 0; board < kBoards; ++board) { if (read (deckText (board)).clock > 0 || board == kOwn) continue; const auto run = [&] (double close) { const std::string t = deckText (board); Bench q (t.substr (t.find ('\n')), 1 / 96000.0); if (close > 0) q.b->close = close; q.vars[vRes] = board == 10 ? 0.7 : 0.8; q.vars[vDrive] = 0.6; q.b->refresh (q.vars, World {}, nullptr); q.sig[sCut] = tune (t).amps (1500);      /* Frostbite is about to sing at 0.8, and which way it leans then hangs on the last decimal */ q.sig[sAmp] = 1.0; q.rest(); std::vector<double> y; double p = 0; for (int i = 0; i < 48000; ++i) { p += 110.0 / 96000; if (p >= 1) p -= 1; q.sig[sOscA] = 2 * p - 1; q.go (1); y.push_back (q.b->out()[0]); } return y; }; const auto a = run (0), b = run (1e-10); double e = 0, s = 0; for (size_t i = 9600; i < a.size(); ++i) { e += (a[i] - b[i]) * (a[i] - b[i]); s += b[i] * b[i]; } const double db = 10 * std::log10 (e / s); worst = std::max (worst, db); std::printf ("      board %d: %.1f dB\n", board, db); } check (worst < -60, "stopping when it is near enough leaves an error at %.0f dB", worst);
    }
    {   // the chaotic board at every pitch, with the steps the engine takes: Newton must always arrive
        int lost = 0, steps = 0; for (double cut : { 0.0, 0.5, 1.0 }) for (double hz : { 65.0, 523.0, 2093.0, 4186.0, 8372.0 }) { const std::string t = deckText (4); const double h = hz / 96000 / 2960; Bench q (t.substr (t.find ('\n')), h / std::ceil (h / 2.5e-6)); q.vars[vRes] = 0.9; q.vars[vShape] = 0; q.vars[vCut] = cut; q.b->refresh (q.vars, World {}, nullptr); q.sig[sAmp] = 1.0; q.sig[sKey] = 1.0; q.rest(); q.sig[sKey] = 0.0; q.b->troubled = 0; q.go (12000); lost += q.b->troubled; steps += 12000; } check (lost == 0, "the chaotic board from C2 to C9: every step is solved (%d of %d not)", lost, steps);
    }
    check (number ("10\xc2\xb5", x) && near (x, 1e-5, 1e-9) && number ("4.7\xce\xbc" "F", x) && near (x, 4.7e-6, 1e-9) && number ("10k\xce\xa9", x) && x == 10000 && number ("-2.5e-3", x) && x == -2.5e-3, "the micro sign is a millionth, and the ohm sign is only a sign");
    check (! number ("4,7k", x) && ! number ("10k*2", x) && ! number ("1.2.3", x) && ! number ("-", x) && ! number ("k", x) && near (read ("t\nR1 a 0 10k*2\n.out a 0").parts[0].value.code[0].x, 20000, 1e-9), "what isn't one whole number is not read as half of one");
    {   // a host with a decimal comma
        struct Comma : std::numpunct<char> { char do_decimal_point() const override { return ','; } }; const char* was = std::setlocale (LC_ALL, nullptr); const std::string before = was != nullptr ? was : "C"; bool set = false; for (const char* n : { "nb-NO", "de-DE", "nb_NO.UTF-8", "de_DE.UTF-8" }) set = set || std::setlocale (LC_ALL, n) != nullptr;
        const auto old = std::locale::global (std::locale (std::locale::classic(), new Comma)); const bool reads = number ("4.7k", x) && near (x, 4700, 1e-9), places = std::abs (read ("t\nR1 a 0 1k ;@ 12.5 20.5 1\n.out a 0").parts[0].x - 12.5f) < 1e-6f; const auto w = write (4700); std::locale::global (old); std::setlocale (LC_ALL, before.c_str());
        check (reads && places && w == "4.7k", "a host with a decimal comma changes nothing (%s%s)", w.c_str(), set ? "" : ", the C one couldn't be set here");
    }
    {   // the same sum on any computer and with the vectors
        const std::string sum = "exp(ln(3)*2)+sqrt(16)/max(2,1)-min(3,4)*abs(-2)+2**3+pow(2,0.5)"; const auto plain = read ("t\nR1 a 0 {" + sum + "}\n.out a 0").parts[0].value, knob = read ("t\nR1 a 0 {" + sum + "+res*0}\n.out a 0").parts[0].value; V none[kVars]; for (auto& v : none) v = 0.0; const double want = 9 + 2 - 6 + 8 + std::sqrt (2.0);
        check (plain.plain() && ! knob.plain() && near (plain.code[0].x, want, 1e-9) && near (knob.at (none), want, 1e-9), "sums in braces: %.6f, by hand %.6f", plain.code[0].x, want);
    }
    {
        const auto d = read ("t\n.param drive=3 cut={drive*2}\nV1 a 0 {cut}\nR1 a b {1k*(1+res)}\nR2 b 0 1k\n.out b 0 0.5"); check (d.errors.empty() && d.parts[0].value.plain() && d.parts[0].value.code[0].x == 6 && ! d.parts[1].value.plain() && d.outGain == 0.5, "a .param goes before a knob of the same name");
        const auto e = read ("t\nR1 a 0 1k\n.out a 0 {cut}"); check (e.errors.size() == 1, "a knob on .out is a mistake that is said: %s", e.errors.empty() ? "" : e.errors[0].text.c_str());
        const auto c = read ("t\nI1 0 a CUT\nR1 a 0 1k\n.out a 0"); check (c.errors.empty() && c.tuneHi > c.tuneLo && c.tuneLo > 0, "CUT without a .tune gets an ordinary range, %s to %s", write (c.tuneLo).c_str(), write (c.tuneHi).c_str());
    }
    {   // the vectors against sums one at a time
        double off = 0; int masks = 0; std::mt19937 dice (5); std::uniform_real_distribution<double> any (-30, 30); for (int i = 0; i < 2000; ++i) { double a[4], b[4]; for (int l = 0; l < 4; ++l) { a[l] = any (dice); b[l] = any (dice); } const V x2 (a[0], a[1], a[2], a[3]), y (b[0], b[1], b[2], b[3]), e = vexp (x2), n = vlog (vabs (y) + 1e-6), f = vfloor (x2), m = sel (lt (x2, y), x2, -y), g = fma (x2, y, x2), h = fnma (x2, y, x2), t = vmin (x2, y) + vmax (x2, 0.5) * vsqrt (vabs (y)); const int q = bits (ge (x2, y)); for (int l = 0; l < 4; ++l) { const auto rel = [&] (double is, double want) { off = std::max (off, std::abs (is - want) / (std::abs (want) + 1e-9)); }; rel (e[l], std::exp (a[l])); if (std::abs (std::abs (b[l]) - 1) > 1e-3) rel (n[l], std::log (std::abs (b[l]) + 1e-6)); rel (f[l], std::floor (a[l])); rel (m[l], a[l] < b[l] ? a[l] : -b[l]); if (std::abs (a[l]) > 1e-3 && std::abs (b[l] + 1) > 1e-2 && std::abs (b[l] - 1) > 1e-2) { rel (g[l], a[l] * b[l] + a[l]); rel (h[l], a[l] - a[l] * b[l]); } rel (t[l], std::min (a[l], b[l]) + std::max (a[l], 0.5) * std::sqrt (std::abs (b[l]))); masks += ((q >> l) & 1) != (a[l] >= b[l] ? 1 : 0); } }
        const V odd (std::numeric_limits<double>::quiet_NaN(), 5, -5, 0); const V held = clampv (odd, -1.0, 1.0); Noise hiss; const std::uint64_t s0[4] { 1, 2, 3, 4 }, s1[4] { 5, 6, 7, 8 }; hiss.seed (s0, s1); for (int i = 0; i < 50; ++i) hiss.next(); double mean = 0, square = 0; for (int i = 0; i < 25000; ++i) { const V z = hiss.next(); for (int l = 0; l < 4; ++l) { mean += z[l] / 1e5; square += z[l] * z[l] / 1e5; } } std::vector<float> p, r; float byHand = 0; for (int i = 0; i < 97; ++i) { p.push_back ((float) std::sin (i)); r.push_back ((float) std::cos (i * 0.7)); byHand += p.back() * r.back(); }
        check (off < 1e-9 && masks == 0 && std::isfinite (held[0]) && held[1] == 1 && held[2] == -1 && bits (only (2)) == 4 && std::abs (mean) < 0.01 && std::abs (square - 1 / 3.0) < 0.01 && std::abs (dot (p.data(), r.data(), 97) - byHand) < 1e-4f, "four at once is the same as one at a time (to %.0e), and noise is noise", off);
    }
    {   // things that are wrong are said, not crashed on
        const char* const bad[] = { "R1 a 0", "R1 a 0 -5\n.out a 0", "Q1 a b c NOPE\n.out a 0", "X1 a b FOO\n.out a 0", "R1 a 0 {res*}\n.out a 0", "R1 a 0 1k\nR1 a 0 2k\n.out a 0", "Z9 a b c", "D1 a 0 2N3904\n.out a 0", ".subckt foo a\nR1 a 0 1k", "" }; int said = 0; for (const char* t : bad) said += ! read (std::string ("t\n") + t).errors.empty(); check (said == 10, "ten broken decks, ten complaints"); std::printf ("      for example: %s\n", read ("t\nQ1 a b c NOPE\n.out a 0").errors[0].text.c_str());
    }
    {
        Bench q (".subckt half in out\nR1 in out 1k\nR2 out 0 1k\n.ends\nV1 a 0 8\nX1 a b half\nE1 c 0 b 0 1\nX2 c d half\n.out d 0 1", 1e-5); q.go (1); check (near (q.at ("d"), 2, 1e-2), "subcircuits: half of half of 8 is %.3f", q.at ("d"));
    }
}

// ---------------------------------------------------------------- the engine
struct Rig
{
    double sr; int preset = -1; std::unique_ptr<Engine> own { std::make_unique<Engine>() }; Engine& e { *own }; Values v; Clock clock; std::vector<float> l, r; std::string solder; std::string problem;
    Rig (Values values, std::string s = "", double rate = 48000, int which = -1) : sr (rate), preset (which), v (values), solder (std::move (s)) { e.prepare (sr, v); power(); pedal(); }
    explicit Rig (int which) : Rig (valuesOf (which), presets()[(size_t) which].solder, 48000, which) {}
    void power (bool same = false) { V k[kVars]; Engine::knobs (v, k); auto x = Live::make ((int) v[BoardP] == kOwn ? ownText (preset < 0 ? 0 : presets()[(size_t) preset].deck) : deckText ((int) v[BoardP]), solder, (int) v[BoardP], e.step (v), Engine::world (v), k, &problem); if (x == nullptr) { std::printf ("      %s\n", problem.c_str()); return; } x->same = same; e.insert (std::move (x)); }
    void pedal() { if (v[PedalP] < 0.5f) return; V k[kVars]; Engine::knobs (v, k); e.insertPedal (Live::make (pedalText ((int) v[PedalP]), "", 0, e.step (v), Engine::world (v), k, &problem, 1), (int) v[PedalP]); }
    void run (double seconds) { int n = (int) (seconds * sr); while (n > 0) { const int m = std::min (n, 256); const size_t at = l.size(); l.resize (at + (size_t) m); r.resize (at + (size_t) m); e.ready (v, clock); e.render (l.data() + at, r.data() + at, m, v, clock); clock.beat += m * clock.bpm / 60 / sr; n -= m; } }
    void clear() { l.clear(); r.clear(); }
    // what Play plays, for this many beats
    void play (int phrase, double beats)
    {
        struct Until { double at; int note; }; std::vector<Until> until; const double step = 64 * clock.bpm / 60 / sr; clock.running = false;
        for (double b = 0; b < beats; b += step)
        {
            for (size_t i = 0; i < until.size();) if (until[i].at < b + step) { e.noteOff (until[i].note); until.erase (until.begin() + (long) i); } else ++i;
            for (const auto& n : phraseOf (phrase)) { const double at = n.at + 16 * std::ceil ((b - n.at) / 16 - 1e-9); if (at >= b && at < b + step) { e.noteOn (n.note, n.vel); until.push_back ({ at + n.len, n.note }); } }
            if (const float w = wheelAt (phrase, b); w >= 0) e.wheel (w); run (64 / sr);
        }
        for (const auto& u : until) e.noteOff (u.note);
    }
    double rms (double a, double b) const { double s = 0; const auto i0 = (size_t) (a * sr), i1 = std::min (l.size(), (size_t) (b * sr)); for (size_t i = i0; i < i1; ++i) s += 0.5 * (l[i] * l[i] + r[i] * r[i]); return 10 * std::log10 (s / (double) std::max<size_t> (1, i1 - i0) + 1e-14); }
};
static Values with (std::initializer_list<std::pair<Param, double>> x) { Values v = defaults(); v[Room] = 0; v[Tolerance] = 0; for (auto& [p, y] : x) v[(size_t) p] = (float) y; return v; }
// strength of one pitch, with a window
static double tone (const std::vector<float>& x, double hz, double sr, size_t from, size_t n) { double c = 0, s = 0, w = 0; for (size_t i = 0; i < n && from + i < x.size(); ++i) { const double g = 0.5 - 0.5 * std::cos (6.283185307 * (double) i / (double) n), p = 6.283185307 * hz * (double) i / sr; c += g * x[from + i] * std::cos (p); s += g * x[from + i] * std::sin (p); w += g; } return 2 * std::hypot (c, s) / w; }
static double pitchNear (const std::vector<float>& x, double guess, double sr, size_t from, size_t n, double width = 1200) { double best = guess, top = 0; for (double cents = -width; cents <= width; cents += 10) { const double f = guess * std::exp2 (cents / 1200), y = tone (x, f, sr, from, n); if (y > top) { top = y; best = f; } } for (double step = 5; step > 0.05; step *= 0.6) for (int s : { -1, 1 }) { const double f = best * std::exp2 (s * step / 1200), y = tone (x, f, sr, from, n); if (y > top) { top = y; best = f; } } return best; }

static void tuning()
{
    for (int b = 0; b < kBoards; ++b)
    {
        if (read (deckText (b)).clock > 0 || b == kOwn) continue;      // played by ear below
        double worst = 0; for (int note : { 33, 57, 81, 96 }) { Rig q (with ({ { BoardP, b }, { Cutoff, 9000 }, { EnvCut, 0 }, { Res, 0.1 }, { FineB, 0 }, { SustainA, 1 } })); q.e.noteOn (note, 0.8f); q.run (1.2); const double want = 440 * std::exp2 ((note - 69) / 12.0), f = pitchNear (q.l, want, q.sr, 9600, 40000, 100); worst = std::max (worst, std::abs (1200 * std::log2 (f / want))); } check (worst < 3, "%s: the oscillators are at most %.1f cents off (they drift on purpose)", read (deckText (b)).title.c_str(), worst);
        if (read (deckText (b)).tuneEven) continue;      // folds, or has three peaks: there is no one pitch to ask for
        // the filter singing by itself. Bobbin wants a push before it begins, at the top at least: its diodes take a little off a small wave, too
        std::string s; double off = 0; int sang = 0; for (double hz : { 110.0, 440.0, 1760.0, 7040.0 }) { Rig q (with ({ { BoardP, b }, { Cutoff, hz }, { EnvCut, 0 }, { Track, 0 }, { Res, 1.0 }, { LevelA, 0.0 }, { NoiseP, b == 23 ? 0.5 : 0.1 }, { Drive, 0.3 }, { SustainA, 1 }, { VelCut, 0 } })); q.e.noteOn (60, 0.75f); q.run (2.2); const double f = pitchNear (q.l, hz, q.sr, 48000, 48000), cents = 1200 * std::log2 (f / hz), loud = 20 * std::log10 (tone (q.l, f, q.sr, 48000, 48000) + 1e-9); const bool sings = loud > (b == 24 || b == 25 ? -44 : -50); sang += sings; if (sings) off = std::max (off, std::abs (cents)); char t[60]; std::snprintf (t, sizeof t, " %.0f:%+.0f ct %.0f dB", hz, cents, loud); s += t; }
        if (b == 1 || b == 11 || b == 21 || b == 24 || b == 25 || read (deckText (b)).tuneHi <= 0) check (sang == 0, "   its filter only rings at%s", s.c_str()); else check (sang >= 3 && off < 40, "   its filter sings at%s", s.c_str());      // Rubber, Prism, Stinger, Lighthouse and Pendulum don't sing (the last two ring for so long that hiss alone gets a whisper out of them), as the real ones; and where Cutoff is no current but a knob on something, there is nothing that could
    }
    { std::string s; double off = 0; for (int note : { 33, 45, 57, 69 }) { Rig q (with ({ { BoardP, 4 }, { Cutoff, 60 }, { EnvCut, 0 }, { Res, 0.8 }, { Track, 0 }, { SustainA, 1 }, { LevelA, 0 }, { VelCut, 0 } })); q.e.noteOn (note, 0.75f); q.run (2.2); const double want = 440 * std::exp2 ((note - 69) / 12.0), f = pitchNear (q.l, want, q.sr, 48000, 48000), c = 1200 * std::log2 (f / want); off = std::max (off, std::abs (c)); char t[60]; std::snprintf (t, sizeof t, " %d:%+.0f ct %.0f dB", note, c, 20 * std::log10 (tone (q.l, f, q.sr, 48000, 48000) + 1e-9)); s += t; } check (off < 25, "Unrest, at rest, plays in tune:%s", s.c_str()); }
}

// what is in there that doesn't belong to the note
static void clean()
{
    for (int fine = 0; fine < 2; ++fine) for (int b = 0; b < kBoards; ++b)
    {
        if (read (deckText (b)).clock > 0 || b == kOwn) continue; Rig q (with ({ { BoardP, b }, { Cutoff, b == 30 ? 1000 : b == 31 ? 20 : 16000 }, { Shape, b == 30 ? 0.0 : (double) defaults()[Shape] }, { EnvCut, 0 }, { Res, 0.1 }, { Drive, 0.5 }, { FineB, 0 }, { SustainA, 1 }, { Quality, fine } })); q.e.noteOn (90, 0.8f); q.run (1.6); const double f0 = pitchNear (q.l, 440 * std::exp2 (21 / 12.0), q.sr, 9600, 40000, 100); double first = 0, worst = 0, at = 0; for (int k = 1; k < 9; ++k) first = std::max (first, tone (q.l, k * f0, q.sr, 9600, 48000));      // a folder's loudest line needn't be the lowest
        for (double f = 60; f < 19000; f += 23) { const double k = std::round (f / f0); if (std::abs (f - k * f0) < 60) continue; const double y = tone (q.l, f, q.sr, 9600, 48000); if (y > worst) { worst = y; at = f; } } check (20 * std::log10 (worst / first) < (read (deckText (b)).tuneEven ? -45 : -58),      // six folds or three slow op-amps make far more edges than a filter lets through
                 "%-9s steps %s, note 90: the loudest thing that isn't its own is %.0f dB, at %.0f Hz", read (deckText (b)).title.c_str(), fine ? "fine  " : "normal", 20 * std::log10 (worst / first), at);
    }
}

// this thread's own time on the processor, so that other programs don't count
#ifdef _WIN32
static double worked() { FILETIME a, b, k, u; GetThreadTimes (GetCurrentThread(), &a, &b, &k, &u); const auto x = [] (FILETIME f) { return (double) (((std::uint64_t) f.dwHighDateTime << 32) | f.dwLowDateTime) * 1e-7; }; return x (k) + x (u); }
#else
static double worked() { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return (double) t.tv_sec + 1e-9 * (double) t.tv_nsec; }
#endif
static void boxes()       // other sets of parts, up to a fifth off: every one of the eight boards has to start from rest, quietly, and come to an answer
{
    for (int b = 0; b < kBoards; ++b)
    {
        if (b == kOwn) continue; int smoke = 0; float rounds = 0; double loud = -200; std::string which; for (int serial : { 417, 77, 2024, 5555 }) for (double tol : { 0.3, 1.0 })
        {
            Rig z (with ({ { BoardP, b }, { Res, 0.2 }, { Tolerance, tol }, { Serial, serial }, { LevelA, 0 }, { SustainA, 1 } })); for (int i = 0; i < 8; ++i) z.e.noteOn (40 + i * 5, 0.8f); z.run (0.15); if (read (deckText (b)).clock <= 0 && z.rms (0, 0.15) > loud) { loud = z.rms (0, 0.15); which = std::to_string (serial); }
            Rig q (with ({ { BoardP, b }, { Cutoff, 1500 }, { Res, 0.6 }, { Tolerance, tol }, { Serial, serial }, { LevelB, 0.8 }, { SustainA, 1 } })); for (int i = 0; i < 8; ++i) q.e.noteOn (40 + i * 5, 0.8f); for (int go = 0; go < 4; ++go) { q.run (0.1); rounds = std::max (rounds, q.e.seen.rounds.load()); } smoke += q.e.seen.smoke.load() + z.e.seen.smoke.load();
        }
        check (smoke == 0 && rounds < 8, "%-10s with eight boxes of parts: %d burnt out, %.1f rounds at most, %.0f dB at most before anything is played into it (serial %s)", read (deckText (b)).title.c_str(), smoke, rounds, loud, which.c_str());
    }
}

static void speed()
{
    for (int low : { 72, 84, 96, 108 }) { double cost[2] { 9, 9 }, wall = 9; for (int both = 0; both < 2; ++both) { Rig q (with ({ { BoardP, 4 }, { Res, 0.9 }, { SustainA, 1 } })); q.e.alone = both == 0; for (int i = 0; i < 8; ++i) q.e.noteOn (low + i, 0.8f); q.run (0.3); for (int go = 0; go < 4; ++go) { const double t = worked(); const auto c = std::chrono::steady_clock::now(); q.run (1); cost[both] = std::min (cost[both], worked() - t); if (both) wall = std::min (wall, std::chrono::duration<double> (std::chrono::steady_clock::now() - c).count()); } } check (wall < 0.75, "Unrest on the highest keys, eight notes from %d up: %.0f%% of one core, and with the second core helping %.0f%% of the time there is", low, 100 * cost[0], 100 * wall); }
    for (int b = 0; b < kBoards; ++b) for (int fine = 0; fine < 2; ++fine)
    {
        Rig q (with ({ { BoardP, b }, { Cutoff, 1500 }, { Res, 0.6 }, { Tolerance, 0.3 }, { LevelB, 0.8 }, { Quality, fine }, { SustainA, 1 } })); q.e.alone = true; for (int i = 0; i < 8; ++i) q.e.noteOn (40 + i * 5, 0.8f); q.run (0.3); double s = 9; for (int go = 0; go < 4; ++go) { const double t = worked(); q.run (1); s = std::min (s, worked() - t); } check (s < (fine ? 0.75 : 0.46), "%-9s eight notes, steps %s: %4.1f%% of one core, %.2f rounds", read (deckText (b)).title.c_str(), fine ? "fine  " : "normal", s * 100, q.e.seen.rounds.load());
    }
    for (int p = 1; p < 5; ++p) { Rig q (with ({ { PedalP, p } })); q.e.noteOn (45, 0.8f); q.run (0.2); const double t = worked(); q.run (2); const double s = (worked() - t) / 2; Rig r (with ({})); r.e.noteOn (45, 0.8f); r.run (0.2); const double t2 = worked(); r.run (2); check (true, "%s costs %.1f%%, and plays at %.0f dB where the bare board does %.0f", read (pedalText (p)).title.c_str(), 100 * (s - (worked() - t2) / 2), q.rms (0.3, 2), r.rms (0.3, 2)); }
}

static void wild()
{
    std::mt19937 g (3); std::uniform_real_distribution<float> u (0, 1); static const float lo[] {
#define X(e, id, name, a, b, d, m, k, c) (float) (a),
        DB_PARAMS
#undef X
    }, hi[] {
#define X(e, id, name, a, b, d, m, k, c) (float) (b),
        DB_PARAMS
#undef X
    };
    int smoke = 0, bad = 0, quiet = 0; double peak = 0; const int rounds = 90;
    for (int i = 0; i < rounds; ++i)
    {
        Values v; for (size_t p = 0; p < v.size(); ++p) { v[p] = lo[p] + (hi[p] - lo[p]) * u (g); } v[BoardP] = (float) (i % kBoards); for (Param p : { WaveA, WaveB, Mode, LfoWave, LfoSync, PedalP, EchoTime, Sync, Quality, SemiB, Octave, BendRange }) v[(size_t) p] = std::round (v[(size_t) p]); v[AttackA] = 0.01f; v[Volume] = 0;
        auto deck = read (deckText (i % kBoards)); std::string s; for (int k = 0; k < 4; ++k) { const auto a = deck.nodes[1 + g() % (deck.nodes.size() - 1)], b = deck.nodes[g() % deck.nodes.size()]; static const char* const what[] { "R", "R", "C", "D" }; static const char* const how[] { "100", "47k", "10n", "RED" }; const int w = (int) (g() % 4); s += "bend " + std::to_string (k + 1) + " " + what[w] + " " + a + " " + b + " " + how[w] + "\n"; } if (i % 3 == 0) s += "set C1 0.02\nset Rmix 40\n"; if (i % 4 == 0) s += "swap Q1 AC127\nswap Q2 2N3055\ncut R3\n";
        Rig q (v, s); for (int n : { 30, 52, 71 }) q.e.noteOn (n, 0.9f); q.run (0.35); for (size_t p = 0; p < v.size(); ++p) if (p != (size_t) BoardP && p != (size_t) Quality && p != (size_t) PedalP && p != (size_t) Mode) q.v[p] = std::clamp (q.v[p] + (u (g) - 0.5f) * 0.5f * (hi[p] - lo[p]), lo[p], hi[p]); for (Param p : { WaveA, WaveB, LfoWave, LfoSync, EchoTime, Sync, SemiB, Octave, BendRange }) q.v[(size_t) p] = std::round (q.v[(size_t) p]); q.run (0.35); for (int n : { 30, 52, 71 }) q.e.noteOff (n);
        double top = 0; bool ok = true; for (float x : q.l) { ok = ok && std::isfinite (x); top = std::max (top, (double) std::abs (x)); } bad += ! ok; smoke += q.e.seen.smoke.load() > 0; peak = std::max (peak, top); quiet += top < 1e-3;
    }
    check (bad == 0 && peak <= 1.0, "%d boards with four random wires and random knobs: real numbers but for %d, peak %.4f. %d went up in smoke and were replaced, %d stayed silent", rounds, bad, peak, smoke, quiet);
}

static void bends()
{
    const auto spectrum = [] (const Rig& q) { std::array<double, 24> s {}; for (int i = 0; i < 24; ++i) s[(size_t) i] = 20 * std::log10 (tone (q.l, 55 * std::exp2 (i / 3.0), q.sr, 12000, 30000) + 1e-6); return s; };
    Rig plain (with ({ { SustainA, 1 } })); plain.e.noteOn (45, 0.8f); plain.run (1);
    { Rig b (with ({ { SustainA, 1 } }), "bend 1 R out cva 47k"); b.e.noteOn (45, 0.8f); b.run (1); const auto x = spectrum (plain), y = spectrum (b); double d = 0; for (size_t i = 0; i < x.size(); ++i) d += std::abs (x[i] - y[i]) / 24; check (d > 6, "a wire from the output to the pitch of oscillator A changes the sound (%.0f dB on average)", d); Rig c (with ({ { SustainA, 1 }, { Bend1, 0 } }), "bend 1 R out cva 47k"); c.e.noteOn (45, 0.8f); c.run (1); const auto z = spectrum (c); d = 0; for (size_t i = 0; i < x.size(); ++i) d += std::abs (x[i] - z[i]) / 24; check (d < 0.5, "with its knob at zero it isn't there (%.2f dB)", d); }
    {   // soldering while it plays: no bang
        Rig b (with ({ { SustainA, 1 } })); b.e.noteOn (45, 0.8f); b.run (1); double before = 0; for (size_t i = 24000; i < b.l.size(); ++i) before = std::max (before, (double) std::abs (b.l[i] - b.l[i - 1])); b.clear(); b.solder = "bend 1 R r2 0 1k\n"; b.power (true); b.run (0.3); double after = 0, top = 0; for (size_t i = 1; i < b.l.size(); ++i) { after = std::max (after, (double) std::abs (b.l[i] - b.l[i - 1])); top = std::max (top, (double) std::abs (b.l[i])); } check (top < 1 && after < before * 6 + 0.1, "soldering while it plays: a step of %.3f where the wave itself has %.3f", after, before);
    }
    { Rig a (with ({ { SustainA, 1 }, { Tolerance, 0.5 }, { Serial, 1 } })), b (with ({ { SustainA, 1 }, { Tolerance, 0.5 }, { Serial, 2 } })), c (with ({ { SustainA, 1 }, { Tolerance, 0.5 }, { Serial, 1 } })); for (auto* q : { &a, &b, &c }) { q->e.noteOn (45, 0.8f); q->run (0.6); } double ab = 0, ac = 0, aa = 0; for (size_t i = 0; i < a.l.size(); ++i) { ab += std::pow (a.l[i] - b.l[i], 2); ac += std::pow (a.l[i] - c.l[i], 2); aa += a.l[i] * a.l[i]; } check (ac == 0 && ab > aa * 1e-4, "serial number 1 is always the same, number 2 is another one (%.0f dB apart)", 10 * std::log10 (ab / aa)); }
    { Rig a (with ({ { SustainA, 1 }, { Battery, 0.8 }, { AttackA, 0.001 } })); a.e.noteOn (45, 0.8f); a.run (0.8); const float one = a.e.seen.supply.load(); for (int i = 0; i < 7; ++i) a.e.noteOn (48 + i * 3, 0.8f); a.run (0.8); check (a.e.seen.supply.load() < one - 0.08f, "a tired battery: %.0f%% with one note, %.0f%% with eight", one * 100, a.e.seen.supply.load() * 100); }
}

static void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    std::ofstream f (path, std::ios::binary); const auto u32 = [&] (std::uint32_t x) { f.write ((const char*) &x, 4); }; const auto u16 = [&] (std::uint16_t x) { f.write ((const char*) &x, 2); }; const std::uint32_t bytes = (std::uint32_t) l.size() * 6; f.write ("RIFF", 4); u32 (36 + bytes); f.write ("WAVEfmt ", 8); u32 (16); u16 (1); u16 (2); u32 ((std::uint32_t) sr); u32 ((std::uint32_t) sr * 6); u16 (6); u16 (24); f.write ("data", 4); u32 (bytes);
    for (size_t i = 0; i < l.size(); ++i) for (float x : { l[i], r[i] }) { const int y = (int) std::lround (std::clamp (x, -1.f, 1.f) * 8388607.f); f.write ((const char*) &y, 3); }
}

// how loud it is to an ear: weighted as in BS.1770, pauses left out
static double loudness (const std::vector<float>& l, const std::vector<float>& r)
{
    std::vector<double> e (l.size() / 4800, 0.0);
    for (const auto* x : { &l, &r }) { double a1 = 0, a2 = 0, b1 = 0, b2 = 0, c1 = 0, c2 = 0; for (size_t i = 0; i / 4800 < e.size() && i < x->size(); ++i) { const double in = (*x)[i], s = 1.53512485958697 * in - 2.69169618940638 * a1 + 1.19839281085285 * a2 + 1.69065929318241 * b1 - 0.73248077421585 * b2; a2 = a1; a1 = in; const double y = s - 2 * b1 + b2 + 1.99004745483398 * c1 - 0.99007225036621 * c2; b2 = b1; b1 = s; c2 = c1; c1 = y; e[i / 4800] += y * y / 4800; } }
    std::vector<double> four; for (size_t i = 0; i + 4 <= e.size(); ++i) four.push_back ((e[i] + e[i + 1] + e[i + 2] + e[i + 3]) / 4); const auto mean = [&] (double gate) { double s = 0; int n = 0; for (double v : four) if (v > gate) { s += v; ++n; } return n ? s / n : 1e-12; }; return -0.691 + 10 * std::log10 (mean (0.1 * mean (1e-7)));
}
// chaos never plays a tune the same way twice: how loud each such sound is over many takes, each nudged by a millionth
static void takes (int part, int of, const std::string& name, double pull)
{
    for (int i = 0; i < (int) presets().size(); ++i) if (Rig one (i); one.v[BoardP] == 4 && (name.empty() || name == presets()[(size_t) i].name)) { std::string s; for (int k = part; k < 24; k += of) { Rig q (i); q.v[Cutoff] *= 1.f + 1e-5f * (float) k; if (pull >= 0) q.v[Shape] = (float) pull; q.play (presets()[(size_t) i].phrase, 16); char t[20]; std::snprintf (t, sizeof t, " %.1f", loudness (q.l, q.r)); s += t; } std::printf ("TAKES %s|%s\n", presets()[(size_t) i].name, s.c_str()); }
}

static void levels (int part, int of)
{
    for (int i = part; i < (int) presets().size(); i += of)
    {
        Rig q (i); const auto t = std::chrono::steady_clock::now(); q.play (presets()[(size_t) i].phrase, 16); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 8 * 100, loud = loudness (q.l, q.r); double top = 0, mid = 0, side = 0, hiss = 0, all = 1e-12; size_t hot = 0; bool fine = q.problem.empty(); for (size_t k = 1; k < q.l.size(); ++k) { fine = fine && std::isfinite (q.l[k]); top = std::max ({ top, (double) std::abs (q.l[k]), (double) std::abs (q.r[k]) }); hot += std::abs (q.l[k]) > 0.8f; mid += std::pow (q.l[k] + q.r[k], 2); side += std::pow (q.l[k] - q.r[k], 2); hiss += std::pow (q.l[k] - q.l[k - 1], 2); all += q.l[k] * q.l[k]; }
        double when = 0; { float m = 0; for (size_t k = 0; k < q.l.size(); ++k) if (std::abs (q.l[k]) > m) { m = std::abs (q.l[k]); when = (double) k / 48000; } } q.clear(); q.run (14); const double after = q.rms (13, 14); check (fine && std::abs (loud + 18) < 1.5 && q.e.seen.smoke.load() == 0 && after < -70 && hot < q.l.size() / 200, "%-24s %6.1f LUFS  peak %5.1f dB at %.2f s  limited %.2f%%  brightness %5.0f Hz  sides %4.0f dB  left after 14 s %5.0f dB  %4.1f%% cpu%s", presets()[(size_t) i].name, loud, 20 * std::log10 (top + 1e-9), when, 100.0 * (double) hot / (8 * 48000), std::sqrt (hiss / all) * 48000 / 6.2832, 10 * std::log10 (side / mid + 1e-9), after, cpu, q.e.seen.smoke.load() ? "  SMOKE" : ""); std::printf ("LEVEL %d %.1f\n", i, std::clamp (q.v[Volume] - 18 - loud, -24.0, 18.0));
    }
}

static void cost (int part, int of, const std::string& only)      // what a sound asks of the computer at its worst: single keys from low to high, and eight at once
{
    for (int i = part; i < (int) presets().size(); i += of)
    {
        if (! only.empty() && std::string (presets()[(size_t) i].name).find (only) == std::string::npos) continue; const auto* name = presets()[(size_t) i].name; double dear = 0; float most = 0; int where = 0; const auto look = [&] (std::vector<int> keys) { Rig q (i); q.e.alone = true; for (int k : keys) q.e.noteOn (k, 0.9f); double t2 = 0; float r2 = 0; for (int k = 0; k < 10; ++k) { const auto t = std::chrono::steady_clock::now(); q.run (0.2); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 0.2; t2 = std::max (t2, s); r2 = std::max (r2, q.e.seen.rounds.load()); } if (! only.empty()) std::printf ("      %-22s %zu from %3d: worst %5.1f%% of one core, %.1f rounds a step\n", name, keys.size(), keys[0], t2 * 100, r2); if (r2 > most) { most = r2; where = keys[0]; } dear = std::max (dear, t2); };
        for (int k = 24; k <= 108; k += 12) look ({ k }); look ({ 36, 43, 48, 52, 55, 60, 64, 67 }); look ({ 60, 64, 67, 71, 74, 79, 83, 88 }); check (most < 6, "%-22s at its worst %5.1f%% of one core, %4.1f rounds a step (key %d)", name, dear * 100, most, where);
    }
}

static void hiss()      // noise at full must not choke any circuit, and what one hears of it is as even as it should be
{
    for (int b = 0; b < kBoards; ++b) { Rig q (with ({ { BoardP, b }, { NoiseP, 1 }, { LevelA, 0 }, { LevelB, 0 }, { Cutoff, 4000 }, { Res, 0.5 }, { SustainA, 1 } })); q.e.noteOn (60, 0.8f); float most = 0; for (int i = 0; i < 10; ++i) { q.run (0.1); most = std::max (most, q.e.seen.rounds.load()); } check (most < (b == kOwn ? 7 : 4.5f), "%-20s full of hiss: %.1f rounds a step", read (deckText (b)).title.c_str(), most); }
    for (double rate : { 44100.0, 48000.0, 96000.0 }) { Rig q (with ({ { BoardP, kOwn }, { NoiseP, 0.4 }, { LevelA, 0 }, { LevelB, 0 }, { Cutoff, 18000 }, { Drive, 0 }, { Res, 0 }, { SustainA, 1 } }), "", rate); q.e.noteOn (60, 0.8f); q.run (0.2); q.clear(); q.run (2); const auto band = [&] (double from, double to) { double p = 0; int n = 0; for (double f = from; f < to; f *= 1.03, ++n) p += std::pow (tone (q.l, f, rate, 0, q.l.size()), 2); return 10 * std::log10 (p / n); }; const double low = band (300, 900); std::printf ("      at %.0f Hz: 0.3 to 0.9 kHz %.1f dB, 3 to 6 kHz %+.1f, 10 to 15 kHz %+.1f\n", rate, low, band (3000, 6000) - low, band (10000, 15000) - low); }
}

static void rest()      // every circuit, in every corner of its knobs: it comes to rest somewhere sensible, and the first steps from there are solved
{
    std::vector<std::pair<std::string, std::string>> all; for (int b = 0; b < kBoards; ++b) all.push_back ({ aboutBoard (b).name, deckText (b) }); for (int i = 0; i < (int) presets().size(); ++i) if ((int) valuesOf (i)[BoardP] == kOwn) all.push_back ({ presets()[(size_t) i].name, ownText (presets()[(size_t) i].deck) }); for (int p = 1; p < kPedals; ++p) all.push_back ({ "pedal " + std::to_string (p), pedalText (p) });
    for (const auto& [name, text] : all)
    {
        const auto k = std::make_shared<const Circuit> (read (text)); const auto t = tune (text); const double step = k->deck.clock > 0 ? std::min (k->deck.longest, 130.8 / 96000 / k->deck.clock) : 1.0 / 96000; double worst = 0, tail = 0; int stuck = 0, tried = 0; std::string where;
        for (int c = 0; c < 48; ++c)
        {
            Batch b (k, 0); V vars[kVars], sig[kSigs]; for (auto& x : vars) x = 0.0; for (auto& x : sig) x = 0.0; vars[vRes] = c & 1; vars[vDrive] = (c >> 1) & 1; vars[vCut] = (c >> 2) & 1; vars[vShape] = (c >> 3) % 3 * 0.5; vars[vAmount] = c & 1; vars[vTone] = (c >> 1) & 1; const bool lit = c >= 24; for (int l = 0; l < 4; ++l) sig[sCut].set (l, t.works ? t.amps (lit ? 60.0 * std::pow (6.0, l) : 1000.0) : 1e-5);
            sig[sOne] = sig[sSupply] = 1.0; sig[sAmp] = lit ? 0.5 : 0.0; b.setStep (step); b.refresh (vars, World {}, nullptr); b.settle (sig); ++tried; double most = 0; for (size_t i = 1; i < k->deck.nodes.size(); ++i) most = std::max (most, largest (vabs (b.node ((int) i)))); if (! (most <= 1e6)) most = 1e9; if (most > worst) { worst = most; where = "corner " + std::to_string (c); }
            const int had = b.troubled; for (int i = 0; i < 200; ++i) b.step (sig); stuck += b.troubled - had; const double y = largest (vabs (b.out())); tail = std::max (tail, std::isfinite (y) ? y : 1e9);
        }
        check (worst < 1300 && stuck == 0 && tail < 500, "%-18s rests in all %d corners, nothing above %.0f V%s%s, %d steps unsolved after it", name.c_str(), tried, worst, worst < 1300 ? "" : " at ", worst < 1300 ? "" : where.c_str(), stuck);
    }
}
int main (int argc, char** argv)
{
    noTinyNumbers(); std::vector<std::string> want (argv + 1, argv + argc); const auto has = [&] (const char* w) { return want.empty() || std::find (want.begin(), want.end(), w) != want.end(); };
    if (! want.empty() && want[0] == "levels") { levels (want.size() > 1 ? std::stoi (want[1]) : 0, want.size() > 2 ? std::stoi (want[2]) : 1); return fails ? 1 : 0; }
    if (want.size() > 2 && want[0] == "vary")      // vary <sound> <key> [<knob> <value>]...: every fifth of a second of one note
    {
        static const std::vector<std::string> ids {
#define X(e, id, name, a, b, d, m, k, c) id,
            DB_PARAMS
#undef X
        };
        for (size_t go = 3; go <= want.size(); go += 2) { int i = 0; while (std::string (presets()[(size_t) i].name).find (want[1]) == std::string::npos) ++i; Values v = valuesOf (i); std::string what = "as it is"; if (go > 3) { const auto& id = want[go - 2]; for (size_t p = 0; p < ids.size(); ++p) if (ids[p] == id) { v[p] = std::stof (want[go - 1]); what = id + " " + want[go - 1]; } } Rig q (v, presets()[(size_t) i].solder, 48000, i); q.e.alone = true; q.e.noteOn (std::stoi (want[2]), 0.9f); std::printf ("%-18s", what.c_str()); for (int k = 0; k < 12; ++k) { const auto t = std::chrono::steady_clock::now(); q.run (0.2); std::printf (" %5.1f", std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() * 500); } std::printf ("   %.2f rounds a step\n", q.e.seen.rounds.load()); }
        return 0;
    }
    if (! want.empty() && want[0] == "cost") { cost (want.size() > 1 ? std::stoi (want[1]) : 0, want.size() > 2 ? std::stoi (want[2]) : 1, want.size() > 3 ? want[3] : ""); std::printf (fails == 0 ? "All good\n" : "%d failed\n", fails); return fails ? 1 : 0; }
    if (! want.empty() && want[0] == "takes") { takes (want.size() > 1 ? std::stoi (want[1]) : 0, want.size() > 2 ? std::stoi (want[2]) : 1, want.size() > 3 ? want[3] : "", want.size() > 4 ? std::stod (want[4]) : -1); return 0; }
    if (want.size() > 1 && want[0] == "demo") { const int part = want.size() > 2 ? std::stoi (want[2]) : 0, of = want.size() > 3 ? std::stoi (want[3]) : 1; for (int i = part; i < (int) presets().size(); i += of) { Rig q (i); q.play (presets()[(size_t) i].phrase, 16); q.run (2.5); char name[300]; std::snprintf (name, sizeof name, "%s/%02d %s.wav", want[1].c_str(), i + 1, presets()[(size_t) i].name); writeWav (name, q.l, q.r, 48000); } return 0; }
    if (has ("sums")) sums(); if (has ("tuning")) tuning(); if (has ("clean")) clean(); if (has ("bends")) bends(); if (has ("rest")) rest(); if (has ("boxes")) boxes(); if (has ("hiss")) hiss(); if (has ("wild")) wild(); if (has ("speed")) speed();
    std::printf (fails == 0 ? "All good\n" : "%d failed\n", fails); return fails == 0 ? 0 : 1;
}
