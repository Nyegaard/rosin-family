// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Board.h"
#include <algorithm>
#include <cstring>
#include <set>

namespace spice
{
// a value with knobs in it, for four voices at once. It is here and not in Deck.cpp because that file has to run on any computer
V Expr::eval (const V* vars) const
{
    V s[24]; int n = 0;
    for (const auto& c : code)
    {
        switch (c.op)
        {
            case Num:  s[n++] = c.x; break;
            case Knob: s[n++] = vars[c.var]; break;
            case Add:  --n; s[n - 1] = s[n - 1] + s[n]; break;
            case Sub:  --n; s[n - 1] = s[n - 1] - s[n]; break;
            case Mul:  --n; s[n - 1] = s[n - 1] * s[n]; break;
            case Div:  --n; s[n - 1] = s[n - 1] / sel (lt (vabs (s[n]), 1e-30), 1e-30, s[n]); break;
            case Pow:  --n; s[n - 1] = sel (gt (s[n - 1], 0.0), vpow (s[n - 1], s[n]), 0.0); break;
            case Min:  --n; s[n - 1] = vmin (s[n - 1], s[n]); break;
            case Max:  --n; s[n - 1] = vmax (s[n - 1], s[n]); break;
            case Neg:  s[n - 1] = -s[n - 1]; break;
            case Exp:  s[n - 1] = vexp (s[n - 1]); break;
            case Ln:   s[n - 1] = vlog (s[n - 1]); break;
            case Sqrt: s[n - 1] = vsqrt (vmax (s[n - 1], 0.0)); break;
            case Abs:  s[n - 1] = vabs (s[n - 1]); break;
        }
    }
    return n > 0 ? s[0] : V (0.0);
}
double Expr::at (const V* vars) const { return eval (vars)[0]; }

static constexpr double kGmin = 1e-12, kStiff = 10.0;       // SPICE's own smallest conductance; and what stands for "no resistance" between two free nodes

// ================================================================== the circuit
Circuit::Circuit (Deck d) : deck (std::move (d)) { if (ok()) arrange(); }

// how many of its nodes a part pulls at. An amplifier only looks at a supply it doesn't share a current with
static size_t touching (const Part& p) { return p.kind == 'U' ? 3 : p.kind == 'O' ? 5 : p.kind == 'N' ? 4 : p.kind == 'S' ? 2 : p.n.size(); }
Pins Circuit::pins (const Part& p) const
{
    Pins q; q.n = (int) std::min<size_t> (5, p.n.size());
    for (int i = 0; i < q.n; ++i) { q.slot[i] = slot[(size_t) p.n[(size_t) i]]; q.row[i] = q.slot[i] >= known ? q.slot[i] - known : -1; }
    for (int i = 0; i < q.n; ++i) for (int j = 0; j < q.n; ++j) q.pos[i][j] = q.row[i] >= 0 && q.row[j] >= 0 ? where (q.row[i], q.row[j]) : -1;
    return q;
}

void Circuit::arrange()
{
    const int nodes = (int) deck.nodes.size(); slot.assign ((size_t) nodes, -1); slot[0] = 0;
    // a source from ground gives its node a voltage: nothing to solve there
    std::vector<char> tied (deck.parts.size(), 0);
    for (size_t i = 0; i < deck.parts.size(); ++i)
    {
        const auto& p = deck.parts[i]; knobs |= p.value.uses; if (p.bend > 0) knobs |= 1u << (vBend1 + p.bend - 1);
        if (p.kind != 'V') continue; const int a = p.n[0], b = p.n[1]; const int far = b == 0 ? a : a == 0 ? b : 0;
        if (far != 0 && slot[(size_t) far] < 0) { slot[(size_t) far] = known++; tied[i] = 1; sources.push_back ({ (int) i, slot[(size_t) far] }); }
    }
    // which of the rest touch something bent
    std::vector<char> bent ((size_t) nodes, 0);
    const auto flips = [&] (const Part& p) { for (const auto& f : deck.flips) if (p.kind == 'U' && lower (f) == lower (p.name)) return true; return false; };      // what a comparator says is settled before the step, so within it nothing about it is bent
    for (const auto& p : deck.parts) { const bool curved = ! flips (p) && (p.kind == 'D' || p.kind == 'Q' || p.kind == 'J' || p.kind == 'M' || p.kind == 'T' || p.kind == 'U' || p.kind == 'O' || p.kind == 'N' || p.kind == 'H' || p.kind == 'S' || (p.kind == 'E' && p.lim > 0) || (p.kind == 'G' && p.lim > 0)); if (curved) for (size_t k = 0; k < touching (p); ++k) bent[(size_t) p.n[k]] = 1; }

    // who is whose neighbour
    std::vector<std::set<int>> next ((size_t) nodes);
    const auto join = [&] (int a, int b) { if (a != b && slot[(size_t) a] < 0 && slot[(size_t) b] < 0) { next[(size_t) a].insert (b); next[(size_t) b].insert (a); } };
    for (const auto& p : deck.parts) { const size_t m = touching (p); if (p.kind == 'H') { join (p.n[0], p.n[1]); join (p.n[2], p.n[3]); } else if (p.kind != 'I' && ! flips (p)) for (size_t i = 0; i < m; ++i) for (size_t j = i + 1; j < m; ++j) join (p.n[i], p.n[j]); }      // a lamp and the resistor it shines on share nothing but light

    // the order: straight nodes first, and always the one with the fewest neighbours left, so that little fills in
    std::vector<int> order; auto graph = next; std::vector<char> done ((size_t) nodes, 0);
    for (int pass = 0; pass < 2; ++pass)
        for (;;)
        {
            int best = -1; for (int i = 1; i < nodes; ++i) if (slot[(size_t) i] < 0 && ! done[(size_t) i] && (bent[(size_t) i] != 0) == (pass == 1) && (best < 0 || graph[(size_t) i].size() < graph[(size_t) best].size())) best = i;
            if (best < 0) break; if (pass == 0 && graph[(size_t) best].size() > 9) { bent[(size_t) best] = 1; continue; }      // the foot of a long line, that everything stands on: taken out beforehand, it would tie all of them to each other
            done[(size_t) best] = 1; order.push_back (best); if (pass == 0) ++straight;
            const auto near = graph[(size_t) best]; for (int a : near) { graph[(size_t) a].erase (best); for (int b : near) if (a != b) graph[(size_t) a].insert (b); }
        }
    unknown = (int) order.size(); slots = known + unknown; for (int i = 0; i < unknown; ++i) slot[(size_t) order[(size_t) i]] = known + i;
    nodeOf.assign ((size_t) slots, 0); for (int i = 0; i < nodes; ++i) nodeOf[(size_t) slot[(size_t) i]] = i;

    // the matrix with everything that will ever be in it
    const int N = unknown; std::vector<char> there ((size_t) (N * N), 0); const auto at = [&] (int r, int k) -> char& { return there[(size_t) (r * N + k)]; };
    for (int i = 0; i < N; ++i) at (i, i) = 1;
    for (int a = 1; a < nodes; ++a) if (slot[(size_t) a] >= known) for (int b : next[(size_t) a]) at (slot[(size_t) a] - known, slot[(size_t) b] - known) = 1;
    for (int k = 0; k < N; ++k) for (int i = k + 1; i < N; ++i) if (at (i, k)) for (int j = k + 1; j < N; ++j) if (at (k, j)) at (i, j) = 1;
    table.assign ((size_t) (N * N), -1); nPos = 0;
    for (int part = 0; part < 2; ++part) for (int r = 0; r < N; ++r) for (int k = 0; k < N; ++k) if (at (r, k) && (r >= straight && k >= straight) == (part == 1)) table[(size_t) (r * N + k)] = nPos++;   // what the curves can change comes last
    for (int i = 0; i < N; ++i) diags.push_back (where (i, i));
    for (int k = 0; k < N; ++k)
    {
        Pivot p { where (k, k), (int) rows.size(), 0, (int) uppers.size(), 0 };
        for (int i = k + 1; i < N; ++i) if (at (i, k)) { Row r { where (i, k), i, (int) updates.size(), 0 }; for (int j = k + 1; j < N; ++j) if (at (k, j)) updates.push_back ({ (std::uint16_t) where (k, j), (std::uint16_t) where (i, j) }); r.count = (int) updates.size() - r.first; rows.push_back (r); }
        for (int j = k + 1; j < N; ++j) if (at (k, j)) uppers.push_back ({ (std::uint16_t) where (k, j), (std::uint16_t) j });
        p.count = (int) rows.size() - p.first; p.ucount = (int) uppers.size() - p.ufirst; pivots.push_back (p);
    }

    // what every straight part adds, and where
    const auto put = [&] (int r, int k, int val, double sign)      // r, k: voltage slots
    {
        if (r < known || k == 0) return; if (k < known) givens.push_back ({ r - known, k, val, sign }); else stamps.push_back ({ where (r - known, k - known), val, sign });
    };
    const auto between = [&] (int a, int b, int val) { put (a, a, val, 1); put (a, b, val, -1); put (b, b, val, 1); put (b, a, val, -1); };
    const auto row = [&] (int s) { return s >= known ? s - known : N; };       // N: thrown away
    // what is inside a transistor, from 20 pF: less than that can't be heard and costs as much as a real one
    const auto inside = [&] (int a, int b, double f) { if (f >= 2e-11 && a != b) { caps.push_back ({ -1, a, b, row (a), row (b), nVals, f }); between (a, b, nVals++); } };
    for (size_t i = 0; i < deck.parts.size(); ++i)
    {
        const auto& p = deck.parts[i]; const auto s = [&] (size_t k) { return slot[(size_t) p.n[k]]; }; const int a = s (0), b = s (1);
        const auto* m = p.model.empty() ? nullptr : deck.model (p.model);
        switch (p.kind)
        {
            case 'R': linears.push_back ({ 'R', (int) i, a, b, nVals, -1 }); between (a, b, nVals++); break;
            case 'C': caps.push_back ({ (int) i, a, b, row (a), row (b), nVals, 0 }); between (a, b, nVals++); break;
            case 'L': coils.push_back ({ (int) i, a, b, row (a), row (b), nVals }); between (a, b, nVals++); break;
            case 'V': if (! tied[i]) { currents.push_back ({ (int) i, row (a), row (b), nVals }); between (a, b, nVals++); } break;
            case 'I': currents.push_back ({ (int) i, row (a), row (b), -1 }); break;
            case 'E': { linears.push_back ({ 'E', (int) i, a, b, nVals, p.lim > 0 ? -1 : nVals + 1 }); between (a, b, nVals++); if (p.lim <= 0) { put (a, s (2), nVals, -1); put (a, s (3), nVals, 1); put (b, s (2), nVals, 1); put (b, s (3), nVals, -1); ++nVals; } break; }
            case 'G': if (p.lim <= 0) { linears.push_back ({ 'G', (int) i, a, b, nVals, -1 }); put (a, s (2), nVals, 1); put (a, s (3), nVals, -1); put (b, s (2), nVals, -1); put (b, s (3), nVals, 1); ++nVals; } break;
            case 'U': case 'N': linears.push_back ({ 'U', (int) i, a, 0, nVals, -1 }); between (a, 0, nVals++); break;
            case 'Q': inside (b, s (2), m->get ("CJE", 0)); inside (b, a, m->get ("CJC", 0)); break;
            case 'D': inside (a, b, m->get ("CJO", 0)); break;
            case 'J': case 'M': inside (b, s (2), m->get ("CGS", 0)); inside (b, a, m->get ("CGD", 0)); break;
            default: break;
        }
    }
}

// ================================================================== a batch of four
static std::uint64_t mix (std::uint64_t x) { x += 0x9e3779b97f4a7c15ull; x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull; x = (x ^ (x >> 27)) * 0x94d049bb133111ebull; return x ^ (x >> 31); }
static std::uint64_t name64 (const std::string& s) { std::uint64_t x = 1469598103934665603ull; for (char k : s) x = (x ^ (std::uint64_t) std::tolower ((unsigned char) k)) * 1099511628211ull; return x; }
static double bell (std::uint64_t seed) { const double a = ((double) (mix (seed) >> 11) + 1) / 9007199254740994.0, b = (double) (mix (seed ^ 0x5bd1e995u) >> 11) / 9007199254740992.0; return std::clamp (std::sqrt (-2 * std::log (a)) * std::cos (6.283185307179586 * b), -3.0, 3.0); }

Batch::Batch (std::shared_ptr<const Circuit> circ, int firstLane) : c (std::move (circ)), first (firstLane)
{
    close = c->deck.vntol; if (c->deck.clock > 0) most = 40;      // op-amps from rail to rail take a few more rounds, and a chaotic board forgives nothing
    const auto n = (size_t) c->slots; const V zero (0.0);
    v.assign (n, zero); before = v; rhs.assign ((size_t) c->unknown + 1, zero); rhs0 = rhs; W.assign ((size_t) c->nPos, zero); base = W; D.assign ((size_t) c->unknown, zero); vals.assign ((size_t) c->nVals, zero);
    cv.assign (c->caps.size(), zero); ci = cv; li.assign (c->coils.size(), zero); lv = li; amounts.assign (c->sources.size() + c->currents.size(), zero);
    z1.assign (c->deck.parts.size(), zero); z2 = to1 = to2 = go1 = go2 = z1; partValue = z1; scaleNow.assign (c->deck.parts.size(), 1.f); for (auto& x : varsNow) x = zero;
    for (size_t i = 0; i < c->deck.parts.size(); ++i)
    {
        const auto& p = c->deck.parts[i]; const auto pins = c->pins (p); const int id = (int) i;
        if (p.kind == 'D') { Diode d {}; d.p = pins; d.part = id; d.vd = zero; diodes.push_back (d); }
        else if (p.kind == 'Q') { Bjt q {}; q.p = pins; q.part = id; q.be = q.bc = zero; bjts.push_back (q); }
        else if (p.kind == 'J' || p.kind == 'M') { Fet f {}; f.p = pins; f.part = id; f.junction = p.kind == 'J'; f.gs = f.gd = zero; fets.push_back (f); }
        else if (p.kind == 'T') { Triode t {}; t.p = pins; t.part = id; t.pk = t.gk = zero; triodes.push_back (t); }
        else if (p.kind == 'U') { Opamp u {}; u.p = pins; u.part = id; u.x = u.d0 = u.d1 = u.d = zero; for (const auto& f : c->deck.flips) u.flips = u.flips || lower (f) == lower (p.name); opamps.push_back (u); most = std::max (most, 30); }
        else if (p.kind == 'O') { Ota o {}; o.p = pins; o.part = id; o.top = c->slot[(size_t) p.n[5]]; o.d = o.b = o.y = o.near = zero; o.hi = 1.0; o.lo = -1.0; otas.push_back (o); most = std::max (most, 30); }
        else if (p.kind == 'N') { Norton o {}; o.p = pins; o.part = id; o.top = c->slot[(size_t) p.n[4]]; o.x = o.vp = o.vn = zero; nortons.push_back (o); most = std::max (most, 30); }
        else if (p.kind == 'H') { Cell o {}; o.p = pins; o.part = id; o.vd = o.lit = zero; o.g = 1e-7; cells.push_back (o); }
        else if (p.kind == 'S') { Contact o {}; o.p = pins; o.part = id; o.on = 1 / p.ro; o.g = zero; contacts.push_back (o); }
        else if ((p.kind == 'E' || p.kind == 'G') && p.lim > 0) { Limited l {}; l.p = pins; l.part = id; l.lim = p.lim; l.go = p.kind == 'E' ? 1 / p.ro : -1; l.d = zero; limits.push_back (l); }
    }
}

// what temperature and chance make of the numbers in the models
void Batch::devices (const World& w)
{
    const double T = 273.15 + w.celsius, Tn = 300.15, r = T / Tn, vt = 8.617333262e-5 * T, tol = 3 * w.tolerance;
    const auto off = [&] (const std::vector<V>& z, int part, double sigma) { return vexp (z[(size_t) part] * (sigma * tol)); };
    const auto isAt = [&] (const Model& m, double other, double n) { return m.get ("IS", other) * std::pow (r, m.get ("XTI", 3) / n) * std::exp ((r - 1) * m.get ("EG", 1.11) / (n * vt)); };
    for (auto& d : diodes) { const auto& p = c->deck.parts[(size_t) d.part]; const auto& m = *c->deck.model (p.model); const double n = m.get ("N", 1); const V strength = p.bend > 0 ? varsNow[vBend1 + p.bend - 1] * varsNow[vBend1 + p.bend - 1] : V (1.0); d.is = off (z1, d.part, 0.15) * isAt (m, 1e-14, n) * vmax (strength, 1e-12) * (double) scaleNow[(size_t) d.part]; d.vt = n * vt; d.a = 1 / (n * vt); d.crit = d.vt * vlog (d.vt / (d.is * 1.41421356)); d.bv = m.get ("BV", 0); d.nbv = m.get ("NBV", 1) * vt; }
    for (auto& q : bjts) { const auto& p = c->deck.parts[(size_t) q.part]; const auto& m = *c->deck.model (p.model); const double n = m.get ("NF", 1); q.s = m.type == "PNP" ? -1 : 1; q.is = off (z1, q.part, 0.15) * isAt (m, 1e-16, n) * (double) scaleNow[(size_t) q.part]; q.vt = n * vt; q.a = 1 / (n * vt); q.crit = q.vt * vlog (q.vt / (q.is * 1.41421356)); q.ibf = 1 / (off (z2, q.part, 0.2) * m.get ("BF", 100) * std::pow (r, m.get ("XTB", 1.5))); q.ibr = 1 / std::max (0.01, m.get ("BR", 1)); const double va = m.get ("VAF", 0); q.ivaf = va > 0 ? 1 / va : 0; }
    for (auto& f : fets) { const auto& p = c->deck.parts[(size_t) f.part]; const auto& m = *c->deck.model (p.model); f.s = m.type == "PJF" || m.type == "PMOS" ? -1 : 1; const double vto = m.get ("VTO", f.junction ? -2 : 1); f.vto = off (z1, f.part, 0.06 * m.get ("SPREAD", 1)) * (f.junction ? -std::abs (vto) : (m.type == "PMOS" ? -vto : vto)); f.beta = off (z2, f.part, 0.1) * (f.junction ? m.get ("BETA", 1e-4) : 0.5 * m.get ("KP", 2e-5) * m.get ("W", 1) / m.get ("L", 1)) * std::pow (r, -1.5) * (double) scaleNow[(size_t) f.part]; f.lambda = m.get ("LAMBDA", 0); f.is = isAt (m, 1e-14, 1); f.vt = vt; f.a = 1 / vt; f.crit = f.vt * vlog (f.vt / (f.is * 1.41421356)); }
    for (auto& t : triodes) { const auto& m = *c->deck.model (c->deck.parts[(size_t) t.part].model); t.mu = off (z1, t.part, 0.04) * m.get ("MU", 100); t.kg = off (z2, t.part, 0.08) * m.get ("KG1", 1060) / (double) scaleNow[(size_t) t.part]; t.ex = m.get ("EX", 1.4); t.kp = m.get ("KP", 600); t.kvb = m.get ("KVB", 300); t.rgi = 1 / m.get ("RGI", 2000); t.mu1 = 1.0 / t.mu; t.kg2 = 2.0 / t.kg; t.kp1 = 1.0 / t.kp; }
    for (auto& u : opamps) { const auto& m = *c->deck.model (c->deck.parts[(size_t) u.part].model); u.w = 6.283185307 * m.get ("GBW", 3e6); u.go = 1 / m.get ("RO", 100); u.head = m.get ("HEAD", 1.5); u.slew = m.get ("SLEW", 0); }
    for (auto& o : cells) { const auto& m = *c->deck.model (c->deck.parts[(size_t) o.part].model); const double n = m.get ("N", 2); o.vt = n * vt; o.a = 1 / o.vt; o.is = off (z1, o.part, 0.15) * isAt (m, 1e-17, n); o.crit = o.vt * vlog (o.vt / (o.is * 1.41421356)); o.slope = m.get ("SLOPE", 0.8); o.per = 1.0 / (off (z2, o.part, 0.1) * (m.get ("R1", 3e4) * (double) scaleNow[(size_t) o.part])); o.dark = 1 / m.get ("DARK", 1e7); o.rise = m.get ("RISE", 2.5e-3); o.fall = m.get ("FALL", 1e-2); }
    // an input pair is never quite even: a millivolt or so, and a few per cent between what goes into the bias pin and what comes out
    for (auto& o : otas) { const auto& m = *c->deck.model (c->deck.parts[(size_t) o.part].model); const double n = m.get ("N", 2); o.head = m.get ("HEAD", 0.5); o.vt = n * vt; o.a = 1 / o.vt; o.k = 0.5 / vt; o.is = isAt (m, 6e-15, 1); o.off = z1[(size_t) o.part] * (4e-4 * tol); o.ratio = off (z2, o.part, 0.02) * (double) scaleNow[(size_t) o.part]; o.crit = o.vt * vlog (o.vt / (o.is * 1.41421356)); }
    for (auto& o : nortons) { const auto& m = *c->deck.model (c->deck.parts[(size_t) o.part].model); o.head = m.get ("HEAD", 0.8); o.low = m.get ("LOW", 0.1); o.go = 1 / m.get ("RO", 100); o.bf = m.get ("BF", 80); o.iq = m.get ("IQ", 2e-6); o.c = m.get ("C", 4e-12) / (double) scaleNow[(size_t) o.part]; o.vt = vt; o.a = 1 / vt; o.leak = o.iq / vt / m.get ("GAIN", 2800); o.is = off (z1, o.part, 0.15) * isAt (m, 1e-14, 1); o.ratio = off (z2, o.part, 0.02); o.crit = vt * vlog (vt / (o.is * 1.41421356)); }
}

void Batch::setStep (V seconds) { if (bits (gt (vabs (seconds - h), h * 1e-9)) != 0) { h = seconds; newStep = true; } }

void Batch::refresh (const V* vars, const World& world, const std::atomic<float>* scales)
{
    bool any = fresh, dev = fresh || ! (world == worldNow);
    for (int k = 0; k < kVars; ++k) if ((c->knobs >> k & 1u) != 0 && (fresh || bits (gt (vabs (vars[k] - varsNow[k]), 1e-9)) != 0)) { any = true; if (k >= vBend1 && k <= vBend4) dev = true; }
    for (int k = 0; k < kVars; ++k) varsNow[k] = vars[k];
    for (size_t i = 0; i < scaleNow.size(); ++i)
    {
        const float to = scales != nullptr ? scales[i].load (std::memory_order_relaxed) : (float) c->deck.parts[i].scale; if (to == scaleNow[i]) continue;
        scaleNow[i] = fresh || std::abs (to / scaleNow[i] - 1) < 1e-4f ? to : scaleNow[i] * std::pow (to / scaleNow[i], 0.04f); any = true; dev = dev || ! c->deck.parts[i].model.empty();
    }
    if (fresh || world.serial != worldNow.serial)
    {
        for (size_t i = 0; i < c->deck.parts.size(); ++i) for (int l = 0; l < 4; ++l) { const auto seed = name64 (c->deck.parts[i].name) ^ mix ((std::uint64_t) world.serial * 1000003u + (std::uint64_t) (first + l)); to1[i].set (l, bell (seed)); to2[i].set (l, bell (seed ^ 0x9e3779b9u)); }
        if (fresh || world.tolerance <= 0) { z1 = to1; z2 = to2; sliding = false; } else sliding = true;
    }
    if (sliding)
    {
        double left = 0; for (size_t i = 0; i < z1.size(); ++i) { const V a = to1[i] - z1[i], b = to2[i] - z2[i]; go1[i] += a * 2.0e-4 - go1[i] * 0.0283; go2[i] += b * 2.0e-4 - go2[i] * 0.0283; z1[i] += go1[i]; z2[i] += go2[i]; left = std::max (left, largest (vmax (vabs (a), vabs (b)))); }
        if (left < 1e-3) { z1 = to1; z2 = to2; for (auto& x : go1) x = 0.0; for (auto& x : go2) x = 0.0; sliding = false; }
        dev = true;      // it sets off gently and arrives gently, in about a tenth of a second
    }
    if (dev) { worldNow = world; devices (world); any = true; }
    if (any)
    {
        const double tol = 3 * world.tolerance;
        for (size_t i = 0; i < c->deck.parts.size(); ++i)
        {
            const auto& p = c->deck.parts[i]; if (! p.model.empty()) continue;
            const double sigma = p.kind == 'R' ? 0.012 : p.kind == 'C' || p.kind == 'L' ? 0.045 : 0;
            partValue[i] = p.value.eval (varsNow) * (double) scaleNow[i]; if (sigma > 0 && tol > 0) partValue[i] *= vexp (z1[i] * (sigma * tol));
        }
        for (auto& l : limits) l.gain = partValue[(size_t) l.part];
        for (size_t i = 0; i < c->sources.size(); ++i) { const auto& p = c->deck.parts[(size_t) c->sources[i].part]; amounts[i] = partValue[(size_t) c->sources[i].part] * (p.n[1] == 0 ? 1.0 : -1.0); }
        for (size_t i = 0; i < c->currents.size(); ++i) amounts[c->sources.size() + i] = partValue[(size_t) c->currents[i].part];
    }
    if (any || newStep) statics();
    fresh = newStep = false;
}

void Batch::touch (int at, double siemens, V volts)
{
    hand = volts; if (at != touched || std::abs (siemens - skin) > skin * 1e-3) { touched = at; skin = siemens; newStep = true; }
}

void Batch::statics()
{
    const V perStep = 1.0 / (h * theta);
    for (const auto& l : c->linears)
    {
        const auto& p = c->deck.parts[(size_t) l.part]; const V x = partValue[(size_t) l.part];
        if (l.kind == 'R') { V g = 1.0 / vmax (x, 1e-3); if (p.bend > 0) { const V b = varsNow[vBend1 + p.bend - 1]; g *= b * b; } vals[(size_t) l.val] = g; }
        else if (l.kind == 'E') { vals[(size_t) l.val] = 1 / p.ro; if (l.val2 >= 0) vals[(size_t) l.val2] = x * (1 / p.ro); }
        else if (l.kind == 'G') vals[(size_t) l.val] = x;
        else vals[(size_t) l.val] = 1 / c->deck.model (p.model)->get ("RO", 100);
    }
    for (const auto& k : c->caps) { V f = k.part >= 0 ? vmax (partValue[(size_t) k.part], 1e-15) : V (k.farads); if (k.part >= 0) if (const int b = c->deck.parts[(size_t) k.part].bend; b > 0) f *= varsNow[vBend1 + b - 1]; vals[(size_t) k.val] = f * perStep; }
    for (const auto& k : c->coils) vals[(size_t) k.val] = h * theta / vmax (partValue[(size_t) k.part], 1e-9);
    for (const auto& k : c->currents) if (k.val >= 0) vals[(size_t) k.val] = kStiff;
    for (auto& x : base) x = 0.0;
    for (const auto& s : c->stamps) base[(size_t) s.pos] += vals[(size_t) s.val] * s.sign;
    for (int d : c->diags) base[(size_t) d] += kGmin;
    if (touched >= c->known && touched < c->slots) base[(size_t) c->diags[(size_t) (touched - c->known)]] += skin;
    for (int k = 0; k < c->straight; ++k)
    {
        const auto& p = c->pivots[(size_t) k]; const V d = 1.0 / base[(size_t) p.diag]; D[(size_t) k] = d;
        for (int r = p.first; r < p.first + p.count; ++r) { const auto& q = c->rows[(size_t) r]; const V l = base[(size_t) q.ik] * d; base[(size_t) q.ik] = l; for (int u = q.first; u < q.first + q.count; ++u) { const auto& x = c->updates[(size_t) u]; base[x.ij] = fnma (l, base[x.kj], base[x.ij]); } }
    }
}

// ------------------------------------------------------------------ the curves
static SPICE_INLINE V tame (V now, V old, V vt, V crit)            // SPICE's pnjlim: an exponential must not be followed too far in one go
{
    const V big = both (gt (now, crit), gt (vabs (now - old), vt + vt)); if (bits (big) == 0) return now;
    const V arg = 1.0 + (now - old) / vt;
    return sel (big, sel (gt (old, 0.0), sel (gt (arg, 0.0), old + vt * vlog (arg), crit), vt * vlog (now / vt)), now);
}
template <class T> static SPICE_INLINE void diodeCurve (T is, T a, T vd, T& i, T& g) { const T e = is * vexp (vd * a); i = e - is + vd * T (kGmin); g = fma (e, a, T (kGmin)); }
SPICE_INLINE void Batch::curve (const Diode& d, V vd, V& i, V& g)
{
    diodeCurve<V> (d.is, d.a, vd, i, g);
    if (d.bv > 0) { const V z = 1e-3 * vexp (vmin ((-vd - d.bv) / d.nbv, 40.0)); i -= z; g += z / d.nbv; }
}
template <class T> static SPICE_INLINE void bjtCurve (T is, T a, T ivaf, T ibf, T ibr, T be, T bc, T& ic, T& ib, T& cbe, T& cbc, T& bbe, T& bbc)
{
    const T gmin (kGmin), ef = is * vexp (be * a), gf = fma (ef, a, gmin), iF = ef - is + be * gmin; T iR, gR;
    if (bits (gt (bc * a, T (-20.0))) == 0) { iR = bc * gmin - is; gR = gmin; }             // the collector is well above the base in all of them: nothing comes back
    else { const T er = is * vexp (bc * a); gR = fma (er, a, gmin); iR = er - is + bc * gmin; }
    const T early = vmax (T (1.0) - bc * ivaf, T (0.1)), it = iF - iR;
    ic = it * early - iR * ibr; ib = iF * ibf + iR * ibr;
    cbe = gf * early; cbc = -(gR * early) - it * ivaf - gR * ibr; bbe = gf * ibf; bbc = gR * ibr;
}
SPICE_INLINE void Batch::curve (const Bjt& q, V be, V bc, V& ic, V& ib, V& cbe, V& cbc, V& bbe, V& bbc) { bjtCurve<V> (q.is, q.a, q.ivaf, q.ibf, q.ibr, be, bc, ic, ib, cbe, cbc, bbe, bbc); }
SPICE_INLINE void Batch::curve (const Fet& f, V gs, V ds, V& id, V& gm, V& gds)       // ds above zero
{
    const V over = gs - f.vto, on = gt (over, 0.0), flat = gt (ds, over), k = 1.0 + f.lambda * ds;
    const V i1 = f.beta * over * over, g1 = 2.0 * f.beta * over, i2 = f.beta * ds * (over + over - ds), g2 = 2.0 * f.beta * ds;
    id = sel (on, sel (flat, i1, i2) * k, 0.0); gm = sel (on, sel (flat, g1, g2) * k, 0.0);
    gds = sel (on, sel (flat, i1 * f.lambda, 2.0 * f.beta * (over - ds) * k + i2 * f.lambda), 0.0) + kGmin;
}
template <class T> struct Valve { T mu1, ex, kg2, kp, kp1, kvb, rgi; };      // the numbers of a valve, or of two
template <class T> static SPICE_INLINE void valveCurve (const Valve<T>& t, T pk, T gk, T& ip, T& gp, T& gg, T& ig, T& ggg)       // Koren's equations
{
    const T one (1.0), Ep = vmax (pk, T (0.01)), s = one / vsqrt (fma (Ep, Ep, t.kvb)), u = t.kp * fma (gk, s, t.mu1), up = gt (u, T (0.0)), e = vexp (-vabs (u)), e1 = one / (one + e);
    const T l = sel (lt (e, T (1e-5)), e - T (0.5) * e * e, vlog (one + e)), soft = vmax (u, T (0.0)) + l, sig = sel (up, one, e) * e1;
    const T E1 = vmax (Ep * t.kp1 * soft, T (1e-30)), below = t.kg2 * vexp (vlog (E1) * (t.ex - one)), k = t.ex * below; ip = below * E1;
    gg = k * Ep * sig * s; gp = vmax (k * (soft * t.kp1 - Ep * Ep * sig * gk * s * s * s), T (0.0)) + T (kGmin); ip += pk * T (kGmin);
    const T x = vexp (clampv (gk * T (10.0), T (-60.0), T (60.0)));
    if (bits (gt (x, T (1e-5))) == 0) { ig = t.rgi * T (0.1) * x; ggg = fma (t.rgi, x, T (kGmin)); }                    // the grids are well below: next to nothing flows
    else { const T more = one + x; ig = t.rgi * T (0.1) * sel (lt (x, T (1e-5)), x, vlog (more)); ggg = t.rgi * x / more + T (kGmin); }
}
SPICE_INLINE void Batch::curve (const Triode& t, V pk, V gk, V& ip, V& gp, V& gg, V& ig, V& ggg) { valveCurve<V> ({ 1.0 / t.mu, t.ex, 2.0 / t.kg, t.kp, 1.0 / t.kp, t.kvb, t.rgi }, pk, gk, ip, gp, gg, ig, ggg); }

// what comes out: the bias current, shared between up and down by the two inputs. Each half stops flowing as the output comes near its supply,
// and past it that half is a transistor wide open: a small resistor that pulls it back
SPICE_INLINE void Batch::curve (const Ota& o, V d, V b, V y, V near, V& i, V& gd, V& gb, V& gy, V& ib, V& gib)
{
    const V e = o.is * vexp (b * o.a); ib = e - o.is + b * kGmin; gib = fma (e, o.a, kGmin); V st; const V t = vtanh ((d + o.off) * o.k, st), up = 0.5 + 0.5 * t, down = 0.5 - 0.5 * t, I = o.ratio * ib;
    if (bits (near) == 0) { i = I * t; gd = I * o.k * st; gb = o.ratio * gib * t; gy = 0.0; return; }
    V su, sd; const V u = (o.hi - y) * 5.0, w = (y - o.lo) * 5.0; V U = vtanh (u, su), D = vtanh (w, sd); const V over = lt (u, 0.0), under = lt (w, 0.0); U = sel (over, u, U); su = sel (over, 1.0, su); D = sel (under, w, D); sd = sel (under, 1.0, sd); const V k = up * U - down * D; i = I * k; gd = I * o.k * st * 0.5 * (U + D); gb = o.ratio * gib * k; gy = I * -5.0 * (up * su + down * sd);
}
// ip into the + input, im what its mirror takes out of the - input, in the base current that is left
SPICE_INLINE void Batch::curve (const Norton& o, V vp, V vn, V& ip, V& gp, V& im, V& gmp, V& gmn, V& in, V& gn)
{
    const V p = o.is * vexp (vp * o.a), q = vexp (vn * o.a), low = lt (q, 0.5), open = sel (low, -1.0, 1.0 - 1.0 / vmax (q, 0.5)), one = o.is * (1 / o.bf);
    ip = p - o.is + vp * kGmin; gp = fma (p, o.a, kGmin); im = o.ratio * p * open; gmp = im * o.a; gmn = sel (low, 0.0, o.ratio * p * o.a / vmax (q, 0.5)) + kGmin; in = one * (q - 1.0) + vn * kGmin; gn = fma (one * q, o.a, kGmin);
}

struct Hot { V* __restrict w; V* __restrict b; const V* __restrict v; };       // the matrix, the right-hand side, the voltages: a vector's own pointer would be read again after every store
static SPICE_INLINE void put (const Hot& hot, const Pins& p, int r, int col, V g)
{
    const int at = p.pos[r][col]; if (at >= 0) hot.w[at] += g; else if (p.slot[col] > 0) hot.b[p.row[r]] -= g * hot.v[p.slot[col]];
}

// out where a tanh is flat a line points nowhere: from its live part it may go a few steps at a time, unless it stays out there on the same side. unit: how much of x is one step of the tanh
static SPICE_INLINE V outThere (V a, V b, V unit) { return gt (vmax (vmin (a, b), -vmax (a, b)), unit * 4.0); }
static SPICE_INLINE V walk (V x, V was, V unit) { const V far = unit * 4.0, from = clampv (was, -far, far), most = unit * 3.0; return sel (outThere (x, was, unit), x, clampv (x, from - most, from + most)); }

// ------------------------------------------------------------------ one round: every curve replaced by a line through where it is
void Batch::load()
{
    const int from = c->straight < c->unknown ? c->where (c->straight, c->straight) : c->nPos;
    std::memcpy ((void*) (W.data() + from), (const void*) (base.data() + from), (size_t) (c->nPos - from) * sizeof (V));
    std::memcpy ((void*) (rhs.data() + c->straight), (const void*) (rhs0.data() + c->straight), (size_t) (c->unknown + 1 - c->straight) * sizeof (V));
    const Hot hot { W.data(), rhs.data(), v.data() }; V* const rb = hot.b;
    const auto at = [&] (const Pins& p, int k) SPICE_FLAT { return hot.v[p.slot[k]]; };
    // three pins: what flows in at pin 0 and at pin 1 is given, the rest leaves at pin 2. a: by (1 - 2), b: by (1 - 0)
    const auto three = [&] (const Pins& p, const V& i0, const V& i1, const V& g0a, const V& g0b, const V& g1a, const V& g1b, const V& a, const V& b, const V& s) SPICE_FLAT
    {
        const V r0 = s * (i0 - g0a * a - g0b * b), r1 = s * (i1 - g1a * a - g1b * b);
        if (p.row[0] >= 0) { put (hot, p, 0, 1, g0a + g0b); put (hot, p, 0, 2, -g0a); put (hot, p, 0, 0, -g0b); rb[p.row[0]] -= r0; }
        if (p.row[1] >= 0) { put (hot, p, 1, 1, g1a + g1b); put (hot, p, 1, 2, -g1a); put (hot, p, 1, 0, -g1b); rb[p.row[1]] -= r1; }
        if (p.row[2] >= 0) { put (hot, p, 2, 1, -(g0a + g0b + g1a + g1b)); put (hot, p, 2, 2, g0a + g1a); put (hot, p, 2, 0, g0b + g1b); rb[p.row[2]] += r0 + r1; }
    };
    const auto diode = [&] (const Diode& d, const V& i, const V& g) SPICE_FLAT
    {
        const V i0 = fnma (g, d.vd, i);
        if (d.p.row[0] >= 0) { put (hot, d.p, 0, 0, g); put (hot, d.p, 0, 1, -g); rb[d.p.row[0]] -= i0; }
        if (d.p.row[1] >= 0) { put (hot, d.p, 1, 1, g); put (hot, d.p, 1, 0, -g); rb[d.p.row[1]] += i0; }
    };
    const auto across = [&] (Diode& d) SPICE_FLAT { V x = at (d.p, 0) - at (d.p, 1); x = tame (x, d.vd, d.vt, d.crit); if (d.bv > 0) x = -tame (-x - d.bv, -d.vd - d.bv, d.nbv, 0.1) - d.bv; d.vd = x; };
    size_t n = 0; for (; n + 1 < diodes.size(); n += 2)
    {
        auto& d = diodes[n]; auto& e = diodes[n + 1]; across (d); across (e); V i1, g1, i2, g2;
        if (d.bv > 0 || e.bv > 0) { curve (d, d.vd, i1, g1); curve (e, e.vd, i2, g2); } else { Twin i, g; diodeCurve<Twin> ({ d.is, e.is }, { d.a, e.a }, { d.vd, e.vd }, i, g); i1 = i.a; i2 = i.b; g1 = g.a; g2 = g.b; }
        diode (d, i1, g1); diode (e, i2, g2);
    }
    if (n < diodes.size()) { auto& d = diodes[n]; across (d); V i, g; curve (d, d.vd, i, g); diode (d, i, g); }

    const auto base2 = [&] (Bjt& q) SPICE_FLAT { const V s (q.s), b = at (q.p, 1); q.be = tame (s * (b - at (q.p, 2)), q.be, q.vt, q.crit); q.bc = tame (s * (b - at (q.p, 0)), q.bc, q.vt, q.crit); };
    for (n = 0; n + 1 < bjts.size(); n += 2)
    {
        auto& q = bjts[n]; auto& r = bjts[n + 1]; base2 (q); base2 (r); Twin ic, ib, cbe, cbc, bbe, bbc; bjtCurve<Twin> ({ q.is, r.is }, { q.a, r.a }, { q.ivaf, r.ivaf }, { q.ibf, r.ibf }, { q.ibr, r.ibr }, { q.be, r.be }, { q.bc, r.bc }, ic, ib, cbe, cbc, bbe, bbc);
        three (q.p, ic.a, ib.a, cbe.a, cbc.a, bbe.a, bbc.a, q.be, q.bc, q.s); three (r.p, ic.b, ib.b, cbe.b, cbc.b, bbe.b, bbc.b, r.be, r.bc, r.s);
    }
    if (n < bjts.size()) { auto& q = bjts[n]; base2 (q); V ic, ib, cbe, cbc, bbe, bbc; curve (q, q.be, q.bc, ic, ib, cbe, cbc, bbe, bbc); three (q.p, ic, ib, cbe, cbc, bbe, bbc, q.be, q.bc, q.s); }
    for (auto& f : fets)
    {
        const V s (f.s), g = at (f.p, 1); V gs = s * (g - at (f.p, 2)), gd = s * (g - at (f.p, 0)); gs = clampv (gs, f.gs - 2.0, f.gs + 2.0); gd = clampv (gd, f.gd - 4.0, f.gd + 4.0);
        if (f.junction) { gs = tame (gs, f.gs, f.vt, f.crit); gd = tame (gd, f.gd, f.vt, f.crit); } f.gs = gs; f.gd = gd;
        const V ds = gs - gd, back = lt (ds, 0.0); V id, gm, gds; curve (f, sel (back, gd, gs), vabs (ds), id, gm, gds); id = sel (back, -id, id);
        // id by gs and by gd: ds = gs - gd
        const V byS = sel (back, gds, gm + gds), byD = sel (back, -(gm + gds), -gds); V ig = 0.0, gGS = kGmin, gGD = kGmin, iGS = gs * kGmin, iGD = gd * kGmin;
        if (f.junction && bits (gt (vmax (gs, gd), -0.3)) != 0) { const V e1 = f.is * vexp (gs * f.a), e2 = f.is * vexp (gd * f.a); iGS += e1 - f.is; gGS += e1 * f.a; iGD += e2 - f.is; gGD += e2 * f.a; }
        ig = iGS + iGD; three (f.p, id - iGD, ig, byS, byD - gGD, gGS, gGD, gs, gd, s);
    }
    const auto cathode = [&] (Triode& t) SPICE_FLAT { const V k = at (t.p, 2); t.gk = clampv (at (t.p, 1) - k, t.gk - 4.0, t.gk + 4.0); t.pk = clampv (at (t.p, 0) - k, t.pk * 0.5 - 40.0, t.pk * 2.0 + 40.0); };
    const auto valve = [&] (const Triode& t, const V& ip, const V& gp, const V& gg, const V& ig, const V& ggg) SPICE_FLAT
    {
        const V r0 = ip - gp * t.pk - gg * t.gk, r1 = ig - ggg * t.gk; const auto& p = t.p;
        if (p.row[0] >= 0) { put (hot, p, 0, 0, gp); put (hot, p, 0, 1, gg); put (hot, p, 0, 2, -(gp + gg)); rb[p.row[0]] -= r0; }
        if (p.row[1] >= 0) { put (hot, p, 1, 1, ggg); put (hot, p, 1, 2, -ggg); rb[p.row[1]] -= r1; }
        if (p.row[2] >= 0) { put (hot, p, 2, 0, -gp); put (hot, p, 2, 1, -(gg + ggg)); put (hot, p, 2, 2, gp + gg + ggg); rb[p.row[2]] += r0 + r1; }
    };
    for (n = 0; n + 1 < triodes.size(); n += 2)
    {
        auto& t = triodes[n]; auto& u = triodes[n + 1]; cathode (t); cathode (u); Twin ip, gp, gg, ig, ggg;
        valveCurve<Twin> ({ { t.mu1, u.mu1 }, { t.ex, u.ex }, { t.kg2, u.kg2 }, { t.kp, u.kp }, { t.kp1, u.kp1 }, { t.kvb, u.kvb }, { t.rgi, u.rgi } }, { t.pk, u.pk }, { t.gk, u.gk }, ip, gp, gg, ig, ggg); valve (t, ip.a, gp.a, gg.a, ig.a, ggg.a); valve (u, ip.b, gp.b, gg.b, ig.b, ggg.b);
    }
    if (n < triodes.size()) { auto& t = triodes[n]; cathode (t); V ip, gp, gg, ig, ggg; curve (t, t.pk, t.gk, ip, gp, gg, ig, ggg); valve (t, ip, gp, gg, ig, ggg); }
    for (auto& u : opamps)
    {
        if (u.flips) continue;
        V d = at (u.p, 1) - at (u.p, 2), slope = 1.0; { const V zero = (u.mid - u.hist) * u.per; d = walk (d - zero, u.d - zero, u.swing * u.per) + zero; } if (u.slew > 0) d = walk (d, u.d, u.slew / u.w); if (ease) d = (d + u.d) * 0.5; V eff = d; if (u.slew > 0) { const V m = u.slew / u.w; eff = m * vtanh (d / m, slope); } u.d = d;
        V bend; const V x = u.hist + u.gain * eff, y = u.mid + u.swing * vtanh ((x - u.mid) / u.swing, bend), least = theta < 1 ? V (0.02) : vmin (u.per * 0.5, 0.02), g = u.gain * slope * vmax (bend, least) * u.go; u.live = vmax (slope * bend, least); u.y = y;      // out = y. At a rail the line keeps a little slope, to find the way back; while looking for rest, where a step lasts seconds, so little that an op-amp feeding itself doesn't run away
        if (u.p.row[0] >= 0) { put (hot, u.p, 0, 1, -g); put (hot, u.p, 0, 2, g); rb[u.p.row[0]] += y * u.go - g * d; }
    }
    for (auto& o : cells)
    {
        const auto& p = o.p; o.vd = tame (at (p, 0) - at (p, 1), o.vd, o.vt, o.crit); V i, g; diodeCurve<V> (o.is, o.a, o.vd, i, g); const V i0 = fnma (g, o.vd, i), r = o.g;
        if (p.row[0] >= 0) { put (hot, p, 0, 0, g); put (hot, p, 0, 1, -g); rb[p.row[0]] -= i0; }
        if (p.row[1] >= 0) { put (hot, p, 1, 1, g); put (hot, p, 1, 0, -g); rb[p.row[1]] += i0; }
        if (p.row[2] >= 0) { put (hot, p, 2, 2, r); put (hot, p, 2, 3, -r); }
        if (p.row[3] >= 0) { put (hot, p, 3, 3, r); put (hot, p, 3, 2, -r); }
    }
    for (auto& o : contacts)
    {
        const auto& p = o.p; const V r = o.g; if (p.row[0] >= 0) { put (hot, p, 0, 0, r); put (hot, p, 0, 1, -r); } if (p.row[1] >= 0) { put (hot, p, 1, 1, r); put (hot, p, 1, 0, -r); }
    }
    for (auto& l : limits)
    {
        const V d = at (l.p, 2) - at (l.p, 3), k = l.go > 0 ? l.go : -1.0; l.d = d; V slope; const V y = l.lim * vtanh (l.gain * d / l.lim, slope), g = l.gain * slope * k, r = y * k - g * d;      // for a G the current leaves at pin 0
        if (l.p.row[0] >= 0) { put (hot, l.p, 0, 2, -g); put (hot, l.p, 0, 3, g); rb[l.p.row[0]] += r; }
        if (l.p.row[1] >= 0) { put (hot, l.p, 1, 2, g); put (hot, l.p, 1, 3, -g); rb[l.p.row[1]] -= r; }
    }
    for (auto& o : otas)
    {
        const auto& p = o.p; V d = at (p, 1) - at (p, 2); d = walk (d, o.d, 1 / o.k); if (ease) d = (d + o.d) * 0.5; o.d = d; o.b = tame (at (p, 3) - at (p, 4), o.b, o.vt, o.crit); o.y = at (p, 0); o.near = gt (vmax (o.y - o.hi, o.lo - o.y), -1.6);
        V i, gd, gb, gy, ib, gib; curve (o, d, o.b, o.y, o.near, i, gd, gb, gy, ib, gib);
        if (p.row[0] >= 0) { put (hot, p, 0, 1, -gd); put (hot, p, 0, 2, gd); put (hot, p, 0, 3, -gb); put (hot, p, 0, 4, gb); put (hot, p, 0, 0, -gy); rb[p.row[0]] += i - gd * d - gb * o.b - gy * o.y; }
        const V r = ib - gib * o.b; if (p.row[3] >= 0) { put (hot, p, 3, 3, gib); put (hot, p, 3, 4, -gib); rb[p.row[3]] -= r; } if (p.row[4] >= 0) { put (hot, p, 4, 4, gib); put (hot, p, 4, 3, -gib); rb[p.row[4]] += r; }
    }
    for (auto& o : nortons)
    {
        const auto& p = o.p; const V k = at (p, 3); o.vp = tame (at (p, 1) - k, o.vp, o.vt, o.crit); V neg = tame (at (p, 2) - k, o.vn, o.vt, o.crit); neg = sel (lt ((neg - o.edge) * (o.vn - o.edge), 0.0), o.edge, neg); if (ease) neg = (neg + o.vn) * 0.5; o.vn = neg;
        V ip, gp, im, gmp, gmn, in, gn; curve (o, o.vp, neg, ip, gp, im, gmp, gmn, in, gn);
        V bend; const V x = o.hist + o.gain * (o.iq - o.bf * in), y = o.mid + o.swing * vtanh ((x - o.mid) / o.swing, bend), g = o.gain * o.bf * vmin (gn, o.gmost) * vmax (bend, 0.02) * o.go;      // more into - and the output falls. At its supply it doesn't, but the line keeps a little slope so that the next round finds the way back, and stops at the edge between the two
        if (p.row[0] >= 0) { put (hot, p, 0, 2, g); put (hot, p, 0, 3, -g); rb[p.row[0]] += y * o.go + g * neg; }
        const V r1 = ip - gp * o.vp, gnn = gn + gmn, r2 = in + im - gmp * o.vp - gnn * neg;
        if (p.row[1] >= 0) { put (hot, p, 1, 1, gp); put (hot, p, 1, 3, -gp); rb[p.row[1]] -= r1; }
        if (p.row[2] >= 0) { put (hot, p, 2, 2, gnn); put (hot, p, 2, 1, gmp); put (hot, p, 2, 3, -(gnn + gmp)); rb[p.row[2]] -= r2; }
        if (p.row[3] >= 0) { put (hot, p, 3, 3, gp + gnn + gmp); put (hot, p, 3, 1, -(gp + gmp)); put (hot, p, 3, 2, -gnn); rb[p.row[3]] += r1 + r2; }
    }
}

// how far the voltages still are from where the lines were drawn, 1 = near enough
double Batch::miss() const
{
    const V* const volts = v.data(); const auto at = [volts] (const Pins& p, int k) { return volts[p.slot[k]]; }; V m = 0.0, wide = 0.0;
    for (const auto& d : diodes) m = vmax (m, vabs (at (d.p, 0) - at (d.p, 1) - d.vd));
    for (const auto& o : cells) m = vmax (m, vabs (at (o.p, 0) - at (o.p, 1) - o.vd));
    for (const auto& q : bjts) { const V s (q.s), b = at (q.p, 1); m = vmax (m, vabs (s * (b - at (q.p, 2)) - q.be)); const V bc = s * (b - at (q.p, 0)); m = vmax (m, sel (both (lt (bc * q.a, -20.0), lt (q.bc * q.a, -20.0)), vabs (bc - q.bc) * 0.02, vabs (bc - q.bc))); }
    for (const auto& f : fets) { const V s (f.s), g = at (f.p, 1); wide = vmax (wide, vabs (s * (g - at (f.p, 2)) - f.gs)); wide = vmax (wide, vabs (s * (g - at (f.p, 0)) - f.gd)); }
    for (const auto& t : triodes) { const V k = at (t.p, 2); wide = vmax (wide, vabs (at (t.p, 1) - k - t.gk)); wide = vmax (wide, vabs (at (t.p, 0) - k - t.pk) * 0.02); }
    for (const auto& u : opamps) if (! u.flips) wide = vmax (wide, vabs (at (u.p, 1) - at (u.p, 2) - u.d) * vmin (u.gain, 1000.0) * u.live * 0.3);
    for (const auto& l : limits) wide = vmax (wide, vabs (at (l.p, 2) - at (l.p, 3) - l.d) * vabs (l.gain) / l.lim);
    for (const auto& o : otas) { { const V d = at (o.p, 1) - at (o.p, 2); m = vmax (m, vabs (d - o.d) * sel (outThere (d, o.d, 1 / o.k), 0.02, 1.0)); } m = vmax (m, vabs (at (o.p, 3) - at (o.p, 4) - o.b)); wide = vmax (wide, sel (o.near, vabs (at (o.p, 0) - o.y), 0.0)); }
    for (const auto& o : nortons) { const V k = at (o.p, 3); m = vmax (m, vabs (at (o.p, 1) - k - o.vp)); m = vmax (m, vabs (at (o.p, 2) - k - o.vn) * 5.0); }
    return largest (vmax (m, wide * 0.3)) / close;
}

#ifdef SPICE_CLOCK
unsigned long long clockLoad, clockSolve, clockMiss, clockStep; 
 #define SPICE_AT(x) { const auto now = __rdtsc(); x += now - then; then = now; }
#else
 #define SPICE_AT(x)
#endif
using Pivot = Circuit::Pivot; using Row = Circuit::Row; using Update = Circuit::Update; using Upper = Circuit::Upper;
int Batch::newton()
{
    const int N = c->unknown, S = c->straight; int round = 0; if (S >= N) return 0;
    V* const __restrict w = W.data(); V* const __restrict b = rhs.data(); V* const __restrict inv = D.data(); V* const __restrict x = v.data() + c->known;
    const Pivot* const piv = c->pivots.data(); const Row* const row = c->rows.data(); const Update* const up = c->updates.data(); const Upper* const upper = c->uppers.data();
#ifdef SPICE_CLOCK
    auto then = __rdtsc();
#endif
    for (;;)
    {
        ease = round >= (c->deck.clock == 0 ? 8 : 20); load(); SPICE_AT (clockLoad)
        for (int k = S; k < N; ++k)
        {
            const auto& p = piv[k]; const V d = 1.0 / w[p.diag], bk = b[k]; inv[k] = d;
            for (const Row *q = row + p.first, *end = q + p.count; q != end; ++q)
            {
                const V l = w[q->ik] * d; b[q->row] = fnma (l, bk, b[q->row]);
                for (const Update *u = up + q->first, *last = u + q->count; u != last; ++u) w[u->ij] = fnma (l, w[u->kj], w[u->ij]);
            }
        }
        for (int k = N - 1; k >= S; --k)
        {
            const auto& p = piv[k]; V y = b[k];
            for (const Upper *u = upper + p.ufirst, *end = u + p.ucount; u != end; ++u) y = fnma (w[u->pos], x[u->col], y);
            x[k] = y * inv[k];
        }
        SPICE_AT (clockSolve) ++round; const double off = miss(); SPICE_AT (clockMiss) if (off < 1) break; if (round >= most) { ++troubled; break; }
    }
    return round;
}

// ------------------------------------------------------------------ one step in time
void Batch::step (const V* sig)
{
    const int N = c->unknown, S = c->straight, K = c->known; const V back ((1 - theta) / theta); const Part* const parts = c->deck.parts.data();
    V* const __restrict volt = v.data(); V* const __restrict b = rhs0.data(); const V* const __restrict val = vals.data(); const V* const __restrict g0 = base.data(); V* const __restrict was = before.data();
    const Pivot* const piv = c->pivots.data(); const Row* const row = c->rows.data(); const Upper* const upper = c->uppers.data();
    const size_t nSrc = c->sources.size(), nCur = c->currents.size(), nCap = c->caps.size(), nCoil = c->coils.size();
    for (size_t i = 0; i < nSrc; ++i) volt[c->sources[i].slot] = amounts[i] * sig[parts[c->sources[i].part].sig];
    for (int i = 0; i <= N; ++i) b[i] = 0.0;
    for (const auto& g : c->givens) b[g.row] = fnma (val[g.val] * g.sign, volt[g.slot], b[g.row]);
    for (size_t i = 0; i < nCur; ++i) { const auto& k = c->currents[i]; V x = amounts[nSrc + i] * sig[parts[k.part].sig]; if (k.val >= 0) x = x * -kStiff; b[k.ra] -= x; b[k.rb] += x; }
    const Circuit::Cap* const cap = c->caps.data(); V* const __restrict capV = cv.data(); V* const __restrict capI = ci.data();
    for (size_t i = 0; i < nCap; ++i) { const auto& k = cap[i]; const V x = fma (val[k.val], capV[i], capI[i] * back); b[k.ra] += x; b[k.rb] -= x; }
    for (size_t i = 0; i < nCoil; ++i) { const auto& k = c->coils[i]; const V x = fma (val[k.val] * back, lv[i], li[i]); b[k.ra] -= x; b[k.rb] += x; }
    if (touched >= K && touched < c->slots) b[touched - K] += hand * skin;
    for (auto& u : opamps)
    {
        const V hi = volt[u.p.slot[3]] - u.head, lo = volt[u.p.slot[4]] + u.head; u.mid = (hi + lo) * 0.5; u.swing = vmax ((hi - lo) * 0.5, 0.05);
        if (u.flips)      // a comparator that feeds itself has three answers to choose from, so it isn't asked: where its inputs will meet during this step is guessed from how they came here (not from a jump: that says nothing about the next step), and from there on it moves as fast as it can
        {
            const V next = u.d0 + clampv (u.d0 - u.d1, -0.2, 0.2), turns = lt (next * u.d0, 0.0), after = sel (turns, next / (next - u.d0), 1.0), way = u.slew > 0 ? h * u.slew : V (1e9); const V a = u.mid - u.swing, z = u.mid + u.swing; u.d1 = u.d0; u.live = 0.0;
            u.x = clampv (u.x + sel (turns, way * (1.0 - after) * sel (gt (u.d0, 0.0), 1.0, -1.0), 0.0), a, z); u.x = clampv (u.x + way * after * sel (gt (next, 0.0), 1.0, -1.0), a, z); if (u.p.row[0] >= 0) b[u.p.row[0]] += u.x * u.go; continue;
        }
        V none; V eff = u.d0; if (u.slew > 0) { const V m = u.slew / u.w; eff = m * vtanh (u.d0 / m, none); }
        u.gain = h * theta * u.w; u.per = 1.0 / u.gain; u.hist = u.x + u.gain * back * eff;
    }
    for (auto& o : cells)      // the light is slow, so what the resistor does during this step was settled before it. It brightens quickly and fades slowly
    {
        const V now = vmax (o.is * (vexp (vmin ((volt[o.p.slot[0]] - volt[o.p.slot[1]]) * o.a, 60.0)) - 1.0), 0.0), slow = sel (gt (now, o.lit), o.rise, o.fall);
        o.lit += (now - o.lit) * (h / (h + slow)); o.g = o.per * vexp (vlog (vmax (o.lit * 1e3, 1e-9)) * o.slope) + o.dark;
    }
    for (auto& o : contacts) o.g = vmax (1.0 - vabs (volt[o.p.slot[2]] - partValue[(size_t) o.part]), 0.0) * o.on;      // the arm was here when the step began
    for (auto& o : otas) { o.hi = volt[o.top] - o.head; o.lo = volt[o.p.slot[4]] + o.head; }
    for (auto& o : nortons) { const V hi = volt[o.top] - o.head, lo = volt[o.p.slot[3]] + o.low; o.mid = (hi + lo) * 0.5; o.swing = vmax ((hi - lo) * 0.5, 0.05); const V g = h / o.c, k = 1.0 / (1.0 + g * o.leak); o.gain = g * k; o.hist = (o.x + g * o.leak * o.mid) * k; const V i = (o.iq + vmax (o.hist - o.mid + o.swing * 4.0, 0.0) / o.gain) / o.bf; o.edge = o.vt * vlog (i * o.bf / o.is + 1.0); o.gmost = i * o.a + kGmin; }      // Euler's way for its own small capacitor: the trapezoid would ring there, step after step, and every step would need a second round
    for (int k = 0; k < S; ++k) { const auto& p = piv[k]; const V bk = b[k]; for (const Row *q = row + p.first, *end = q + p.count; q != end; ++q) b[q->row] = fnma (g0[q->ik], bk, b[q->row]); }

    if (const double on = c->deck.predict; on == 1) for (int k = K + S; k < K + N; ++k) { const V now = volt[k]; volt[k] = now + now - was[k]; was[k] = now; }
    else for (int k = K + S; k < K + N; ++k) { const V now = volt[k]; volt[k] = now + (now - was[k]) * on; was[k] = now; }      // most likely it goes on the way it went
    rounds = newton(); total += rounds; ++steps;

    V* const __restrict x = volt + K;
    for (int k = S - 1; k >= 0; --k) { const auto& p = piv[k]; V y = b[k]; for (const Upper *u = upper + p.ufirst, *end = u + p.ucount; u != end; ++u) y = fnma (g0[u->pos], x[u->col], y); x[k] = y * D[(size_t) k]; }
    for (size_t i = 0; i < nCap; ++i) { const auto& k = cap[i]; const V now = volt[k.a] - volt[k.b]; capI[i] = fnma (capI[i], back, val[k.val] * (now - capV[i])); capV[i] = now; }
    for (size_t i = 0; i < nCoil; ++i) { const auto& k = c->coils[i]; const V now = volt[k.a] - volt[k.b]; li[i] += val[k.val] * (now + lv[i] * back); lv[i] = now; }
    for (auto& u : opamps) { V none; const V d = volt[u.p.slot[1]] - volt[u.p.slot[2]]; if (u.flips) { u.d0 = d; continue; } V eff = d; if (u.slew > 0) { const V m = u.slew / u.w; eff = m * vtanh (d / m, none); } u.x = clampv (u.hist + u.gain * eff, u.mid - u.swing * 4.0, u.mid + u.swing * 4.0); u.d0 = d; }
    for (auto& o : nortons) { const V n = o.vn; const V in = o.is * (1 / o.bf) * (vexp (n * o.a) - 1.0) + n * kGmin; const V i = o.iq - o.bf * in; o.x = clampv (o.hist + o.gain * i, o.mid - o.swing * 4.0, o.mid + o.swing * 4.0); }      // far enough beyond the rail that the rail is the same for long and short steps
}

void Batch::settle (const V* sig)
{
    const V keep = h; const double was = theta; const int cap = most; theta = 1; most = 60; std::vector<double> slews; for (auto& u : opamps) { slews.push_back (u.slew); u.slew = 0; }      // in no hurry: over a step of seconds the fastest an output can move says nothing, and the search would get lost in it
    const auto go = [&] (double t) { h = t; statics(); for (int i = c->known; i < c->slots; ++i) before[(size_t) i] = v[(size_t) i]; for (auto& u : opamps) u.d1 = u.d0; step (sig);
        for (auto& u : opamps) if (! u.flips) { const V out = v[(size_t) u.p.slot[0]], near = u.y + u.gain * u.live * (u.d0 - u.d), y = sel (lt (vabs (near - out), 0.2), near, out), r = clampv ((y - u.mid) / u.swing, -0.9999, 0.9999); u.x = u.mid + u.swing * 0.5 * vlog ((1.0 + r) / (1.0 - r)); } };      // over a step this long its gain is a hundred million and more. So what it has inside is read off its output, not worked out from the last digits of its inputs, and where even that is lost in the last digits, off the joint outside
    if (c->deck.flips.empty()) for (double t = 1e-7; t < 100; t *= 2) go (t);
    else { for (double t = 1e-7; t < 1e-3; t *= 2) go (t); for (int i = 0; i < 2000; ++i) go (1e-3); }      // an oscillator has no rest, and a step longer than its period would take it far outside its two thresholds. So two seconds, a millisecond at a time
    for (int i = c->known; i < c->slots; ++i) before[(size_t) i] = v[(size_t) i];
    for (size_t i = 0; i < opamps.size(); ++i) opamps[i].slew = slews[i]; h = keep; theta = was; most = cap; statics();
}

void Batch::adopt (const Batch& o)
{
    const auto& a = c->deck; const auto& b = o.c->deck; 
    for (size_t i = 1; i < a.nodes.size(); ++i) for (size_t j = 1; j < b.nodes.size(); ++j) if (a.nodes[i] == b.nodes[j]) { const auto s = (size_t) c->slot[i], t = (size_t) o.c->slot[j]; v[s] = o.v[t]; before[s] = o.before[t]; break; }
    const auto match = [&] (int part, const auto& list) { if (part < 0) return -1; for (size_t j = 0; j < list.size(); ++j) if (list[j].part >= 0 && b.parts[(size_t) list[j].part].name == a.parts[(size_t) part].name) return (int) j; return -1; };
    for (size_t i = 0; i < c->caps.size(); ++i) { const auto& k = c->caps[i]; const int j = match (k.part, o.c->caps); if (j >= 0) { cv[i] = o.cv[(size_t) j]; ci[i] = o.ci[(size_t) j]; } else { cv[i] = v[(size_t) k.a] - v[(size_t) k.b]; ci[i] = 0.0; } }
    for (size_t i = 0; i < c->coils.size(); ++i) if (const int j = match (c->coils[i].part, o.c->coils); j >= 0) { li[i] = o.li[(size_t) j]; lv[i] = o.lv[(size_t) j]; }
    for (auto& x : diodes) if (const int j = match (x.part, o.diodes); j >= 0) x.vd = o.diodes[(size_t) j].vd;
    for (auto& x : cells) if (const int j = match (x.part, o.cells); j >= 0) { x.vd = o.cells[(size_t) j].vd; x.lit = o.cells[(size_t) j].lit; }
    for (auto& x : bjts) if (const int j = match (x.part, o.bjts); j >= 0) { x.be = o.bjts[(size_t) j].be; x.bc = o.bjts[(size_t) j].bc; }
    for (auto& x : fets) if (const int j = match (x.part, o.fets); j >= 0) { x.gs = o.fets[(size_t) j].gs; x.gd = o.fets[(size_t) j].gd; }
    for (auto& x : triodes) if (const int j = match (x.part, o.triodes); j >= 0) { x.pk = o.triodes[(size_t) j].pk; x.gk = o.triodes[(size_t) j].gk; }
    for (auto& x : opamps) if (const int j = match (x.part, o.opamps); j >= 0) { x.x = o.opamps[(size_t) j].x; x.d0 = o.opamps[(size_t) j].d0; x.d1 = o.opamps[(size_t) j].d1; }
        else if (! x.flips && x.part >= 0 && b.part (a.parts[(size_t) x.part].name) >= 0)      // it was a plain amplifier until now (.calm), so what it has inside is read off its output
        {
            const V hi = v[(size_t) x.p.slot[3]] - x.head, lo = v[(size_t) x.p.slot[4]] + x.head, mid = (hi + lo) * 0.5, swing = vmax ((hi - lo) * 0.5, 0.05), r = clampv ((v[(size_t) x.p.slot[0]] - mid) / swing, -0.9999, 0.9999); x.x = mid + swing * 0.5 * vlog ((1.0 + r) / (1.0 - r)); x.d0 = x.d1 = x.d = v[(size_t) x.p.slot[1]] - v[(size_t) x.p.slot[2]];
        }
    for (auto& x : otas) if (const int j = match (x.part, o.otas); j >= 0) { x.d = o.otas[(size_t) j].d; x.b = o.otas[(size_t) j].b; }
    for (auto& x : nortons) if (const int j = match (x.part, o.nortons); j >= 0) { const auto& y = o.nortons[(size_t) j]; x.x = y.x; x.vp = y.vp; x.vn = y.vn; }
}

void Batch::restart (int lane, const Batch& o)
{
    const V m = only (lane);
    const auto take = [&] (V& x, const V& y) { x = sel (m, y, x); }; const auto all = [&] (std::vector<V>& x, const std::vector<V>& y) { for (size_t i = 0; i < x.size() && i < y.size(); ++i) take (x[i], y[i]); };
    all (v, o.v); all (before, o.before); all (cv, o.cv); all (ci, o.ci); all (li, o.li); all (lv, o.lv);
    for (size_t i = 0; i < diodes.size(); ++i) take (diodes[i].vd, o.diodes[i].vd);
    for (size_t i = 0; i < cells.size(); ++i) { take (cells[i].vd, o.cells[i].vd); take (cells[i].lit, o.cells[i].lit); }
    for (size_t i = 0; i < bjts.size(); ++i) { take (bjts[i].be, o.bjts[i].be); take (bjts[i].bc, o.bjts[i].bc); }
    for (size_t i = 0; i < fets.size(); ++i) { take (fets[i].gs, o.fets[i].gs); take (fets[i].gd, o.fets[i].gd); }
    for (size_t i = 0; i < triodes.size(); ++i) { take (triodes[i].pk, o.triodes[i].pk); take (triodes[i].gk, o.triodes[i].gk); }
    for (size_t i = 0; i < opamps.size(); ++i) { take (opamps[i].x, o.opamps[i].x); take (opamps[i].d0, o.opamps[i].d0); take (opamps[i].d1, o.opamps[i].d1); }
    for (size_t i = 0; i < otas.size(); ++i) { take (otas[i].d, o.otas[i].d); take (otas[i].b, o.otas[i].b); }
    for (size_t i = 0; i < nortons.size(); ++i) { auto& x = nortons[i]; const auto& y = o.nortons[i]; take (x.x, y.x); take (x.vp, y.vp); take (x.vn, y.vn); }
}

// ------------------------------------------------------------------ the picture of the filter: SPICE's .AC
void Batch::response (int lane, const double* weights, const double* hz, int count, std::complex<double>* out) const
{
    using C = std::complex<double>; const int N = c->unknown, K = c->known, M = c->slots; const auto id = [M] (int r, int s) { return (size_t) (r * M + s); };
    std::vector<double> G ((size_t) (N * M), 0.0), Cs = G, Li = G; std::vector<double> drive ((size_t) N, 0.0), given ((size_t) K, 0.0);
    const auto add = [&] (std::vector<double>& m, int r, int s, double g) { if (r >= K && s > 0) m[id (r - K, s)] += g; };
    const auto between = [&] (std::vector<double>& m, int a, int b, double g) { add (m, a, a, g); add (m, a, b, -g); add (m, b, b, g); add (m, b, a, -g); };
    const auto L = [lane] (V x) { return x[lane]; };
    for (int i = 0; i < N; ++i) G[id (i, K + i)] += kGmin;
    for (const auto& l : c->linears) { const auto& p = c->deck.parts[(size_t) l.part]; const double g = L (vals[(size_t) l.val]); if (l.kind != 'G') between (G, l.a, l.b, g); if (l.kind == 'G' || l.val2 >= 0) { const double k = l.kind == 'G' ? g : -L (vals[(size_t) l.val2]); const int x = c->slot[(size_t) p.n[2]], y = c->slot[(size_t) p.n[3]]; add (G, l.a, x, k); add (G, l.a, y, -k); add (G, l.b, x, -k); add (G, l.b, y, k); } }
    for (const auto& k : c->caps) between (Cs, k.a, k.b, L (vals[(size_t) k.val]) * L (h) * theta);
    for (const auto& k : c->coils) between (Li, k.a, k.b, L (vals[(size_t) k.val]) / (L (h) * theta));
    for (size_t i = 0; i < c->sources.size(); ++i) given[(size_t) c->sources[i].slot] = L (amounts[i]) * weights[c->deck.parts[(size_t) c->sources[i].part].sig];
    for (size_t i = 0; i < c->currents.size(); ++i) { const auto& k = c->currents[i]; double x = L (amounts[c->sources.size() + i]) * weights[c->deck.parts[(size_t) k.part].sig]; if (k.val >= 0) { const auto& p = c->deck.parts[(size_t) k.part]; between (G, c->slot[(size_t) p.n[0]], c->slot[(size_t) p.n[1]], kStiff); x *= -kStiff; } if (k.ra < N) drive[(size_t) k.ra] -= x; if (k.rb < N) drive[(size_t) k.rb] += x; }
    const auto s = [] (const Pins& p, int k) { return p.slot[k]; };
    for (const auto& d : diodes) { V i, g; curve (d, v[(size_t) s (d.p, 0)] - v[(size_t) s (d.p, 1)], i, g); between (G, s (d.p, 0), s (d.p, 1), L (g)); }
    for (const auto& o : cells) { V i, g; diodeCurve<V> (o.is, o.a, v[(size_t) s (o.p, 0)] - v[(size_t) s (o.p, 1)], i, g); between (G, s (o.p, 0), s (o.p, 1), L (g)); between (G, s (o.p, 2), s (o.p, 3), L (o.g)); }
    for (const auto& o : contacts) between (G, s (o.p, 0), s (o.p, 1), L (o.g));
    const auto three = [&] (const Pins& p, double g0a, double g0b, double g1a, double g1b) { for (int r = 0; r < 3; ++r) { const double a = r == 0 ? g0a : r == 1 ? g1a : -(g0a + g1a), b = r == 0 ? g0b : r == 1 ? g1b : -(g0b + g1b); add (G, s (p, r), s (p, 1), a + b); add (G, s (p, r), s (p, 2), -a); add (G, s (p, r), s (p, 0), -b); } };
    for (const auto& q : bjts) { V ic, ib, a, b, e, f; const V x (q.s), base1 = v[(size_t) s (q.p, 1)]; curve (q, x * (base1 - v[(size_t) s (q.p, 2)]), x * (base1 - v[(size_t) s (q.p, 0)]), ic, ib, a, b, e, f); three (q.p, L (a), L (b), L (e), L (f)); }
    for (const auto& f : fets) { const V x (f.s), g = v[(size_t) s (f.p, 1)], gs = x * (g - v[(size_t) s (f.p, 2)]), gd = x * (g - v[(size_t) s (f.p, 0)]), ds = gs - gd, back = lt (ds, 0.0); V i, gm, gds; curve (f, sel (back, gd, gs), vabs (ds), i, gm, gds); three (f.p, L (sel (back, gds, gm + gds)), L (sel (back, -(gm + gds), -gds)), kGmin, kGmin); }
    for (const auto& t : triodes) { V ip, gp, gg, ig, ggg; const V k = v[(size_t) s (t.p, 2)]; curve (t, v[(size_t) s (t.p, 0)] - k, v[(size_t) s (t.p, 1)] - k, ip, gp, gg, ig, ggg); const int P = s (t.p, 0), g = s (t.p, 1), q = s (t.p, 2); add (G, P, P, L (gp)); add (G, P, g, L (gg)); add (G, P, q, -L (gp + gg)); add (G, g, g, L (ggg)); add (G, g, q, -L (ggg)); add (G, q, P, -L (gp)); add (G, q, g, -L (gg + ggg)); add (G, q, q, L (gp + gg + ggg)); }
    for (const auto& u : opamps) { if (u.flips) continue; V bend; vtanh ((u.x - u.mid) / u.swing, bend); const double g = L (u.w * bend) * u.go; add (Li, s (u.p, 0), s (u.p, 1), -g); add (Li, s (u.p, 0), s (u.p, 2), g); }
    for (const auto& l : limits) { V slope; const V d = v[(size_t) s (l.p, 2)] - v[(size_t) s (l.p, 3)]; vtanh (l.gain * d / l.lim, slope); const double g = L (l.gain * slope) * (l.go > 0 ? l.go : -1.0); add (G, s (l.p, 0), s (l.p, 2), -g); add (G, s (l.p, 0), s (l.p, 3), g); add (G, s (l.p, 1), s (l.p, 2), g); add (G, s (l.p, 1), s (l.p, 3), -g); }
    for (const auto& o : otas) { const auto w = [&] (int k) { return v[(size_t) s (o.p, k)]; }; V i, gd, gb, gy, ib, gib; curve (o, w (1) - w (2), w (3) - w (4), w (0), V (1.0) - V (2.0), i, gd, gb, gy, ib, gib); const int Q = s (o.p, 0); add (G, Q, s (o.p, 1), -L (gd)); add (G, Q, s (o.p, 2), L (gd)); add (G, Q, s (o.p, 3), -L (gb)); add (G, Q, s (o.p, 4), L (gb)); add (G, Q, Q, -L (gy)); between (G, s (o.p, 3), s (o.p, 4), L (gib)); }
    for (const auto& o : nortons)
    {
        const V k = v[(size_t) s (o.p, 3)]; V ip, gp, im, gmp, gmn, in, gn, bend; curve (o, v[(size_t) s (o.p, 1)] - k, v[(size_t) s (o.p, 2)] - k, ip, gp, im, gmp, gmn, in, gn); vtanh ((o.x - o.mid) / o.swing, bend); const double g = L (gn * bend) * o.bf * o.go / o.c;
        const int P = s (o.p, 1), M2 = s (o.p, 2), E = s (o.p, 3); add (Li, s (o.p, 0), M2, g); add (Li, s (o.p, 0), E, -g); between (G, P, E, L (gp)); between (G, M2, E, L (gn + gmn)); add (G, M2, P, L (gmp)); add (G, M2, E, -L (gmp)); add (G, E, P, -L (gmp)); add (G, E, E, L (gmp));
    }

    std::vector<C> A ((size_t) (N * N)), b ((size_t) N); const int P = c->slot[(size_t) std::max (0, c->deck.outP)], Q = c->slot[(size_t) std::max (0, c->deck.outN)];
    for (int f = 0; f < count; ++f)
    {
        const double w = 6.283185307179586 * hz[f]; const C jw (0, w), iw = 1.0 / jw; const auto y = [&] (int r, int k) { const auto i = id (r, k); return G[i] + jw * Cs[i] + iw * Li[i]; };
        for (int r = 0; r < N; ++r) { b[(size_t) r] = drive[(size_t) r]; for (int k = 1; k < K; ++k) if (given[(size_t) k] != 0) b[(size_t) r] -= y (r, k) * given[(size_t) k]; for (int k = 0; k < N; ++k) A[(size_t) (r * N + k)] = y (r, K + k); }
        for (int k = 0; k < N; ++k)
        {
            int best = k; for (int r = k + 1; r < N; ++r) if (std::norm (A[(size_t) (r * N + k)]) > std::norm (A[(size_t) (best * N + k)])) best = r;
            if (best != k) { for (int j = k; j < N; ++j) std::swap (A[(size_t) (k * N + j)], A[(size_t) (best * N + j)]); std::swap (b[(size_t) k], b[(size_t) best]); }
            const C d = 1.0 / A[(size_t) (k * N + k)]; for (int r = k + 1; r < N; ++r) { const C l = A[(size_t) (r * N + k)] * d; if (l == C (0)) continue; for (int j = k + 1; j < N; ++j) A[(size_t) (r * N + j)] -= l * A[(size_t) (k * N + j)]; b[(size_t) r] -= l * b[(size_t) k]; }
        }
        for (int k = N - 1; k >= 0; --k) { C x = b[(size_t) k]; for (int j = k + 1; j < N; ++j) x -= A[(size_t) (k * N + j)] * b[(size_t) j]; b[(size_t) k] = x / A[(size_t) (k * N + k)]; }
        const auto at = [&] (int sl) { return sl >= K ? b[(size_t) (sl - K)] : C (sl > 0 ? given[(size_t) sl] : 0); }; out[f] = (at (P) - at (Q)) * c->deck.outGain;
    }
}
} // namespace spice
