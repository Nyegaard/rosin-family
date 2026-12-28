// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Bench.h"
#include "Decks.h"
#include <set>
using namespace db; using namespace spice;
using P = juce::Point<float>; using R = juce::Rectangle<float>;

namespace dbui
{
static constexpr float U = 7.5f;                         // pixels per step of the plan
struct Place { float x, y; int turn; }; struct Plan { std::map<std::string, Place> parts; std::vector<std::tuple<std::string, float, float>> joints; float size = 1; };
static const std::map<std::string, Plan>& plans()
{
    static const auto all = []
    {
        std::map<std::string, Plan> m; std::string now = "all"; Plan common; for (const auto& raw : juce::StringArray::fromLines (juce::String::fromUTF8 (Decks::places_txt, Decks::places_txtSize)))
        {
            const auto l = raw.trim(); if (l.isEmpty() || l[0] == '#') continue; if (l[0] == '[') { now = l.substring (1, l.length() - 1).toStdString(); if (now != "all") { common = m["all"]; m[now] = common; } continue; }
            const auto w = juce::StringArray::fromTokens (l, " ", ""); if (w[0] == "=") m[now].size = w[1].getFloatValue(); else if (w[0] == "*") m[now].joints.push_back ({ w[1].toStdString(), w[2].getFloatValue(), w[3].getFloatValue() }); else m[now].parts[lower (w[0].toStdString())] = { w[1].getFloatValue(), w[2].getFloatValue(), w[3].getIntValue() };
        }
        return m;
    }(); return all;
}

static bool tapMoved (const std::string& s) { return s.rfind ("tap ", 0) == 0 || s.find ("\ntap ") != std::string::npos; }

static const Plan* planFor (const Deck& d, const std::string& called)      // the one that knows most of these parts
{
    const Plan* plan = nullptr; int most = 0; for (const auto& [name, pl] : plans()) if (name != "all") { int n = 0; for (const auto& p : d.parts) n += pl.parts.count (lower (p.name)) != 0; if (name == called) n += 1000; if (n > most) { most = n; plan = &pl; } } return plan;
}
float sheetOf (const Deck& d, const std::string& called) { const auto* p = planFor (d, called); size_t known = 0; if (p != nullptr) for (const auto& q : d.parts) known += p->parts.count (lower (q.name)); return p != nullptr && p->size > 1 && 2 * known > d.parts.size() ? p->size : juce::jlimit (1.f, 1.6f, std::sqrt ((float) d.parts.size() / 90.f)); }

Bench::Bench (Rig& p) : proc (p) { setMouseCursor (juce::MouseCursor::NormalCursor); setOpaque (true); }
Bench::~Bench() { lift(); }
void Bench::lift() { grip.let(); if (auto* e = proc.engine()) { e->finger = 0; e->fingerSlot = -1; } holding = false; held = 0; }

// ------------------------------------------------------------------ where everything goes
static bool isChip (const Part& p) { return p.kind == 'U' || p.kind == 'O' || p.kind == 'N' || p.kind == 'H' || p.n.size() == 4; }
static std::vector<std::pair<P, P>> pinsOf (const Part& p)          // offset and direction of each, before turning
{
    const auto n = p.n.size(); if (p.kind == 'Q' || p.kind == 'T' || p.kind == 'J' || p.kind == 'M') { std::vector<std::pair<P, P>> v { { { 0, -3 }, { 0, -1 } }, { { -3, 0 }, { -1, 0 } }, { { 0, 3 }, { 0, 1 } } }; while (v.size() < n) v.push_back ({ { 2, 2.4f }, { 0, 1 } }); return v; }
    if (p.kind == 'S') return { { { -4, 0 }, { -1, 0 } }, { { 4, 0 }, { 1, 0 } } };      // what turns the arm is a shaft, not a wire
    if (p.kind == 'U') return { { { 5, 0 }, { 1, 0 } }, { { -5, -1.5f }, { -1, 0 } }, { { -5, 1.5f }, { -1, 0 } }, { { 0, -3.6f }, { 0, -1 } }, { { 0, 3.6f }, { 0, 1 } } };
    if (p.kind == 'O') return { { { 5, 0 }, { 1, 0 } }, { { -5, -1.5f }, { -1, 0 } }, { { -5, 1.5f }, { -1, 0 } }, { { 1.5f, 3.6f }, { 0, 1 } }, { { -1.5f, 3.6f }, { 0, 1 } }, { { 0, -3.6f }, { 0, -1 } } };
    if (p.kind == 'N') return { { { 5, 0 }, { 1, 0 } }, { { -5, -1.5f }, { -1, 0 } }, { { -5, 1.5f }, { -1, 0 } }, { { 0, 3.6f }, { 0, 1 } }, { { 0, -3.6f }, { 0, -1 } } };
    if (n >= 4) return { { { 5, -1.5f }, { 1, 0 } }, { { 5, 1.5f }, { 1, 0 } }, { { -5, -1.5f }, { -1, 0 } }, { { -5, 1.5f }, { -1, 0 } } };
    if (p.kind == 'V' && p.n[1] == 0) return { { { 2.4f, 0 }, { 1, 0 } }, { { 0, 0 }, { 0, 0 } } };
    return { { { -4, 0 }, { -1, 0 } }, { { 4, 0 }, { 1, 0 } } };
}
static P turned (P p, int t) { if (t & 4) p.x = -p.x; for (int i = 0; i < (t & 3); ++i) p = { -p.y, p.x }; return p; }
P Bench::turnedBy (P p, int t) { return turned (p, t); }
juce::String Bench::jackName (const Part& p) { static const char* const n[] { "", "", "osc A", "osc B", "sub", "noise", "", "", "in", "key", "lfo", "hum", "accent", "dull hiss", "square 1", "square 2", "square 3", "square 4", "square 5", "square 6", "choke", "wire 1", "wire 2", "wire 3", "wire 4", "trigger", "hiss", "key again" }; static_assert (std::size (n) == (size_t) kSigs); return p.sig >= 0 && p.sig < kSigs ? n[p.sig] : ""; }
juce::Colour Bench::jackColour (const Part& p) { static const juce::uint32 cs[] { 0, 0, 0xffd23b2a, 0xff2d6fd0, 0xff2f9d4e, 0xffe6e6e0 }; return p.sig >= sOscA && p.sig <= sNoise ? juce::Colour (cs[p.sig]) : p.sig == sPink ? juce::Colour (0xffb9a9a0) : p.sig == sAccent || p.sig == sChoke ? juce::Colour (0xffd23b2a) : p.sig >= sSq1 && p.sig <= sSq6 ? juce::Colour (0xff2d6fd0) : p.sig >= sWire1 ? juce::Colour (0xff49d97c) : juce::Colour (0xffd8a52c); }

void Bench::lay()
{
    items.clear(); base = read (proc.deck()); const size_t nodes = base.nodes.size(); rail.assign (nodes, 0); railVolts.assign (nodes, 0); rail[0] = 1; V k[kVars]; proc.knobs (k);
    for (const auto& p : base.parts) if (p.kind == 'V' && p.n.size() > 1 && p.n[1] == 0 && p.sig == sSupply) { rail[(size_t) p.n[0]] = 1; railVolts[(size_t) p.n[0]] = p.value.at (k); }
    for (const auto& p : base.parts) if (p.kind == 'R' && lower (p.name) == "rbat") for (int i = 0; i < 2; ++i) if (rail[(size_t) p.n[(size_t) i]] && ! rail[(size_t) p.n[(size_t) (1 - i)]]) { rail[(size_t) p.n[(size_t) (1 - i)]] = 1; railVolts[(size_t) p.n[(size_t) (1 - i)]] = railVolts[(size_t) p.n[(size_t) i]]; }
    const Plan* plan = planFor (base, proc.plan());
    std::vector<R> taken; const auto finish = [&] (Item& it)
    {
        const auto& p = base.parts[(size_t) it.part]; it.pins.clear(); if (it.knob >= 0)      // two ends and, if both halves are used, the wiper
        {
            int ends[2] { p.n[0], p.n[1] }, wiper = -1; if (it.mate >= 0) { const auto& q = base.parts[(size_t) it.mate]; wiper = p.n[0] == q.n[0] || p.n[0] == q.n[1] ? p.n[0] : p.n[1]; ends[0] = p.n[0] == wiper ? p.n[1] : p.n[0]; ends[1] = q.n[0] == wiper ? q.n[1] : q.n[0]; } const auto pin = [&] (int node, P at2, P dir) { it.pins.push_back ({ node, P (it.x, it.y) * U + turned (at2, it.turn) * U, turned (dir, it.turn) }); };
            pin (ends[0], { -4, 0 }, { -1, 0 }); pin (ends[1], { 4, 0 }, { 1, 0 }); if (wiper >= 0) pin (wiper, { 0, 4 }, { 0, 1 }); it.body = R (5.2f * U, 5.2f * U).withCentre (P (it.x, it.y) * U); taken.push_back (it.body.expanded (12.f, 8.f)); return;
        }
        const auto off = pinsOf (p); for (size_t i = 0; i < p.n.size() && i < off.size(); ++i) if (! (p.kind == 'V' && i == 1 && p.n[1] == 0)) it.pins.push_back ({ p.n[i], P (it.x, it.y) * U + turned (off[i].first, it.turn) * U, turned (off[i].second, it.turn) });
        const bool two = p.n.size() == 2 || p.kind == 'S', chip = isChip (p); const float w = two ? 5.4f : chip ? 7.f : 4.8f, h = two ? 2.8f : chip ? 5.4f : 4.8f; const bool up = (it.turn & 1) != 0; it.body = R (w * U, h * U); if (up) it.body = R (h * U, w * U); it.body = it.body.withCentre (P (it.x, it.y) * U); taken.push_back (it.body.expanded (two ? 9.f : 14.f, 8.f));
    };
    std::vector<int> later; const float right = juce::jmax (12.f, (float) getWidth() / U - 6.f), low = juce::jmax (12.f, (float) getHeight() / U - 6.f);
    for (int i = 0; i < (int) base.parts.size(); ++i)
    {
        const auto& p = base.parts[(size_t) i]; bool dull = true; for (int n : p.n) dull = dull && rail[(size_t) n]; if (dull && ! (p.kind == 'V' && p.sig != sSupply)) continue;      // the power supply is under the bench
        Item it; it.part = i; it.knob = potOf (p); it.mate = otherHalf (base, i); if (it.mate >= 0 && it.mate < i) continue; if (p.x >= 0) { it.x = p.x; it.y = p.y; it.turn = p.turn; } else if (const auto at = plan != nullptr ? plan->parts.find (lower (p.name)) : std::map<std::string, Place>::const_iterator(); plan != nullptr && at != plan->parts.end()) { it.x = at->second.x; it.y = at->second.y; it.turn = at->second.turn; } else { later.push_back (i); continue; }
        finish (it); bool clash = false; for (size_t q = 0; q + 1 < taken.size(); ++q) clash = clash || taken[q].reduced (17.f, 15.f).intersects (it.body); if (clash && p.x < 0 && proc.isOwn()) { taken.pop_back(); later.push_back (i); continue; } items.push_back (std::move (it));
    }
    // the rest goes next to what it is joined to, in the first free spot on a widening square
    for (size_t left = later.size(); left > 0; --left)
    {
        size_t pick = 0; int links = -1; P where { 40, 28 }; for (size_t q = 0; q < later.size(); ++q) { P s; int n = 0; for (const auto& it : items) for (const auto& pin : it.pins) if (! rail[(size_t) pin.node]) for (int m : base.parts[(size_t) later[q]].n) if (m == pin.node) { s += pin.at / U; ++n; } if (n > links) { links = n; pick = q; if (n > 0) where = s / (float) n; else where = { 30, 28 }; } }
        Item it; it.part = later[pick]; it.knob = potOf (base.parts[(size_t) it.part]); it.mate = otherHalf (base, it.part); later.erase (later.begin() + (long) pick); bool found = false; const auto& p = base.parts[(size_t) it.part]; if (p.kind == 'V' && p.n[1] == 0) where = { 4, 28 };
        for (int ring = 0; ring < 60 && ! found; ++ring) for (int s = 0; s < (ring == 0 ? 1 : 16) && ! found; ++s) { const float a = (float) s * 0.3927f; it.x = juce::jlimit (6.f, right, where.x + (float) ring * 1.7f * std::cos (a)); it.y = juce::jlimit (6.f, low, where.y + (float) ring * 1.4f * std::sin (a)); it.turn = p.n.size() == 2 && ((ring + s) & 1) ? 1 : 0; finish (it); const auto me = taken.back(); taken.pop_back(); found = std::none_of (taken.begin(), taken.end(), [&] (const R& r) { return r.intersects (me); }); }
        finish (it); items.push_back (std::move (it));
    }
    mean.assign (nodes, 0); swing.assign (nodes, 0); route(); if (plan == nullptr) return; (void) plan;
}

void Bench::route()
{
    ++made; wires.clear(); joints.assign (base.nodes.size(), {}); std::vector<std::vector<Pin>> of (base.nodes.size()); const int tap = base.tapFrom; const bool moved = tapMoved (proc.solder());
    for (const auto& it : items) for (size_t i = 0; i < it.pins.size(); ++i) { if (moved && it.part == tap && i >= 2) continue; of[(size_t) it.pins[i].node].push_back (it.pins[i]); }
    std::map<int, std::vector<P>> extra; for (const auto& [name, pl] : plans()) { if (proc.plan().empty() ? name == "ring" && base.part ("Eo") >= 0 : name == proc.plan()) for (const auto& [node, x, y] : pl.joints) if (const int n = base.find (node); n > 0) extra[n].push_back (P (x, y) * U); } for (const auto& j : base.joints) extra[j.node].push_back (P (j.x, j.y) * U);
    for (int n = 1; n < (int) of.size(); ++n)
    {
        auto pins = of[(size_t) n]; if (pins.empty()) continue; for (const auto& p : pins) joints[(size_t) n].push_back (p.at); if (rail[(size_t) n]) continue; for (const auto& e : extra[n]) { pins.push_back ({ n, e, { 0, 0 } }); joints[(size_t) n].push_back (e); }
        // the shortest way to touch them all: each time, the nearest one that isn't on yet
        std::vector<bool> on (pins.size(), false); on[0] = true; for (size_t left = pins.size() - 1; left > 0; --left)
        {
            float best = 1e9f; size_t a = 0, b = 0; for (size_t i = 0; i < pins.size(); ++i) if (on[i]) for (size_t j = 0; j < pins.size(); ++j) if (! on[j]) { const float d = std::abs (pins[i].at.x - pins[j].at.x) + std::abs (pins[i].at.y - pins[j].at.y); if (d < best) { best = d; a = i; b = j; } }
            on[b] = true; const auto &p = pins[a], &q = pins[b]; const auto says = [] (const Pin& x, P to) { const P d = to - x.at; return x.dir.x * (d.x > 0.5f ? 1.f : d.x < -0.5f ? -1.f : 0.f) + x.dir.y * (d.y > 0.5f ? 1.f : d.y < -0.5f ? -1.f : 0.f); }; const P e1 (p.at.x, q.at.y), e2 (q.at.x, p.at.y); wires.push_back ({ n, p.at, says (p, e1) + says (q, e1) >= says (p, e2) + says (q, e2) ? e1 : e2, q.at });
        }
    }
    for (auto& it : items) if (it.knob >= 0)      // where a name gets in the way of the least
    {
        const P c (it.x * U, it.y * U); const float wide = juce::GlyphArrangement::getStringWidth (font (11.f, true), knobName (base, it.knob)) + 4; float best = 1e9f; for (P side : { P (0, 1), P (0, -1), P (1, 0), P (-1, 0) })
        {
            const auto r = R (wide, 12).withCentre (c + P (side.x * (20 + wide / 2), side.y * 25)); float bad = side.y > 0 ? 0.f : 0.5f; if (r.getX() < 12 || r.getRight() > (float) getWidth() - 8 || r.getY() < 12 || r.getBottom() > (float) getHeight() - 15) bad += 20; for (const auto& o : items) if (&o != &it) { if (o.body.intersects (r)) bad += 4; for (const auto& q : o.pins) if (r.contains (q.at)) bad += 2; } for (const auto& q : it.pins) if (R (c, q.at).expanded (2).intersects (r)) bad += 4;
            for (const auto& w : wires) for (const auto& [a, b] : { std::pair<P, P> { w.a, w.elbow }, { w.elbow, w.b } }) if (R (a, b).expanded (1.5f).intersects (r)) bad += 2; if (bad < best) { best = bad; it.name = side; }
        }
        if (best >= 2 && std::count_if (items.begin(), items.end(), [&] (const Item& o) { return o.knob == it.knob; }) > 3) it.name = {};      // there are so many of this one that a few can do without
    }
}

// ------------------------------------------------------------------ parts
static void shade (juce::Graphics& g, R r, juce::Colour c, bool upright, float corner)      // a round thing lit from above
{
    juce::ColourGradient m (c.darker (0.35f), r.getX(), r.getY(), c.darker (0.8f), upright ? r.getRight() : r.getX(), upright ? r.getY() : r.getBottom(), false); m.addColour (0.28, c.brighter (0.55f)); m.addColour (0.55, c); g.setGradientFill (m); g.fillRoundedRectangle (r, corner);
}
static juce::Colour band (int digit) { static const juce::uint32 c[] { 0xff181818, 0xff6b3a1a, 0xffd0291f, 0xffef7d1a, 0xfff2d21f, 0xff2f9a45, 0xff2b5fc4, 0xff7b3fa8, 0xff8b8f90, 0xfff3f3ee }; return juce::Colour (c[(size_t) juce::jlimit (0, 9, digit)]); }
double valueNow (Rig& proc, const Part& p) { V k[kVars]; proc.knobs (k); const double x = p.value.at (k) * p.scale; return std::isfinite (x) ? x : 0; }
double Bench::valueOf (const Part& p) const { return valueNow (proc, p); }

// ------------------------------------------------------------------ knobs that are also on the panel
int potOf (const Part& p) { if (p.kind != 'R' || p.bend > 0) return -1; const unsigned on = p.value.uses & ((1u << (vTone + 1)) - 1); if (on == 0 || (on & (on - 1)) != 0) return -1; int k = 0; while ((on >> k) != 1) ++k; return k; }
static double grows (const Part& p, int var) { V k[kVars]; for (auto& x : k) x = 0.0; const double a = p.value.at (k); k[var] = 1.0; return p.value.at (k) - a; }
static int wiperWith (const Deck& d, int part, bool back)      // back: only one that would choose this one too. Two of them can hang on one joint, and each half belongs to one
{
    const auto& p = d.parts[(size_t) part]; const int k = potOf (p); if (k < 0) return -1; for (int i = 0; i < (int) d.parts.size(); ++i)
    {
        const auto& q = d.parts[(size_t) i]; if (i == part || potOf (q) != k || grows (p, k) * grows (q, k) >= 0) continue; int same = 0; for (int a : p.n) for (int b : q.n) if (a == b) same += a == 0 ? 2 : 1; if (same == 1 && (! back || wiperWith (d, i, false) == part)) return i;
    }
    return -1;
}
int otherHalf (const Deck& d, int part) { return wiperWith (d, part, true); }
juce::String knobName (const Deck& d, int var) { static const char* const own[] { "Resonance", "Drive", "Shape", "Cutoff", "Amount", "Tone" }; const auto& k = d.knob[(size_t) var]; return k.name.empty() ? juce::String (own[(size_t) var]) : juce::String::fromUTF8 (k.name.c_str()); }
void Grip::take (int var) { let(); which = var; held = proc.knob (var); if (held != nullptr) { from = held->getValue(); held->beginChangeGesture(); } }
void Grip::move (float up, bool fine) { if (held != nullptr) held->setValueNotifyingHost (juce::jlimit (0.f, 1.f, from + up / (fine ? 1400.f : 220.f))); }
void Grip::let() { if (held != nullptr) std::exchange (held, nullptr)->endChangeGesture(); }
void Grip::home (int var) { take (var); if (held != nullptr) held->setValueNotifyingHost (held->getDefaultValue()); let(); }
float Grip::at (int var) const { const auto* p = proc.knob (var); return p != nullptr ? p->getValue() : 0.f; }
juce::String Grip::says() const { const auto c = proc.circuit(); return held == nullptr || c == nullptr ? juce::String() : knobName (c->deck, which) + "  " + (inHertz (c->deck, which) || which != vCut ? held->getCurrentValueAsText() : juce::String (juce::roundToInt (held->getValue() * 100)) + "%"); }

bool Bench::isCalm (int part) const { const auto& p = base.parts[(size_t) part]; const int in = live != nullptr ? live->deck.part (p.name) : -1; return in >= 0 && p.kind == 'U' && live->deck.parts[(size_t) in].kind == 'E'; }
P Bench::besideSound() const
{
    const P j = joints[(size_t) base.outP].back(); for (const P off : { P (-22, -4), P (24, -4), P (0, -14), P (0, 15), P (-22, 12), P (24, 12) })
    {
        const auto word = R (40, 12).withCentre (j + off); bool clear = true; for (const auto& it : items) { const bool up = (it.turn & 1) != 0; clear = clear && ! word.intersects (R (up ? 2.2f * U : 4.6f * U, up ? 4.6f * U : 2.2f * U).withCentre ({ it.x * U, it.y * U })); } if (clear) return j + off;
    }
    return j + P (-22, -4);
}
int Bench::inLive (int part) const { return live == nullptr || isCalm (part) ? -1 : live->deck.part (base.parts[(size_t) part].name); }
void Bench::drawPart (juce::Graphics& g, const Item& it) const
{
    const auto& p0 = base.parts[(size_t) it.part]; const int in = inLive (it.part); const Part& p = in >= 0 ? live->deck.parts[(size_t) in] : p0; const bool up = (it.turn & 1) != 0; const P c (it.x * U, it.y * U); const float alpha = it.cut ? 0.28f : 1.f; const juce::Graphics::ScopedSaveState keep (g); if (it.cut) g.beginTransparencyLayer (alpha);
    const auto leg = [&] (P a, P b) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawLine (a.x + 2, a.y + 4, b.x + 2, b.y + 4, 2.f); g.setColour (juce::Colour (0xffb9c0c2)); g.drawLine (a.x, a.y, b.x, b.y, 2.2f); g.setColour (juce::Colours::white.withAlpha (0.7f)); g.drawLine (a.x - 0.4f, a.y - 0.5f, b.x - 0.4f, b.y - 0.5f, 0.7f); };
    const auto shadow = [&] (R r, float corner) { g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (r.translated (3, 6), corner); };
    const auto print = [&] (const juce::String& t, R r, juce::Colour col, float size) { g.setColour (col); g.setFont (font (size, true)); g.drawText (t, r, juce::Justification::centred, false); };
    const auto lying = [&] (float w, float h) { return up ? R (h * U, w * U).withCentre (c) : R (w * U, h * U).withCentre (c); };
    if (it.knob >= 0)
    {
        for (const auto& q : it.pins) leg (q.at, c); const float r = 2.35f * U; const auto b = R (2 * r, 2 * r).withCentre (c); shadow (b, r); juce::ColourGradient m (juce::Colour (0xffd9dedc), c.x - r, c.y - r, juce::Colour (0xff6c7577), c.x + r, c.y + r, false); g.setGradientFill (m); g.fillEllipse (b); g.setColour (juce::Colour (0xff23282a)); g.fillEllipse (b.reduced (1.4f));
        for (int i = 0; i <= 10; ++i) { const float a = kDial * ((float) i / 5 - 1); const P d (std::sin (a), -std::cos (a)); g.setColour (juce::Colour (0xfff2e4c8).withAlpha (i % 5 == 0 ? 1.f : 0.6f)); g.drawLine ({ c + d * (r - 5.f), c + d * (r - 2.f) }, i % 5 == 0 ? 1.7f : 1.f); }
        print (knobName (live != nullptr ? live->deck : base, it.knob), R (90, 12).withCentre (c + P (it.name.x * (20 + juce::GlyphArrangement::getStringWidth (font (11.f, true), knobName (base, it.knob)) / 2), it.name.y * (r + 7))), juce::Colour (0xfff2e4c8), 11.f); if (it.cut) { paintCap (g, it); g.endTransparencyLayer(); } return;
    }
    if (it.pins.size() == 2) { leg (it.pins[0].at, c); leg (it.pins[1].at, c); } else if (p.kind != 'V') for (const auto& q : it.pins) if (q.node != 0 || p.kind == 'Q' || p.kind == 'T' || p.kind == 'J') leg (q.at, isChip (p) ? P (q.at.x - q.dir.x * 2 * U, q.at.y - q.dir.y * 2 * U) : c);
    switch (p.kind)
    {
        case 'R':
        {
            const auto b = lying (4.4f, 1.35f); shadow (b, 5); shade (g, b, juce::Colour (0xffd9bd8b), up, 5.f); const auto ends = [&] (float at) { const auto e = up ? R (b.getWidth() + 2.4f, 5.4f).withCentre ({ c.x, c.y + at }) : R (5.4f, b.getHeight() + 2.4f).withCentre ({ c.x + at, c.y }); shade (g, e, juce::Colour (0xffd9bd8b), up, 2.6f); }; ends (-2.0f * U); ends (2.0f * U);
            const double v = std::max (0.1, valueOf (p)); int e = (int) std::floor (std::log10 (v)) - 1; int two = juce::roundToInt (v / std::pow (10.0, e)); if (two > 99) { two /= 10; ++e; } const juce::Colour s[4] { band (two / 10), band (two % 10), e < 0 ? juce::Colour (0xffc9a13a) : band (e), juce::Colour (0xffc9a13a) }; const float at[4] { -1.15f, -0.5f, 0.15f, 1.2f };
            for (int i = 0; i < 4; ++i) { const float d = at[i] * U * ((it.turn & 2) ? -1.f : 1.f); const auto r = up ? R (b.getWidth(), 3.2f).withCentre ({ c.x, c.y + d }) : R (3.2f, b.getHeight()).withCentre ({ c.x + d, c.y }); g.setColour (s[i]); g.fillRect (r); } g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.35f), b.getX(), b.getY(), juce::Colours::black.withAlpha (0.25f), up ? b.getRight() : b.getX(), up ? b.getY() : b.getBottom(), false)); g.fillRoundedRectangle (b.reduced (2, 0), 4.f); break;
        }
        case 'C':
        {
            const double v = valueOf (p), ten = std::pow (10.0, std::floor (std::log10 (std::max (1e-15, v))) - 1); const auto name = juce::String (write (std::round (v / ten) * ten));
            if (v >= 0.9e-6) { const auto b = lying (4.2f, 2.f); shadow (b, 3); shade (g, b, juce::Colour (0xff2c4f9e), up, 3.f); const auto s = up ? b.withTrimmedTop (b.getHeight() * 0.72f).withTrimmedBottom (4) : b.withTrimmedLeft (b.getWidth() * 0.72f).withTrimmedRight (4); g.setColour (juce::Colour (0xffc9d3e6).withAlpha (0.8f)); g.fillRect (s); print (name, up ? b.withTrimmedBottom (b.getHeight() * 0.3f) : b.withTrimmedRight (b.getWidth() * 0.3f), juce::Colours::white, up ? 9.f : 10.5f); }
            else if (v < 0.9e-9) { const auto b = R (2.5f * U, 2.5f * U).withCentre (c); shadow (b, 10); g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8b465), b.getX(), b.getY(), juce::Colour (0xffa8662a), b.getRight(), b.getBottom(), false)); g.fillEllipse (b); print (name, b, juce::Colour (0xff3a2410), 9.f); }
            else { const auto b = up ? R (2.9f * U, 3.f * U).withCentre (c) : R (3.6f * U, 2.3f * U).withCentre (c); shadow (b, 6); g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff5854a), b.getX(), b.getY(), juce::Colour (0xffa33714), b.getRight(), b.getBottom(), false)); g.fillRoundedRectangle (b, 6.f); g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawLine (b.getX() + 4, b.getY() + 3, b.getRight() - 6, b.getY() + 3, 1.6f); print (name, b, juce::Colour (0xff2a0d04), 11.f); }
            break;
        }
        case 'L': { const auto b = R (3.7f * U, 3.7f * U).withCentre (c); shadow (b, 14); juce::Path ring; ring.addEllipse (b); ring.addEllipse (b.reduced (8.5f)); ring.setUsingNonZeroWinding (false); g.setColour (juce::Colour (0xff3d5c46)); g.fillPath (ring); for (int i = 0; i < 20; ++i) { const float a = (float) i * 0.31416f; g.setColour (i % 2 ? juce::Colour (0xffd9803a) : juce::Colour (0xffb35f22)); g.drawLine (c.x + 5.2f * std::cos (a), c.y + 5.2f * std::sin (a), c.x + 14.2f * std::cos (a + 0.14f), c.y + 14.2f * std::sin (a + 0.14f), 2.6f); } break; }
        case 'S': { const auto b = R (3.4f * U, 3.4f * U).withCentre (c); shadow (b, 14); g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0d08a), c.x - 8, c.y - 9, juce::Colour (0xff8a6420), c.x + 9, c.y + 11, true)); g.fillEllipse (b); g.setColour (juce::Colour (0xff2a2016)); g.fillEllipse (b.reduced (4.5f)); print (write (valueOf (p)), b, juce::Colour (0xfff0d9a4), 11.f); break; }
        case 'D':
        {
            const auto* m = live != nullptr ? live->deck.model (p.model) : base.model (p.model); const bool led = m != nullptr && m->get ("LED", 0) > 0; const bool back = it.turn == 2 || it.turn == 3;
            if (led) { const auto b = R (2.6f * U, 2.6f * U).withCentre (c); shadow (b, 10); const auto col = ledBody (p.model); g.setGradientFill (juce::ColourGradient (col.brighter (0.7f), c.x - 5, c.y - 6, col.darker (0.3f), c.x + 6, c.y + 8, true)); g.fillEllipse (b); g.setColour (juce::Colours::white.withAlpha (0.6f)); g.fillEllipse (c.x - 6, c.y - 7, 5, 4); }
            else { const auto b = lying (2.9f, 1.25f); shadow (b, 5); const auto glass = p.model.rfind ("ZENER", 0) == 0 ? juce::Colour (0xff7fa7c9) : p.model == "1N34A" ? juce::Colour (0xffd9dccf) : p.model == "1N5817" ? juce::Colour (0xff33383a) : juce::Colour (0xffe07b3a); shade (g, b, glass, up, 4.5f); const float d = 0.95f * U * (back ? -1.f : 1.f); g.setColour (p.model == "1N5817" ? juce::Colours::white : juce::Colour (0xff141414)); g.fillRect (up ? R (b.getWidth(), 3.4f).withCentre ({ c.x, c.y + d }) : R (3.4f, b.getHeight()).withCentre ({ c.x + d, c.y })); g.setColour (juce::Colours::white.withAlpha (0.5f)); if (up) g.fillRect (b.getX() + 2.f, b.getY() + 3, 1.3f, b.getHeight() - 6); else g.fillRect (b.getX() + 3, b.getY() + 2.f, b.getWidth() - 6, 1.3f); }
            break;
        }
        case 'Q': case 'J': case 'M':
        {
            const bool can = p.model == "AC127" || p.model == "AC128" || p.model == "BC109C", big = p.model == "2N3055"; if (can || big) { const float r = big ? 17.f : 12.5f; const auto b = R (2 * r, 2 * r).withCentre (c); shadow (b, r); juce::ColourGradient m (juce::Colour (0xffeef1ee), c.x - r, c.y - r, juce::Colour (0xff6c7577), c.x + r, c.y + r, false); m.addColour (0.5, juce::Colour (0xffb1babb)); g.setGradientFill (m); g.fillEllipse (b); g.setColour (juce::Colour (0xff58605f)); g.drawEllipse (b.reduced (2.5f), 1.f); print (juce::String (p.model).substring (0, 6), b, juce::Colour (0xff222829), 8.5f); break; }
            juce::Path d; d.addCentredArc (0, 0, 13.f, 13.f, 0, -2.25f, 2.25f, true); d.closeSubPath(); const P f = turned ({ 1, 0 }, it.turn); d.applyTransform (juce::AffineTransform::rotation (std::atan2 (f.y, f.x) + juce::MathConstants<float>::halfPi).translated (c.x, c.y)); g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillPath (d, juce::AffineTransform::translation (3, 6)); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff565b5e), c.x - 9, c.y - 11, juce::Colour (0xff121416), c.x + 9, c.y + 12, false)); g.fillPath (d); g.setColour (juce::Colours::white.withAlpha (0.16f)); g.strokePath (d, juce::PathStrokeType (1.f)); print (juce::String (p.model).replace ("2N", "").replace ("2S", ""), R (26, 12).withCentre (c), juce::Colour (0xffd4d8d5), 9.f); break;
        }
        case 'T': { const float r = 16.f; const auto b = R (2 * r, 2 * r).withCentre (c); shadow (b, r); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4b4a45), c.x, c.y, juce::Colour (0xff20201f), c.x, c.y + r, true)); g.fillEllipse (b); g.setColour (juce::Colour (0xff878c88)); g.drawRoundedRectangle (R (19, 14).withCentre (c), 4.f, 2.4f); for (int i = 0; i < 9; ++i) { const float a = (float) i * 0.698f; g.setColour (juce::Colour (0xffc9cfcc)); g.fillEllipse (c.x + 12.6f * std::cos (a) - 1.1f, c.y + 12.6f * std::sin (a) - 1.1f, 2.2f, 2.2f); } break; }
        case 'U': case 'O': case 'N': case 'H': { const auto b = R (6.4f * U, 4.6f * U).withCentre (c); shadow (b, 3); for (int i = 0; i < 4; ++i) for (int s : { -1, 1 }) { const float x = c.x + ((float) i - 1.5f) * 11.f, y = c.y + (float) s * 2.3f * U; g.setColour (juce::Colour (0xffc7cdcc)); g.drawLine (x, y, x + (float) s * 1.5f, y + (float) s * 6.f, 2.6f); } g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4f52), b.getX(), b.getY(), juce::Colour (0xff17191b), b.getX(), b.getBottom(), false)); g.fillRoundedRectangle (b, 2.5f); g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (b.getX() + 4, c.y - 3, 6, 6); print (p.model, b, juce::Colour (0xffcfd4d0), 10.5f); break; }
        case 'E': case 'G':
            if (p.n.size() == 4) { const auto b = R (6.4f * U, 4.4f * U).withCentre (c); shadow (b, 4); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff35597a), b.getX(), b.getY(), juce::Colour (0xff15293b), b.getX(), b.getBottom(), false)); g.fillRoundedRectangle (b, 4.f); juce::Path t; const bool left = (it.turn & 3) == 2; const float s = left ? -1.f : 1.f; t.addTriangle (c.x - 9 * s, c.y - 9, c.x - 9 * s, c.y + 3, c.x + 7 * s, c.y - 3); g.setColour (juce::Colour (0xffd7e4ec)); g.strokePath (t, juce::PathStrokeType (1.3f)); const double v = valueOf (p); print (std::abs (v) < 1e-9 ? juce::String ("off") : p.kind == 'E' ? "x" + (v < 10 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) : juce::String (write (std::round (v * 1e6) * 1e-6)) + "S", b.withTrimmedTop (b.getHeight() * 0.62f), juce::Colour (0xffd7e4ec), 9.f); break; }
            [[fallthrough]];
        case 'I': case 'V':
        {
            if (p.kind == 'V' && p0.n[1] == 0) { const auto colr = jackColour (p); const float r = 12.f; const auto b = R (2 * r, 2 * r).withCentre (c); shadow (b, r); leg (it.pins[0].at, c); g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f4f0), c.x - r, c.y - r, juce::Colour (0xff6f7879), c.x + r, c.y + r, false)); g.fillEllipse (b); g.setGradientFill (juce::ColourGradient (colr.brighter (0.4f), c.x - 6, c.y - 7, colr.darker (0.4f), c.x + 6, c.y + 8, false)); g.fillEllipse (b.reduced (3.f)); g.setColour (juce::Colour (0xff1a1a1a)); g.fillEllipse (b.reduced (8.5f)); print (jackName (p), R (44, 12).withCentre ({ c.x + 4, c.y + r + 8 }), juce::Colour (0xfff2e4c8), 11.f); break; }
            const float r = 12.f; const auto b = R (2 * r, 2 * r).withCentre (c); shadow (b, r); juce::ColourGradient m (juce::Colour (0xfff0e2b8), c.x - r, c.y - r, juce::Colour (0xff7b5f22), c.x + r, c.y + r, false); g.setGradientFill (m); g.fillEllipse (b); const P d = turned ({ 1, 0 }, it.turn); juce::Path a; a.addArrow ({ c.x - d.x * 8, c.y - d.y * 8, c.x + d.x * 8, c.y + d.y * 8 }, 2.f, 8.f, 6.f); g.setColour (juce::Colour (0xff2d2410)); g.fillPath (a); const juce::String t = p.sig == sCut ? "cutoff" : p.sig == sAmp ? "volume" : p.sig == sKey ? "key" : ""; if (t.isNotEmpty()) print (t, R (50, 12).withCentre (up ? P (c.x + 27, c.y + 2) : P (c.x, c.y + r + 8)), juce::Colour (0xfff2e4c8), 11.f); break;
        }
        default: break;
    }
    if (it.cut) g.endTransparencyLayer();
}

void Bench::paintCap (juce::Graphics& g, const Item& it) const      // cream points to what the original had, red to what is ours
{
    const P c (it.x * U, it.y * U); const float r = 1.42f * U, a = kDial * (2 * grip.at (it.knob) - 1); const P d (std::sin (a), -std::cos (a)); g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillEllipse (R (2 * r, 2 * r).withCentre (c + P (1.5f, 3.f))); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a5f61), c.x - r * 0.7f, c.y - r * 0.8f, juce::Colour (0xff101213), c.x + r * 0.7f, c.y + r * 0.9f, false)); g.fillEllipse (R (2 * r, 2 * r).withCentre (c));
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawEllipse (R (1.36f * r, 1.36f * r).withCentre (c), 0.8f); g.setColour (live != nullptr && live->deck.knob[(size_t) it.knob].ours ? juce::Colour (0xffff6a4d) : juce::Colour (0xfffff4dc)); g.drawLine ({ c + d * (0.2f * r), c + d * (r - 0.8f) }, 2.4f);
}

static void drawPlate (juce::Graphics& g, R all)
{
    // a cutting mat, and on it a sheet of copper that has seen some years
    g.fillAll (juce::Colour (0xff1c514b)); g.setColour (juce::Colours::white.withAlpha (0.07f)); for (float x = 0; x < all.getWidth(); x += 15) g.fillRect (x, 0.f, 1.f, all.getHeight()); for (float y = 0; y < all.getHeight(); y += 15) g.fillRect (0.f, y, all.getWidth(), 1.f);
    const auto sheet = all.reduced (7.f); g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (sheet.translated (2, 3), 4.f); juce::ColourGradient cu (juce::Colour (0xff8a5238), sheet.getX(), sheet.getY(), juce::Colour (0xff54301f), sheet.getRight(), sheet.getBottom(), false); cu.addColour (0.35, juce::Colour (0xff70402a)); cu.addColour (0.6, juce::Colour (0xff7a4730)); g.setGradientFill (cu); g.fillRoundedRectangle (sheet, 4.f);
    juce::Random dice (4); for (int i = 0; i < 900; ++i) { const float y = sheet.getY() + dice.nextFloat() * sheet.getHeight(), x = sheet.getX() + dice.nextFloat() * sheet.getWidth(), w = 20 + 120 * dice.nextFloat(); g.setColour ((dice.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.014f + 0.02f * dice.nextFloat())); g.fillRect (R (x, y, std::min (w, sheet.getRight() - x), 1.f)); } for (int i = 0; i < 26; ++i) { const float r = 14 + 50 * dice.nextFloat(); const P c (sheet.getX() + dice.nextFloat() * sheet.getWidth(), sheet.getY() + dice.nextFloat() * sheet.getHeight()); const juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (sheet.toNearestInt()); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2f1a10).withAlpha (0.2f), c.x, c.y, juce::Colours::transparentBlack, c.x + r, c.y, true)); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r); }
}
void Bench::draw()
{
    const float z = juce::jlimit (1.f, 3.f, (float) juce::Component::getApproximateScaleFactorForComponent (this) * 1.5f); picture = juce::Image (juce::Image::RGB, juce::roundToInt ((float) getWidth() * z), juce::roundToInt ((float) getHeight() * z), false); juce::Graphics g (picture); g.addTransform (juce::AffineTransform::scale (z)); const auto all = getLocalBounds().toFloat();
    if (plate.getBounds() != picture.getBounds()) { plate = juce::Image (juce::Image::RGB, picture.getWidth(), picture.getHeight(), false); juce::Graphics on (plate); on.addTransform (juce::AffineTransform::scale (z)); drawPlate (on, all); }
    g.drawImage (plate, all);
    // brass rods. First what they throw on the copper, then the rods
    const auto rods = [&] (P off, juce::Colour c, float w) { g.setColour (c); for (const auto& r : wires) { juce::Path p; p.startNewSubPath (r.a + off); p.lineTo (r.elbow + off); p.lineTo (r.b + off); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); } }; rods ({ 3, 6 }, juce::Colours::black.withAlpha (0.38f), 3.2f); rods ({}, juce::Colour (0xff8a6420), 4.f); rods ({ -0.3f, -0.4f }, juce::Colour (0xffe2b84e), 2.6f); rods ({ -0.7f, -0.9f }, juce::Colour (0xfffff0b8).withAlpha (0.8f), 0.8f);
    // to the copper, and to the power supply under the bench
    for (const auto& it : items) for (const auto& q : it.pins) if (rail[(size_t) q.node] && ! it.cut)
    {
        if (q.node == 0) { const auto& p = base.parts[(size_t) it.part]; if (p.n.size() == 4 || p.kind == 'I') { if (p.n.size() == 4) continue; } g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe6ebea), q.at.x - 3, q.at.y - 3, juce::Colour (0xff7b8686), q.at.x + 5, q.at.y + 5, true)); g.fillEllipse (R (11, 9).withCentre (q.at)); continue; }
        const double v = railVolts[(size_t) q.node]; const auto c = v > 100 ? juce::Colour (0xffff8a2a) : v > 0 ? juce::Colour (0xffd93025) : juce::Colour (0xff2f62c9); const P e = q.at + q.dir * 11.f; juce::Path w; w.startNewSubPath (q.at); w.lineTo (e); g.setColour (juce::Colours::black.withAlpha (0.4f)); g.strokePath (w, juce::PathStrokeType (4.f), juce::AffineTransform::translation (2, 4)); g.setColour (c); g.strokePath (w, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.setColour (juce::Colour (0xfff2e4c8)); g.setFont (font (10.f)); const auto t = (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)); const auto just = q.dir.x > 0.5f ? juce::Justification::centredLeft : q.dir.x < -0.5f ? juce::Justification::centredRight : juce::Justification::centred; const P at = e + q.dir * 3.f; { const auto w1 = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 4; const auto tag = q.dir.x > 0.5f ? R (at.x - 1, at.y - 6, w1, 12) : q.dir.x < -0.5f ? R (at.x - w1 + 1, at.y - 6, w1, 12) : R (w1, 12).withCentre (at + q.dir * 5.f); g.setColour (juce::Colour (0xff4a2a1c).withAlpha (0.75f)); g.fillRoundedRectangle (tag, 3.f); g.setColour (juce::Colour (0xfff2e4c8)); } g.drawText (t, q.dir.x > 0.5f ? R (at.x, at.y - 6, 30, 12) : q.dir.x < -0.5f ? R (at.x - 30, at.y - 6, 30, 12) : R (30, 12).withCentre (at + q.dir * 5.f), just, false);
    }
    for (const auto& it : items) drawPart (g, it);
    // a drop of solder where they meet
    for (size_t n = 1; n < joints.size(); ++n) if (! rail[n]) for (const auto& j : joints[n]) { g.setGradientFill (juce::ColourGradient (juce::Colours::white, j.x - 2, j.y - 2.4f, juce::Colour (0xff818b8c), j.x + 3, j.y + 3, true)); g.fillEllipse (R (7.4f, 7.4f).withCentre (j)); }
    // what a hand can do here
    g.setColour (juce::Colour (0xfff2e4c8)); g.setFont (font (11.f)); for (const auto& [node, t] : { std::pair<int, const char*> { base.senseA, "pitch A" }, { base.senseB, "pitch B" }, { base.senseCut, "cutoff" } }) if (node > 0 && ! joints[(size_t) node].empty()) { const auto j = joints[(size_t) node][0]; g.drawText (t, R (50, 12).withCentre (j - P (0, 11)), juce::Justification::centred, false); }
    if (base.outP > 0 && ! joints[(size_t) base.outP].empty()) g.drawText ("sound", R (40, 12).withCentre (besideSound()), juce::Justification::centred, false); stale = false;
}

// ------------------------------------------------------------------ alive
int Bench::slotOf (int node) const { if (live == nullptr || node < 0 || node >= (int) base.nodes.size()) return -1; const int n = live->deck.find (base.nodes[(size_t) node]); return n >= 0 ? live->slot[(size_t) n] : -1; }
P Bench::nearest (int node, P to) const { P best = to; float d = 1e9f; if (node >= 0 && node < (int) joints.size()) for (const auto& j : joints[(size_t) node]) if (j.getDistanceFrom (to) < d) { d = j.getDistanceFrom (to); best = j; } return best; }
juce::Path Bench::cable (P a, P b, float sag) const { juce::Path p; const float d = a.getDistanceFrom (b), s = sag * (18 + d * 0.22f); p.startNewSubPath (a); p.cubicTo (a.x + (b.x - a.x) * 0.2f, a.y + (b.y - a.y) * 0.2f + s, a.x + (b.x - a.x) * 0.8f, a.y + (b.y - a.y) * 0.8f + s, b.x, b.y); return p; }

void Bench::sync()
{
    if (const unsigned b = proc.boards.load(); b != seen || proc.circuit() != live)
    {
        seen = b; live = proc.circuit(); const auto t = proc.deck(); if (t != text || items.empty()) { text = t; soldered = "?"; lift(); wiring = false; overPart = overNode = fromNode = turning = -1; lay(); }      // nothing in the hands: it may not be there any more
        if (const auto s = proc.solder(); s != soldered) { soldered = s; route(); } for (auto& it : items) { bool cut = false; if (live != nullptr) for (const auto& n : partsOf (it.part)) cut = cut || live->deck.part (n) < 0; made += cut != it.cut; it.cut = cut; } stale = true;
        if (base.find (proc.probe) <= 0 || joints[(size_t) base.find (proc.probe)].empty()) { proc.probe.clear(); for (const char* n : { "tap", "x", "out", "c" }) if (const int k = base.find (n); proc.probe.empty() && k > 0 && ! joints[(size_t) k].empty()) proc.probe = n; if (proc.probe.empty() && base.outP > 0 && ! joints[(size_t) base.outP].empty()) proc.probe = base.nodes[(size_t) base.outP]; }
    }
    auto* e = proc.engine(); if (e == nullptr) return; e->seen.probe = slotOf (base.find (proc.probe)); phase += 0.04f;
    const bool ours = e->seen.circuit.load() == live.get(); for (size_t n = 1; n < mean.size(); ++n) { const int s = ours ? slotOf ((int) n) : -1; if (s < 0 || s >= RigSeen::kNodes) continue; const float lo = e->seen.lo[s].load(), hi = e->seen.hi[s].load(); mean[n] += (0.5f * (lo + hi) - mean[n]) * 0.4f; const float w = hi - lo; swing[n] += (w - swing[n]) * (w > swing[n] ? 0.7f : 0.18f); }
    if (! stale) for (auto& it : items) { const auto& p = base.parts[(size_t) it.part]; if (p.value.plain() || it.knob >= 0 || (p.kind != 'R' && p.kind != 'C')) continue; char t[32]; std::snprintf (t, sizeof t, "%.1e", valueOf (p)); if (it.value != t) { it.value = t; stale = true; } }      // the bands follow the knobs
    if (fromNode > 0 && ! wiring && ++held > 7) { holding = true; e->fingerSlot = slotOf (fromNode); e->finger = juce::jmin (1.f, e->finger.load() + 0.035f); }
    if (overNode > 0) words = describeNode (overNode); else if (overPart >= 0) words = describe (overPart); repaint();
}

void Bench::paint (juce::Graphics& g)
{
    if (stale || picture.isNull()) draw(); g.drawImage (picture, getLocalBounds().toFloat()); for (const auto& it : items) if (it.knob >= 0 && ! it.cut) paintCap (g, it); auto* e = proc.engine(); if (e == nullptr) return; const float power = juce::jlimit (0.f, 1.5f, e->seen.supply.load());
    // every joint shows its voltage: red above the copper, blue below, wider when it moves more
    for (size_t n = 1; n < joints.size(); ++n) if (! rail[n] && ! joints[n].empty())
    {
        const float s = juce::jlimit (0.f, 1.f, std::log10 (1 + swing[n] * 200) / 3.2f); if (s < 0.02f) continue; const auto c = mean[n] >= 0 ? juce::Colour (0xffffa040).interpolatedWith (juce::Colour (0xffff3020), juce::jlimit (0.f, 1.f, mean[n] / 12)) : juce::Colour (0xff60d0ff).interpolatedWith (juce::Colour (0xff3050ff), juce::jlimit (0.f, 1.f, -mean[n] / 12)); const float r = 5 + 13 * s;
        for (const auto& j : joints[n]) { g.setGradientFill (juce::ColourGradient (c.withAlpha (0.25f + 0.5f * s), j.x, j.y, c.withAlpha (0.f), j.x + r, j.y, true)); g.fillEllipse (R (2 * r, 2 * r).withCentre (j)); }
    }
    // valves are warm, LEDs carry a current
    for (const auto& it : items) if (! it.cut)
    {
        const auto& p = base.parts[(size_t) it.part]; const P c (it.x * U, it.y * U); if (p.kind == 'T') { const float a = juce::jlimit (0.f, 1.f, power * power * 0.75f); g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffc060).withAlpha (a), c.x, c.y, juce::Colour (0xffff5010).withAlpha (0.f), c.x + 15, c.y, true)); g.fillEllipse (R (30, 30).withCentre (c)); }
        if (p.kind == 'S') { const float on = touchNow (p.name); if (on > 0.02f) { const float r = 13 + 9 * on; g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffc861).withAlpha (0.85f * on), c.x, c.y, juce::Colour (0x00ffc861), c.x + r, c.y, true)); g.fillEllipse (R (2 * r, 2 * r).withCentre (c)); } }
        if ((p.kind == 'D' || p.kind == 'H') && live != nullptr) { const int in = live->deck.part (p.name); if (in < 0) continue; const auto& q = live->deck.parts[(size_t) in]; const float on = ledNow (q.name); const auto col = ledLight (q.model); if (on > 0) { const float r = 12 + 16 * on; g.setGradientFill (juce::ColourGradient (col.brighter (0.6f).withAlpha (on), c.x, c.y, col.withAlpha (0.f), c.x + r, c.y, true)); g.fillEllipse (R (2 * r, 2 * r).withCentre (c)); } }
    }
    // what was soldered
    const auto wire = [&] (P a, P b, juce::Colour c, float sag, float strength) { const auto p = cable (a, b, sag); g.setColour (juce::Colours::black.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (4.f), juce::AffineTransform::translation (4, 8)); g.setColour (c.darker (0.5f)); g.strokePath (p, juce::PathStrokeType (4.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.setColour (c.withMultipliedSaturation (0.35f + 0.65f * strength).withMultipliedBrightness (0.6f + 0.4f * strength)); g.strokePath (p, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.setColour (juce::Colours::white.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (0.9f), juce::AffineTransform::translation (-0.5f, -0.9f)); for (P q : { a, b }) { g.setColour (juce::Colour (0xffe3e8e6)); g.fillEllipse (R (9, 9).withCentre (q)); } return p; };
    for (const auto& w : bentWires())
    {
        const int i = w.slot; const float s = proc.bend (i); const auto path = wire (w.a, w.b, col::bend[(size_t) i], i % 2 ? -1.f : 1.f, s); const P m = path.getPointAlongPath (path.getLength() * 0.5f); const auto t = w.tag; const auto f = font (11.f, true); const auto tag = R (juce::GlyphArrangement::getStringWidth (f, t) + 12, 15).withCentre (m); g.setColour (juce::Colour (0xff1d2527)); g.fillRoundedRectangle (tag, 7.f); g.setColour (col::bend[(size_t) i]); g.drawRoundedRectangle (tag, 7.f, 1.4f); g.setColour (juce::Colours::white); g.setFont (f); g.drawText (t, tag, juce::Justification::centred, false);
    }
    { int i = 0; for (const auto& w : tapWires()) { wire (w.first, w.second, i == 0 ? juce::Colour (0xffe9ede6) : juce::Colour (0xff70b590), i == 0 ? 0.7f : 1.f, 1); ++i; } }
    // the probe
    if (const int n = base.find (proc.probe); n > 0 && ! joints[(size_t) n].empty()) { const P j = joints[(size_t) n][0], end = j + P (30, -34); juce::Path lead; lead.startNewSubPath (end); lead.cubicTo (end.x + 30, end.y - 30, (float) getWidth() - 60, 20, (float) getWidth(), 34); g.setColour (juce::Colours::black.withAlpha (0.3f)); g.strokePath (lead, juce::PathStrokeType (3.4f), juce::AffineTransform::translation (3, 6)); g.setColour (juce::Colour (0xff2b2f30)); g.strokePath (lead, juce::PathStrokeType (3.2f)); g.setColour (juce::Colour (0xffc8cfcc)); g.drawLine ({ j, j + (end - j) * 0.35f }, 1.8f); g.setColour (juce::Colour (0xffffd23c)); g.drawLine ({ j + (end - j) * 0.3f, end }, 6.5f); g.setColour (juce::Colour (0xffb98a10)); g.drawLine ({ j + (end - j) * 0.55f, j + (end - j) * 0.62f }, 7.5f); }
    // the hand
    if (overPart >= 0) for (const auto& it : items) if (it.part == overPart) { g.setColour (col::amber.withAlpha (0.9f)); g.drawRoundedRectangle (it.body.expanded (3), it.knob >= 0 ? it.body.getWidth() / 2 + 3 : 6.f, 1.6f); if (const auto t = handWords(); t.isNotEmpty()) { const auto b = R (juce::jmax (54.f, juce::GlyphArrangement::getStringWidth (font (13.f, true), t) + 14), 18).withCentre (it.body.getCentre().translated (0, -it.body.getHeight() / 2 - 16)); g.setColour (juce::Colour (0xff1d2527)); g.fillRoundedRectangle (b, 4.f); g.setColour (col::amber); g.setFont (font (13.f, true)); g.drawText (t, b, juce::Justification::centred); } }
    if (overNode > 0) for (const auto& j : joints[(size_t) overNode]) { g.setColour (juce::Colours::white.withAlpha (0.9f)); g.drawEllipse (R (15, 15).withCentre (j), 1.8f); }
    if (wiring && fromNode >= 0) { const P a = nearest (fromNode, mouseAt); g.setColour (col::amber); g.strokePath (cable (a, mouseAt, 0.6f), juce::PathStrokeType (3.f)); g.fillEllipse (R (8, 8).withCentre (mouseAt)); }
    if (holding) { const float f = e->finger.load(), r = 16 + 5 * f + std::sin (phase * 8) * f; g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2b48f).withAlpha (0.92f), mouseAt.x - 5, mouseAt.y - 6, juce::Colour (0xffc07850).withAlpha (0.75f), mouseAt.x + r, mouseAt.y + r, true)); g.fillEllipse (R (2 * r, 2.3f * r).withCentre (mouseAt.translated (0, r * 0.5f))); g.setColour (juce::Colour (0xffffe0cc).withAlpha (0.8f)); g.drawEllipse (R (r, r).withCentre (mouseAt.translated (0, r * 0.3f)), 1.4f); }
}

std::vector<Bench::Bent> Bench::bentWires() const
{
    std::vector<Bent> all; const auto edits = Edits::from (proc.solder()); for (int i = 0; i < 4; ++i)
    {
        const auto w = juce::StringArray::fromTokens (juce::String (edits.get ("bend", std::to_string (i + 1))), " ", ""); if (w.size() < 4) continue; const int a = base.find (w[1].toStdString()), b = base.find (w[2].toStdString()); if (a < 0 || b < 0) continue; P pa, pb; float d = 1e9f; const auto ground = [&] (P near2) { return P (near2.x + 14, near2.y + 34); };
        if (a == 0 || b == 0) { const int k = a == 0 ? b : a; if (joints[(size_t) k].empty()) continue; pa = joints[(size_t) k][0]; pb = ground (pa); if (a == 0) std::swap (pa, pb); } else for (const auto& x : joints[(size_t) a]) for (const auto& y : joints[(size_t) b]) if (x.getDistanceFrom (y) < d) { d = x.getDistanceFrom (y); pa = x; pb = y; } if (d > 1e8f && a > 0 && b > 0) continue;
        all.push_back ({ i, a, b, pa, pb, w[3] + (w[0].equalsIgnoreCase ("R") ? juce::String::fromUTF8 ("\xce\xa9") : w[0].equalsIgnoreCase ("C") ? juce::String ("F") : juce::String()) });
    }
    return all;
}
std::vector<std::pair<P, P>> Bench::tapWires() const
{
    std::vector<std::pair<P, P>> all; if (live != nullptr && live->deck.tapFrom >= 0 && tapMoved (proc.solder())) for (const auto& it : items) if (it.part == base.tapFrom && it.pins.size() == 4) { const auto& q = live->deck.parts[(size_t) live->deck.tapFrom]; for (int i = 2; i < 4; ++i) if (const int n = base.find (live->deck.nodes[(size_t) q.n[(size_t) i]]); n > 0) all.push_back ({ it.pins[(size_t) i].at, nearest (n, it.pins[(size_t) i].at) }); } return all;
}
float Bench::touchNow (const std::string& part) const
{
    auto* e = proc.engine(); const int in = live != nullptr ? live->deck.part (part) : -1; if (e == nullptr || in < 0 || live->deck.parts[(size_t) in].kind != 'S') return 0; const auto& q = live->deck.parts[(size_t) in]; const int a = live->slot[(size_t) q.n[2]]; const float at = a > 0 ? 0.5f * (e->seen.hi[a].load() + e->seen.lo[a].load()) : 0.f; return juce::jlimit (0.f, 1.f, 1 - std::abs (at - (float) valueOf (q)));
}
float Bench::ledNow (const std::string& part) const
{
    auto* e = proc.engine(); const int in = live != nullptr ? live->deck.part (part) : -1; if (e == nullptr || in < 0) return 0; const auto& q = live->deck.parts[(size_t) in]; const auto* m = live->deck.model (q.model); if (m == nullptr || m->get ("LED", 0) <= 0) return 0; const int a = live->slot[(size_t) q.n[0]], k = live->slot[(size_t) q.n[1]]; return ledOn (*m, (a > 0 ? e->seen.hi[a].load() : 0.f) - (k > 0 ? e->seen.lo[k].load() : 0.f));
}

// ------------------------------------------------------------------ words
juce::String voltsText (double v) { return std::abs (v) < 0.0995 ? (std::abs (v) < 0.00995 ? juce::String (v * 1000, 1) : juce::String (juce::roundToInt (v * 1000))) + " mV" : juce::String (v, std::abs (v) < 10 ? 2 : 1) + " V"; }
static juce::String unitOf (char k) { return k == 'R' ? juce::String::fromUTF8 (" \xce\xa9") : k == 'C' ? "F" : k == 'L' ? "H" : k == 'I' ? "A" : k == 'G' ? "S" : ""; }
juce::String Bench::describeNode (int n) const
{
    const auto name = juce::String (base.nodes[(size_t) n]); juce::String t = "Joint " + name + ": " + voltsText (mean[(size_t) n]); if (swing[(size_t) n] > 5e-4f) t += ", moving " + voltsText (swing[(size_t) n]);
    return t + (rail[(size_t) n] ? ". The power supply" : ". Drag to another joint to solder something in between, hold it to put a finger on it, right-click to listen here");
}
juce::String aboutPart (const Deck& d, int i, double value)
{
    const auto& p = d.parts[(size_t) i]; const auto x = juce::String (write (value)) + unitOf (p.kind); juce::String t;
    switch (p.kind)
    {
        case 'R': t = x + ", a resistor"; break; case 'C': t = x + ", a capacitor"; break; case 'L': t = x + ", a coil"; break;
        case 'D': t = juce::String (p.model) + ", " + (d.model (p.model)->get ("LED", 0) > 0 ? "an LED" : "a diode") + ""; break; case 'Q': t = juce::String (p.model) + ", a transistor"; break; case 'J': case 'M': t = juce::String (p.model) + ", a field-effect transistor"; break;
        case 'T': t = juce::String (p.model) + ", a radio valve"; break; case 'U': t = juce::String (p.model) + ", an op-amp on its back"; break; case 'O': t = juce::String (p.model) + ", an amplifier with a throttle: the current into its control leg says how strongly it pushes"; break; case 'N': t = juce::String (p.model) + ", an amplifier that compares currents"; break; case 'H': t = juce::String (p.model) + ", a lamp and a resistor in the dark together: the brighter it shines, the more gets through"; break;
        case 'S': t = "Contact " + juce::String (write (value)) + " of a scanner: it touches while the arm turns past it"; break;
        case 'E': t = "Amplifies its input " + juce::String (value, 1) + " times"; break; case 'G': t = (i == d.tapFrom ? "The lead to the amplifier: what you hear is picked up here. " : "Turns a voltage into a current: ") + x; break;
        case 'I': t = p.sig == sCut ? "The current that opens the filter: Cutoff, envelope and all" : p.sig == sAmp ? "The current that opens the amplifier: the loudness envelope" : p.sig == sKey ? "A push when a key goes down" : "A current of " + x; break; case 'V': t = p.sig == sNoise ? "Noise comes in here" : p.sig == sSub ? "A square wave an octave below comes in here" : p.sig == sOscA ? "Oscillator A comes in here" : p.sig == sOscB ? "Oscillator B comes in here" : "A voltage of " + x; break; default: break;
    }
    return t;
}
juce::String movedBy (const Deck& d, const Part& p)
{
    juce::StringArray k; for (int i : { vCut, vRes, vDrive, vShape, vAmount, vTone }) if ((p.value.uses >> i & 1) != 0) k.add (knobName (d, i)); if ((p.value.uses >> vWheel & 1) != 0) k.add ("the mod wheel"); if (k.isEmpty()) return {}; const auto last = k[k.size() - 1]; k.remove (k.size() - 1); return ". " + (k.isEmpty() ? last + " moves it" : k.joinIntoString (", ") + " and " + last + " move it");
}
juce::String Bench::handWords() const { return grip.on() ? grip.says() : turning >= 0 ? "x" + juce::String (factor, factor < 10 ? 2 : 0) : juce::String(); }
const Bench::Item* Bench::itemOf (int part) const { for (const auto& it : items) if (it.part == part || (part >= 0 && it.mate == part)) return &it; return nullptr; }
std::vector<std::string> Bench::partsOf (int part) const { std::vector<std::string> n { base.parts[(size_t) part].name }; if (const auto* it = itemOf (part); it != nullptr && it->mate >= 0) n = { base.parts[(size_t) it->part].name, base.parts[(size_t) it->mate].name }; return n; }
juce::String Bench::describe (int i) const
{
    const auto& p0 = base.parts[(size_t) i]; const int in = live != nullptr ? live->deck.part (p0.name) : -1; const auto name = juce::String (p0.name); if (isCalm (i)) return name + ": " + aboutPart (base, i, 0) + ". Right-click for more"; if (in < 0) return name + " is cut out. Click to put it back"; const auto& p = live->deck.parts[(size_t) in]; const auto times = [] (const Part& q) { return std::abs (q.scale - 1) > 1e-3 ? ", " + juce::String (q.scale, 2) + " times what the drawing says" : juce::String(); };
    if (const auto* it = itemOf (i); it != nullptr && it->knob >= 0)
    {
        const auto ohms = [&] (const Part& q) { return juce::String (write (valueOf (q))) + unitOf ('R'); }; const int other = it->mate >= 0 ? live->deck.part (base.parts[(size_t) it->mate].name) : -1; const auto called = knobName (live->deck, it->knob); const auto& kn = live->deck.knob[(size_t) it->knob];
        return (other >= 0 ? name + " and " + juce::String (live->deck.parts[(size_t) other].name) + ": the two halves of a potentiometer, " + ohms (p) + " and " + ohms (live->deck.parts[(size_t) other]) : name + ": a potentiometer at " + ohms (p)) + times (p) + ". It is the knob " + called + (kn.ours ? ", which the original doesn't have" : "") + ". Drag up or down to turn it, double-click for where it starts, right-click for more";
    } auto t = aboutPart (live->deck, in, valueOf (p)); if (! p.model.empty()) t << ". Click for others";
    t += times (p); const auto by = movedBy (live->deck, p); return name + ": " + t + (p.kind == 'V' && p.sig != sSupply ? "" : by + ". Drag up or down to change it, double-click for the drawing's value, right-click for more");
}

// ------------------------------------------------------------------ hands
P Bench::partAt (const juce::String& name) const { const int i = base.part (name.toStdString()); const auto* it = i >= 0 ? itemOf (i) : nullptr; return it != nullptr ? it->body.getCentre() : P(); }
P Bench::jointAt (const juce::String& node) const { const int n = base.find (node.toStdString()); return n > 0 && ! joints[(size_t) n].empty() ? joints[(size_t) n][0] : P(); }
int Bench::partUnder (P at) const { for (const auto& it : items) if (it.body.expanded (2).contains (at)) return it.part; return -1; }
int Bench::nodeUnder (P at, float reach) const { int best = -1; for (size_t n = 1; n < joints.size(); ++n) if (! rail[n]) for (const auto& j : joints[n]) if (const float d = j.getDistanceFrom (at); d < reach) { reach = d; best = (int) n; } return best; }
void Bench::mouseMove (const juce::MouseEvent& e) { mouseAt = e.position; overNode = nodeUnder (e.position, 8.f); overPart = overNode > 0 ? -1 : partUnder (e.position); if (overNode <= 0 && overPart < 0) words = {}; setMouseCursor (overNode > 0 ? juce::MouseCursor::PointingHandCursor : overPart >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor); }
void Bench::mouseExit (const juce::MouseEvent&) { if (turning < 0 && fromNode < 0) { overNode = overPart = -1; words = {}; } }
void Bench::mouseDown (const juce::MouseEvent& e)
{
    mouseMove (e); downAt = e.position; turning = fromNode = -1; wiring = false; held = 0; lift(); if (e.mods.isPopupMenu()) { if (overNode > 0) nodeMenu (overNode); else if (overPart >= 0) partMenu (overPart); return; } if (overNode > 0) { fromNode = overNode; return; } if (overPart < 0) return;
    const auto& p = base.parts[(size_t) overPart]; if (p.kind == 'V' && p.sig != sSupply) return; const auto* it = itemOf (overPart); if (it != nullptr && it->cut) { unset ("cut", partsOf (overPart)); return; } double x = 1; const auto s = Edits::from (proc.solder()).get ("set", p.name); factor0 = factor = ! s.empty() && number (s, x) ? (float) x : 1.f; turning = -2;
}
void Bench::mouseDrag (const juce::MouseEvent& e)
{
    mouseAt = e.position; if (e.mods.isPopupMenu()) return;
    if (fromNode > 0) { if (! wiring && ! holding && e.position.getDistanceFrom (downAt) > 9) wiring = true; if (wiring) { const int n = nodeUnder (e.position, 14.f); overNode = n > 0 && n != fromNode ? n : fromNode; } return; }
    if (turning == -1 || overPart < 0) return; if (turning == -2) { if (std::abs (e.position.y - downAt.y) < 3) return; turning = overPart; if (const auto* it = itemOf (overPart); it != nullptr && it->knob >= 0) grip.take (it->knob); else proc.pushUndo(); }
    if (grip.on()) { grip.move (downAt.y - e.position.y, e.mods.isShiftDown()); return; } factor = juce::jlimit (0.001f, 1000.f, factor0 * std::pow (10.f, (downAt.y - e.position.y) / (e.mods.isShiftDown() ? 700.f : 110.f))); if (std::abs (factor - 1) < 0.03f) factor = 1; proc.turn (base.parts[(size_t) overPart].name, factor); stale = true;
}
void Bench::mouseUp (const juce::MouseEvent& e)
{
    if (wiring && fromNode > 0) { const int n = nodeUnder (e.position, 14.f); const int a = fromNode; if (n > 0 && n != a) askBend (a, n); else if (n < 0 && partUnder (e.position) < 0) askBend (a, 0); }
    if (grip.on()) grip.let(); else if (turning >= 0) proc.turned(); else if (turning == -2 && overPart >= 0 && ! e.mods.isPopupMenu() && e.getNumberOfClicks() < 2) binMenu (overPart); wiring = false; fromNode = turning = -1; lift(); mouseMove (e);
}
void Bench::mouseDoubleClick (const juce::MouseEvent& e) { const int p = partUnder (e.position); if (p < 0 || nodeUnder (e.position, 8.f) >= 0) return; if (const auto* it = itemOf (p); it != nullptr && it->knob >= 0) { if (! it->cut) grip.home (it->knob); } else unset ("set", partsOf (p)); }

void Bench::setPart (const std::string& verb, const std::string& name, const std::string& rest) { auto e = Edits::from (proc.solder()); e.put (verb, name, rest); proc.rework (e.text()); }
void Bench::unset (const std::string& verb, const std::vector<std::string>& names) { auto e = Edits::from (proc.solder()); bool any = false; for (const auto& n : names) any = e.drop (verb, n) || any; if (any) proc.rework (e.text()); }
bool Bench::solder (const std::string& a, const std::string& b, const std::string& kind, const std::string& value)
{
    auto e = Edits::from (proc.solder()); int slot = 0; for (int i = 4; i > 0; --i) if (e.get ("bend", std::to_string (i)).empty()) slot = i; if (slot == 0) { proc.trouble = "All four wires are in use: right-click a joint to take one out"; return false; }
    e.put ("bend", std::to_string (slot), kind + " " + a + " " + b + " " + value); if (! proc.rework (e.text())) return false; if (proc.bend (slot - 1) < 0.02f) proc.setBend (slot - 1, 1); return true;
}
std::string Bench::probeNode() const { return proc.probe; }
void Bench::putProbe (const std::string& node) { proc.probe = node; }

void Bench::askBend (int a, int b)
{
    static const struct { const char *words, *kind, *value; } kinds[] { { "A plain wire", "R", "10" }, { "Resistor, 1k", "R", "1k" }, { "Resistor, 10k", "R", "10k" }, { "Resistor, 47k", "R", "47k" }, { "Resistor, 220k", "R", "220k" }, { "Capacitor, 1n", "C", "1n" }, { "Capacitor, 22n", "C", "22n" }, { "Capacitor, 1u", "C", "1u" }, { "Diode, 1N4148", "D", "1N4148" }, { "Germanium diode", "D", "1N34A" }, { "Red LED", "D", "RED" }, { "Blue LED", "D", "BLUE" }, { "Zener, 5.1 V", "D", "ZENER5V1" } };
    const auto na = base.nodes[(size_t) a], nb = base.nodes[(size_t) b]; juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader ("From " + juce::String (na) + " to " + (b == 0 ? juce::String ("the copper") : juce::String (nb))); for (int i = 0; i < (int) std::size (kinds); ++i) { if (i == 5 || i == 8) m.addSeparator(); m.addItem (i + 1, kinds[i].words); }
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<Bench> (this), was = text, na, nb] (int i) { if (i > 0 && safe != nullptr && safe->text == was) safe->solder (na, nb, kinds[i - 1].kind, kinds[i - 1].value); });
}
const char* binNote (const std::string& name)
{
    static const std::map<std::string, const char*> note { { "2N3904", "the everyday one" }, { "2N2222A", "a little stronger, in everything since 1962" }, { "BC547B", "the everyday one in Europe" }, { "BC109C", "quiet, high gain" }, { "2N5088", "high gain, for big fuzzes" }, { "MPSA18", "very high gain, very quiet" }, { "MPSA13", "two in one: ten thousand times" }, { "BC337", "for more current" }, { "BD139", "medium power" }, { "TIP31", "power, in every old amplifier" }, { "2N3055", "a power transistor, slow and heavy" }, { "AC127", "germanium: soft and leaky" }, { "2N1308", "germanium, from old computers" }, { "2N3906", "the everyday one" }, { "2N2907A", "a little stronger" }, { "BC557B", "the everyday one in Europe" }, { "2N5087", "high gain, quiet" }, { "BD140", "medium power" }, { "AC128", "germanium: soft and leaky" }, { "OC44", "germanium, for treble boosters. Measured from real ones" }, { "OC71", "germanium in glass, 1953: low gain" }, { "NKT275", "germanium, the one in the round fuzz" }, { "1N4148", "the everyday one" }, { "1N4001", "for power supplies, slow to open" }, { "1N34A", "germanium: soft" }, { "OA91", "germanium, softer" }, { "1N5817", "Schottky: early" }, { "BAT41", "Schottky, small" }, { "INFRARED", "1.1 volts, and you cannot see it" }, { "RED", "1.7 volts" }, { "YELLOW", "1.9 volts" }, { "GREEN", "2 volts" }, { "BLUE", "3 volts" }, { "WHITE", "3.2 volts" }, { "ZENER3V3", "gives in at 3.3 volts, softly" }, { "ZENER5V1", "gives in at 5.1 volts" }, { "ZENER9V1", "gives in at 9.1 volts" }, { "ZENER12V", "gives in at 12 volts" }, { "12AX7", "high gain" }, { "12AT7", "medium gain, for reverb" }, { "12AY7", "medium gain, in old tweed amplifiers" }, { "12AU7", "low gain, more room" }, { "6DJ8", "strong and clean" }, { "6SL7", "high gain, the big old kind" }, { "6SN7", "low gain, the big old kind" }, { "300B", "a loudspeaker valve from 1938: hardly any gain" }, { "J201", "opens early, for small voltages" }, { "2N5457", "gentle" }, { "2N5952", "the one in phasers" }, { "2N3819", "the everyday one" }, { "MPF102", "for radios" }, { "BF245B", "the everyday one in Europe" }, { "2SK30A", "gentle, from Japan" }, { "2SK170", "very quiet, very strong" }, { "2N5460", "gentle" }, { "J175", "a switch" }, { "2N7000", "the everyday one" }, { "CD4007N", "from a logic chip: weak and soft" }, { "IRF520", "power, slow to switch" }, { "BS250", "the everyday one" }, { "CD4007P", "from a logic chip: weak and soft" }, { "TL072", "fast and polite" }, { "TL061", "the same, on a tenth of the current" }, { "LM741", "1968, slow" }, { "RC4558", "the one in green overdrives" }, { "LM358", "cheap, and it shows" }, { "LM308", "the slow one in a famous distortion" }, { "OP07", "precise and slow" }, { "NE5532", "in every mixing desk" }, { "OPA2134", "fast and clean" } };
    const auto n = note.find (name); return n != note.end() ? n->second : nullptr;
}
static const char* shelfOf (const Model& m)
{
    if (m.type == "D") return m.get ("LED", 0) > 0 ? "Light-emitting diodes" : m.get ("BV", 0) > 0 ? "Zener diodes" : "Diodes"; const bool old = m.get ("EG", 1.11) < 0.8; if (m.type == "NPN") return old ? "Germanium transistors, NPN" : "Transistors, NPN"; if (m.type == "PNP") return old ? "Germanium transistors, PNP" : "Transistors, PNP";
    return m.type == "NJF" ? "Junction field-effect transistors, N" : m.type == "PJF" ? "Junction field-effect transistors, P" : m.type == "NMOS" ? "MOSFETs, N" : m.type == "PMOS" ? "MOSFETs, P" : m.type == "TRIODE" ? "Radio valves" : m.type == "OPTO" ? "Lamps with a light-dependent resistor" : "Op-amps";
}
void shelves (juce::PopupMenu& m, const std::vector<std::string>& types, const std::string& now, const std::function<void (std::string, std::string)>& pick)
{
    std::string last; for (const auto& x : bin()) { if (std::find (types.begin(), types.end(), x.type) == types.end()) continue; if (last != shelfOf (x)) { last = shelfOf (x); m.addSectionHeader (last); } const auto* n = binNote (x.name); m.addItem (juce::String (x.name) + (n != nullptr ? "   " + juce::String (n) : juce::String()), true, x.name == now, [pick, type = x.type, name = x.name] { pick (type, name); }); }
}
std::vector<std::string> family (const std::string& t) { return t == "NPN" || t == "PNP" ? std::vector<std::string> { "NPN", "PNP" } : t == "NJF" || t == "PJF" ? std::vector<std::string> { "NJF", "PJF" } : t == "NMOS" || t == "PMOS" ? std::vector<std::string> { "NMOS", "PMOS" } : std::vector<std::string> { t }; }
juce::Colour ledLight (const std::string& m) { return juce::Colour (m == "GREEN" ? 0xff50ff80 : m == "BLUE" ? 0xff60a0ff : m == "YELLOW" ? 0xffffd040 : m == "WHITE" ? 0xfff4f6ff : m == "INFRARED" ? 0xff7a1c28 : m == "VTL5C3" ? 0xffffb050 : 0xffff4030); }
juce::Colour ledBody (const std::string& m) { return juce::Colour (m == "GREEN" ? 0xff2c8f45 : m == "BLUE" ? 0xff2c55b0 : m == "YELLOW" ? 0xffb08a1c : m == "WHITE" ? 0xffb9c0c4 : m == "INFRARED" ? 0xff3a2a38 : 0xffa3261c); }
float ledOn (const Model& m, float v) { const double opens = m.get ("N", 1) * 0.02585 * std::log (2e-4 / m.get ("IS", 1e-14)); return juce::jlimit (0.f, 1.f, (float) (v - opens) * 3.f); }      // from a fifth of a milliamp on
void Bench::swap (const std::string& name, const std::string& model) { const int i = base.part (name); if (i >= 0 && base.parts[(size_t) i].model == model) unset ("swap", name); else setPart ("swap", name, model); }
void Bench::binMenu (int part)
{
    const auto& p = base.parts[(size_t) part]; const int in = live != nullptr ? live->deck.part (p.name) : -1; const auto* m0 = base.model (p.model); if (m0 == nullptr || in < 0) return; juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
    shelves (m, family (m0->type), (isCalm (part) ? p : live->deck.parts[(size_t) in]).model, [safe = juce::Component::SafePointer<Bench> (this), was = text, id = p.name] (std::string, std::string to) { if (safe != nullptr && safe->text == was) safe->swap (id, to); }); m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}
void Bench::partMenu (int part)
{
    const auto names = partsOf (part); const auto& name = names[0]; const auto e = Edits::from (proc.solder()); const auto* item = itemOf (part); const bool cut = item != nullptr && item->cut, pot = item != nullptr && item->knob >= 0; juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader (names.size() > 1 ? names[0] + " and " + names[1] : name); m.addItem (1, cut ? "Put it back" : "Cut it out"); m.addItem (2, "As in the drawing", ! e.get ("set", name).empty() || ! e.get ("swap", name).empty()); if (! base.parts[(size_t) part].model.empty() && ! cut) m.addItem (3, "Another one from the bin..."); static const float sizes[] { 0.1f, 0.5f, 2.f, 10.f }; if (pot && ! cut) { double x = 1; if (const auto s = e.get ("set", name); s.empty() || ! number (s, x)) x = 1; juce::PopupMenu s; s.setLookAndFeel (&getLookAndFeel()); const char* const words2[] { "A tenth of it", "Half of it", "Twice as big", "Ten times as big" }; for (int i = 0; i < 4; ++i) s.addItem (10 + i, words2[i], true, std::abs (x - sizes[i]) < 1e-4); m.addSubMenu ("Another potentiometer", s); }
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<Bench> (this), was = text, names, cut, part] (int i)
    {
        if (safe == nullptr || i == 0 || safe->text != was) return; if (i == 3) { safe->binMenu (part); return; } auto x = Edits::from (safe->proc.solder());
        for (const auto& n : names) { if (i == 1 && cut) x.drop ("cut", n); else if (i == 1) x.put ("cut", n, ""); else if (i == 2) { x.drop ("set", n); x.drop ("swap", n); } else x.put ("set", n, juce::String (sizes[(size_t) (i - 10)]).toStdString()); } safe->proc.rework (x.text());
    });
}
void Bench::nodeMenu (int node)
{
    const auto name = base.nodes[(size_t) node]; const auto e = Edits::from (proc.solder()); juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader ("Joint " + juce::String (name)); m.addItem (1, "Put the probe here"); m.addItem (2, "Listen here", base.tapFrom >= 0); if (tapMoved (proc.solder())) m.addItem (3, "Listen where the drawing says"); m.addItem (4, "Solder it to the copper..."); bool any = false;
    for (int i = 1; i <= 4; ++i) { const auto w = juce::StringArray::fromTokens (juce::String (e.get ("bend", std::to_string (i))), " ", ""); if (w.size() >= 4 && (w[1].equalsIgnoreCase (juce::String (name)) || w[2].equalsIgnoreCase (juce::String (name)))) { if (! any) m.addSeparator(); any = true; m.addItem (10 + i, "Take out wire " + juce::String (i) + " (" + w[1] + " to " + (w[2] == "0" ? juce::String ("the copper") : w[2]) + ")"); } }
    if (more != nullptr) more (m, name);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<Bench> (this), was = text, name, node] (int i)      // was: another board may have come while the menu was open
    {
        if (safe == nullptr || i <= 0 || safe->text != was) return; if (i == 1) safe->putProbe (name); else if (i == 2) safe->listen (name); else if (i == 3) safe->listen ({}); else if (i == 4) safe->askBend (node, 0); else safe->unset ("bend", std::to_string (i - 10));
    });
}
void Bench::listen (const std::string& node)
{
    auto e = Edits::from (proc.solder()); e.lines.erase (std::remove_if (e.lines.begin(), e.lines.end(), [] (const std::string& l) { return l.rfind ("tap ", 0) == 0; }), e.lines.end()); if (! node.empty() && base.tapFrom >= 0)
    {
        // a pair of joints that move against each other is heard between the two, like the output
        std::string other = "0"; const auto was = node.back(); if (was == '1' || was == '2') { auto n = node; n.back() = was == '1' ? '2' : '1'; if (base.find (n) > 0) other = n; } const bool swap2 = was == '1' && other != "0"; e.lines.push_back ("tap " + (swap2 ? other + " " + node : node + " " + other));
    }
    proc.rework (e.text());
}
} // namespace dbui
