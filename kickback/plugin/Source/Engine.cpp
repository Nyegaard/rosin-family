// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Engine.h"
#include "../../../deadbug/plugin/Source/Urgent.h"
#include <algorithm>
#include <chrono>
#include <cstring>

namespace kb
{
using namespace spice;
static constexpr double kEchoBeats[] { 1.5, 1, 2.0 / 3, 0.75, 0.5, 1.0 / 3, 0.25, 2 };
static constexpr int kWeight[kDrums] { 12, 27, 10, 10, 11, 25, 34, 20, 28, 41, 17, 12, 7, 7, 9, 38 };      // what each circuit takes, in percent of one core as measured once: the heaviest is begun first
static constexpr double kSquares[6] { 205.4, 369.7, 304.4, 522.7, 540.0, 800.0 };      // Werner, Abel and Smith for the first four; the last two have trimmers, and Roland's service notes say what to set them to
static float decibels (float x) { return std::exp2 (x / 6.0206f); }

// ------------------------------------------------------------------ wires from drum to drum
std::vector<Wire> readWires (const std::string& text)      // "bd.bt sd.a2 10k", one to a line
{
    std::vector<Wire> v; std::istringstream in (text); std::string line;
    while (std::getline (in, line))
    {
        std::istringstream l (line); std::string a, b, r; if (! (l >> a >> b >> r)) continue; Wire w; const auto end = [] (const std::string& s, int& d, std::string& node) { const auto dot = s.find ('.'); if (dot == std::string::npos) return; for (int i = 0; i < kDrums; ++i) if (s.substr (0, dot) == drum (i).id) d = i; node = s.substr (dot + 1); };
        end (a, w.a, w.from); end (b, w.b, w.to); if (w.a >= 0 && w.b >= 0 && w.a != w.b && ! w.from.empty() && ! w.to.empty() && number (r, w.ohms) && w.ohms >= 1) v.push_back (w);
    }
    return v;
}
std::string writeWires (const std::vector<Wire>& v) { std::string s; for (const auto& w : v) s += std::string (drum (w.a).id) + "." + w.from + " " + drum (w.b).id + "." + w.to + " " + spice::write (w.ohms) + "\n"; return s; }

std::string withWires (const std::string& deck, int d, const std::vector<Wire>& wires)
{
    std::string more; int n = 0;
    for (const auto& w : wires) if ((w.a == d || w.b == d) && n < kWires)
    {
        ++n; const auto i = std::to_string (n); more += "Rwire" + i + " " + (w.a == d ? w.from : w.to) + " wire" + i + " " + spice::write (w.ohms / 2 + kLine) + "\nVwire" + i + " wire" + i + " 0 WIRE" + i + " 1\n";
    }
    if (more.empty()) return deck; const auto end = deck.rfind (".end"); return end == std::string::npos ? deck + "\n" + more : deck.substr (0, end) + "* ---- to other drums\n" + more + deck.substr (end);
}

// ------------------------------------------------------------------ a board
std::unique_ptr<Board> Board::make (const std::string& text, const std::string& edits, int d, double step, const World& world, const V* vars, const std::vector<Wire>& wires, std::string* problem)
{
    const auto fail = [&] (const std::string& s) { if (problem != nullptr) *problem = s; return std::unique_ptr<Board>(); }; auto deck = read (withWires (text, d, wires));
    if (! deck.errors.empty()) return fail ((deck.errors[0].line > 0 ? "Line " + std::to_string (deck.errors[0].line) + ": " : "") + deck.errors[0].text);
    Edits::from (edits).apply (deck); if (edits.empty() && deck.nodes.size() > 0) deck.straighten(); auto b = std::make_unique<Board>(); b->circuit = std::make_shared<const Circuit> (deck); const auto& c = *b->circuit; b->drum = d;
    if (c.unknown == 0) return fail ("every node is held by a source, so there is nothing to work out"); if (c.unknown > 110) return fail ("that is " + std::to_string (c.unknown) + " nodes; 110 is what fits in real time, and then only just");
    b->scales = std::make_unique<std::atomic<float>[]> (deck.parts.size()); for (size_t i = 0; i < deck.parts.size(); ++i) b->scales[i] = (float) deck.parts[i].scale;
    if (deck.sendFrom > 0) b->send = c.slot[(size_t) deck.sendFrom];
    int n = 0; for (size_t i = 0; i < wires.size(); ++i) if ((wires[i].a == d || wires[i].b == d) && n < kWires) { const int node = deck.find (wires[i].a == d ? wires[i].from : wires[i].to); if (node > 0) b->ends[n] = { c.slot[(size_t) node], (int) i, wires[i].ohms / 2 + kLine }; ++n; }
    V sig[kSigs]; for (auto& x : sig) x = 0.0; sig[sOne] = sig[sSupply] = 1.0; sig[sAccent] = sig[sKey] = sig[sKey2] = 4.0; sig[sAmp] = 0.5; bool& metal = b->metal; for (const auto& p : deck.parts) if (p.sig >= sSq1 && p.sig <= sSq6) metal = true; b->strike = deck.strike; b->times = deck.strikes; b->apart = deck.apart; for (int q = 0; q < 6; ++q) if (deck.metal[(size_t) q] > 0) b->squares[q] = deck.metal[(size_t) q] / kSquares[q]; for (int q = sSq1; q <= sSq6; ++q) sig[q] = 0.5;
    b->batch = std::make_unique<Batch> (b->circuit, 0); b->batch->setStep (step); b->batch->refresh (vars, world, b->scales.get()); b->batch->settle (sig); b->batch->steps = b->batch->total = b->batch->troubled = 0;
    if (metal)      // the squares never stop, so what they go into has long found its balance
    {
        double ph[6] {}; for (int i = 0, many = (int) (0.3 / step); i < many; ++i) { for (int q = 0; q < 6; ++q) { ph[q] += kSquares[q] * b->squares[q] * step; ph[q] -= std::floor (ph[q]); sig[sSq1 + q] = ph[q] < 0.5 ? 1.0 : 0.0; } b->batch->step (sig); } b->batch->steps = b->batch->total = b->batch->troubled = 0;
    }
    if (deck.warm > 0) { sig[sSupply] = 0.9; for (int i = 0, many = (int) (deck.warm / step), on = (int) (2e-3 / step); i < many; ++i) { if (i == on) sig[sSupply] = 1.0; b->batch->step (sig); } b->batch->steps = b->batch->total = b->batch->troubled = 0; }      // switched on, and given time: what never stops needs a push, and a while to get going
    for (int l = 0; l < kLanes; ++l) if (! std::isfinite (b->batch->out()[l])) return fail ("it has no resting point: something in it goes to infinity"); b->rest = std::make_unique<Batch> (*b->batch); return b;
}

// ------------------------------------------------------------------ setting up
Engine::Engine() { for (auto& w : waiting) w.reserve (256); }
Engine::~Engine() { quit = true; ++bell; bell.notify_all(); for (auto& t : helpers) if (t.joinable()) t.join(); for (auto& d : drums) delete d.next.exchange (nullptr); delete nextPedal.exchange (nullptr); collect(); }
World Engine::world (const Values& v) { World w; w.celsius = v[Celsius]; w.tolerance = v[Tolerance]; w.serial = (unsigned) std::lround (v[Serial]); return w; }
void Engine::knobs (const Values& v, int d, V* k) { for (int i = 0; i < kVars; ++i) k[i] = 0.0; k[vTone] = v[(size_t) at (d, Tone)]; k[vRes] = v[(size_t) at (d, Decay)]; k[vShape] = v[(size_t) at (d, Extra)]; k[vAmount] = v[(size_t) at (d, Level)]; for (int i = 0; i < 4; ++i) k[vBend1 + i] = 1.0; }
void Engine::pedalKnobs (const Values& v, V* k) { for (int i = 0; i < kVars; ++i) k[i] = 0.0; k[vAmount] = v[Amount]; k[vTone] = v[ToneP]; }

static double bell2 (std::uint64_t seed)      // a number from the bell curve, always the same for the same seed
{
    double s = 0; for (int i = 0; i < 12; ++i) { seed += 0x9e3779b97f4a7c15ull; auto z = seed; z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull; z = (z ^ (z >> 27)) * 0x94d049bb133111ebull; z ^= z >> 31; s += (double) (z >> 11) / 9007199254740992.0; } return s - 6;
}

void Engine::prepare (double rate, const Values& v)
{
    sr = rate; os = over (v); fine = v[Quality] > 0.5f; now = v; space.prepare (rate); level = -1; skipped.fill (-1000000000); pedalIn = 0; wetL.assign (kChunk, 0.f); wetR.assign (kChunk, 0.f);
    for (int i = 0; i < kDrums; ++i)
    {
        auto& d = drums[(size_t) i]; d.awake = false; d.count = 0; d.since = 1.0; d.dc = 0.0; d.fresh = d.moved = true; d.dull = d.dark1 = d.dark2 = 0.0; for (auto& w : d.wave) w = 0.0; waiting[i].clear();
        std::uint64_t s[2][4]; std::uint64_t x = 88172645463325252ull + (std::uint64_t) i * 7919; for (auto& a : s) for (auto& y : a) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; y = x; } d.noise.seed (s[0], s[1]);
        for (int q = 0; q < 6; ++q) for (int l = 0; l < kLanes; ++l) { d.squares.ph[q].set (l, 0.137 * (q + 1) + 0.219 * l - std::floor (0.137 * (q + 1) + 0.219 * l)); d.squares.last[q] = 0.0; }
        if (d.board != nullptr) { d.board->batch = std::make_unique<Batch> (*d.board->rest); d.board->batch->setStep (1 / (sr * os)); }
    }
   #if defined (__APPLE__) && defined (__aarch64__)
    const int cores = (int) std::thread::hardware_concurrency() - 1;      // every one of them is a real core
   #else
    const int cores = (int) std::thread::hardware_concurrency() / 2;      // two of them share a core
   #endif
    if (helpers.empty()) { const int spare = hands >= 0 ? hands : std::clamp (cores - 1, 0, 2); for (int i = 0; i < spare; ++i) try { helpers.emplace_back ([this] { help(); }); } catch (...) {} }      // without them everything still plays, on one core
    const int taps = 48 * os + 1; fir.assign ((size_t) taps, 0.f); double total = 0; const auto bessel = [] (double x) { double t = 1, s = 1; for (int k = 1; k < 30; ++k) { t *= x * x / (4.0 * k * k); s += t; } return s; };
    for (int i = 0; i < taps; ++i) { const double x = i - (taps - 1) * 0.5, y = 2.0 * x / (taps - 1), c = 0.462 / os, w = bessel (8.6 * std::sqrt (std::max (0.0, 1 - y * y))) / bessel (8.6), f = x == 0 ? 2 * c : std::sin (6.283185307179586 * c * x) / (3.14159265358979 * x); fir[(size_t) i] = (float) (f * w); total += f * w; }
    for (auto& f : fir) f = (float) (f / total); const auto clear = [&] (Down& d) { for (auto& h : d.hist) h.assign ((size_t) taps * 2, 0.f); d.at = 0; d.x = d.y = {}; }; clear (clean); clear (dirty); for (auto& o : own) clear (o);
    for (auto& x : low) x = 0.0; for (auto& x : high) x = 0.0;
}

void Engine::insert (std::unique_ptr<Board> b) { collect(); if (b == nullptr) return; const auto i = (size_t) b->drum; shown[i] = b->circuit; latest[i] = b.get(); delete drums[i].next.exchange (b.release()); }
void Engine::insertPedal (std::unique_ptr<Board> b, int kind) { collect(); if (b == nullptr) { b = std::make_unique<Board>(); kind = 0; } b->drum = kind; delete nextPedal.exchange (b.release()); }      // no pedal is an empty board
void Engine::collect() { for (auto& d : done) delete d.exchange (nullptr); }
void Engine::turn (int d, int part, float scale) { auto* b = latest[(size_t) d]; const auto& c = shown[(size_t) d]; if (b != nullptr && c != nullptr && part >= 0 && part < (int) c->deck.parts.size()) { b->scales[(size_t) part] = scale; drums[(size_t) d].moved = true; } }

void Engine::swap()
{
    const auto away = [this] (std::unique_ptr<Board>& l) { if (l == nullptr) return; for (auto& d : done) { Board* none = nullptr; if (d.compare_exchange_strong (none, l.get())) { l.release(); return; } } };
    for (int i = 0; i < kDrums; ++i)
    {
        auto& d = drums[(size_t) i]; auto* n = d.next.load (std::memory_order_relaxed); if (n == nullptr) continue; if (d.board != nullptr && ! n->same && d.awake) { d.ending = Drum::Swaps; continue; }      // it fades first
        n = d.next.exchange (nullptr); if (n == nullptr) continue; const bool same = n->same && d.board != nullptr; if (same) { n->batch->adopt (*d.board->batch); } else { d.awake = false; d.dc = 0.0; d.fresh = true; }
        away (d.board); d.board.reset (n); d.moved = true; for (auto& w : d.wave) w = 0.0; if (i == chosen.load()) { for (auto& x : low) x = 0.0; for (auto& x : high) x = 0.0; seen.board = i; seen.circuit = n->circuit.get(); }
    }
    if (auto* n = nextPedal.exchange (nullptr)) { away (pedalBoard); pedalBoard.reset (n); pedalNow = n->batch != nullptr ? n->drum : 0; pedalIn = 0; }
    if (seen.board != chosen.load()) { const auto& b = drums[(size_t) chosen.load()].board; seen.board = chosen.load(); seen.circuit = b != nullptr ? b->circuit.get() : nullptr; for (auto& x : low) x = 0.0; for (auto& x : high) x = 0.0; for (int q = 0; q < Seen::kNodes; ++q) seen.lo[q] = seen.hi[q] = b != nullptr && q < b->circuit->slots ? (float) b->batch->voltage (q)[0] : 0.f; }
}

// ------------------------------------------------------------------ who hits what, and when
void Engine::strike (int d, const Hit& h) { auto& x = drums[(size_t) d]; if (x.count == kMost) return; int i = x.count++; while (i > 0 && x.hits[(size_t) i - 1].when > h.when) { x.hits[(size_t) i] = x.hits[(size_t) i - 1]; --i; } x.hits[(size_t) i] = h; seen.hits[d].fetch_add (1, std::memory_order_relaxed); }
float Engine::voltsOf (float v) { return 3.6f + 10.4f * std::pow (std::clamp (v, 0.f, 1.f), 4.f); }
float Engine::velocityOf (float volts) { return std::clamp (std::pow (std::max (0.f, volts - 3.6f) / 10.4f, 0.25f), 0.05f, 1.f); }
void Engine::push (int d, float volts, float touch, float tune, int when) { if (d >= 0 && d < kDrums && waiting[d].size() < waiting[d].capacity()) waiting[d].push_back ({ when, volts, touch, tune }); }
void Engine::silence() { for (auto& w : waiting) w.clear(); for (auto& d : drums) { d.count = 0; if (d.awake && d.ending == Drum::Stays) d.ending = Drum::Stops; } }

void Engine::sequence (int n, const Clock& c)
{
    const double per = c.bpm / 60 / sr, swing = now[Swing] * 0.125; const int p = (int) now[PatternP], length = std::max (1, patterns.length[(size_t) p].load()); const long long first = (long long) std::floor (c.beat * 4) - 1, last = (long long) std::floor ((c.beat + n * per) * 4) + 1;
    for (long long k = first; k <= last; ++k)
    {
        const double t = (double) k * 0.25 + (k & 1 ? swing : 0), long2 = 0.25 + (k & 1 ? -swing : swing); const int s = (int) (((k % length) + length) % length); { const auto when = std::llround ((t - c.beat) / per); if (when >= 0 && when < n) { seen.step = s; seen.beat = (float) t; } }
        for (int d = 0; d < kDrums; ++d)
        {
            const auto x = patterns.get (p, d, s); if (x.hit == 0 || skipped[(size_t) d] == k) continue;
            for (int r = 0; r < x.rolls; ++r)
            {
                const auto when = std::llround ((t + long2 * r / x.rolls - c.beat) / per); if (when < 0 || when >= n) continue; if (r == 0) { dice = dice * 1664525 + 1013904223; } if (x.chance < 4 && (int) (dice >> 28 & 3) >= x.chance) continue;
                const float top = 5.5f + 8.5f * now[AccentP], volts = x.hit == 1 ? voltsOf (kSoft) : x.hit == 2 ? 5.5f : top; strike (d, { (int) when, r == 0 ? volts : std::max (3.6f, volts * 0.85f), x.hit == 1 ? touchOf (kSoft) : 1.f, (float) x.tune });
            }
        }
    }
}

bool Engine::sounding() const { for (const auto& d : drums) if (d.awake) return true; return false; }

// ------------------------------------------------------------------ the circuits
void Engine::wakeUp (Drum& d, int)
{
    if (d.awake) return; d.awake = true; d.quiet = 0; d.gate = 1; d.ending = Drum::Stays; d.since = 1.0; if (d.board == nullptr || ! d.board->metal || d.slept <= 0) return;
    for (int q = 0; q < 6; ++q) { V x = d.squares.ph[q] + pitch[q] * (d.board->squares[q] * (double) d.slept); d.squares.ph[q] = x - vfloor (x); d.squares.last[q] = sel (lt (d.squares.ph[q], 0.5), 1.0, 0.0); } d.slept = 0;
}

void Engine::ready (Drum& d, int i, int n)      // the knobs, once a chunk
{
    V to[kVars]; knobs (now, i, to); const double slow = 1 - std::exp (-n / (0.012 * sr)); const bool first = d.fresh; if (d.fresh) { for (int q = 0; q < kVars; ++q) d.k[q] = to[q]; d.fresh = false; d.moved = true; }
    else for (int q = 0; q < kVars; ++q) { const V off = to[q] - d.k[q]; d.k[q] = d.k[q] + sel (lt (vabs (off), 1e-4), off, off * slow); }
    d.board->batch->refresh (d.k, worldNow, d.board->scales.get());
    // four machines, side by side
    const int m = (int) now[Machines]; const float pan = now[(size_t) at (i, Pan)], wide = now[Spread], loud = drum (i).gain * (now[(size_t) at (i, Mute)] > 0.5f ? 0.f : 1.f) / std::sqrt ((float) m); static constexpr float place[4][4] { { 0, 0, 0, 0 }, { -1, 1, 0, 0 }, { 0, -1, 1, 0 }, { -0.35f, 0.35f, -1, 1 } };
    V left (0.0), right (0.0); for (int l = 0; l < kLanes; ++l) { const float x = std::clamp (pan + wide * place[m - 1][l], -1.f, 1.f), a = (x + 1) * 0.785398f, on = l < m ? loud * 1.41421f : 0.f; left.set (l, std::cos (a) * on); right.set (l, std::sin (a) * on); d.late.set (l, m > 1 ? wide * 0.0035 * l * (0.6 + 0.4 * std::abs (bell2 ((std::uint64_t) (i * 4 + l)))) : 0.0); } const double near2 = first ? 1.0 : slow; d.left = d.left + (left - d.left) * near2; d.right = d.right + (right - d.right) * near2;
}

static SPICE_INLINE V square (V& ph, V& last, V inc)      // 0 to 1, with its corners rounded so that they don't fold back
{
    ph = ph + inc; const V over = gt (ph, 1.0); ph = ph - both (over, 1.0); const V y = sel (lt (ph, 0.5), 1.0, 0.0), rose = over, fell = gt (last - y, 0.5); const V a = ph / inc, b = (ph - 0.5) / inc; last = y;
    const V up = both (rose, (1.0 - a) * (1.0 - a) * -0.5), down = both (fell, (1.0 - b) * (1.0 - b) * 0.5); return y + up + down;      // half of the usual correction: the other half lies one step back, where the circuit has already been
}

void Engine::run (const int* who, int count, int n)
{
    struct Now { Drum* d; Batch* b; int next = 0, part = 1; double h = 0, times = 1, apart = 0; V inc[6], down { 1e-3 }; bool metal = false; float peak = 0; V sig[kSigs]; const float* gate; }; Now x[kDrums];
    const double base = 1 / (sr * os); int part = 1; const bool looking = seen.board.load (std::memory_order_relaxed) >= 0; const int eye = chosen.load (std::memory_order_relaxed);
    const auto speed = [&] (Now& q, int i, float tune) { q.d->tune = tune; const double f = std::exp2 ((tune + now[(size_t) at (i, Tune)]) / 12.0); q.h = base * f / part; q.b->setStep (q.h); for (int s = 0; s < 6; ++s) q.inc[s] = pitch[s] * (q.d->board->squares[s] * f / (os * part)); };
    for (int c = 0; c < count; ++c) { auto& d = drums[(size_t) who[c]]; float most = (float) d.tune; for (int h = 0; h < d.count; ++h) most = std::max (most, d.hits[(size_t) h].tune); part = std::max (part, (int) std::ceil (std::exp2 ((most + now[(size_t) at (who[c], Tune)]) / 12.0) / 1.27)); }
    for (int c = 0; c < count; ++c)
    {
        auto& q = x[c]; q.d = &drums[(size_t) who[c]]; q.b = q.d->board->batch.get(); q.metal = q.d->board->metal; q.down = q.d->board->strike; q.times = q.d->board->times; q.apart = q.d->board->apart; ready (*q.d, who[c], n); for (auto& s : q.sig) s = 0.0; q.sig[sOne] = 1.0; q.sig[sSupply] = (double) now[Supply]; speed (q, who[c], (float) q.d->tune); std::fill_n (q.d->l, n * os, 0.f); std::fill_n (q.d->r, n * os, 0.f);
    }
    // hiss of 130 millivolts that ends at 7.2 kHz, as the original's amplifier for it does; and the dark version for the toms, below 273 Hz
    const double a1 = 1 - std::exp (-6.283185307 * 7200 * base), hiss = 0.13 * std::sqrt (3.0) * std::sqrt ((2 - a1) / a1), g = std::tan (3.14159265 * 273 * base), k1 = 1 / 0.736, d1 = 1 / (1 + g * (g + k1)), d2 = g * d1, d3 = g * d2, dcs = 1 - std::exp (-6.283185307 * 5 * base), tck = 1 - std::exp (-base / 0.002);
    const int probe = seen.probe.load (std::memory_order_relaxed); if (looking) for (int c = 0; c < count; ++c) if (const int joints = drums[(size_t) who[c]].board->circuit->slots; who[c] == eye && (seen.of.load() != eye || seen.ofProbe.load() != probe || seen.ofJoints.load() != joints)) { for (auto& s : seen.phase) s.store (0.f, std::memory_order_relaxed); seen.of = eye; seen.ofProbe = probe; seen.ofJoints = joints; ++seen.fresh; }      // another drum, joint or circuit: the old curve isn't this one's
    for (int i = 0; i < n; ++i)
    {
        bool struck = false; for (int c = 0; c < count; ++c)
        {
            auto& q = x[c]; while (q.next < q.d->count && q.d->hits[(size_t) q.next].when <= i) { const auto& h = q.d->hits[(size_t) q.next++]; if (h.tune != q.d->tune) speed (q, who[c], h.tune); struck = struck || who[c] == eye; const bool was = q.d->peak > 1e-3f; q.d->since = -q.d->late; q.d->volts = (double) h.volts; q.d->touchTo = (double) h.touch; if (! was) q.d->touch = q.d->touchTo; q.d->quiet = 0; if (q.d->ending == Drum::Sleeps) { q.d->ending = Drum::Stays; q.d->gate = 1; } }
        }
        for (int o = 0; o < os; ++o)
        {
            for (int c = 0; c < count; ++c)
            {
                auto& q = x[c]; auto& d = *q.d; const V fresh = d.noise.next() * hiss; d.dull = d.dull + (fresh - d.dull) * a1; const V v3 = d.dull - d.dark2, v1 = d.dark1 * d1 + v3 * d2, v2 = d.dark2 + d.dark1 * d2 + v3 * d3; d.dark1 = v1 * 2.0 - d.dark1; d.dark2 = v2 * 2.0 - d.dark2; q.sig[sWhite] = fresh; q.sig[sNoise] = d.dull; q.sig[sPink] = v2; q.sig[sAccent] = d.volts;
            }
            for (int s = 0; s < part; ++s)
            {
                for (int c = 0; c < count; ++c)
                {
                    auto& q = x[c]; auto& d = *q.d; const V down2 = lt (d.since, 0.0); V on = lt (d.since, q.down); if (q.apart > 0) { const V many = vfloor (d.since * (1 / q.apart)); on = lt (d.since - vmin (many, V (q.times - 1)) * q.apart, q.down); const V past = d.since - q.times * q.apart; q.sig[sKey2] = sel (lt (past, 0.0), d.volts, sel (lt (past, q.down), 0.0, d.volts)); } else q.sig[sKey2] = sel (down2, d.volts, sel (on, 0.0, d.volts)); q.sig[sKey] = sel (down2, d.volts, sel (on, 0.0, d.volts)); q.sig[sTrig] = sel (down2, 0.0, sel (on, 1.0, 0.0)); d.since = d.since + q.h; if (q.metal) for (int z = 0; z < 6; ++z) q.sig[sSq1 + z] = square (d.squares.ph[z], d.squares.last[z], q.inc[z]);
                    if (who[c] == 8) q.sig[sChoke] = choke[(ticks + i * os + o - kChunk * os) & (kPast - 1)];
                    for (int w = 0; w < kWires; ++w) q.sig[sWire1 + w] = d.wave[w];
                }
                for (int c = 0; c < count; ++c) x[c].b->step (x[c].sig);
                if (count > 1) for (int c = 0; c < count; ++c) for (int w = 0; w < kWires; ++w)      // what leaves one end arrives at the other a step later
                {
                    const auto& e = x[c].d->board->ends[w]; if (e.slot < 0) continue; for (int c2 = c + 1; c2 < count; ++c2) for (int w2 = 0; w2 < kWires; ++w2)
                    {
                        const auto& f = x[c2].d->board->ends[w2]; if (f.slot < 0 || f.wire != e.wire) continue; auto &ea = x[c].d->wave[w], &eb = x[c2].d->wave[w2]; const V ia = (x[c].b->voltage (e.slot) - ea) * (1 / e.ohms), ib = (x[c2].b->voltage (f.slot) - eb) * (1 / f.ohms), na = eb + ib * (2 * kLine), nb = ea + ia * (2 * kLine); ea = clampv (na, -400.0, 400.0); eb = clampv (nb, -400.0, 400.0);
                    }
                }
            }
            for (int c = 0; c < count; ++c)
            {
                auto& q = x[c]; auto& d = *q.d; V y = q.b->out(); if (who[c] == 7 && d.board->send >= 0) choke[(ticks + i * os + o) & (kPast - 1)] = q.b->voltage (d.board->send); const V good = lt (vabs (y), 1e3); if (bits (good) != 15) { y = both (good, y); for (int l = 0; l < kLanes; ++l) if ((bits (good) >> l & 1) == 0) q.b->restart (l, *d.board->rest); ++seen.smoke; }      // the magic smoke got out: that machine gets a new board
                d.dc = d.dc + (y - d.dc) * dcs; y = y - d.dc; const V mag = vabs (y); q.peak = std::max (q.peak, (float) std::max (std::max (mag[0], mag[1]), std::max (mag[2], mag[3]))); d.touch += (d.touchTo - d.touch) * tck; d.l[i * os + o] = (float) (sum (y * d.left) * d.touch); d.r[i * os + o] = (float) (sum (y * d.right) * d.touch);
                if (looking && who[c] == eye)
                {
                    const int nodes = std::min (Seen::kNodes, d.board->circuit->slots); if ((o & 1) == 0) for (int z = 1; z < nodes; ++z) { const V v = q.b->voltage (z); low[z] = vmin (low[z], v); high[z] = vmax (high[z], v); }
                    if (o == os - 1) { const int to = seen.head.load (std::memory_order_relaxed); seen.trace[to] = probe > 0 && probe < nodes ? (float) q.b->voltage (probe)[0] : 0.f; seen.phase[to] = struck ? 1.f : 0.f; seen.head.store ((to + 1) & (Seen::kScope - 1), std::memory_order_release); }
                }
            }
        }
    }
    for (int c = 0; c < count; ++c)
    {
        auto& d = *x[c].d; d.peak = x[c].peak; d.count = 0; d.quiet = d.peak > 1.5e-4f ? 0 : d.quiet + n / sr;
        if (who[c] == eye && looking && (lookAt += n) > (int) (0.02 * sr)) { lookAt = 0; const int nodes = std::min (Seen::kNodes, d.board->circuit->slots); for (int z = 1; z < nodes; ++z) { seen.lo[z] = (float) low[z][0]; seen.hi[z] = (float) high[z][0]; low[z] = high[z] = x[c].b->voltage (z); } seen.rounds = (float) ((double) x[c].b->total / std::max (1LL, x[c].b->steps)); x[c].b->total = x[c].b->steps = 0; }
    }
}

// ------------------------------------------------------------------ more hands
void Engine::help()
{
    noTinyNumbers(); rosin::urgent(); unsigned heard = 0;
    for (;;) { bell.wait (heard); heard = bell.load(); if (quit) return; while (open.load (std::memory_order_acquire)) if (! takeOne()) breathe(); }
}
bool Engine::takeOne()      // a ticket: which round this is, how many jobs it has, and the next one
{
    auto t = ticket.load (std::memory_order_acquire); const int next = (int) (t & 255), count = (int) (t >> 8 & 255); if (next >= count || ! ticket.compare_exchange_strong (t, t + 1, std::memory_order_acq_rel)) return false;
    const auto& j = jobs[next]; run (j.who, j.count, jobLength); finished.fetch_add (1, std::memory_order_acq_rel); return true;
}
void Engine::together()
{
    if (alone || jobCount < 2 || helpers.empty()) { for (int i = 0; i < jobCount; ++i) run (jobs[i].who, jobs[i].count, jobLength); return; }
    if (! open.load (std::memory_order_relaxed)) { open.store (true, std::memory_order_release); ++bell; bell.notify_all(); }
    finished.store (0, std::memory_order_relaxed); ticket.store (((ticket.load (std::memory_order_relaxed) >> 16) + 1) << 16 | (std::uint64_t) jobCount << 8, std::memory_order_release);
    while (takeOne()) {} while (finished.load (std::memory_order_acquire) < jobCount) breathe();
}

// ------------------------------------------------------------------ the way out
void Engine::down (Down& d, const float* l, const float* r, float* L, float* R, int n)
{
    const int taps = (int) fir.size(); const float dc = 1 - 6.2831853f * 8.f / (float) sr;
    for (int i = 0; i < n; ++i)
    {
        for (int k = 0; k < os; ++k) { d.hist[0][(size_t) d.at] = d.hist[0][(size_t) (d.at + taps)] = l[i * os + k]; d.hist[1][(size_t) d.at] = d.hist[1][(size_t) (d.at + taps)] = r[i * os + k]; if (++d.at == taps) d.at = 0; }
        float y[2]; for (size_t c = 0; c < 2; ++c) { const float x = dot (d.hist[c].data() + d.at, fir.data(), taps); y[c] = x - d.x[c] + dc * d.y[c]; d.x[c] = x; d.y[c] = y[c]; } L[i] = y[0]; R[i] = y[1];
    }
}

void Engine::pedal (float* L, float* R, int steps)
{
    auto& b = *pedalBoard->batch; V k[kVars], sig[kSigs]; pedalKnobs (now, k); b.setStep (1 / (sr * os)); b.refresh (k, worldNow, pedalBoard->scales.get()); for (auto& x : sig) x = 0.0; sig[sOne] = 1.0; sig[sSupply] = (double) now[Supply]; const float g = decibels (now[PedalOut]);
    pedalPhase += steps / (sr * os) * now[PedalRate]; pedalPhase -= std::floor (pedalPhase); const double tri = 1 - 4 * std::abs (pedalPhase - 0.5); sig[sLfo] = V (tri, tri * 0.94, 0, 0);
    for (int i = 0; i < steps; ++i) { pedalIn = std::min (1.f, pedalIn + 1.f / (0.01f * (float) (sr * os))); sig[sIn] = V ((double) L[i], (double) R[i], 0, 0); b.step (sig); const V y = b.out(); double a = y[0], c = y[1]; if (! (std::abs (a) < 1e3 && std::abs (c) < 1e3)) { for (int q = 0; q < kLanes; ++q) b.restart (q, *pedalBoard->rest); a = c = 0; ++seen.smoke; } L[i] = (float) a * g * pedalIn; R[i] = (float) c * g * pedalIn; }
}

void Engine::chunk (float* L, float* R, int n, const Clock& c, bool play, const Outs* outs, int offset)
{
    swap(); worldNow = world (now);
    for (int q = 0; q < 6; ++q) for (int l = 0; l < kLanes; ++l) pitch[q].set (l, kSquares[q] * std::exp2 (now[Metal] / 12.0) * (1 + worldNow.tolerance * 0.045 * bell2 ((std::uint64_t) worldNow.serial * 64 + (std::uint64_t) (q * 4 + l))) * (1 - (worldNow.celsius - 27) * 0.0004) / sr);
    if (play && c.running) sequence (n, c);
    for (int i = 0; i < kDrums; ++i) { auto& w = waiting[i]; size_t kept = 0; for (auto& h : w) { if (h.when < offset + n) strike (i, { std::max (0, h.when - offset), h.volts, h.touch, h.tune }); else w[kept++] = h; } w.resize (kept); }
    // who is awake. A drum that is soldered to one that is, is too
    unsigned up = 0; for (int i = 0; i < kDrums; ++i) { auto& d = drums[(size_t) i]; if (d.board == nullptr) { d.count = 0; continue; } if (d.awake && d.ending == Drum::Swaps) { for (int h = 0; h < d.count; ++h) if (waiting[i].size() < waiting[i].capacity()) waiting[i].push_back ({ offset + n, d.hits[(size_t) h].volts, d.hits[(size_t) h].touch, d.hits[(size_t) h].tune }); d.count = 0; } if (d.count > 0) wakeUp (d, i); if (d.awake) up |= 1u << i; else d.slept += (float) n; }
    if ((up >> 7 & 1) == 0) for (int q = 0; q < n * os; ++q) choke[(ticks + q) & (kPast - 1)] = 0.0; unsigned left = 0xffff; jobCount = 0; const int length = n * os;
    if (up != 0) for (int i = 0; i < kDrums; ++i) if (left >> i & 1)
    {
        unsigned group = 1u << i, before = 0; while (group != before) { before = group; for (int q = 0; q < kDrums; ++q) if (group >> q & 1) group |= wires[q].load (std::memory_order_relaxed) & 0xffff; } left &= ~group; if ((group & up) == 0) continue;
        auto& j = jobs[jobCount++]; j.count = j.weight = 0; for (int q = 0; q < kDrums; ++q) if (group >> q & 1 && drums[(size_t) q].board != nullptr) { wakeUp (drums[(size_t) q], q); j.who[j.count++] = q; j.weight += kWeight[q]; }
    }
    std::sort (jobs, jobs + jobCount, [] (const Job& a, const Job& b) { return a.weight > b.weight; }); jobLength = n; together(); ticks += n * os;
    float cl[kChunk * 32] {}, cr[kChunk * 32] {}, dl[kChunk * 32] {}, dr[kChunk * 32] {}, sl[kChunk * 32] {}, sr2[kChunk * 32] {}; const bool pedals = pedalNow > 0 && pedalBoard != nullptr; const float fadeOut = 1 / (0.004f * (float) sr); int voices = 0;
    for (int i = 0; i < kDrums; ++i)
    {
        auto& d = drums[(size_t) i]; auto& glow = seen.glow[i]; if (! d.awake) { glow = 0; if (outs != nullptr && outs[i].L != nullptr) { const float none[kChunk * 32] {}; down (own[(size_t) i], none, none, outs[i].L + offset, outs[i].R + offset, n); } continue; }
        ++voices; const float dirt = pedals ? now[(size_t) at (i, Dirt)] : 0.f, send = now[(size_t) at (i, Send)]; const bool away = outs != nullptr && outs[i].L != nullptr; if (d.quiet > 0.12 && d.ending == Drum::Stays) d.ending = Drum::Sleeps; const bool ends = d.ending != Drum::Stays; const float by = d.ending == Drum::Sleeps ? 0.1f * fadeOut : fadeOut; float g = d.gate, top = 0;
        for (int s = 0; s < n; ++s) { g = ends ? std::max (0.f, g - by) : std::min (1.f, g + fadeOut); for (int o = 0; o < os; ++o) { const int q = s * os + o; d.l[q] *= g; d.r[q] *= g; } top = std::max (top, std::abs (d.l[s * os]) + std::abs (d.r[s * os])); }
        d.gate = g; if (away) down (own[(size_t) i], d.l, d.r, outs[i].L + offset, outs[i].R + offset, n);
        else for (int q = 0; q < length; ++q) { dl[q] += d.l[q] * dirt; dr[q] += d.r[q] * dirt; cl[q] += d.l[q] * (1 - dirt); cr[q] += d.r[q] * (1 - dirt); sl[q] += d.l[q] * send; sr2[q] += d.r[q] * send; }
        glow = std::max (top, glow.load() * std::exp (-(float) n / (0.08f * (float) sr))); if (ends && g <= 0) { d.awake = false; d.ending = Drum::Stays; d.slept = 0; d.gate = 1; d.tune = 0; }
    }
    if (pedals) { pedal (dl, dr, length); for (int q = 0; q < length; ++q) { cl[q] += dl[q]; cr[q] += dr[q]; } } down (clean, cl, cr, L, R, n); down (dirty, sl, sr2, wetL.data(), wetR.data(), n);
    float a[kChunk], b[kChunk]; std::copy_n (wetL.data(), n, a); std::copy_n (wetR.data(), n, b); space.run (a, b, n, 0, now[Echo], (float) (kEchoBeats[(int) now[EchoTime]] * 60 / c.bpm), now[EchoBack], now[Room], now[RoomSize]);
    const float goal = decibels (now[Volume]), slow = 1 - std::exp (-1.f / (0.01f * (float) sr)); if (level < 0) level = goal; const auto top = [] (float x) { const float y = std::abs (x); return y < 0.8f ? x : std::copysign (0.8f + 0.199f * std::tanh ((y - 0.8f) / 0.199f), x); }; float most = 0;
    for (int i = 0; i < n; ++i) { level += (goal - level) * slow; L[i] = top ((L[i] + a[i] - wetL[(size_t) i]) * level); R[i] = top ((R[i] + b[i] - wetR[(size_t) i]) * level); most = std::max (most, std::max (std::abs (L[i]), std::abs (R[i]))); }
    seen.voices = voices; seen.supply = now[Supply]; seen.loud = std::max (most, seen.loud.load() * std::exp (-(float) n / (0.15f * (float) sr)));
}

void Engine::render (float* L, float* R, int n, const Values& v, Clock clock, bool play, const Outs* outs)
{
    noTinyNumbers(); const auto began = std::chrono::steady_clock::now(); now = v; if (! clock.running || ! play) seen.step = -1; const double start = clock.beat;
    for (int i = 0; i < n;) { const int m = std::min ((int) kChunk, n - i); clock.beat = start + i * clock.bpm / 60 / sr; chunk (L + i, R + i, m, clock, play, outs, i); i += m; } for (auto& w : waiting) for (auto& h : w) h.when = std::max (0, h.when - n);
    open.store (false, std::memory_order_release); const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - began).count() * sr / n; seen.load = seen.load.load() + (1 - std::exp (-(float) n / (0.5f * (float) sr))) * ((float) took - seen.load.load());
}
} // namespace kb
