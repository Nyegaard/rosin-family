// SPDX-License-Identifier: AGPL-3.0-or-later
// The colours are Kelvin's "Cold" theme; so are the arcs where wires cross, and the "Connects" sign at the end of a wire.
#include "Drawing.h"
using namespace db; using namespace spice;
using P = juce::Point<float>; using R = juce::Rectangle<float>; using tidy::Pt; using schema::What;

namespace dbui
{
namespace ink
{
    static const juce::Colour ground { 0xff12161c }, dots { 0xff2a2e34 }, wire { 0xff7bcba1 }, bus { 0xff7fa4ea }, text { 0xffe7eaee }, muted { 0xff9ea3ac }, accent { 0xffe89265 }, error { 0xfff17070 }, warning { 0xffeebb58 }, body { 0xff9facba }, fill { 0xff1c2127 }, quiet { 0xff7b8189 }, panel { 0xff1a1e25 };
}
static constexpr float kTray = 78, kSlot = 36;
static size_t legsOf (const std::string& kind) { return kind == "OTA" ? 6 : kind == "OPAMP" || kind == "NORTON" ? 5 : kind == "E" || kind == "OPTO" ? 4 : kind.size() > 1 ? 3 : 2; }
static int railOf (const std::string& kind, size_t leg) { return kind == "OPAMP" ? (leg == 3 ? 1 : leg == 4 ? -1 : 0) : kind == "OTA" ? (leg == 5 ? 1 : leg == 4 ? -1 : 0) : kind == "NORTON" ? (leg == 4 ? 1 : leg == 3 ? -1 : 0) : 0; }      // which supply a new chip's leg goes to
static bool isChip (const std::string& kind) { return kind == "OPAMP" || kind == "OTA" || kind == "NORTON" || kind == "OPTO"; }
static const char* const kUp = "+rail"; static const char* const kDown = "0"; static const char* const kProbe = "probe"; static const char* const kEar = "ear";
static P pt (Pt p) { return { (float) p.x, (float) p.y }; }
static P dirOf (Pt p) { return { (float) p.x, (float) p.y }; }
static Pt rounded (P p) { return { juce::roundToInt (p.x), juce::roundToInt (p.y) }; }
static P spun (P p, int shape) { if ((shape & 4) != 0) p.x = -p.x; for (int i = 0; i < (shape & 3); ++i) p = { -p.y, p.x }; return p; }
static float toLine (P p, P a, P b) { const P d = b - a; const float l = d.x * d.x + d.y * d.y, t = l > 0 ? juce::jlimit (0.f, 1.f, ((p.x - a.x) * d.x + (p.y - a.y) * d.y) / l) : 0.f; return p.getDistanceFrom (a + d * t); }
static juce::String pretty (const std::string& s) { return juce::String (s).replace ("meg", "M").replace ("u", juce::String::fromUTF8 ("\xc2\xb5")); }

Drawing::Drawing (Rig& p, Bench& b) : proc (p), bench (b)
{
    setOpaque (true); setWantsKeyboardFocus (true);
    slots = { { "R", "10k", "Resistor: holds the current back" }, { "C", "10n", "Capacitor: lets change through, and stops what stands still" }, { "L", "100m", "Coil: the other way round, it stops change" }, { "D", "1N4148", "Diode: one way only" }, { "D", "RED", "LED: a diode that lights up" }, { "NPN", "2N3904", "Transistor, NPN: a little current into the base lets a lot through" }, { "PNP", "2N3906", "Transistor, PNP: the same, upside down" }, { "NJF", "J201", "Field-effect transistor: open until the gate goes below the source" }, { "PJF", "2N5460", "Field-effect transistor, upside down" }, { "NMOS", "2N7000", "MOSFET: closed until the gate goes well above the source" }, { "PMOS", "BS250", "MOSFET, upside down" }, { "TRIODE", "12AX7", "Radio valve. It wants a high voltage" }, { "OPAMP", "TL072", "Op-amp: makes its two inputs agree, if you give it a way to" }, { "OTA", "LM13700", "Amplifier with a throttle: the current into its control leg says how strongly it pushes" }, { "NORTON", "LM3900", "Amplifier that compares currents instead of voltages" }, { "OPTO", "VTL5C3", "A lamp and a resistor in the dark together: the brighter the one, the lower the other. It fades slowly" }, { "E", "10", "Amplifier: multiplies a voltage" }, { "I", "1m", "Current source: the same current whatever happens" }, { "V", "9", "Battery" }, { kDown, "", "Ground: drop it on a wire or a pin" }, { kUp, "", "The supply: drop it on a wire or a pin" }, { kProbe, "", "The scope's probe: drop it on a wire or a pin" }, { kEar, "", "Listen here: drop it on a wire or a pin" } };
    for (auto* c : { &less, &more, &all, &tidy, &volts, &bigger }) { addAndMakeVisible (c); c->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2c333d)); c->setColour (juce::TextButton::textColourOffId, ink::text); c->setColour (juce::TextButton::textColourOnId, ink::text); c->setWantsKeyboardFocus (false); }
    less.setTooltip ("Smaller. The mouse wheel does it too"); more.setTooltip ("Larger. The mouse wheel does it too"); all.setTooltip ("Shows all of it"); tidy.setTooltip ("Arranges the whole drawing again, from the beginning"); volts.setTooltip ("Shows the voltage of every joint"); bigger.setTooltip ("Gives the drawing the whole window");
    less.onClick = [this] { zoomBy (1 / 1.25f, getLocalBounds().toFloat().getCentre()); }; more.onClick = [this] { zoomBy (1.25f, getLocalBounds().toFloat().getCentre()); }; all.onClick = [this] { fit(); }; tidy.onClick = [this] { tidyUp(); }; volts.setClickingTogglesState (true); volts.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3f6f58)); volts.onClick = [this] { repaint(); }; bigger.onClick = [this] { if (onBigger) onBigger(); };
}
Drawing::~Drawing() { if (finger) if (auto* e = proc.engine()) { e->finger = 0; e->fingerSlot = -1; } }
void Drawing::resized() { int x = getWidth() - 6; for (auto* b : { &bigger, &volts, &tidy, &all, &more, &less }) { const int w = b == &less || b == &more ? 26 : b == &bigger ? 62 : 48; x -= w; b->setBounds (x, getHeight() - 30, w, 24); x -= 4; } if (! plan.items.empty()) fit(); }
void Drawing::setBigger (bool b) { big = b; bigger.setButtonText (b ? "Smaller" : "Bigger"); }

// ------------------------------------------------------------------ what is drawn
static std::string noSets (const std::string& edits) { std::string s; for (const auto& l : Edits::from (edits).lines) if (l.rfind ("set ", 0) != 0) s += l + "\n"; return s; }

void Drawing::sync()
{
    if (! isVisible()) return; const auto now = proc.solder(); const int b = proc.board(); const bool built = seen != proc.boards.load() || live != proc.circuit();
    if (built || b != boardSeen || now != editsSeen)
    {
        const auto t = proc.deck(); const bool same = b == boardSeen && t == deckSeen && noSets (now) == noSets (editsSeen) && ! plan.items.empty(); seen = proc.boards.load(); live = proc.circuit();
        if (same) { auto next = read (t); Edits::from (now).apply (next); if (next.parts.size() == plan.deck.parts.size()) for (size_t i = 0; i < next.parts.size(); ++i) plan.deck.parts[i].scale = next.parts[i].scale; editsSeen = now; stale = true; }
        else { const bool fresh = plan.items.empty() || (b != boardSeen && ! mine); deckSeen = t; editsSeen = now; boardSeen = b; emptyHands(); rebuild (fresh); } mine = false;
    }
    phase += 0.04f; auto* e = proc.engine(); if (e == nullptr) return; const bool ours = live != nullptr && e->seen.circuit.load() == live.get();
    for (size_t n = 1; n < mean.size(); ++n) { const int in = ours ? live->deck.find (plan.deck.nodes[n]) : -1, s = in >= 0 ? live->slot[(size_t) in] : -1; if (s < 0 || s >= RigSeen::kNodes) continue; const float lo = e->seen.lo[s].load(), hi = e->seen.hi[s].load(); mean[n] += (0.5f * (lo + hi) - mean[n]) * 0.4f; const float w = hi - lo; swing[n] += (w - swing[n]) * (w > swing[n] ? 0.7f : 0.18f); }
    if (values.size() != plan.items.size()) { values.assign (plan.items.size(), {}); stale = true; } for (size_t i = 0; i < plan.items.size(); ++i) if (auto t = valueText ((int) i); t != values[i]) { values[i] = t; stale = true; }
    if (hand == Hand::Wire && ! dragging && ++held > 7) { const int n = netOf (from); const int in = ours && n > 0 ? live->deck.find (plan.deck.nodes[(size_t) n]) : -1; if (in > 0) { finger = true; e->fingerSlot = live->slot[(size_t) in]; e->finger = juce::jmin (1.f, e->finger.load() + 0.035f); } }
    if (noteUntil != 0 && juce::Time::getMillisecondCounter() > noteUntil) { noteUntil = 0; note = {}; } if (hand == Hand::None) words = tell (over); repaint();
}

void Drawing::emptyHands()      // the circuit has become another one in the middle of a pull: what was held may not be there any more
{
    if (finger) { finger = false; if (auto* e = proc.engine()) { e->finger = 0; e->fingerSlot = -1; } } if (hand != Hand::Pan && hand != Hand::Carry) { hand = Hand::None; dragging = false; } grip.let();
}

bool Drawing::makeRoom()      // a name that found no place but on top of a part: the part it belongs to steps aside, or the one it lies on, a little further each time
{
    bool shifted = false; for (int tries = 0; tries < 8; ++tries)
    {
        Pt away; int under = -1, i = tidy::cramped (plan.parts, plan.nets, d, away, &under); if (i < 0) break; if ((tries & 1) != 0 && under >= 0 && under != i) { i = under; away = tidy::times (away, -1); } auto off = d; tidy::unhook (off, plan.parts, plan.nets, i); bool went = false;
        for (auto& q : off.parts) if (q.part == i) { Pt to = tidy::room (plan.parts, plan.nets, off, i, q.shape, q.at); if (to == q.at) to = tidy::room (plan.parts, plan.nets, off, i, q.shape, tidy::add (q.at, tidy::times (away, 4 + 2 * (tries / 2)))); went = to != q.at; q.at = to; } if (! went) continue; d = tidy::settle (plan.parts, plan.nets, off); shifted = true;
    }
    return shifted;
}

void Drawing::rebuild (bool fresh)
{
    ++plans;
    auto next = schema::plan (deckSeen, Edits::from (editsSeen)); const auto known = schema::places (deckSeen, editsSeen); int common = 0; for (const auto& it : next.items) common += plan.find (it.name) >= 0; const bool carry = ! fresh && common * 10 >= (int) std::min (next.items.size(), plan.items.size()) * 6;
    tidy::Drawing kept; bool shifted = false; std::vector<int> added;
    for (size_t i = 0; i < next.items.size(); ++i)
    {
        const auto& it = next.items[i]; const int old = plan.find (it.name); const auto* was = carry && old >= 0 ? d.find (old) : nullptr; bool found = false; for (const auto& p : known) if (lower (p.name) == lower (it.name)) { kept.parts.push_back ({ (int) i, p.shape, { p.x, p.y } }); if (carry && old < 0) added.push_back ((int) i); found = true; break; }
        if (! found && was != nullptr && plan.items[(size_t) old].pins.size() == it.pins.size()) kept.parts.push_back ({ (int) i, was->shape, was->at });
    }
    for (int i : added) for (auto& p : kept.parts) if (p.part == i) { const Pt to = tidy::room (next.parts, next.nets, kept, i, p.shape, p.at); shifted = shifted || to != p.at; p.at = to; }      // something new never lands on something old
    if (carry)
    {
        std::vector<int> to (plan.deck.nodes.size(), -1); for (size_t n = 0; n < to.size(); ++n) to[n] = next.deck.find (plan.deck.nodes[n]); for (const auto& it : plan.items) if (const int k = next.find (it.name); k >= 0) for (size_t i = 0; i < it.pins.size() && i < next.items[(size_t) k].pins.size(); ++i) if (auto& t = to[(size_t) it.pins[i].node]; t < 0) t = next.items[(size_t) k].pins[i].node;      // two joints that became one
        for (auto w : d.wires) if ((w.net = to[(size_t) w.net]) >= 0) kept.wires.push_back (w); for (auto m : d.marks) if ((m.net = to[(size_t) m.net]) >= 0) kept.marks.push_back (m);
    }
    const auto oldNodes = plan.deck.nodes; const auto oldMean = mean, oldSwing = swing; plan = std::move (next); mean.assign (plan.deck.nodes.size(), 0.f); swing = mean; for (size_t n = 0; n < mean.size(); ++n) for (size_t k = 0; k < oldNodes.size() && k < oldMean.size(); ++k) if (oldNodes[k] == plan.deck.nodes[n]) { mean[n] = oldMean[k]; swing[n] = oldSwing[k]; }
    if (! kept.parts.empty()) d = tidy::settle (plan.parts, plan.nets, kept);
    else { const auto pieces = tidy::draw (plan.parts, plan.nets); double best = 0; for (const int wide : { 120, 170, 230, 300, 380, 480 }) { auto t = tidy::together (pieces, wide); const double size = t.bounds ? std::min (1.75 / std::max (1, t.bounds->x1 - t.bounds->x0), 1.0 / std::max (1, t.bounds->y1 - t.bounds->y0)) : 1; if (size > best * 1.15) { best = size; d = std::move (t); } } }      // as many pieces side by side as fill the window best
    if (carry) shifted = makeRoom() || shifted;      // two pins nose to nose that have just been parted
    if (shifted) { proc.place (schema::withPlaces (editsSeen, placed()), false); editsSeen = proc.solder(); }
    over = from = {}; picked = -1; values.clear(); stale = true; if (! carry) fit();
}

std::vector<schema::Place> Drawing::placed() const { std::vector<schema::Place> v; for (const auto& p : d.parts) v.push_back ({ plan.items[(size_t) p.part].name, p.at.x, p.at.y, p.shape }); return v; }
void Drawing::fit()
{
    const auto b = d.bounds.value_or (tidy::Rect {}); const float w = (float) (b.x1 - b.x0) * 0.5f, h = (float) (b.y1 - b.y0) * 0.5f, left = kTray + 14, room = (float) getWidth() - left - 14, tall = (float) getHeight() - 48; if (w <= 0 || h <= 0 || room < 50 || tall < 50) return;
    zoom = juce::jlimit (0.2f, 1.5f, std::min (room / (w * 10), tall / (h * 10))); origin = { left + (room - w * unit()) * 0.5f - (float) b.x0 * 0.5f * unit(), 12 + (tall - h * unit()) * 0.5f - (float) b.y0 * 0.5f * unit() }; stale = true; repaint();
}
void Drawing::zoomBy (float by, P about) { const P c = cell (about); zoom = juce::jlimit (0.15f, 4.f, zoom * by); origin = about - c * unit(); stale = true; repaint(); }
void Drawing::tidyUp()
{
    auto t = text(); auto deck = t.deck; if (proc.isOwn()) schema::placesFromComments (deck); else deck.clear(); proc.place (schema::noPlaces (t.edits), true, deck); plan = {}; d = {}; boardSeen = -1; sync();
}

// ------------------------------------------------------------------ values and words
bool Drawing::turns (int i) const { const auto& it = plan.items[(size_t) i]; if (it.part < 0 || (it.what != What::Part && it.what != What::Port)) return false; const auto& p = plan.deck.parts[(size_t) it.part]; return p.model.empty() && ! (p.kind == 'V' && p.sig > sSupply); }
juce::String Drawing::valueText (int i) const
{
    const auto& it = plan.items[(size_t) i]; if (it.part < 0) return it.label; const auto& p = plan.deck.parts[(size_t) it.part]; if (! p.model.empty()) return p.model; if (p.sig > sSupply) return schema::portLabel (p); const double v = valueNow (proc, p); if (it.what == What::Port) return pretty (write (v * (p.n[0] == 0 ? -1 : 1))) + " V";
    if (p.kind == 'E') return juce::String::fromUTF8 ("\xc3\x97") + pretty (write (v)); return std::abs (v) < 1e-15 ? juce::String ("0") : pretty (write (v)) + (p.kind == 'G' ? "S" : p.kind == 'V' ? " V" : p.kind == 'I' ? "A" : "");
}
R Drawing::box (const tidy::Rect& r) const { const P a = at ({ (float) r.x0 * 0.5f, (float) r.y0 * 0.5f }), b = at ({ (float) r.x1 * 0.5f, (float) r.y1 * 0.5f }); return R (a, b); }
R Drawing::valueBox (int i) const
{
    const auto* p = d.find (i); if (p == nullptr) return {}; const auto& it = plan.items[(size_t) i]; const bool pill = it.what == What::Port; const auto& b = (pill ? it.nameAt : it.valueAt)[(size_t) p->shape]; const float w = (float) std::max (2, valueText (i).length()) * 0.62f, x = b.just < 0 ? b.x : b.just > 0 ? b.x - w : b.x - w * 0.5f; const P a = at (pt (p->at) + P (x - 0.15f, b.y - 0.6f)); return { a.x, a.y, (w + 0.3f) * unit(), 1.2f * unit() };
}
juce::String Drawing::tell (const Target& t) const
{
    if (t.kind == Target::None) return {}; if (t.item >= 0 && (t.kind == Target::Body || t.kind == Target::Value))
    {
        const auto& it = plan.items[(size_t) t.item]; if (it.what == What::Out) return "What you hear is picked up here. Drag one of its ends to another wire to listen there"; if (it.what >= What::SenseA) return "A volt here moves " + juce::String (it.what == What::SenseA ? "oscillator A" : it.what == What::SenseB ? "oscillator B" : "the cutoff") + " an octave. Bring anything in the circuit here and it bends";
        const auto& p = plan.deck.parts[(size_t) it.part]; auto s = juce::String (it.name) + ": " + aboutPart (plan.deck, it.part, valueNow (proc, p)); s << movedBy (plan.deck, p); if (std::abs (p.scale - 1) > 1e-3) s << ", " << juce::String (p.scale, 2) << " times what the drawing says";
        if (t.kind == Target::Value) return s + (p.model.empty() ? ". Drag the number up or down, or double-click to type one" : ". Click for others"); return s + (it.what == What::Port && turns (t.item) ? ". Drag to move it, double-click to type another voltage" : ". Drag to move it, R turns it, X flips it, Delete takes it out");
    }
    const int n = netOf (t); if (n < 0) return {}; juce::String s; if (t.kind == Target::Pin) { const auto& it = plan.items[(size_t) t.item]; const auto& name = it.pins[(size_t) t.pin].name; if (name.size() > 1) s << it.name << ", " << name << ". "; }
    if (n == 0) return s + "Ground: everything else is measured from here"; s << "Joint " << plan.deck.nodes[(size_t) n] << ": " << voltsText (mean[(size_t) n]); if (swing[(size_t) n] > 5e-4f) s << ", moving " << voltsText (swing[(size_t) n]); return s + (t.kind == Target::Wire ? ". Drag a new wire from here, hold it to put a finger on it, Delete cuts it, right-click for more" : ". Drag to another wire or pin to join them, or to an empty place for a new part");
}

// ------------------------------------------------------------------ what is under the mouse
int Drawing::netOf (const Target& t) const { return t.kind == Target::Pin ? plan.items[(size_t) t.item].pins[(size_t) t.pin].node : t.kind == Target::Wire || t.kind == Target::Mark ? t.net : -1; }
Drawing::Target Drawing::under (P p, float reach) const
{
    if (p.x < kTray) return {}; const P c = cell (p); const float px = 1 / unit(); Target best; float near2 = juce::jlimit (0.75f, 1.2f, 7 * px) * reach;
    for (const auto& q : d.parts) { const auto& s = plan.parts[(size_t) q.part].shapes[(size_t) q.shape]; for (size_t i = 0; i < s.pins.size(); ++i) if (const float f = c.getDistanceFrom (pt (tidy::add (q.at, s.pins[i].at))); f < near2) { near2 = f; best = { Target::Pin, q.part, (int) i }; } } if (best.kind != Target::None) return best;
    if (reach <= 1) for (const auto& q : d.parts) { const auto& it = plan.items[(size_t) q.part]; if (it.part >= 0 && it.what == What::Part && (turns (q.part) || ! plan.deck.parts[(size_t) it.part].model.empty()) && valueBox (q.part).contains (p)) return { Target::Value, q.part }; }
    if (reach <= 1) for (const auto& q : d.parts) if (const auto& r = plan.parts[(size_t) q.part].shapes[(size_t) q.shape].solids[0]; box (r.shift (q.at)).contains (p)) return { Target::Body, q.part };
    near2 = std::max (0.45f, 6 * px) * reach; for (size_t i = 0; i < d.wires.size(); ++i) if (const float f = toLine (c, pt (d.wires[i].a), pt (d.wires[i].b)); f < near2) { near2 = f; best = { Target::Wire, -1, -1, d.wires[i].net, (int) i }; } if (best.kind != Target::None) return best;
    for (const auto& m : d.marks) { const auto& of = plan.nets[(size_t) m.net].marks[(size_t) m.outward]; if ((size_t) m.mark < of.size()) for (const auto& r : of[(size_t) m.mark].solids) if (box (r.shift (m.at)).contains (p)) return { Target::Mark, -1, -1, m.net }; } return {};
}
P Drawing::screen (Pt p) const { return at (pt (p)); }
P Drawing::partAt (const juce::String& n) const { const int i = plan.find (n.toStdString()); const auto* p = i >= 0 ? d.find (i) : nullptr; return p != nullptr ? box (plan.parts[(size_t) i].shapes[(size_t) p->shape].solids[0].shift (p->at)).getCentre() : P(); }
P Drawing::pinAt (const juce::String& n, int pin) const { const int i = plan.find (n.toStdString()); const auto* p = i >= 0 ? d.find (i) : nullptr; return p != nullptr ? screen (tidy::add (p->at, plan.parts[(size_t) i].shapes[(size_t) p->shape].pins[(size_t) pin].at)) : P(); }
P Drawing::valueAt (const juce::String& n) const { const int i = plan.find (n.toStdString()); return i >= 0 ? valueBox (i).getCentre() : P(); }
P Drawing::wireAt (const juce::String& node) const { const int n = plan.deck.find (node.toStdString()); P best; float most = 0; for (const auto& w : d.wires) if (w.net == n) if (const float l = pt (w.a).getDistanceFrom (pt (w.b)); l > most) { most = l; best = at ((pt (w.a) + pt (w.b)) * 0.5f); } return best; }
R Drawing::slotBox (int i) const { return { 4 + (float) (i % 2) * kSlot, 6 + (float) (i / 2) * (kSlot + 1), kSlot - 2, kSlot }; }
int Drawing::slotUnder (P p) const { for (int i = 0; i < (int) slots.size(); ++i) if (slotBox (i).contains (p)) return i; return -1; }
P Drawing::slotAt (const juce::String& kind) const { for (int i = 0; i < (int) slots.size(); ++i) if (juce::String (slots[(size_t) i].kind) == kind) return slotBox (i).getCentre(); return {}; }

// ------------------------------------------------------------------ changes. All of them are changes to the text
void Drawing::say (const juce::String& s) { note = s; noteUntil = juce::Time::getMillisecondCounter() + 4000; repaint(); }
bool Drawing::change (schema::Text t, std::vector<schema::Place> extra)
{
    schema::placesFromComments (t.deck); auto all2 = placed(); all2.insert (all2.end(), extra.begin(), extra.end()); t.edits = schema::withPlaces (t.edits, all2); mine = true; if (! proc.powerOn (t.deck, t.edits)) { mine = false; say (proc.trouble); proc.trouble = {}; return false; } sync(); return true;
}
void Drawing::remember() { proc.place (schema::withPlaces (proc.solder(), placed()), true); editsSeen = proc.solder(); stale = true; }
void Drawing::ownFirst (std::function<void()> go)      // a change to a built-in board becomes your own board: never over one you made, unasked
{
    if (proc.isOwn() || ! proc.ownChanged()) { go(); return; } juce::PopupMenu m; m.addSectionHeader ("This would take the place of the board of your own"); m.addItem ("Do it. Undo brings the old one back", std::move (go)); m.addItem ("Never mind", [] {}); show (m);
}
bool Drawing::connect (const std::string& a, const std::string& b) { auto t = text(); std::string why; if (! schema::join (t, a, b, why)) { say (why); return false; } return change (t); }
bool Drawing::plugIn (int item, int pin, const std::string& node)
{
    const auto& it = plan.items[(size_t) item]; const auto& p = it.pins[(size_t) pin]; auto t = text(); std::string why; if (it.what == What::Out && p.line == 0 ? ! schema::hearAt (t, node, why) : ! schema::plug (t, { p }, node, why)) { say (why); return false; } return change (t);
}
static std::vector<schema::Pin> pinsOf (const schema::Plan& plan, const tidy::Side& s) { std::vector<schema::Pin> v; for (const auto& [part, pin] : s.pins) v.push_back (plan.items[(size_t) part].pins[(size_t) pin]); return v; }
static bool leaves (const schema::Plan& plan, const tidy::Cut& c)      // true: the second end is the one that gets a new joint
{
    const auto fixed = [&] (const tidy::Side& s) { bool f = s.marked || s.pins.empty(); for (const auto& p : pinsOf (plan, s)) f = f || p.line <= 0; return f; }; if (fixed (c.a) != fixed (c.b)) return fixed (c.a); return c.b.pins.size() <= c.a.pins.size();
}
bool Drawing::cutWire (int wire)
{
    const auto c = tidy::cut (plan.parts, d, wire); if (! c.apart) { say ("those two ends are joined another way too"); return false; } const auto& s = leaves (plan, c) ? c.b : c.a; auto t = text(); std::string why; if (! schema::plug (t, pinsOf (plan, s), schema::freshNode (plan.deck), why)) { say (why); return false; } return change (t);
}
bool Drawing::put (const std::string& kind, const std::string& value, Pt where, int shape, const std::vector<std::string>& given)
{
    std::vector<std::string> nodes = given; const size_t need = legsOf (kind); int fresh = 0; const auto& deck = plan.deck; while (nodes.size() < need) nodes.push_back (""); for (size_t i = 0; i < need; ++i) if (nodes[i].empty()) nodes[i] = railOf (kind, i) != 0 ? schema::rail (deck, railOf (kind, i) < 0) : kind == "E" && (i == 1 || i == 3) ? "0" : schema::freshNode (deck, fresh++);
    std::string name, why; auto t = text(); if (! schema::add (t, schema::newLine (deck, kind, value, nodes, &name), why)) { say (why); return false; } if (! change (t, { { name, where.x, where.y, shape } })) return false; picked = plan.find (name); return true;
}
bool Drawing::putInto (int wire, const std::string& kind, const std::string& value, Pt where)
{
    const auto c = tidy::cut (plan.parts, d, wire); if (! c.apart) { say ("those two ends are joined another way too"); return false; } const auto w = d.wires[(size_t) wire]; const bool second = leaves (plan, c); const auto old = plan.deck.nodes[(size_t) w.net], fresh = schema::freshNode (plan.deck); auto t = text(); std::string why, name; if (! schema::plug (t, pinsOf (plan, second ? c.b : c.a), fresh, why)) { say (why); return false; }
    const auto line = schema::newLine (plan.deck, kind, value, second ? std::vector<std::string> { old, fresh } : std::vector<std::string> { fresh, old }, &name); if (! schema::add (t, line, why)) { say (why); return false; } const bool level = w.a.y == w.b.y; if (! change (t, { { name, where.x, where.y, level ? 0 : 1 } })) return false; picked = plan.find (name); return true;
}
bool Drawing::takeOut (const std::string& part) { auto t = text(); std::string why; if (! schema::remove (t, part, why)) { say (why); return false; } return change (t); }
bool Drawing::type (const std::string& part, const std::string& value) { auto t = text(); std::string why; if (! schema::setValue (t, part, value, why)) { say (why); return false; } return change (t); }
void Drawing::turn (int item, int shape)
{
    const auto* p = d.find (item); if (p == nullptr) return; auto next = d; tidy::unhook (next, plan.parts, plan.nets, item); const Pt to = tidy::room (plan.parts, plan.nets, next, item, shape & 7, p->at); for (auto& q : next.parts) if (q.part == item) { q.shape = shape & 7; q.at = to; } d = tidy::settle (plan.parts, plan.nets, next); makeRoom(); remember();
}

// ------------------------------------------------------------------ hands
void Drawing::mouseMove (const juce::MouseEvent& e)
{
    mouseAt = e.position; const auto t = under (e.position); if (t != over) { over = t; repaint(); } if (const int s = slotUnder (e.position); s >= 0) words = juce::String (slots[(size_t) s].tip) + (slots[(size_t) s].value.empty() ? "" : ". Drag it into the drawing" + juce::String (". Click to choose which")); else words = tell (over);
    setMouseCursor (over.kind == Target::Pin || over.kind == Target::Wire ? juce::MouseCursor::CrosshairCursor : over.kind == Target::Value ? (turns (over.item) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor) : over.kind == Target::Body ? juce::MouseCursor::DraggingHandCursor : slotUnder (e.position) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}
void Drawing::mouseExit (const juce::MouseEvent&) { if (hand == Hand::None) { over = {}; words = {}; repaint(); } }
void Drawing::mouseDown (const juce::MouseEvent& e)
{
    if (typing != nullptr) typing.reset(); if (isShowing()) grabKeyboardFocus(); mouseMove (e); downAt = e.position; originAt = origin; dragging = false; held = 0; hand = Hand::None; note = {}; slot = slotUnder (e.position); if (slot >= 0) { if (e.mods.isPopupMenu()) { slotMenu (slot); slot = -1; } else { hand = Hand::Carry; carryShape = 0; } return; } if (e.position.x < kTray) return;
    picked = over.item; if (e.mods.isPopupMenu()) { if (over.kind == Target::Body || over.kind == Target::Value) partMenu (over.item); else if (netOf (over) >= 0) netMenu (over, e.position); else emptyMenu (e.position); return; }
    press (e); repaint();
}
void Drawing::press (const juce::MouseEvent&)
{
    from = over; switch (over.kind)
    {
        case Target::Pin: case Target::Wire: case Target::Mark: hand = Hand::Wire; break;
        case Target::Body: { hand = Hand::Move; const auto* p = d.find (over.item); startAt = lastAt = p->at; base = d; tidy::unhook (base, plan.parts, plan.nets, over.item); touched.clear(); for (int n : plan.parts[(size_t) over.item].nets) if (n >= 0) touched.insert (n); break; }
        case Target::Value: if (turns (over.item)) { hand = Hand::Turn; double x = 1; const auto s = Edits::from (proc.solder()).get ("set", plan.items[(size_t) over.item].name); factor0 = factor = ! s.empty() && number (s, x) ? (float) x : 1.f; knobHeld = potOf (plan.deck.parts[(size_t) plan.items[(size_t) over.item].part]); } break;
        case Target::None: default: hand = Hand::Pan; break;
    }
}
void Drawing::mouseDrag (const juce::MouseEvent& e)
{
    mouseAt = e.position; if (hand == Hand::None || e.mods.isPopupMenu()) return; if (! dragging) { if (finger || e.position.getDistanceFrom (downAt) < 5) return; dragging = true; if (hand == Hand::Turn) { if (knobHeld >= 0) grip.take (knobHeld); else proc.pushUndo(); } }
    switch (hand)
    {
        case Hand::Pan: origin = originAt + (e.position - downAt); stale = true; break;
        case Hand::Move:
        {
            const P by = (e.position - downAt) / unit(); const Pt want = tidy::add (startAt, rounded (by)); if (want == lastAt) break; lastAt = want; auto next = base; for (auto& q : next.parts) if (q.part == from.item) q.at = tidy::room (plan.parts, plan.nets, base, from.item, q.shape, want); d = tidy::settle (plan.parts, plan.nets, next, &touched); stale = true; break;
        }
        case Hand::Turn: if (knobHeld >= 0) { grip.move (downAt.y - e.position.y, e.mods.isShiftDown()); break; } factor = juce::jlimit (0.001f, 1000.f, factor0 * std::pow (10.f, (downAt.y - e.position.y) / (e.mods.isShiftDown() ? 700.f : 110.f))); if (std::abs (factor - 1) < 0.03f) factor = 1; proc.turn (plan.items[(size_t) from.item].name, factor); break;
        case Hand::Wire: { over = under (e.position, 1.7f); const int n = netOf (from), m = netOf (over); words = m < 0 ? juce::String ("Let go here for a new part on the end of this wire") : m == n ? juce::String ("Joined already") : "Joins " + juce::String (plan.deck.nodes[(size_t) n]) + " and " + juce::String (m == 0 ? "ground" : plan.deck.nodes[(size_t) m]); break; }
        case Hand::Carry: over = under (e.position, 1.7f); if (e.position.x < kTray) over = {}; break;
        case Hand::None: default: break;
    }
    repaint();
}
void Drawing::mouseUp (const juce::MouseEvent& e)
{
    const auto was = hand; hand = Hand::None; if (finger) { finger = false; if (auto* en = proc.engine()) { en->finger = 0; en->fingerSlot = -1; } }
    if (was == Hand::Move && dragging) { const auto* p = d.find (from.item); const bool moved = p != nullptr && p->at != startAt; d = tidy::settle (plan.parts, plan.nets, d); if (moved) makeRoom(); stale = true; if (moved) remember(); }
    else if (was == Hand::Turn && dragging) { if (knobHeld >= 0) grip.let(); else proc.turned(); } else if (was == Hand::Wire && dragging) letGo (e.position);
    else if (was == Hand::Carry) { if (dragging) dropCarried (e.position); else if (slot >= 0) slotMenu (slot); } else if (! dragging && ! e.mods.isPopupMenu() && over.kind == Target::Value && ! turns (over.item) && e.getNumberOfClicks() < 2) binMenu (over.item);
    slot = -1; dragging = false; mouseMove (e); repaint();
}
void Drawing::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto t = under (e.position); if (t.kind == Target::None && e.position.x >= kTray) { fit(); return; }
    if ((t.kind == Target::Value || t.kind == Target::Body) && turns (t.item)) { const auto name = plan.items[(size_t) t.item].name; auto now = schema::valueOf (text(), name); if (now.empty()) now = write (valueNow (proc, plan.deck.parts[(size_t) plan.items[(size_t) t.item].part])); ask (valueBox (t.item), now, [this, name] (const std::string& v) { return type (name, v); }); }
    else if (t.kind == Target::Value || (t.kind == Target::Body && plan.items[(size_t) t.item].part >= 0 && ! plan.deck.parts[(size_t) plan.items[(size_t) t.item].part].model.empty())) binMenu (t.item);
}
void Drawing::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) { if (hand == Hand::Pan || typing != nullptr) return; if (e.mods.isShiftDown()) { origin += P (w.deltaY, 0) * 300.f; stale = true; repaint(); } else zoomBy (std::pow (2.f, juce::jlimit (-0.5f, 0.5f, w.deltaY) * 1.2f), e.position); }
void Drawing::mouseMagnify (const juce::MouseEvent& e, float by) { zoomBy (by, e.position); }
bool Drawing::keyPressed (const juce::KeyPress& k)
{
    const auto c = juce::CharacterFunctions::toLowerCase (k.getTextCharacter()); const bool gone = k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey; if (hand == Hand::Carry && (c == 'r' || c == 'x')) { carryShape = c == 'x' ? carryShape ^ 4 : (carryShape & 4) | ((carryShape + 1) & 3); repaint(); return true; }
    if (k == juce::KeyPress::escapeKey) { if (hand == Hand::Move && dragging) { for (auto& q : base.parts) if (q.part == from.item) q.at = startAt; d = tidy::settle (plan.parts, plan.nets, base); stale = true; } const bool had = hand != Hand::None; grip.let(); hand = Hand::None; dragging = false; repaint(); return had; }
    if (hand != Hand::None) return false; const int item = over.item >= 0 ? over.item : over.kind == Target::None ? picked : -1; if (item >= 0 && (size_t) item < plan.items.size()) { const auto* p = d.find (item); if (p == nullptr) return false; if (c == 'r') { turn (item, (p->shape & 4) | ((p->shape + 1) & 3)); return true; } if (c == 'x') { turn (item, (p->shape ^ 4) ^ ((p->shape & 1) != 0 ? 2 : 0)); return true; } if (gone && plan.items[(size_t) item].part >= 0) { const auto name = plan.items[(size_t) item].name; ownFirst ([this, name] { takeOut (name); }); return true; } }
    if (gone && over.kind == Target::Wire) { const int w = over.wire; ownFirst ([this, w] { cutWire (w); }); return true; } return false;
}

void Drawing::letGo (P p)
{
    const auto to = under (p, 1.7f); const int a = netOf (from), b = netOf (to); if (a < 0) return; if (b < 0) { if (p.x >= kTray && under (p).kind == Target::None) grow (from, rounded (cell (p)), p); return; }
    const auto fixed = [&] (const Target& t, int other) { int pins = 0; for (const auto& q : plan.parts) for (int n : q.nets) pins += n == other; return t.kind == Target::Pin && plan.items[(size_t) t.item].what >= What::Out && pins > 1; }; const auto na = plan.deck.nodes[(size_t) a], nb = plan.deck.nodes[(size_t) b]; if (a == b) { if (to != from) say ("those two are joined already"); return; }
    ownFirst ([this, f = from, to, na, nb, ff = fixed (from, b), ft = fixed (to, a)] { if (ff) plugIn (f.item, f.pin, nb); else if (ft) plugIn (to.item, to.pin, na); else connect (na, nb); });      // the ear and the pitch leads are moved, not joined; but a loose end is always joined to them
}
void Drawing::grow (const Target& f, Pt where, P)      // a new part on the end of a wire pulled into the open
{
    const auto node = plan.deck.nodes[(size_t) netOf (f)]; const P s = f.kind == Target::Pin ? cell (downAt) : cell (downAt), by = pt (where) - s; const int way = std::abs (by.x) >= std::abs (by.y) ? (by.x >= 0 ? 0 : 2) : (by.y >= 0 ? 1 : 3); juce::PopupMenu m; m.addSectionHeader ("On the end of this wire");
    auto parts = partsMenu ([this, node, where, way] (std::string kind, std::string value) { ownFirst ([=, this] {
        const bool two = kind.size() == 1 && kind != "E"; int pin = two ? 0 : kind == "E" ? 2 : 1, shape = two ? way : way == 2 ? 4 : 0; if (kind == "V") { pin = 0; shape = way; } const auto legs = legsOf (kind); std::vector<std::string> nodes (legs); nodes[(size_t) pin] = node;
        const P leg = two ? P (-3, 0) : kind == "TRIODE" ? P (-4, 0) : kind == "OPTO" ? P (-4, -2) : isChip (kind) ? P (-5, -2) : kind == "E" ? P (-4, -1) : P (-3, 0); put (kind, value, tidy::sub (where, rounded (spun (leg, shape))), shape, nodes); }); });
    for (juce::PopupMenu::MenuItemIterator i (parts); i.next();) m.addItem (i.getItem()); m.addSeparator(); m.addItem ("Ground", [this, node] { ownFirst ([this, node] { connect (node, "0"); }); }); const auto up = schema::rail (plan.deck, false), down = schema::rail (plan.deck, true); if (up != "0") m.addItem ("The supply, " + juce::String (up), [this, node, up] { ownFirst ([this, node, up] { connect (node, up); }); }); if (down != "0") m.addItem ("The supply below ground, " + juce::String (down), [this, node, down] { ownFirst ([this, node, down] { connect (node, down); }); }); show (m);
}
void Drawing::dropCarried (P p)
{
    if (slot < 0 || p.x < kTray || ! getLocalBounds().toFloat().contains (p)) return; const auto s = slots[(size_t) slot]; const auto to = under (p, 1.7f); const int n = netOf (to); const Pt where = rounded (cell (p));
    if (s.value.empty()) { if (n < 0) { say ("drop it on a wire or a pin"); return; } const auto node = plan.deck.nodes[(size_t) n]; if (s.kind == kProbe) { bench.putProbe (node); return; } if (s.kind == kEar) { ownFirst ([this, node] { if (plan.deck.tapFrom >= 0) bench.listen (node); else { auto t = text(); std::string why; if (schema::hearAt (t, node, why)) change (t); else say (why); } }); return; } const auto rail = s.kind == kDown ? std::string ("0") : schema::rail (plan.deck, false); ownFirst ([this, node, rail] { connect (node, rail); }); return; }
    const bool two = s.kind.size() == 1 && s.kind != "E"; if (two && to.kind == Target::Wire) { const int w = to.wire; ownFirst ([this, w, s, where] { putInto (w, s.kind, s.value, where); }); } else ownFirst ([this, s, where, turnTo = carryShape] { put (s.kind, s.value, where, turnTo); });
}

// ------------------------------------------------------------------ menus
void Drawing::show (juce::PopupMenu& m)      // the answer can come late: by then the window may be closed, or the circuit another one
{
    for (juce::PopupMenu::MenuItemIterator i (m, true); i.next();) if (auto& act = i.getItem().action) act = [safe = juce::Component::SafePointer<Drawing> (this), was = plans, act] { if (safe == nullptr) return; if (safe->plans == was) act(); else safe->say ("the circuit changed while the menu was open, so nothing was done"); };
    m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withMousePosition().withParentComponent (nullptr));
}
juce::PopupMenu Drawing::partsMenu (std::function<void (std::string, std::string)> pick) const
{
    juce::PopupMenu m; const auto group = [&] (const char* title, const std::vector<std::string>& types) { juce::PopupMenu sub; shelves (sub, types, {}, pick); m.addSubMenu (title, sub); };
    const auto numbers = [&] (const char* title, const char* kind, std::initializer_list<const char*> v) { juce::PopupMenu sub; for (const char* x : v) sub.addItem (pretty (x), [pick, kind = std::string (kind), value = std::string (x)] { pick (kind, value); }); m.addSubMenu (title, sub); };
    numbers ("Resistor", "R", { "100", "1k", "4.7k", "10k", "22k", "47k", "100k", "220k", "1meg" }); numbers ("Capacitor", "C", { "100p", "1n", "4.7n", "10n", "22n", "47n", "100n", "1u", "10u" }); numbers ("Coil", "L", { "1m", "10m", "100m", "1" }); m.addSeparator(); group ("Diode", { "D" }); group ("Transistor", { "NPN", "PNP" }); group ("Field-effect transistor", { "NJF", "PJF", "NMOS", "PMOS" }); group ("Radio valve", { "TRIODE" }); group ("Op-amp", { "OPAMP" }); group ("Amplifier with a throttle", { "OTA" }); group ("Amplifier for currents", { "NORTON" }); group ("Lamp and light-dependent resistor", { "OPTO" }); m.addSeparator(); numbers ("Amplifier", "E", { "2", "10", "100" }); numbers ("Current source", "I", { "10u", "100u", "1m", "10m" }); numbers ("Battery", "V", { "1", "4.5", "9" }); return m;
}
void Drawing::binMenu (int item)
{
    const auto& p = plan.deck.parts[(size_t) plan.items[(size_t) item].part]; const auto* m0 = plan.deck.model (p.model); if (m0 == nullptr) return; juce::PopupMenu m; shelves (m, family (m0->type), p.model, [this, name = p.name] (std::string, std::string to) { bench.swap (name, to); }); show (m);
}
void Drawing::slotMenu (int i)
{
    const auto& s = slots[(size_t) i]; if (s.value.empty()) { say (juce::String::fromUTF8 (s.tip)); return; } juce::PopupMenu m; if (s.kind.size() == 1 && s.kind != "D") m.addSectionHeader ("What comes out of here"); const auto offer = [&] (const std::string& v, const juce::String& t) { m.addItem (t, true, v == s.value, [this, i, v] { slots[(size_t) i].value = v; repaint(); }); };
    if (s.kind.size() > 1 || s.kind == "D") shelves (m, { s.kind }, s.value, [this, i] (std::string, std::string to) { slots[(size_t) i].value = to; repaint(); }); else for (const char* v : s.kind == "R" ? std::vector<const char*> { "100", "1k", "2.2k", "4.7k", "10k", "22k", "47k", "100k", "220k", "470k", "1meg" } : s.kind == "C" ? std::vector<const char*> { "100p", "470p", "1n", "4.7n", "10n", "22n", "47n", "100n", "470n", "1u", "10u" } : s.kind == "L" ? std::vector<const char*> { "1m", "10m", "100m", "1" } : s.kind == "I" ? std::vector<const char*> { "10u", "100u", "1m", "10m" } : s.kind == "V" ? std::vector<const char*> { "1", "1.5", "4.5", "9" } : std::vector<const char*> { "2", "5", "10", "100" }) offer (v, pretty (v)); show (m);
}
void Drawing::partMenu (int item)
{
    const auto it = plan.items[(size_t) item]; const auto* p = d.find (item); if (p == nullptr) return; const int shape = p->shape; juce::PopupMenu m; m.addSectionHeader (it.what >= What::Out ? it.label : it.name); const auto e = Edits::from (proc.solder()); const bool part = it.part >= 0;
    if (part && ! plan.deck.parts[(size_t) it.part].model.empty()) m.addItem ("Another one from the bin...", [this, item] { binMenu (item); }); if (turns (item)) m.addItem ("Type a value...", [this, item, name = it.name] { ask (valueBox (item), schema::valueOf (text(), name), [this, name] (const std::string& v) { return type (name, v); }); });
    m.addItem ("Turn it    R", [this, item, shape] { turn (item, (shape & 4) | ((shape + 1) & 3)); }); m.addItem ("Flip it    X", [this, item, shape] { turn (item, (shape ^ 4) ^ ((shape & 1) != 0 ? 2 : 0)); });
    if (part) { if (! e.get ("set", it.name).empty() || ! e.get ("swap", it.name).empty()) m.addItem ("As the text says", [this, name = it.name] { auto x = Edits::from (proc.solder()); x.drop ("set", name); x.drop ("swap", name); proc.rework (x.text()); }); m.addSeparator(); m.addItem ("Take it out    Delete", [this, name = it.name] { ownFirst ([this, name] { takeOut (name); }); }); } show (m);
}
void Drawing::netMenu (const Target& t, P p)
{
    const int n = netOf (t); const auto node = plan.deck.nodes[(size_t) n]; juce::PopupMenu m; m.addSectionHeader (n == 0 ? juce::String ("Ground") : "Joint " + juce::String (node)); if (n > 0) { m.addItem ("Put the probe here", [this, node] { bench.putProbe (node); }); m.addItem ("Listen here", plan.deck.tapFrom >= 0, false, [this, node] { bench.listen (node); }); if (proc.solder().find ("tap ") != std::string::npos) m.addItem ("Listen where the text says", [this] { bench.listen ({}); }); m.addSeparator(); }
    if (t.kind == Target::Wire) m.addItem ("Cut the wire here    Delete", [this, w = t.wire] { ownFirst ([this, w] { cutWire (w); }); }); if (t.kind == Target::Pin) m.addItem ("Unplug this end", plan.items[(size_t) t.item].pins[(size_t) t.pin].line > 0, false, [this, t] { ownFirst ([this, t] { plugIn (t.item, t.pin, schema::freshNode (plan.deck)); }); });
    if (n > 0) { m.addItem ("Give it a name...", [this, node, p] { ask (R (p.x - 40, p.y - 12, 90, 22), node, [this, node] (const std::string& v) { auto x = text(); std::string why; if (! schema::rename (x, node, v, why)) { say (why); return false; } return change (x); }); }); m.addItem ("Join it to ground", [this, node] { ownFirst ([this, node] { connect (node, "0"); }); }); if (const auto up = schema::rail (plan.deck, false); up != "0" && up != node) m.addItem ("Join it to the supply, " + juce::String (up), [this, node, up] { ownFirst ([this, node, up] { connect (node, up); }); }); if (const auto down = schema::rail (plan.deck, true); down != "0" && down != node) m.addItem ("Join it to the supply below ground, " + juce::String (down), [this, node, down] { ownFirst ([this, node, down] { connect (node, down); }); }); }
    show (m);
}
void Drawing::emptyMenu (P p)
{
    juce::PopupMenu m; m.addSectionHeader ("A new part here"); auto parts = partsMenu ([this, where = rounded (cell (p))] (std::string kind, std::string value) { ownFirst ([=, this] { put (kind, value, where, 0); }); }); for (juce::PopupMenu::MenuItemIterator i (parts); i.next();) m.addItem (i.getItem()); m.addSeparator(); m.addItem ("Show all of it", [this] { fit(); }); m.addItem ("Tidy up", [this] { tidyUp(); }); show (m);
}
void Drawing::ask (R where, const juce::String& start, std::function<bool (const std::string&)> done)
{
    typing = std::make_unique<juce::TextEditor>(); auto& t = *typing; t.setFont (mono (15.f)); t.setColour (juce::TextEditor::backgroundColourId, ink::panel); t.setColour (juce::TextEditor::textColourId, ink::text); t.setColour (juce::TextEditor::focusedOutlineColourId, ink::accent); t.setColour (juce::CaretComponent::caretColourId, ink::accent); t.setText (start, false); t.selectAll(); addAndMakeVisible (t); const float w = juce::jlimit (90.f, 420.f, (float) start.length() * 9 + 30); t.setBounds (R (w, 24).withCentre (where.getCentre()).constrainedWithin (getLocalBounds().toFloat()).toNearestInt()); if (isShowing()) t.grabKeyboardFocus();
    const auto close = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Drawing> (this)] { if (safe != nullptr) safe->typing.reset(); }); }; t.onEscapeKey = close; t.onFocusLost = close; t.onReturnKey = [this, done, close] { const auto v = typing->getText().toStdString(); typing->onFocusLost = nullptr; if (! proc.isOwn() && proc.ownChanged()) { close(); ownFirst ([done, v] { done (v); }); } else if (done (v)) close(); };
}

// ------------------------------------------------------------------ symbols
void Drawing::symbol (juce::Graphics& g, const schema::Item& it, const spice::Part* p, const std::string& type, int shape, P c, float u, float alpha) const
{
    const auto line = ink::body.withMultipliedAlpha (alpha), fill = ink::fill.withMultipliedAlpha (alpha); const float w = juce::jlimit (0.9f, 2.4f, 0.15f * u); const juce::PathStrokeType stroke (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const auto to = [&] (float x, float y) { return c + spun (P (x, y), shape) * u; }; const auto path = [&] (std::initializer_list<P> l, bool close = false) { juce::Path q; bool first = true; for (P x : l) { const P s = to (x.x, x.y); if (first) q.startNewSubPath (s); else q.lineTo (s); first = false; } if (close) q.closeSubPath(); return q; };
    const auto draw = [&] (std::initializer_list<P> l) { g.setColour (line); g.strokePath (path (l), stroke); }; const auto solid = [&] (std::initializer_list<P> l) { g.setColour (line); g.fillPath (path (l, true)); }; const auto body = [&] (std::initializer_list<P> l) { const auto q = path (l, true); g.setColour (fill); g.fillPath (q); g.setColour (line); g.strokePath (q, stroke); };
    const auto ring = [&] (float x, float y, float r) { const auto b = R (2 * r * u, 2 * r * u).withCentre (to (x, y)); g.setColour (fill); g.fillEllipse (b); g.setColour (line.withMultipliedAlpha (0.75f)); g.drawEllipse (b, w * 0.8f); }; const auto arrow = [&] (P tip, P by, float s) { const float l = std::max (0.001f, by.getDistanceFromOrigin()); const P n = by / l, side (-n.y, n.x); solid ({ tip, tip - n * s + side * s * 0.45f, tip - n * s - side * s * 0.45f }); };
    const auto sign = [&] (const char* s, float x, float y, float size = 1.1f) { const P q = to (x, y); g.setColour (line); const float h = size * u * 0.28f; if (s[0] == '+' || s[0] == '-') { g.drawLine (q.x - h, q.y, q.x + h, q.y, w); if (s[0] == '+') g.drawLine (q.x, q.y - h, q.x, q.y + h, w); } };
    if (it.what == What::Port || it.what >= What::SenseA)
    {
        const bool out = it.what >= What::SenseA; const float half = ((float) std::max (2, (int) std::ceil (it.label.size() * 1.24)) + 3) * 0.25f; const P o = spun (P (out ? -1.f : 1.f, 0), shape); const bool level = std::abs (o.x) > 0.5f; const P mid = level ? P (-o.x * (0.5f + half), 0) : P (0, -o.y * 1.5f); const auto r = R (2 * half * u, 1.7f * u).withCentre (c + mid * u);
        const int sig = p != nullptr ? p->sig : (int) sOne; static const juce::uint32 cs[] { 0xffe89265, 0xffe89265, 0xffff6a55, 0xff6aa8ff, 0xff62cf86, 0xffd9dde2 }; const auto col = (out ? ink::bus : juce::Colour (sig <= sNoise ? cs[sig] : 0xffe89265)).withMultipliedAlpha (alpha); g.setColour (line); g.drawLine ({ c, c + o * (-0.5f * u) }, w); if (! level) g.drawLine ({ c, c - o * (0.65f * u) }, w); g.setColour (fill.interpolatedWith (col, 0.16f)); g.fillRoundedRectangle (r, 0.45f * u); g.setColour (col); g.drawRoundedRectangle (r, 0.45f * u, w); return;
    }
    if (it.what == What::Out)
    {
        if (it.pins.size() == 1) draw ({ { 0, 0 }, { 1, 0 } }); else { draw ({ { 0, -1 }, { 1, -1 } }); draw ({ { 0, 1 }, { 1, 1 } }); } const auto col = ink::accent.withMultipliedAlpha (alpha); const auto cone = path ({ { 1, -0.95f }, { 1.9f, -0.95f }, { 3, -1.75f }, { 3, 1.75f }, { 1.9f, 0.95f }, { 1, 0.95f } }, true); g.setColour (fill.interpolatedWith (col, 0.2f)); g.fillPath (cone); g.setColour (col); g.strokePath (cone, stroke); for (float r : { 0.8f, 1.35f }) { juce::Path a; for (int k = -5; k <= 5; ++k) { const P q = to (2.65f + r * std::cos ((float) k * 0.16f), r * std::sin ((float) k * 0.16f)); if (k == -5) a.startNewSubPath (q); else a.lineTo (q); } g.strokePath (a, stroke); } return;
    }
    const char kind = p != nullptr ? p->kind : type.empty() ? 'R' : type == "NPN" || type == "PNP" ? 'Q' : type == "NJF" || type == "PJF" ? 'J' : type == "NMOS" || type == "PMOS" ? 'M' : type == "TRIODE" ? 'T' : type == "OPAMP" ? 'U' : type == "OTA" ? 'O' : type == "NORTON" ? 'N' : type == "OPTO" ? 'H' : type[0]; const auto* m = p != nullptr && ! p->model.empty() ? plan.deck.model (p->model) : nullptr;
    switch (kind)
    {
        case 'R': draw ({ { -3, 0 }, { -2, 0 } }); draw ({ { 2, 0 }, { 3, 0 } }); body ({ { -2, -0.72f }, { 2, -0.72f }, { 2, 0.72f }, { -2, 0.72f } }); if (p != nullptr && potOf (*p) >= 0) { draw ({ { -1.25f, 1.35f }, { 1.25f, -1.35f } }); draw ({ { 0.62f, -1.2f }, { 1.25f, -1.35f }, { 1.2f, -0.7f } }); } break;
        case 'C': draw ({ { -3, 0 }, { -0.35f, 0 } }); draw ({ { 0.35f, 0 }, { 3, 0 } }); draw ({ { -0.35f, -1.1f }, { -0.35f, 1.1f } }); draw ({ { 0.35f, -1.1f }, { 0.35f, 1.1f } }); break;
        case 'L': { draw ({ { -3, 0 }, { -2, 0 } }); draw ({ { 2, 0 }, { 3, 0 } }); juce::Path q; q.startNewSubPath (to (-2, 0)); for (int k = 1; k <= 48; ++k) { const float a = (float) (k % 12) / 12.f * juce::MathConstants<float>::pi; const int hump = (k - 1) / 12; q.lineTo (to (-1.5f + (float) hump - 0.5f * (k % 12 == 0 ? -1.f : std::cos (a)), k % 12 == 0 ? 0.f : -0.8f * std::sin (a))); } g.setColour (line); g.strokePath (q, stroke); break; }
        case 'D':
        {
            const std::string name = p != nullptr ? p->model : ""; const bool led = m != nullptr && m->get ("LED", 0) > 0, zener = m != nullptr && m->get ("BV", 0) > 0; const auto col = ledLight (name); draw ({ { -3, 0 }, { -0.9f, 0 } }); draw ({ { 0.8f, 0 }, { 3, 0 } }); const auto tri = path ({ { -0.9f, -1 }, { -0.9f, 1 }, { 0.8f, 0 } }, true); g.setColour (led ? fill.interpolatedWith (col.withMultipliedAlpha (alpha), 0.5f) : line); g.fillPath (tri); g.setColour (line); g.strokePath (tri, stroke);
            if (zener) draw ({ { 0.4f, -1.25f }, { 0.8f, -1 }, { 0.8f, 1 }, { 1.2f, 1.25f } }); else draw ({ { 0.8f, -1 }, { 0.8f, 1 } }); if (led) { const float up = (shape & 1) != 0 && dbui::spun (P (0, -1), shape).x > 0 ? 1.f : -1.f, on = (shape & 1) != 0 ? -0.3f : 0.75f; for (float x : { on, on + 0.75f }) { draw ({ { x, 1.05f * up }, { x + 0.5f, 1.6f * up } }); arrow ({ x + 0.65f, 1.78f * up }, { 0.5f, 0.55f * up }, 0.5f); } } break;      // the light goes where the words are not
        }
        case 'V': case 'I': draw ({ { -3, 0 }, { -1.4f, 0 } }); draw ({ { 1.4f, 0 }, { 3, 0 } }); ring (0, 0, 1.4f); if (kind == 'I') { draw ({ { -0.85f, 0 }, { 0.4f, 0 } }); arrow ({ 0.95f, 0 }, { 1, 0 }, 0.8f); } else { sign ("+", -0.72f, 0); const P a = to (0.72f, -0.3f), b = to (0.72f, 0.3f); g.setColour (line); g.drawLine ({ a, b }, w); } break;
        case 'Q':
        {
            const bool over2 = (m != nullptr ? m->type : type) == "PNP"; const float s = over2 ? -1.f : 1.f; ring (0.25f, 0, 1.95f); draw ({ { -3, 0 }, { -0.7f, 0 } }); g.setColour (line); g.strokePath (path ({ { -0.7f, -1.1f }, { -0.7f, 1.1f } }), juce::PathStrokeType (w * 1.9f)); draw ({ { -0.7f, -0.45f * s }, { 1, -1.45f * s }, { 1, -3 * s } }); draw ({ { -0.7f, 0.45f * s }, { 1, 1.45f * s }, { 1, 3 * s } }); const P way (1.7f, s); if (over2) arrow ({ -0.45f, 0.6f * s }, { -way.x, -way.y }, 0.9f); else arrow ({ 0.85f, 1.36f * s }, way, 0.9f); break;
        }
        case 'J': { const bool over2 = (m != nullptr ? m->type : type) == "PJF"; ring (0.25f, 0, 1.95f); draw ({ { -3, 0 }, { -0.5f, 0 } }); g.setColour (line); g.strokePath (path ({ { -0.5f, -1.25f }, { -0.5f, 1.25f } }), juce::PathStrokeType (w * 1.9f)); draw ({ { -0.5f, -0.85f }, { 1, -0.85f }, { 1, -3 } }); draw ({ { -0.5f, 0.85f }, { 1, 0.85f }, { 1, 3 } }); if (over2) arrow ({ -1.7f, 0 }, { -1, 0 }, 0.85f); else arrow ({ -0.65f, 0 }, { 1, 0 }, 0.85f); break; }
        case 'M': { const bool over2 = (m != nullptr ? m->type : type) == "PMOS"; const float s = over2 ? -1.f : 1.f; ring (0.25f, 0, 1.95f); draw ({ { -3, 0 }, { -0.95f, 0 } }); draw ({ { -0.95f, -1 }, { -0.95f, 1 } }); for (float y : { -1.f, 0.f, 1.f }) { g.setColour (line); g.strokePath (path ({ { -0.45f, y - 0.34f }, { -0.45f, y + 0.34f } }), juce::PathStrokeType (w * 1.7f)); } draw ({ { -0.45f, -s }, { 1, -s }, { 1, -3 * s } }); draw ({ { -0.45f, s }, { 1, s }, { 1, 3 * s } }); draw ({ { -0.45f, 0 }, { 1, 0 }, { 1, s } }); if (over2) arrow ({ 0.7f, 0 }, { 1, 0 }, 0.8f); else arrow ({ -0.35f, 0 }, { -1, 0 }, 0.8f); break; }
        case 'T': ring (0, 0, 2.6f); draw ({ { 0, -4 }, { 0, -1.3f } }); g.setColour (line); g.strokePath (path ({ { -1.2f, -1.3f }, { 1.2f, -1.3f } }), juce::PathStrokeType (w * 1.9f)); draw ({ { -4, 0 }, { -1.7f, 0 } }); for (float x : { -1.4f, -0.3f, 0.8f }) draw ({ { x, 0 }, { x + 0.6f, 0 } }); draw ({ { -1.2f, 1.75f }, { -1, 1.3f }, { 1, 1.3f }, { 1.2f, 1.75f } }); draw ({ { 0, 1.3f }, { 0, 4 } }); break;
        case 'U': draw ({ { 4, 0 }, { 5, 0 } }); draw ({ { -5, -2 }, { -3, -2 } }); draw ({ { -5, 2 }, { -3, 2 } }); draw ({ { -1, -4 }, { -1, -2.5f } }); draw ({ { -1, 4 }, { -1, 2.5f } }); body ({ { -3, -3.6f }, { -3, 3.6f }, { 4, 0 } }); sign ("+", -2.15f, -2); sign ("-", -2.15f, 2); break;
        case 'O': draw ({ { 4, 0 }, { 5, 0 } }); draw ({ { -5, -2 }, { -3, -2 } }); draw ({ { -5, 2 }, { -3, 2 } }); draw ({ { -1, -4 }, { -1, -2.5f } }); draw ({ { -2, 4 }, { -2, 3.1f } }); draw ({ { 1, 4 }, { 1, 1.6f } }); arrow ({ 1, 1.75f }, { 0, -1 }, 0.95f); body ({ { -3, -3.6f }, { -3, 3.6f }, { 4, 0 } }); for (float x : { 0.2f, 1.1f }) { const P q = to (x, 0); g.setColour (line); g.drawEllipse (R (1.5f * u, 1.5f * u).withCentre (q), w * 0.8f); } sign ("+", -2.15f, -2); sign ("-", -2.15f, 2); break;
        case 'N': draw ({ { 4, 0 }, { 5, 0 } }); draw ({ { -5, -2 }, { -3, -2 } }); draw ({ { -5, 2 }, { -3, 2 } }); draw ({ { -1, -4 }, { -1, -2.5f } }); draw ({ { -1, 4 }, { -1, 2.5f } }); body ({ { -3, -3.6f }, { -3, 3.6f }, { 4, 0 } }); arrow ({ -3.1f, 0 }, { 1, 0 }, 0.9f); draw ({ { -4.1f, 0 }, { -3.4f, 0 } }); sign ("+", -2.15f, -2); sign ("-", -2.15f, 2); break;
        case 'H': body ({ { -3, -2.9f }, { 3, -2.9f }, { 3, 2.9f }, { -3, 2.9f } }); draw ({ { -4, -2 }, { -1.7f, -2 }, { -1.7f, -0.75f } }); draw ({ { -1.7f, 0.75f }, { -1.7f, 2 }, { -4, 2 } }); g.setColour (line); g.fillPath (path ({ { -2.5f, -0.75f }, { -0.9f, -0.75f }, { -1.7f, 0.7f } }, true)); draw ({ { -2.5f, 0.75f }, { -0.9f, 0.75f } }); draw ({ { 4, -2 }, { 1.8f, -2 }, { 1.8f, -1.3f } }); draw ({ { 1.8f, 1.3f }, { 1.8f, 2 }, { 4, 2 } }); draw ({ { 1.3f, -1.3f }, { 2.3f, -1.3f }, { 2.3f, 1.3f }, { 1.3f, 1.3f }, { 1.3f, -1.3f } }); for (float y : { -0.45f, 0.45f }) { draw ({ { -0.5f, y }, { 0.35f, y } }); arrow ({ 0.75f, y }, { 1, 0 }, 0.55f); } break;
        case 'S': draw ({ { -3, 0 }, { -1.5f, 0 } }); draw ({ { 1.5f, 0 }, { 3, 0 } }); ring (-1.1f, 0, 0.4f); ring (1.1f, 0, 0.4f); draw ({ { -0.75f, -0.25f }, { 1, -1.5f } }); draw ({ { 0, 3 }, { 0, 2 } }); draw ({ { 0, 1.5f }, { 0, 0.8f } }); draw ({ { 0, 0.3f }, { 0, -0.4f } }); break;      // the broken line: a shaft, not a wire
        case 'E': case 'G': default:
        {
            const size_t ins = it.pins.size() >= 2 ? it.pins.size() - 2 : 0; if (it.pins.size() == 4) { draw ({ { 0.6f, -1 }, { 4, -1 } }); draw ({ { 0.6f, 1 }, { 4, 1 } }); sign ("+", 3.4f, -1.6f, 0.9f); sign ("-", 3.4f, 1.6f, 0.9f); } else draw ({ { 3, 0 }, { 4, 0 } }); draw ({ { -4, -1 }, { -2.2f, -1 } }); draw ({ { -4, 1 }, { -2.2f, 1 } }); body ({ { -2.2f, -2.4f }, { -2.2f, 2.4f }, { 3, 0 } }); const bool flipped = it.pins.size() > ins && it.pins[ins].name == "-"; sign (flipped ? "-" : "+", -1.5f, -1, 0.95f); sign (flipped ? "+" : "-", -1.5f, 1, 0.95f); if (kind == 'G') { const P q = to (0.75f, 0); g.setColour (line); g.drawEllipse (R (1.1f * u, 1.1f * u).withCentre (q), w * 0.8f); } break;
        }
    }
}

// ------------------------------------------------------------------ painting
void Drawing::still (float scale)
{
    stale = false; pictureScale = scale; const int w = juce::jmax (1, juce::roundToInt ((float) getWidth() * scale)), h = juce::jmax (1, juce::roundToInt ((float) getHeight() * scale)); if (picture.isNull() || picture.getWidth() != w || picture.getHeight() != h) picture = juce::Image (juce::Image::ARGB, w, h, true); else picture.clear (picture.getBounds());
    juce::Graphics g (picture); g.addTransform (juce::AffineTransform::scale (scale)); const float u = unit(); const auto view = getLocalBounds().toFloat().expanded (4 * u); const auto f = mono (1.28f * u); const auto letters = [&] (const juce::String& s, P where, int just, juce::Colour c) { if (u < 3.2f) return; g.setColour (c); g.setFont (f); const float wide = (float) s.length() * 0.75f * u + 8; const R r (just < 0 ? where.x : just > 0 ? where.x - wide : where.x - wide * 0.5f, where.y - 0.8f * u, wide, 1.6f * u); g.drawText (s, r, just < 0 ? juce::Justification::centredLeft : just > 0 ? juce::Justification::centredRight : juce::Justification::centred, false); };
    std::vector<int> count (plan.nets.size()); for (const auto& p : plan.parts) for (int n : p.nets) if (n >= 0) ++count[(size_t) n]; const float line = juce::jlimit (0.9f, 2.4f, 0.15f * u);
    for (const auto& q : d.parts)
    {
        const auto& it = plan.items[(size_t) q.part]; const P c = screen (q.at); if (! view.contains (c)) continue; const auto* p = it.part >= 0 ? &plan.deck.parts[(size_t) it.part] : nullptr; auto shown = it; const auto value = (size_t) q.part < values.size() ? values[(size_t) q.part] : valueText (q.part); if (it.what == What::Port) shown.label = value.toStdString(); symbol (g, shown, p, {}, q.shape, c, u, 1);
        const auto& n = it.nameAt[(size_t) q.shape]; const auto& v = it.valueAt[(size_t) q.shape]; if (it.what == What::Out) {} else if (it.what != What::Part) letters (it.what == What::Port ? value : juce::String (it.label), c + P (n.x, n.y) * u, 0, ink::text);
        else { letters (it.name, c + P (n.x, n.y) * u, n.just, p != nullptr && p->bend > 0 ? col::bend[(size_t) p->bend - 1] : ink::text); const bool turnedNow = p != nullptr && std::abs (p->scale - 1) > 1e-3, knob = p != nullptr && ! p->value.plain() && p->model.empty(); letters (value, c + P (v.x, v.y) * u, v.just, turnedNow ? ink::warning : knob ? ink::bus : ink::muted); }
        const auto& s = plan.parts[(size_t) q.part].shapes[(size_t) q.shape]; for (size_t i = 0; i < s.pins.size(); ++i) if (const int node = plan.parts[(size_t) q.part].nets[i]; node > 0 && count[(size_t) node] < 2) { g.setColour (ink::ground); const auto r = R (0.7f * u, 0.7f * u).withCentre (screen (tidy::add (q.at, s.pins[i].at))); g.fillEllipse (r); g.setColour (ink::warning); g.drawEllipse (r, line); }      // a loose end
    }
    for (const auto& m : d.marks)
    {
        const auto& of = plan.nets[(size_t) m.net].marks[(size_t) m.outward]; if ((size_t) m.mark >= of.size()) continue; const auto& mk = of[(size_t) m.mark]; const Pt endAt = mk.path.empty() ? m.at : tidy::add (m.at, mk.path.back()); const P e = screen (endAt); if (! view.contains (e)) continue; const P o = dirOf (tidy::Dirs[(size_t) mk.symbol]), side (-o.y, o.x); const auto kind = plan.nets[(size_t) m.net].kind; const auto name = juce::String (plan.deck.nodes[(size_t) m.net]); g.setColour (kind == tidy::NetKind::Signal ? ink::bus : ink::accent);
        if (m.net == 0) { g.drawLine ({ e, e + o * (0.7f * u) }, line); for (int k = 0; k < 3; ++k) { const P mid = e + o * ((0.7f + 0.4f * (float) k) * u); const float l = (0.95f - 0.32f * (float) k) * u; g.drawLine ({ mid - side * l, mid + side * l }, line); } }
        else if (kind != tidy::NetKind::Signal) { g.drawLine ({ e, e + o * (0.9f * u) }, line); g.drawLine ({ e + o * (0.9f * u) - side * (0.8f * u), e + o * (0.9f * u) + side * (0.8f * u) }, line); letters (name, e + o * ((o.y != 0 ? 1.9f : 1.3f) * u), o.x > 0 ? -1 : o.x < 0 ? 1 : 0, ink::accent); }
        else
        {
            const float wide = (float) std::max (2, (int) std::ceil (name.length() * 1.24)) * 0.5f + 1.1f; const auto way = [&] (float along, float across) { return e + o * (along * u) + side * (across * u); }; juce::Path q; q.startNewSubPath (way (0, 0)); q.lineTo (way (0.6f, -0.75f)); q.lineTo (way (wide, -0.75f)); q.lineTo (way (wide, 0.75f)); q.lineTo (way (0.6f, 0.75f)); q.closeSubPath(); g.setColour (ink::bus.withAlpha (0.13f)); g.fillPath (q); g.setColour (ink::bus.withAlpha (0.8f)); g.strokePath (q, juce::PathStrokeType (line * 0.8f));
            if (o.y == 0) letters (name, way (wide * 0.5f + 0.25f, 0), 0, ink::bus); else { const juce::Graphics::ScopedSaveState keep (g); const P mid = way (wide * 0.5f + 0.25f, 0); g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, mid.x, mid.y)); letters (name, mid, 0, ink::bus); }
        }
    }
    hops.assign (d.wires.size(), {}); for (size_t i = 0; i < d.wires.size(); ++i) { const auto& a = d.wires[i]; if (a.a.y != a.b.y) continue; for (const auto& b : d.wires) if (b.net != a.net && b.a.x == b.b.x && b.a.x > a.a.x && b.a.x < a.b.x && b.a.y < a.a.y && b.b.y > a.a.y) hops[i].push_back ((float) b.a.x); for (size_t k = 0; k < d.wires.size(); ++k) if (const auto& b = d.wires[k]; b.net != a.net && b.a.x == b.b.x && b.a.x > a.a.x && b.a.x < a.b.x && (b.a.y == a.a.y || b.b.y == a.a.y)) hops[i].push_back ((float) b.a.x); std::sort (hops[i].begin(), hops[i].end()); hops[i].erase (std::unique (hops[i].begin(), hops[i].end()), hops[i].end()); }
}
void Drawing::wireColour (int n, juce::Colour& c, float& glow) const
{
    float most = 1; for (float v : mean) most = std::max (most, std::abs (v)); const float v = (size_t) n < mean.size() ? mean[(size_t) n] / most : 0, a = std::sqrt (std::abs (v)); c = ink::wire.interpolatedWith (v > 0 ? juce::Colour (0xffffb070) : juce::Colour (0xff70a0ff), 0.75f * a); glow = (size_t) n < swing.size() ? juce::jlimit (0.f, 1.f, 0.25f * std::log10 (1 + 300 * swing[(size_t) n] / most * std::min (most, 12.f))) : 0;
}
void Drawing::paintWires (juce::Graphics& g)
{
    const float u = unit(), w = juce::jlimit (1.f, 2.6f, 0.16f * u); const int lit = hand == Hand::Wire && dragging ? netOf (from) : netOf (over); std::vector<juce::Colour> colour (plan.nets.size()); std::vector<float> glow (plan.nets.size()); for (size_t n = 0; n < colour.size(); ++n) { wireColour ((int) n, colour[n], glow[n]); if (plan.nets[n].kind != tidy::NetKind::Signal) glow[n] = 0; }
    for (const auto& x : d.wires) if (const float a = x.net == lit ? 0.8f : glow[(size_t) x.net]; a > 0.02f) { g.setColour (colour[(size_t) x.net].withAlpha (0.28f * a)); g.drawLine ({ screen (x.a), screen (x.b) }, w + (2 + 5 * a) * juce::jlimit (0.5f, 1.5f, zoom)); }
    for (size_t i = 0; i < d.wires.size(); ++i)
    {
        const auto& x = d.wires[i]; const P a = screen (x.a), b = screen (x.b); g.setColour (x.net == lit ? colour[(size_t) x.net].brighter (0.6f) : colour[(size_t) x.net].withMultipliedAlpha (0.92f)); if (i >= hops.size() || hops[i].empty()) { g.drawLine ({ a, b }, x.net == lit ? w * 1.5f : w); continue; }
        juce::Path q; q.startNewSubPath (a); const float r = 0.36f * u; for (float hx : hops[i]) { const float sx = at ({ hx, 0 }).x; q.lineTo (sx - r, a.y); q.addCentredArc (sx, a.y, r, r, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false); } q.lineTo (b); g.strokePath (q, juce::PathStrokeType (x.net == lit ? w * 1.5f : w));
    }
    for (Pt j : d.junctions) { int n = 0; for (const auto& x : d.wires) if (x.a == j || x.b == j) { n = x.net; break; } g.setColour (n == lit ? colour[(size_t) n].brighter (0.6f) : colour[(size_t) n]); g.fillEllipse (R (0.62f * u, 0.62f * u).withCentre (screen (j))); }
    if (over.kind == Target::Wire && hand == Hand::None) { const auto& x = d.wires[(size_t) over.wire]; g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawLine ({ screen (x.a), screen (x.b) }, w * 0.7f); }
}
void Drawing::paintTray (juce::Graphics& g)
{
    g.setColour (ink::panel.withAlpha (0.96f)); g.fillRect (0.f, 0.f, kTray, (float) getHeight()); g.setColour (ink::dots); g.drawVerticalLine ((int) kTray, 0, (float) getHeight()); const int hot = hand == Hand::None ? slotUnder (mouseAt) : slot;
    for (int i = 0; i < (int) slots.size(); ++i)
    {
        const auto& s = slots[(size_t) i]; const auto b = slotBox (i); g.setColour (i == hot ? juce::Colour (0xff343c48) : juce::Colour (0xff222830)); g.fillRoundedRectangle (b, 4.f); const P c = b.getCentre(); const float u = 4.6f; g.setColour (ink::accent);
        if (s.kind == kDown) { g.drawLine (c.x, c.y - 9, c.x, c.y - 1, 1.4f); for (int k = 0; k < 3; ++k) g.drawLine (c.x - 9 + 3 * (float) k, c.y - 1 + 4 * (float) k, c.x + 9 - 3 * (float) k, c.y - 1 + 4 * (float) k, 1.4f); }
        else if (s.kind == kUp) { g.drawLine (c.x, c.y + 10, c.x, c.y - 4, 1.4f); g.drawLine (c.x - 7, c.y - 4, c.x + 7, c.y - 4, 1.4f); g.setFont (font (10.f, true)); g.drawText ("+", R (20, 10).withCentre (c.translated (0, -10)), juce::Justification::centred); }
        else if (s.kind == kProbe) { g.setColour (juce::Colour (0xffc8cfcc)); g.drawLine (c.x - 10, c.y + 10, c.x - 4, c.y + 4, 1.4f); g.setColour (juce::Colour (0xffffd23c)); g.drawLine (c.x - 5, c.y + 5, c.x + 8, c.y - 8, 5.f); }
        else if (s.kind == kEar) { schema::Item it; it.what = What::Out; it.pins.resize (1); symbol (g, it, nullptr, {}, 0, c.translated (-9, 0), 5.2f, 1); }
        else { spice::Part p; schema::Item it; std::string type = s.kind; if (s.kind == "D") { p.kind = 'D'; p.model = s.value; symbol (g, it, &p, {}, 0, c.translated (0, i == 4 ? 3.f : 0.f), 5.2f, 1); } else { if (s.kind == "E") it.pins = { { 0, 0, 0, "out" }, { 0, 0, 0, "+" }, { 0, 0, 0, "-" } }; symbol (g, it, nullptr, type, 0, c, isChip (s.kind) ? 3.4f : s.kind == "TRIODE" ? 4.f : s.kind.size() > 1 ? u : s.kind == "E" ? 4.2f : 5.2f, 1); } }
    }
}
void Drawing::paintHands (juce::Graphics& g)
{
    const float u = unit(); const auto pill = [&] (const juce::String& s, P where, juce::Colour c) { const auto f = font (12.5f, true); const auto r = R (juce::GlyphArrangement::getStringWidth (f, s) + 16, 19).withCentre (where).constrainedWithin (getLocalBounds().toFloat().reduced (4)); g.setColour (ink::panel); g.fillRoundedRectangle (r, 9.f); g.setColour (c); g.drawRoundedRectangle (r, 9.f, 1.2f); g.setFont (f); g.drawText (s, r, juce::Justification::centred, false); };
    const auto target = [&] (const Target& t) { if (t.kind == Target::Pin) { const auto* p = d.find (t.item); g.drawEllipse (R (1.5f * u + 4, 1.5f * u + 4).withCentre (screen (tidy::add (p->at, plan.parts[(size_t) t.item].shapes[(size_t) p->shape].pins[(size_t) t.pin].at))), 1.8f); } };
    if (picked >= 0 && (size_t) picked < plan.items.size()) if (const auto* p = d.find (picked)) { g.setColour (ink::accent.withAlpha (0.7f)); g.drawRoundedRectangle (box (plan.parts[(size_t) picked].shapes[(size_t) p->shape].solids[0].shift (p->at)), 5.f, 1.2f); }
    if (hand == Hand::None && (over.kind == Target::Body || over.kind == Target::Value)) { const auto* p = d.find (over.item); g.setColour (juce::Colours::white.withAlpha (over.kind == Target::Body ? 0.45f : 0.2f)); g.drawRoundedRectangle (box (plan.parts[(size_t) over.item].shapes[(size_t) p->shape].solids[0].shift (p->at)), 5.f, 1.2f); if (over.kind == Target::Value) { g.setColour (ink::accent.withAlpha (0.18f)); g.fillRoundedRectangle (valueBox (over.item), 3.f); g.setColour (ink::accent.withAlpha (0.8f)); g.drawRoundedRectangle (valueBox (over.item), 3.f, 1.f); } }
    if (hand == Hand::None) { g.setColour (juce::Colours::white.withAlpha (0.85f)); target (over); }
    if (hand == Hand::Turn && dragging) { const auto b = valueBox (from.item); g.setColour (ink::accent.withAlpha (0.18f)); g.fillRoundedRectangle (b, 3.f); pill (grip.on() ? grip.says() : (factor < 10 ? juce::String (factor, 2) : juce::String (juce::roundToInt (factor))) + " times", b.getCentre().translated (0, -b.getHeight() * 0.5f - 16), ink::accent); }
    if (hand == Hand::Move && dragging)      // where its ends are level with the ends of others
    {
        const auto* p = d.find (from.item); const auto& s = plan.parts[(size_t) from.item].shapes[(size_t) p->shape]; g.setColour (ink::accent.withAlpha (0.55f)); const float dash[] { 4, 4 }; int shownLines = 0; for (const auto& pin : s.pins) { const Pt a = tidy::add (p->at, pin.at); Pt level { INT_MAX, 0 }, plumb { INT_MAX, 0 }; for (const auto& q : d.parts) if (q.part != from.item) for (const auto& o : plan.parts[(size_t) q.part].shapes[(size_t) q.shape].pins) { const Pt b = tidy::add (q.at, o.at); if (b.y == a.y && (level.x == INT_MAX || std::abs (b.x - a.x) < std::abs (level.x - a.x))) level = b; if (b.x == a.x && (plumb.x == INT_MAX || std::abs (b.y - a.y) < std::abs (plumb.y - a.y))) plumb = b; } for (Pt b : { level, plumb }) if (b.x != INT_MAX && tidy::distance (a, b) < 30 && shownLines++ < 4) { g.drawDashedLine ({ screen (a), screen (b) }, dash, 2, 1.f); g.fillEllipse (R (5, 5).withCentre (screen (b))); } }
    }
    if (hand == Hand::Wire && dragging)
    {
        const int a = netOf (from), b = netOf (over); const bool joins = b >= 0 && b != a; P s = downAt; bool level = true; if (from.kind == Target::Pin) { const auto* p = d.find (from.item); const auto& pin = plan.parts[(size_t) from.item].shapes[(size_t) p->shape].pins[(size_t) from.pin]; s = screen (tidy::add (p->at, pin.at)); level = pin.outward.y == 0; } else if (from.kind == Target::Wire) { const auto& w = d.wires[(size_t) from.wire]; const P c = screen (rounded (cell (downAt))); if (w.a.y == w.b.y) { s = { c.x, screen (w.a).y }; level = false; } else s = { screen (w.a).x, c.y }; }
        P e = screen (rounded (cell (mouseAt))); if (over.kind == Target::Pin) { const auto* p = d.find (over.item); e = screen (tidy::add (p->at, plan.parts[(size_t) over.item].shapes[(size_t) p->shape].pins[(size_t) over.pin].at)); } const auto c = joins ? ink::accent : b == a ? ink::quiet : ink::wire; juce::Path q; q.startNewSubPath (s); q.lineTo (level ? P (e.x, s.y) : P (s.x, e.y)); q.lineTo (e); g.setColour (c.withAlpha (0.25f)); g.strokePath (q, juce::PathStrokeType (7.f, juce::PathStrokeType::curved)); g.setColour (c); g.strokePath (q, juce::PathStrokeType (2.f, juce::PathStrokeType::curved)); g.fillEllipse (R (8, 8).withCentre (e));
        if (joins) { target (over); pill (b == 0 ? "To ground" : "Connects", e.translated (0, -20), ink::accent); }
    }
    if (hand == Hand::Carry && dragging && slot >= 0)
    {
        const auto& s = slots[(size_t) slot]; const bool two = s.kind.size() == 1 && s.kind != "E" && ! s.value.empty(), onWire = over.kind == Target::Wire, inside = mouseAt.x >= kTray; int shape = carryShape; P c = inside ? screen (rounded (cell (mouseAt))) : mouseAt; if (two && onWire) { const auto& w = d.wires[(size_t) over.wire]; shape = w.a.y == w.b.y ? 0 : 1; if (shape == 0) c.y = screen (w.a).y; else c.x = screen (w.a).x; }
        if (s.value.empty()) { g.setColour (ink::accent); target (over); const int n = netOf (over); g.fillEllipse (R (12, 12).withCentre (mouseAt)); if (n >= 0) pill (s.kind == kProbe ? "Probe" : s.kind == kEar ? "Listen" : s.kind == kDown ? "To ground" : "To the supply", mouseAt.translated (0, -22), ink::accent); }
        else { spice::Part p; schema::Item it; std::string type = s.kind; if (s.kind == "D") { p.kind = 'D'; p.model = s.value; symbol (g, it, &p, {}, shape, c, u, 0.85f); } else { if (s.kind == "E") it.pins = { { 0, 0, 0, "out" }, { 0, 0, 0, "+" }, { 0, 0, 0, "-" } }; symbol (g, it, nullptr, type, shape, c, u, 0.85f); } pill (two && onWire ? "Goes in here" : pretty (s.value), c.translated (0, -3 * u - 14), ink::accent); }
    }
    if (finger) if (auto* e = proc.engine()) { const float f = e->finger.load(), r = 14 + 5 * f + std::sin (phase * 8) * f; g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2b48f).withAlpha (0.92f), mouseAt.x - 5, mouseAt.y - 6, juce::Colour (0xffc07850).withAlpha (0.75f), mouseAt.x + r, mouseAt.y + r, true)); g.fillEllipse (R (2 * r, 2.3f * r).withCentre (mouseAt.translated (0, r * 0.5f))); }
    if (note.isNotEmpty()) pill (note, { (kTray + (float) getWidth()) * 0.5f, 22 }, ink::warning);
}
void Drawing::paint (juce::Graphics& g)
{
    const float scale = juce::jlimit (0.5f, 3.f, g.getInternalContext().getPhysicalPixelScaleFactor()); if (stale || picture.isNull() || std::abs (scale - pictureScale) > 0.01f) still (scale); g.fillAll (ink::ground); const float u = unit(); auto* e = proc.engine();
    {   // the grid, one dot for every fourth cell
        float step = 4 * u; while (step < 16) step *= 2; g.setColour (ink::dots); for (float x = origin.x + std::ceil ((kTray - origin.x) / step) * step; x < (float) getWidth(); x += step) for (float y = origin.y + std::ceil (-origin.y / step) * step; y < (float) getHeight(); y += step) g.fillRect (x - 0.7f, y - 0.7f, 1.4f, 1.4f);
    }
    const float power = e != nullptr ? juce::jlimit (0.f, 1.5f, e->seen.supply.load()) : 0;
    for (const auto& q : d.parts) if (const auto& it = plan.items[(size_t) q.part]; it.part >= 0)      // what lights up
    {
        const auto& p = plan.deck.parts[(size_t) it.part]; const P c = screen (q.at); const auto light = [&] (juce::Colour col, float a, float r) { g.setGradientFill (juce::ColourGradient (col.withAlpha (a), c.x, c.y, col.withAlpha (0.f), c.x + r, c.y, true)); g.fillEllipse (R (2 * r, 2 * r).withCentre (c)); };
        if (p.kind == 'T') light (juce::Colour (0xffff9030), juce::jlimit (0.f, 0.6f, 0.5f * power * power), 4.5f * u); if (p.kind == 'D' || p.kind == 'H') { const auto* m = plan.deck.model (p.model); if (m == nullptr || m->get ("LED", 0) <= 0) continue; const float on = ledOn (*m, mean[(size_t) p.n[0]] + 0.5f * swing[(size_t) p.n[0]] - mean[(size_t) p.n[1]] + 0.5f * swing[(size_t) p.n[1]]); if (on > 0) light (ledLight (p.model), 0.8f * on, 4 * u); }
    }
    paintWires (g); g.drawImage (picture, getLocalBounds().toFloat());
    for (const auto& q : d.parts) if (const auto& it = plan.items[(size_t) q.part]; it.part >= 0 && plan.deck.parts[(size_t) it.part].kind == 'T') { const P c = screen (q.at) + spun (P (0, 1.5f), q.shape) * u; const float a = juce::jlimit (0.f, 1.f, power * power * 0.8f), r = 1.5f * u; g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffc060).withAlpha (a), c.x, c.y, juce::Colour (0xffff5010).withAlpha (0.f), c.x + r, c.y, true)); g.fillEllipse (R (2 * r, 2 * r).withCentre (c)); }
    if (volts.getToggleState()) { std::vector<int> best (plan.nets.size(), -1); const auto length = [&] (int i) { const auto& w = d.wires[(size_t) i]; return (w.b.x - w.a.x) * 2 + (w.b.y - w.a.y); }; for (int i = 0; i < (int) d.wires.size(); ++i) { auto& b = best[(size_t) d.wires[(size_t) i].net]; if (b < 0 || length (i) > length (b)) b = i; } g.setFont (font (juce::jlimit (9.f, 13.f, 1.15f * u))); for (size_t n = 1; n < best.size(); ++n) if (best[n] >= 0) { const auto& w = d.wires[(size_t) best[n]]; const P c = at ((pt (w.a) + pt (w.b)) * 0.5f); const auto s = voltsText (mean[n]); const float wide = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), s) + 7; if ((float) std::max (w.b.x - w.a.x, (w.b.y - w.a.y) * 2) * u < wide) continue; const auto r = R (wide, 13).withCentre (c); g.setColour (ink::ground.withAlpha (0.85f)); g.fillRoundedRectangle (r, 3.f); juce::Colour col; float glow; wireColour ((int) n, col, glow); g.setColour (col.brighter (0.4f)); g.drawText (s, r, juce::Justification::centred, false); } }
    if (const int n = plan.deck.find (proc.probe); n > 0) { P j; float least = 1e9f; for (const auto& w : d.wires) if (w.net == n) for (Pt x : { w.a, w.b }) if (const P s = screen (x); s.x - s.y * 0.3f < least) { least = s.x - s.y * 0.3f; j = s; } if (least < 1e8f) { const P end = j + P (20, -24); g.setColour (juce::Colour (0xffc8cfcc)); g.drawLine ({ j, j + (end - j) * 0.4f }, 1.6f); g.setColour (juce::Colour (0xffffd23c)); g.drawLine ({ j + (end - j) * 0.35f, end }, 5.5f); } }
    paintHands (g); paintTray (g); if (hand == Hand::Carry && dragging && mouseAt.x < kTray) { g.setColour (ink::accent); g.fillEllipse (R (8, 8).withCentre (mouseAt)); } if (big) { const auto t = words.isNotEmpty() ? words : juce::String(); if (t.isNotEmpty()) { g.setColour (ink::ground.withAlpha (0.85f)); g.fillRect (kTray + 1, (float) getHeight() - 32, (float) getWidth() - kTray - 250, 28.f); g.setColour (ink::muted); g.setFont (font (13.5f)); g.drawText (t, R (kTray + 10, (float) getHeight() - 32, (float) getWidth() - kTray - 270, 28), juce::Justification::centredLeft, true); } }
}
} // namespace dbui
