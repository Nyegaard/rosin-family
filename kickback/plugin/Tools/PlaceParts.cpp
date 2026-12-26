// SPDX-License-Identifier: AGPL-3.0-or-later
// Where the parts of a circuit go on the bench: tries a great many places and keeps what makes the wires short and nothing overlap.
// PlaceParts <seconds each> <deck.cir>...  writes what belongs in places.txt
#include "../../../spice/Deck.h"
#include "../Source/Copper.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
using namespace spice;
struct P { double x = 0, y = 0; };
static P turned (P p, int t) { if (t & 4) p.x = -p.x; for (int i = 0; i < (t & 3); ++i) p = { -p.y, p.x }; return p; }
static std::vector<P> pinsOf (const Part& p)      // as Bench.cpp has them
{
    if (p.kind == 'Q' || p.kind == 'J' || p.kind == 'M') return { { 0, -3 }, { -3, 0 }, { 0, 3 } }; if (p.kind == 'U') return { { 5, 0 }, { -5, -1.5 }, { -5, 1.5 }, { 0, -3.6 }, { 0, 3.6 } }; if (p.kind == 'O') return { { 5, 0 }, { -5, -1.5 }, { -5, 1.5 }, { 1.5, 3.6 }, { -1.5, 3.6 }, { 0, -3.6 } };
    if (p.n.size() >= 4) return { { 5, -1.5 }, { 5, 1.5 }, { -5, -1.5 }, { -5, 1.5 } }; if (p.kind == 'V' && p.n[1] == 0) return { { 2.4, 0 } }; return { { -4, 0 }, { 4, 0 } };
}
static int potOf (const Part& p) { if (p.kind != 'R') return -1; int var = -1; for (const auto& s : p.value.code) if (s.op == Expr::Knob) { if (var >= 0 && var != s.var) return -1; var = s.var; } return var; }
struct Item { std::string name; std::vector<int> nets; std::vector<P> pins; double w = 0, h = 0; bool two = false, jack = false; double x = 0, y = 0; int turn = 0; };
struct Board
{
    std::vector<Item> items; std::vector<std::vector<std::pair<int, int>>> nets; std::vector<char> rail; std::vector<double> length, clash; double W = 113, H = 56;
    P at (const Item& it, size_t k) const { const auto p = turned (it.pins[k], it.turn); return { it.x + p.x, it.y + p.y }; }
    double net (int n) const      // all of them joined the shortest way, along the sheet's edges
    {
        const auto& v = nets[(size_t) n]; if (v.size() < 2 || rail[(size_t) n]) return 0; std::vector<P> p; for (auto [i, k] : v) p.push_back (at (items[(size_t) i], (size_t) k)); std::vector<double> d (p.size(), 1e9); std::vector<char> in (p.size(), 0); d[0] = 0; double s = 0;
        for (size_t left = p.size(); left > 0; --left) { size_t b = 0; double best = 1e18; for (size_t i = 0; i < p.size(); ++i) if (! in[i] && d[i] < best) { best = d[i]; b = i; } in[b] = 1; s += best + 0.012 * best * best; for (size_t i = 0; i < p.size(); ++i) if (! in[i]) d[i] = std::min (d[i], std::abs (p[i].x - p[b].x) + std::abs (p[i].y - p[b].y)); } return s;
    }
    static double over (double a, double b, double wa, double wb) { return std::max (0.0, (wa + wb) / 2 - std::abs (a - b)); }
    double hits (int i, int j) const      // bodies, and the room their legs need
    {
        const auto &a = items[(size_t) i], &b = items[(size_t) j]; const bool ua = a.turn & 1, ub = b.turn & 1; const double wa = ua ? a.h : a.w, ha = ua ? a.w : a.h, wb = ub ? b.h : b.w, hb = ub ? b.w : b.h; const double x = over (a.x, b.x, wa, wb), y = over (a.y, b.y, ha, hb); return x > 0 && y > 0 ? 6 + 5 * std::min (x, y) + x * y : 0;
    }
    double edge (int i) const { const auto& a = items[(size_t) i]; const bool u = a.turn & 1; const double hw = (u ? a.h : a.w) / 2, hh = (u ? a.w : a.h) / 2, l = 1.6; double s = 0; for (double d : { l + hw - a.x, a.x + hw - (W - l), l + hh - a.y, a.y + hh - (H - l) }) if (d > 0) s += 25 * d; if (a.jack) s += 0.5 * a.x; if (a.name.rfind ("RV", 0) == 0 || a.name.rfind ("rv", 0) == 0) s += 0.10 * (H - a.y); return s; }
    double around (int i) const { double s = edge (i); for (int j = 0; j < (int) items.size(); ++j) if (j != i) s += hits (i, j); return s; }
    std::vector<int> netsOf (int i, int j = -1) const { std::vector<int> v; for (int q : { i, j }) if (q >= 0) for (int n : items[(size_t) q].nets) if (! rail[(size_t) n] && std::find (v.begin(), v.end(), n) == v.end()) v.push_back (n); return v; }
};

int main (int argc, char** argv)
{
    const double seconds = argc > 1 ? std::atof (argv[1]) : 5;
    for (int f = 2; f < argc; ++f)
    {
        std::ifstream in (argv[f]); std::stringstream s; s << in.rdbuf(); auto deck = read (s.str()); if (! deck.errors.empty()) { std::printf ("%s: %s\n", argv[f], deck.errors[0].text.c_str()); return 1; }
        std::string id = argv[f]; id = id.substr (id.find_last_of ("/\\") + 1); id = id.substr (0, id.find ('.')); Board b; const double z = kb::sheetFor ((int) deck.parts.size()); b.W = 848 * z / 7.5; b.H = 420 * z / 7.5; const size_t N = deck.nodes.size(); b.nets.resize (N); b.rail.assign (N, 0); b.rail[0] = 1;
        for (const auto& p : deck.parts) if (p.kind == 'V' && p.n.size() > 1 && p.n[1] == 0 && p.sig == sSupply) b.rail[(size_t) p.n[0]] = 1; std::vector<char> done (deck.parts.size(), 0);
        for (size_t i = 0; i < deck.parts.size(); ++i)
        {
            const auto& p = deck.parts[i]; if (done[i]) continue; bool dull = true; for (int n : p.n) dull = dull && b.rail[(size_t) n]; if (dull && ! (p.kind == 'V' && p.sig != sSupply)) continue; Item it; it.name = p.name; it.nets = p.n; it.pins = pinsOf (p); it.two = p.n.size() == 2; it.jack = p.kind == 'V' && p.n[1] == 0;
            const bool chip = p.kind == 'U' || p.kind == 'O' || p.n.size() >= 4; it.w = it.jack ? 7.5 : it.two ? 10.4 : chip ? 13 : 8.4; it.h = it.jack ? 6.5 : it.two ? 4.3 : chip ? 9.4 : 8.4;
            if (const int v = potOf (p); v >= 0)
            {
                it.w = 10.4; it.h = 10.6; for (size_t j = i + 1; j < deck.parts.size(); ++j) { const auto& q = deck.parts[j]; if (potOf (q) != v) continue; int joint = -1; for (int a : p.n) for (int c : q.n) if (a == c && a != 0) joint = a; if (joint < 0) for (int a : p.n) for (int c : q.n) if (a == c) joint = a; if (joint < 0) continue; const int e0 = p.n[0] == joint ? p.n[1] : p.n[0], e1 = q.n[0] == joint ? q.n[1] : q.n[0]; it.nets = { e0, e1, joint }; it.pins = { { -4, 0 }, { 4, 0 }, { 0, 4 } }; done[j] = 1; break; }
            }
            it.nets.resize (std::min (it.nets.size(), it.pins.size())); for (size_t k = 0; k < it.nets.size(); ++k) b.nets[(size_t) it.nets[k]].push_back ({ (int) b.items.size(), (int) k }); b.items.push_back (std::move (it));
        }
        const int M = (int) b.items.size(); Board best = b; double bestCost = 1e18; std::mt19937 dice (808 + (unsigned) f); const auto roll = [&] { return std::uniform_real_distribution<double> (0, 1) (dice); };
        for (auto& it : b.items) { it.x = 8 + roll() * (b.W - 16); it.y = 8 + roll() * (b.H - 16); it.turn = (int) (roll() * 8); } b.length.assign (N, 0); double cost = 0; const auto all = [&] { double c = 0; for (size_t n = 0; n < N; ++n) c += b.length[n] = b.net ((int) n); for (int i = 0; i < M; ++i) { c += b.edge (i); for (int j = 0; j < i; ++j) c += b.hits (i, j); } return c; }; cost = all();
        const auto t0 = std::chrono::steady_clock::now(); double T = 60, press = 1; long tries = 0; for (;;)
        {
            if ((++tries & 255) == 0) { const double t = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds; if (t >= 1) break; T = 60 * std::pow (0.04 / 60, t); if ((tries & 0xffff) == 0) cost = all(); } (void) press;
            const int i = (int) (roll() * M) % M; auto& a = b.items[(size_t) i]; const auto was = a; const double kind = roll();
            if (kind < 0.12 && M > 1)      // two change places
            {
                int j = (int) (roll() * M) % M; if (j == i) continue; auto& c = b.items[(size_t) j]; const auto wasC = c; const auto ns = b.netsOf (i, j); double before = b.around (i) + b.around (j) - b.hits (i, j); for (int n : ns) before += b.length[(size_t) n]; std::swap (a.x, c.x); std::swap (a.y, c.y); double after = b.around (i) + b.around (j) - b.hits (i, j); std::vector<double> l; for (int n : ns) { l.push_back (b.net (n)); after += l.back(); }
                if (after <= before || roll() < std::exp ((before - after) / T)) { cost += after - before; for (size_t q = 0; q < ns.size(); ++q) b.length[(size_t) ns[q]] = l[q]; } else { a = was; c = wasC; } continue;
            }
            const auto ns = b.netsOf (i); double before = b.around (i); for (int n : ns) before += b.length[(size_t) n]; const double reach = 1 + 45 * std::sqrt (T / 60);
            if (kind < 0.35) a.turn = (int) (roll() * 8); else if (kind < 0.55 && ! ns.empty()) { const auto& v = b.nets[(size_t) ns[(size_t) (roll() * (double) ns.size()) % ns.size()]]; const auto [j, k] = v[(size_t) (roll() * (double) v.size()) % v.size()]; if (j == i) continue; const auto p = b.at (b.items[(size_t) j], (size_t) k); a.x = p.x + (roll() - 0.5) * 16; a.y = p.y + (roll() - 0.5) * 16; } else { a.x += (roll() - 0.5) * 2 * reach; a.y += (roll() - 0.5) * 2 * reach; }
            a.x = std::round (std::clamp (a.x, 3.0, b.W - 3) * 2) / 2; a.y = std::round (std::clamp (a.y, 3.0, b.H - 3) * 2) / 2; double after = b.around (i); std::vector<double> l; for (int n : ns) { l.push_back (b.net (n)); after += l.back(); }
            if (after <= before || roll() < std::exp ((before - after) / T)) { cost += after - before; for (size_t q = 0; q < ns.size(); ++q) b.length[(size_t) ns[q]] = l[q]; if (cost < bestCost - 1e-6 && T < 3) { bestCost = cost; best = b; } } else a = was;
        }
        int clashes = 0; double wire = 0; for (int i = 0; i < M; ++i) for (int j = 0; j < i; ++j) clashes += best.hits (i, j) > 0; for (size_t n = 0; n < N; ++n) wire += best.net ((int) n);
        std::printf ("\n[%s]\n", id.c_str()); for (const auto& it : best.items) { std::string n = it.name; for (auto& c : n) c = (char) std::tolower ((unsigned char) c); std::printf ("%s %g %g %d\n", n.c_str(), it.x, it.y, it.turn); } std::fprintf (stderr, "%s: %d things on %.0f by %.0f, wire %.0f, %d too close, %ld tries\n", id.c_str(), M, best.W, best.H, wire, clashes, tries);
    }
    return 0;
}
