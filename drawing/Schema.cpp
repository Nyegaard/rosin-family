// SPDX-License-Identifier: GPL-3.0-or-later
//
// labelMarks and powerMarks follow Kelvin's sch_tidy/shapes.rs, https://github.com/hridaya423/kelvin at commit 8db0db8d.
// Copyright (C) 2026 the Kelvin authors. GPL-3.0-or-later. What was changed, and when, is in Schema.h.
#include "Schema.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace schema
{
using namespace tidy;
using spice::Deck; using spice::lower; using spice::upper;

// ------------------------------------------------------------------ small things
Pt spun (Pt p, int shape) { if ((shape & 4) != 0) p.x = -p.x; for (int i = 0; i < (shape & 3); ++i) p = { -p.y, p.x }; return p; }
bool isAuto (const std::string& n) { return n.size() > 1 && n[0] == 'n' && std::all_of (n.begin() + 1, n.end(), [] (char c) { return c >= '0' && c <= '9'; }); }
static int railKind (const std::string& n)      // 1 above the ground, -1 below it, 0 not a rail
{
    static const std::set<std::string> up { "vcc", "vdd", "v+", "b+", "ht", "hv", "+9v", "9v", "+12v", "12v", "vbb" }, down { "vee", "vss", "v-", "-9v", "-12v", "neg" }; return up.count (n) != 0 ? 1 : down.count (n) != 0 ? -1 : 0;
}
static int widthOf (const std::string& s) { return std::max (2, (int) std::ceil ((double) s.size() * 1.24)); }      // in half cells, at the size it is drawn
static std::string shortened (const std::string& s, size_t most) { return s.size() <= most ? s : s.substr (0, most - 2) + ".."; }

std::string portLabel (const spice::Part& p)
{
    static const char* const names[] { "", "", "Osc A", "Osc B", "Sub", "Noise", "Cutoff", "Volume", "In", "Key", "LFO", "Hum", "Accent", "Dull hiss", "Square 1", "Square 2", "Square 3", "Square 4", "Square 5", "Square 6", "Choke", "Wire 1", "Wire 2", "Wire 3", "Wire 4", "Trigger", "Bright hiss", "Key again" }; static_assert (std::size (names) == (size_t) spice::kSigs);
    if (p.sig > spice::sSupply && p.sig < spice::kSigs) return names[p.sig]; if (! p.value.plain()) return p.name; const double v = p.value.code[0].x * p.scale * (p.n.size() > 1 && p.n[0] == 0 ? -1 : 1); return spice::write (v) + " V";
}

// ------------------------------------------------------------------ marks
static Mark markOf (std::vector<Pt> path, int symbol, const std::array<std::vector<Rect>, 4>& boxes) { Mark m; const Pt end = path.empty() ? Pt {} : path.back(); m.path = std::move (path); m.symbol = symbol; for (const auto& r : boxes[(size_t) symbol]) m.solids.push_back (r.shift (end)); return m; }

// Ours, not Kelvin's: longer ways round for a crowded page, the shortest first. They come after Kelvin's own, so they only count where none of those fits
static void further (std::vector<Mark>& list, Pt o, const std::vector<std::pair<Pt, int>>& turns, int straight, const std::array<std::vector<Rect>, 4>& boxes)
{
    std::vector<std::pair<int, Mark>> more; for (int out = 1; out <= 12; ++out) { if (straight >= 0) more.push_back ({ out, markOf ({ times (o, out) }, straight, boxes) }); for (const auto& [side, symbol] : turns) for (int along = 1; along <= 12; ++along) if (out + along <= 16) more.push_back ({ out + along + 1, markOf ({ times (o, out), add (times (o, out), times (side, along)) }, symbol, boxes) }); }
    std::stable_sort (more.begin(), more.end(), [] (const auto& a, const auto& b) { return a.first < b.first; }); for (auto& m : more) list.push_back (std::move (m.second));
}

static std::array<std::vector<Mark>, 4> labelMarks (const std::string& name)
{
    const int w = widthOf (name) + 3; const std::array<std::vector<Rect>, 4> boxes { { { { 0, -2, w, 2 } }, { { -2, 0, 2, w } }, { { -w, -2, 0, 2 } }, { { -2, -w, 2, 0 } } } }; std::array<std::vector<Mark>, 4> out;
    for (int i = 0; i < 4; ++i)
    {
        const Pt o = Dirs[(size_t) i]; auto& list = out[(size_t) i];
        if (o.y == 0)
        {
            for (int stub : { 0, 2, 4, 6 }) list.push_back (markOf (stub == 0 ? std::vector<Pt> {} : std::vector<Pt> { times (o, stub) }, i, boxes));
            for (int turn : { -2, 2 }) list.push_back (markOf ({ times (o, 2), add (times (o, 2), times (Down, turn)) }, i, boxes)); for (int stub : { 8, 12 }) list.push_back (markOf ({ times (o, stub) }, i, boxes));
        }
        else { for (int stub : { 2, 4, 6 }) for (Pt side : { Right, Left }) list.push_back (markOf ({ times (o, stub), add (times (o, stub), times (side, 2)) }, dirIndex (side), boxes)); list.push_back (markOf ({}, i, boxes)); list.push_back (markOf ({ times (o, 2) }, i, boxes)); }
        if (o.y == 0) further (list, o, { { Up, i }, { Down, i } }, i, boxes); else further (list, o, { { Right, dirIndex (Right) }, { Left, dirIndex (Left) } }, i, boxes);
    }
    return out;
}

static std::array<std::vector<Mark>, 4> powerMarks (NetKind kind, const std::string& name)      // the ground has no name on it
{
    const Pt natural = kind == NetKind::Ground ? Down : Up; const int w = name.empty() ? 0 : widthOf (name) / 2 + 1; std::array<std::vector<Rect>, 4> boxes;
    if (name.empty()) boxes = { { { { 0, -2, 4, 2 } }, { { -2, 0, 2, 4 } }, { { -4, -2, 0, 2 } }, { { -2, -4, 2, 0 } } } };
    else boxes = { { { { 0, -2, 4 + 2 * w, 2 } }, { { -w, 0, w, 6 } }, { { -4 - 2 * w, -2, 0, 2 } }, { { -w, -6, w, 0 } } } };
    std::array<std::vector<Mark>, 4> out;
    for (int i = 0; i < 4; ++i)
    {
        const Pt o = Dirs[(size_t) i]; auto& list = out[(size_t) i]; const int n = dirIndex (natural);
        if (o == natural) { list.push_back (markOf ({}, n, boxes)); list.push_back (markOf ({ times (o, 2) }, n, boxes)); for (Pt side : { Right, Left }) list.push_back (markOf ({ o, add (o, times (side, 3)) }, n, boxes)); }
        else if (o.y == 0)
        {
            const auto way = [&] (int stub, int along) { std::vector<Pt> p { times (o, stub) }; if (along != 0) p.push_back (add (p[0], times (natural, along))); list.push_back (markOf (p, n, boxes)); };
            way (2, 0); way (2, 2); way (4, 0); way (4, 3); way (6, 0); way (2, 5); way (8, 2); list.push_back (markOf ({}, i, boxes)); list.push_back (markOf ({ times (o, 2) }, i, boxes));
        }
        else { for (Pt side : { Right, Left }) list.push_back (markOf ({ times (o, 2), add (times (o, 2), times (side, 4)) }, n, boxes)); list.push_back (markOf ({}, dirIndex (back (natural)), boxes)); }
        if (o.y == 0) further (list, o, { { natural, n } }, n, boxes); else further (list, o, { { Right, n }, { Left, n } }, o == natural ? n : -1, boxes);
    }
    return out;
}

// ------------------------------------------------------------------ symbols
static Rect around (const Box& b, int width)      // the cells some text needs
{
    const float w = (float) width * 0.5f, x = b.just < 0 ? b.x : b.just > 0 ? b.x - w : b.x - w * 0.5f; return { (int) std::floor (2 * x), (int) std::floor (2 * (b.y - 0.5f)), (int) std::ceil (2 * (x + w)), (int) std::ceil (2 * (b.y + 0.5f)) };
}
static Rect spunBox (const Rect& r, int shape) { const Pt a = spun ({ r.x0, r.y0 }, shape), b = spun ({ r.x1, r.y1 }, shape); return { std::min (a.x, b.x), std::min (a.y, b.y), std::max (a.x, b.x), std::max (a.y, b.y) }; }

static void shapesFor (Item& it, Part& part, const std::vector<Lead>& pins, const Rect& body, const std::string& value)
{
    const int nameW = widthOf (it.name), valueW = widthOf (value); const bool pill = it.what != What::Part, two = part.role == Role::Small, box = pins.size() == 4 && pins[2].outward == Right && pins[3].outward == Right; const float side = (float) body.x1 * 0.5f, tall = (float) std::max (-body.y0, body.y1) * 0.5f;
    for (int s = 0; s < 8; ++s)
    {
        Shape shape; for (const auto& p : pins) shape.pins.push_back ({ spun (p.at, s), spun (p.outward, s) }); { auto r = spunBox (body, s); if (! pill) r = { r.x0 - 1, r.y0 - 1, r.x1 + 1, r.y1 + 1 }; shape.solids.push_back (r); } auto &n = it.nameAt[(size_t) s], &v = it.valueAt[(size_t) s]; const Pt away = spun (Right, s);
        if (pill)      // the words are inside
        {
            if (it.what == What::Out) { shape.penalty = s == 0 ? 0 : s == 4 ? 4 : kByHand; part.shapes.push_back (shape); const Rect r = shape.solids[0]; n = { (float) (r.x0 + r.x1) * 0.25f, (float) (r.y0 + r.y1) * 0.25f, 0, 0, 0 }; continue; }
            const int w = widthOf (it.label) + 3; const Pt o = shape.pins[0].outward; Rect r = o == Right ? Rect { -w - 1, -2, -1, 2 } : o == Left ? Rect { 1, -2, w + 1, 2 } : o == Down ? Rect { -w / 2 - 1, -5, w / 2 + 1, -1 } : Rect { -w / 2 - 1, 1, w / 2 + 1, 5 };
            shape.solids = { r }; n = { (float) (r.x0 + r.x1) * 0.25f, (float) (r.y0 + r.y1) * 0.25f, (float) (r.x1 - r.x0) * 0.5f, (float) (r.y1 - r.y0) * 0.5f, 0 }; shape.penalty = s == 0 ? 0 : s == 4 ? 4 : kByHand; part.shapes.push_back (shape); continue;
        }
        if (two || box) { if (away.y == 0) { n = { 0, -tall - 0.6f, 0, 0, 0 }; v = { 0, tall + 0.6f, 0, 0, 0 }; } else { n = { tall + 0.5f, -0.6f, 0, 0, -1 }; v = { tall + 0.5f, 0.6f, 0, 0, -1 }; } shape.penalty = s < 2 ? 0 : s < 4 ? 1 : box && (s == 4 || s == 6) ? 2 : kByHand; }
        else if (pins.size() == 3 && pins[0].outward.y != 0)      // transistors and valves: beside, away from the control side
        {
            if (away.y == 0) { const int j = away.x > 0 ? -1 : 1; const float x = (side + 0.4f) * (float) away.x; n = { x, -0.6f, 0, 0, j }; v = { x, 0.6f, 0, 0, j }; } else { const float y = (side + 0.7f) * (float) away.y; n = { 0, away.y > 0 ? y : y - 1.1f, 0, 0, 0 }; v = { 0, away.y > 0 ? y + 1.1f : y, 0, 0, 0 }; }
            shape.penalty = s == 0 ? 0 : s == 6 ? 6 : s == 4 ? 7 : kByHand;
        }
        else      // triangles: on the slopes
        {
            if (away.y == 0) { const float x = 1.4f * (float) away.x; n = { x, -tall + 0.6f, 0, 0, -away.x }; v = { x, tall - 0.6f, 0, 0, -away.x }; } else { const float y = 2.4f * (float) away.y; n = { tall - 0.6f, y - 0.6f, 0, 0, -1 }; v = { tall - 0.6f, y + 0.6f, 0, 0, -1 }; }
            shape.penalty = s == 0 ? 0 : s == 6 ? 3 : s == 4 ? 8 : kByHand;
        }
        shape.solids.push_back (around (n, nameW)); if (! value.empty()) shape.solids.push_back (around (v, valueW)); part.shapes.push_back (shape);
    }
}

int Plan::find (const std::string& name) const { const auto l = lower (name); for (size_t i = 0; i < items.size(); ++i) if (lower (items[i].name) == l) return (int) i; return -1; }

static std::vector<std::string> linesOf (const std::string& s) { std::vector<std::string> v; std::istringstream in (s); std::string l; while (std::getline (in, l)) { while (! l.empty() && l.back() == '\r') l.pop_back(); v.push_back (l); } return v; }
static std::string textOf (const std::vector<std::string>& v) { std::string s; for (const auto& l : v) s += l + "\n"; return s; }
struct Word { size_t from = 0, to = 0; std::string text; };
static std::vector<Word> spans (const std::string& line)      // the words of a line, and where they stand in it
{
    std::vector<Word> v; int deep = 0; size_t from = std::string::npos; const auto flush = [&] (size_t to) { if (from != std::string::npos) v.push_back ({ from, to, line.substr (from, to - from) }); from = std::string::npos; }; size_t i = 0;
    for (; i < line.size() && (line[i] != ';' || deep > 0); ++i) { const char c = line[i]; if (c == '{') ++deep; if (deep > 0) { if (from == std::string::npos) from = i; if (c == '}') --deep; continue; } if (std::isspace ((unsigned char) c) || c == ',' || c == '(' || c == ')') flush (i); else if (from == std::string::npos) from = i; }
    flush (i); return v;
}

Plan plan (const std::string& text, const spice::Edits& edits)
{
    Plan p; p.deck = spice::read (text); edits.apply (p.deck); const auto& d = p.deck; const auto lines = linesOf (text); int outLine = 0, senseLine[3] {}; for (size_t i = 0; i < lines.size(); ++i) { const auto w = spans (lines[i]); if (w.empty()) continue; const auto k = lower (w[0].text); if (k == ".out") outLine = (int) i + 1; if (k == ".sense" && w.size() > 2) { const auto t = lower (w[1].text); senseLine[t == "a" ? 0 : t == "b" ? 1 : 2] = (int) i + 1; } if (k == ".end") break; }
    std::vector<char> fed (d.nodes.size()); for (const auto& q : d.parts) if (q.kind == 'V' && q.n.size() == 2) { if (q.n[1] == 0) fed[(size_t) q.n[0]] = 1; if (q.n[0] == 0) fed[(size_t) q.n[1]] = 1; }
    const auto put = [&] (Item it, Part part, std::vector<Lead> pins, Rect body, const std::string& value) { for (const auto& q : it.pins) part.nets.push_back (q.node); shapesFor (it, part, pins, body, value); p.items.push_back (std::move (it)); p.parts.push_back (std::move (part)); };
    for (size_t i = 0; i < d.parts.size(); ++i)
    {
        const auto& q = d.parts[i]; Item it; it.part = (int) i; it.name = shortened (q.name, 9); it.name = q.name; it.locked = q.name.find ('.') != std::string::npos; const bool there = ! it.locked && q.bend == 0; Part part; const auto pin = [&] (int k, int word, const char* name) { it.pins.push_back ({ q.n[(size_t) k], there ? q.line : 0, there ? word : 0, name }); };
        switch (q.kind)
        {
            case 'R': case 'C': case 'L': case 'D':
                pin (0, 1, q.kind == 'D' ? "anode" : "1"); pin (1, 2, q.kind == 'D' ? "cathode" : "2"); part.series = q.kind == 'L' || (q.kind == 'R' && (fed[(size_t) q.n[0]] != 0 || fed[(size_t) q.n[1]] != 0));
                put (it, part, { { { -3, 0 }, Left }, { { 3, 0 }, Right } }, { -5, -2, 5, 2 }, q.kind == 'D' ? shortened (q.model, 9) : "00000"); break;
            case 'V': case 'I':
                if (q.kind == 'V' && (q.n[0] == 0 || q.n[1] == 0)) { it.what = What::Port; it.label = portLabel (q); part.role = Role::Port; part.input = q.sig != spice::sOne && q.sig != spice::sSupply; const int k = q.n[0] == 0 && q.n[1] != 0 ? 1 : 0; pin (k, k + 1, ""); put (it, part, { { { 0, 0 }, Right } }, { -4, -2, -1, 2 }, ""); break; }
                it.label = q.sig > spice::sSupply ? portLabel (q) : ""; pin (0, 1, "+"); pin (1, 2, "-"); put (it, part, { { { -3, 0 }, Left }, { { 3, 0 }, Right } }, { -5, -3, 5, 3 }, it.label.empty() ? "00000" : it.label); break;
            case 'Q': case 'J': case 'M': case 'T':
            {
                const auto* m = d.model (q.model); const auto type = m != nullptr ? m->type : std::string(); const bool over = type == "PNP" || type == "PJF" || type == "PMOS", valve = q.kind == 'T'; part.role = Role::Chip; static const char* const n[3][3] { { "collector", "base", "emitter" }, { "drain", "gate", "source" }, { "plate", "grid", "cathode" } }; const auto& names = n[q.kind == 'Q' ? 0 : valve ? 2 : 1]; for (int k = 0; k < 3; ++k) pin (k, k + 1, names[k]);
                if (valve) put (it, part, { { { 0, -4 }, Up }, { { -4, 0 }, Left }, { { 0, 4 }, Down } }, { -6, -6, 6, 6 }, shortened (q.model, 9)); else put (it, part, { { { 1, over ? 3 : -3 }, over ? Down : Up }, { { -3, 0 }, Left }, { { 1, over ? -3 : 3 }, over ? Up : Down } }, { -5, -5, 5, 5 }, shortened (q.model, 9)); break;
            }
            case 'U': part.role = Role::Chip; pin (0, 5, "out"); pin (1, 1, "+"); pin (2, 2, "-"); pin (3, 3, "supply +"); pin (4, 4, "supply -"); put (it, part, { { { 5, 0 }, Right }, { { -5, -2 }, Left }, { { -5, 2 }, Left }, { { -1, -4 }, Up }, { { -1, 4 }, Down } }, { -8, -7, 8, 7 }, shortened (q.model, 9)); break;
            case 'O': part.role = Role::Chip; pin (0, 6, "out"); pin (1, 1, "+"); pin (2, 2, "-"); pin (3, 3, "control"); pin (4, 5, "supply -"); pin (5, 4, "supply +"); put (it, part, { { { 5, 0 }, Right }, { { -5, -2 }, Left }, { { -5, 2 }, Left }, { { 1, 4 }, Down }, { { -2, 4 }, Down }, { { -1, -4 }, Up } }, { -8, -7, 8, 7 }, shortened (q.model, 9)); break;
            case 'N': part.role = Role::Chip; pin (0, 5, "out"); pin (1, 1, "+"); pin (2, 2, "-"); pin (3, 4, "supply -"); pin (4, 3, "supply +"); put (it, part, { { { 5, 0 }, Right }, { { -5, -2 }, Left }, { { -5, 2 }, Left }, { { -1, 4 }, Down }, { { -1, -4 }, Up } }, { -8, -7, 8, 7 }, shortened (q.model, 9)); break;
            case 'H': part.role = Role::Chip; pin (0, 1, "lamp +"); pin (1, 2, "lamp -"); pin (2, 3, "1"); pin (3, 4, "2"); put (it, part, { { { -4, -2 }, Left }, { { -4, 2 }, Left }, { { 4, -2 }, Right }, { { 4, 2 }, Right } }, { -7, -6, 7, 6 }, shortened (q.model, 9)); break;
            case 'S': part.role = Role::Chip; pin (0, 1, "1"); pin (1, 2, "2"); pin (2, 3, "where the arm is"); put (it, part, { { { -3, 0 }, Left }, { { 3, 0 }, Right }, { { 0, 3 }, Down } }, { -5, -3, 5, 5 }, "at 00"); break;
            case 'E': case 'G':
            {
                part.role = Role::Chip; const bool volts = q.kind == 'E', far = volts ? q.n[1] == 0 : q.n[0] == 0, near = volts ? q.n[0] == 0 : q.n[1] == 0; std::vector<Lead> leads; bool flipped = false;      // current goes in at the first joint and out at the second, so for a G they change places
                if (far || near) { const int k = far ? (volts ? 0 : 1) : (volts ? 1 : 0); flipped = ! far; pin (k, k + 1, "out"); leads.push_back ({ { 4, 0 }, Right }); } else { pin (volts ? 0 : 1, volts ? 1 : 2, "out +"); pin (volts ? 1 : 0, volts ? 2 : 1, "out -"); leads.push_back ({ { 4, -1 }, Right }); leads.push_back ({ { 4, 1 }, Right }); }
                pin (2, 3, flipped ? "-" : "+"); pin (3, 4, flipped ? "+" : "-"); leads.push_back ({ { -4, -1 }, Left }); leads.push_back ({ { -4, 1 }, Left }); put (it, part, leads, { -6, -5, 6, 5 }, "x00000"); break;
            }
            default: break;
        }
    }
    {   // what you hear, and where hands bend the pitch
        Item it; it.what = What::Out; it.name = ".out"; it.label = "Out"; Part part; part.role = Role::Port; std::vector<Lead> leads; if (d.outN == 0) { it.pins.push_back ({ std::max (0, d.outP), outLine, 1, "you hear this" }); leads.push_back ({ { 0, 0 }, Left }); } else { it.pins.push_back ({ std::max (0, d.outP), outLine, 1, "you hear this" }); it.pins.push_back ({ d.outN, outLine, 2, "less this" }); leads.push_back ({ { 0, -1 }, Left }); leads.push_back ({ { 0, 1 }, Left }); }
        if (d.outP >= 0) put (it, part, leads, { 1, -4, 8, 4 }, ""); const int at[3] { d.senseA, d.senseB, d.senseCut }; static const char* const names[3] { ".sense A", ".sense B", ".sense CUT" }; static const char* const labels[3] { "bends A", "bends B", "bends Cutoff" };
        for (int k = 0; k < 3; ++k) if (at[k] >= 0) { Item s; s.what = (What) ((int) What::SenseA + k); s.name = names[k]; s.label = labels[k]; s.pins.push_back ({ at[k], senseLine[k], 2, "one volt here is an octave" }); Part sp; sp.role = Role::Port; put (s, sp, { { { 0, 0 }, Left } }, { 1, -2, 4, 2 }, ""); }
    }
    std::vector<int> count (d.nodes.size()); for (const auto& q : p.parts) for (int n : q.nets) if (n >= 0) ++count[(size_t) n];
    for (size_t i = 0; i < d.nodes.size(); ++i)
    {
        Net n; const auto& name = d.nodes[i]; const int rk = railKind (name); if (i == 0) { n.kind = NetKind::Ground; n.marks = powerMarks (n.kind, ""); } else if (rk != 0) { n.kind = rk > 0 ? NetKind::Supply : NetKind::Ground; n.negative = rk < 0; n.marks = powerMarks (n.kind, name); } else n.marks = labelMarks (name);
        n.tagged = n.kind != NetKind::Signal || count[i] > 9; p.nets.push_back (std::move (n));
    }
    return p;
}

// ------------------------------------------------------------------ positions
static std::vector<std::string> wordsOf (const std::string& s) { std::vector<std::string> v; std::istringstream in (s); std::string w; while (in >> w) v.push_back (w); return v; }
static bool placeIn (const std::vector<std::string>& w, size_t first, Place& p)      // the last three words are numbers; what is before them is the name, which may have a space in it (".sense A")
{
    if (w.size() < first + 4) return false; const size_t k = w.size() - 3; char* end; int v[3]; for (size_t i = 0; i < 3; ++i) { v[i] = (int) std::strtol (w[k + i].c_str(), &end, 10); if (*end != 0) return false; }
    p.name = w[first]; for (size_t i = first + 1; i < k; ++i) p.name += " " + w[i]; p.x = std::clamp (v[0], -2000, 2000); p.y = std::clamp (v[1], -2000, 2000); p.shape = v[2] & 7; return true;
}
std::vector<Place> placesOf (const std::string& edits) { std::vector<Place> v; for (const auto& l : linesOf (edits)) { const auto w = wordsOf (l); Place p; if (! w.empty() && w[0] == "at" && placeIn (w, 1, p)) v.push_back (p); } return v; }
std::string noPlaces (const std::string& edits) { std::string s; for (const auto& l : linesOf (edits)) if (l.rfind ("at ", 0) != 0 && ! l.empty()) s += l + "\n"; return s; }
static std::string written (const Place& p) { return p.name + " " + std::to_string (p.x) + " " + std::to_string (p.y) + " " + std::to_string (p.shape); }
std::string withPlaces (const std::string& edits, const std::vector<Place>& places) { auto s = noPlaces (edits); for (const auto& p : places) s += "at " + written (p) + "\n"; return s; }
std::string placesAsComments (const std::string& edits)
{
    std::string s, line; for (const auto& p : placesOf (edits)) { const auto one = written (p); if (! line.empty() && line.size() + one.size() > 110) { s += line + "\n"; line.clear(); } line += line.empty() ? "*~ " + one : ", " + one; } if (! line.empty()) s += line + "\n"; return s;
}
std::string placesFromComments (std::string& text)
{
    std::vector<std::string> kept; std::string at; for (const auto& l : linesOf (text)) { if (l.rfind ("*~", 0) != 0) { kept.push_back (l); continue; } std::istringstream in (l.substr (2)); std::string one; while (std::getline (in, one, ',')) { Place p; if (placeIn (wordsOf (one), 0, p)) at += "at " + written (p) + "\n"; } }
    if (! at.empty()) text = textOf (kept); return at;
}

std::vector<Place> places (std::string text, const std::string& edits) { auto v = placesOf (placesFromComments (text)); for (const auto& p : placesOf (edits)) { bool had = false; for (auto& q : v) if (lower (q.name) == lower (p.name)) { q = p; had = true; } if (! had) v.push_back (p); } return v; }

// ------------------------------------------------------------------ hands on the text
static void joinLines (std::string& text)      // "+" lines go onto the one before, so that a part is one line
{
    auto v = linesOf (text); bool any = false; for (size_t i = 1; i < v.size(); ++i) { const auto a = v[i].find_first_not_of (" \t"); if (a == std::string::npos || v[i][a] != '+') continue; size_t k = i; while (k > 0 && (v[k - 1].empty() || v[k - 1][0] == '*')) --k; if (k == 0) continue; auto& to = v[k - 1]; const auto c = to.find (';'); auto rest = v[i].substr (a + 1); const auto rc = rest.find (';'); if (rc != std::string::npos) rest = rest.substr (0, rc); to.insert (c == std::string::npos ? to.size() : c, " " + rest + " "); v.erase (v.begin() + (long) i); --i; any = true; } if (any) text = textOf (v);
}
static std::vector<char> insideSub (const std::vector<std::string>& v) { std::vector<char> in (v.size()); bool open = false; for (size_t i = 0; i < v.size(); ++i) { const auto w = spans (v[i]); const auto k = w.empty() ? std::string() : lower (w[0].text); if (k == ".subckt") open = true; in[i] = open; if (k == ".ends") open = false; } return in; }
static size_t titleLine (const std::vector<std::string>& v) { for (size_t i = 0; i < v.size(); ++i) if (v[i].find_first_not_of (" \t") != std::string::npos) return i; return 0; }
static std::vector<size_t> nodeWords (const std::vector<Word>& w)      // which words of this line are joints
{
    if (w.empty()) return {}; const auto k = lower (w[0].text); const auto to = [&] (size_t last) { std::vector<size_t> v; for (size_t i = 1; i <= last && i < w.size(); ++i) v.push_back (i); return v; };
    if (k == ".out") return to (2); if (k == ".sense") return w.size() > 2 ? std::vector<size_t> { 2 } : std::vector<size_t> {}; if (k == "*@") return w.size() > 2 && lower (w[1].text) == "joint" ? std::vector<size_t> { 2 } : std::vector<size_t> {};
    switch (k[0]) { case 'r': case 'c': case 'l': case 'v': case 'i': case 'd': return to (2); case 'e': case 'g': return to (4); case 'j': return to (3); case 'q': return to (3); case 'm': return to (w.size() > 5 && w[5].text.find ('=') == std::string::npos ? 4 : 3); case 'x': { size_t last = w.size() - 1; for (size_t i = 1; i < w.size(); ++i) if (w[i].text.find ('=') != std::string::npos) { last = i - 1; break; } return last > 1 ? to (last - 1) : std::vector<size_t> {}; } default: return {}; }
}
static void putWord (std::string& line, size_t k, const std::string& to) { const auto w = spans (line); if (k < w.size()) line.replace (w[k].from, w[k].to - w[k].from, to); }
static std::string same (const std::string& n) { const auto l = lower (n); return l == "gnd" ? "0" : l; }

static bool fine (const Text& before, const Text& t, std::string& why)      // it still reads, and no source is shorted
{
    const auto d = spice::read (t.deck); if (! d.errors.empty() && spice::read (before.deck).errors.empty()) { why = d.errors[0].text; return false; }
    std::map<std::pair<int, int>, std::string> held; std::set<std::string> old; const auto o = spice::read (before.deck); const auto faults = [] (const Deck& x, const auto& found) { std::map<std::pair<int, int>, std::string> h; for (const auto& p : x.parts) if (p.kind == 'V') { const std::pair key { std::min (p.n[0], p.n[1]), std::max (p.n[0], p.n[1]) }; if (key.first == key.second) found (p.name + " has both ends on the same joint now: that would short it"); else if (const auto [it, fresh] = h.try_emplace (key, p.name); ! fresh) found (it->second + " and " + p.name + " can't both hold the same joint: put a resistor between them"); } };
    faults (o, [&] (const std::string& s) { old.insert (s); }); bool ok = true; faults (d, [&] (const std::string& s) { if (ok && old.count (s) == 0) { why = s; ok = false; } }); return ok;
}
static void renameNode (Text& t, const std::string& from, const std::string& to)
{
    joinLines (t.deck); auto v = linesOf (t.deck); const auto in = insideSub (v); const auto title = titleLine (v); for (size_t i = 0; i < v.size(); ++i) if (i != title && ! in[i]) for (size_t k : nodeWords (spans (v[i]))) { const auto w = spans (v[i]); if (k < w.size() && same (w[k].text) == from) putWord (v[i], k, to); } t.deck = textOf (v);
    std::string e; for (const auto& l : linesOf (t.edits)) { auto w = wordsOf (l); if (! w.empty() && w[0] == "bend" && w.size() > 5) { for (size_t k : { 3, 4 }) if (same (w[k]) == from) w[k] = to; if (same (w[3]) == same (w[4])) continue; } else if (! w.empty() && w[0] == "tap" && w.size() > 2) for (size_t k : { 1, 2 }) if (same (w[k]) == from) w[k] = to; std::string s; for (const auto& x : w) s += (s.empty() ? "" : " ") + x; if (! s.empty()) e += s + "\n"; } t.edits = e;
}
static int rankOf (const std::string& n) { return n == "0" ? 3 : railKind (n) != 0 ? 2 : isAuto (n) ? 0 : 1; }

bool join (Text& t, const std::string& a0, const std::string& b0, std::string& why, std::string* name)
{
    auto a = same (a0), b = same (b0); if (a == b) { why = "those two are joined already"; return false; } if (a.find ('.') != std::string::npos || b.find ('.') != std::string::npos) { why = "that joint is inside a .subckt: change it in the circuit text"; return false; }
    if (rankOf (a) >= 2 && rankOf (b) >= 2) { why = "that would short the supply"; return false; } const auto d = spice::read (t.deck); const auto count = [&] (const std::string& n) { const int k = d.find (n); int c = 0; for (const auto& p : d.parts) for (int x : p.n) c += x == k; return c; };
    if (rankOf (b) > rankOf (a) || (rankOf (a) == rankOf (b) && count (b) > count (a))) std::swap (a, b); auto next = t; renameNode (next, b, a); if (! fine (t, next, why)) return false; t = next; if (name != nullptr) *name = a; return true;
}
static void bakeTap (Text& t)      // a lead that was moved by hand becomes what the text says
{
    auto e = spice::Edits::from (t.edits); const auto d = spice::read (t.deck); for (const auto& l : e.lines) { const auto w = wordsOf (l); if (w.size() < 3 || w[0] != "tap") continue; if (d.tapFrom >= 0) { const auto& p = d.parts[(size_t) d.tapFrom]; auto v = linesOf (t.deck); if (p.name.find ('.') == std::string::npos && p.line > 0 && (size_t) p.line <= v.size()) { putWord (v[(size_t) p.line - 1], 3, w[1]); putWord (v[(size_t) p.line - 1], 4, w[2]); t.deck = textOf (v); } } break; }
    std::string s; for (const auto& l : e.lines) if (l.rfind ("tap ", 0) != 0) s += l + "\n"; t.edits = s;
}
bool plug (Text& t, const std::vector<Pin>& pins, const std::string& node, std::string& why)
{
    if (pins.empty()) { why = "there is nothing on that end"; return false; } for (const auto& p : pins) if (p.line <= 0) { why = "that end can't be moved here: it is inside a .subckt, or a wire soldered on the bench"; return false; }
    auto next = t; const auto d = spice::read (t.deck); if (d.tapFrom >= 0) for (const auto& p : pins) if (p.line == d.parts[(size_t) d.tapFrom].line && p.word > 2) { bakeTap (next); break; }
    auto v = linesOf (next.deck); for (const auto& p : pins) { if ((size_t) p.line > v.size()) { why = "the circuit has changed"; return false; } const auto w = spans (v[(size_t) p.line - 1]); if ((size_t) p.word >= w.size()) { v[(size_t) p.line - 1] = v[(size_t) p.line - 1].substr (0, w.empty() ? 0 : w.back().to) + " " + node; continue; } putWord (v[(size_t) p.line - 1], (size_t) p.word, node); }
    next.deck = textOf (v); if (! fine (t, next, why)) return false; t = next; return true;
}
bool rename (Text& t, const std::string& from0, const std::string& to0, std::string& why)
{
    const auto from = same (from0), to = same (to0); if (to.empty() || ! std::all_of (to.begin(), to.end(), [] (char c) { return std::isalnum ((unsigned char) c) || c == '_' || c == '+' || c == '-'; })) { why = "a name can have letters, numbers, _ + and - in it"; return false; }
    if (from == to) return true; if (from == "0") { why = "the copper is always called 0"; return false; } if (from.find ('.') != std::string::npos) { why = "that joint is inside a .subckt: change it in the circuit text"; return false; } if (spice::read (t.deck).find (to) >= 0) { why = "there is a joint called " + to + " already: draw a wire to join them"; return false; } renameNode (t, from, to); return true;
}
static int lineOfPart (const Deck& d, const std::string& name) { const int k = d.part (name); return k < 0 || name.find ('.') != std::string::npos ? 0 : d.parts[(size_t) k].line; }
static std::string withoutPart (const std::string& edits, const std::string& name, bool place) { std::string s; for (const auto& l : linesOf (edits)) { const auto w = wordsOf (l); if (w.size() > 1 && lower (w[1]) == lower (name) && (w[0] == "set" || w[0] == "swap" || w[0] == "cut" || (place && w[0] == "at"))) continue; if (! l.empty()) s += l + "\n"; } return s; }

bool remove (Text& t, const std::string& name, std::string& why)
{
    if (name.size() == 6 && lower (name).find ("bend") == 1) { auto e = spice::Edits::from (t.edits); e.drop ("bend", name.substr (5)); t.edits = withoutPart (e.text(), name, true); return true; }
    auto next = t; joinLines (next.deck); const auto d = spice::read (next.deck); const int line = lineOfPart (d, name); if (line <= 0) { why = "that part is inside a .subckt: change it in the circuit text"; return false; } if (d.parts.size() < 2) { why = "that is the last part"; return false; }
    if (d.tapFrom >= 0 && lower (d.parts[(size_t) d.tapFrom].name) == lower (name)) bakeTap (next); auto v = linesOf (next.deck); v.erase (v.begin() + line - 1); for (size_t i = 0; i < v.size();) { const auto w = spans (v[i]); if (w.size() > 1 && lower (w[0].text) == ".tap" && lower (w[1].text) == lower (name)) v.erase (v.begin() + (long) i); else ++i; } next.deck = textOf (v); next.edits = withoutPart (next.edits, name, true); if (! fine (t, next, why)) return false; t = next; return true;
}
static bool oneNumber (std::string& value, std::string& why)      // as somebody types it: "4,7k" and "10 k" are numbers too
{
    std::string s; for (char c : value) if (! std::isspace ((unsigned char) c)) s += c; const auto digit = [&] (size_t i) { return i < s.size() && s[i] >= '0' && s[i] <= '9'; };
    if (const auto at = s.find (','); at != std::string::npos && at > 0 && s.find (',', at + 1) == std::string::npos && s.find_first_of (".(){}") == std::string::npos && digit (at - 1) && digit (at + 1))
    {
        if (digit (at + 2) && digit (at + 3) && ! digit (at + 4) && s.substr (0, at) != "0") { why = "is " + value + " a small number or a big one? Write it without the comma"; return false; } s[at] = '.';
    }
    double x; if (spice::number (s, x)) value = s; return true;
}
bool setValue (Text& t, const std::string& name, const std::string& value0, std::string& why)
{
    auto value = value0; while (! value.empty() && std::isspace ((unsigned char) value.back())) value.pop_back(); while (! value.empty() && std::isspace ((unsigned char) value.front())) value.erase (value.begin()); if (value.empty()) { why = "a value is missing"; return false; }
    auto next = t; joinLines (next.deck); const auto d = spice::read (next.deck); const int line = lineOfPart (d, name); if (line <= 0) { why = "that part can't be changed here: it is inside a .subckt, or a wire soldered on the bench"; return false; } const auto& p = d.parts[(size_t) d.part (name)]; auto v = linesOf (next.deck); auto& l = v[(size_t) line - 1]; const auto w = spans (l); size_t at = 3;
    if (! p.model.empty()) { value = upper (value); const auto* m = d.model (value); if (m == nullptr) { why = "there is no " + value + " in the parts bin"; return false; } at = 0; for (size_t i = w.size(); i-- > 1;) if (upper (w[i].text) == p.model) { at = i; break; } if (at == 0) { why = "I can't find where it says what it is"; return false; } }
    else
    {
        if (! oneNumber (value, why)) return false; double x; if (! spice::number (value, x) && value.front() != '{') value = "{" + value + "}"; if (p.kind == 'E' || p.kind == 'G') at = 5; if (p.kind == 'S') at = 4;
        if ((p.kind == 'V' || p.kind == 'I') && w.size() > 3) { double y; const auto u = upper (w[3].text); if (u == "SIN" || u == "PULSE" || u == "AC" || u == "PWL" || u == "EXP") { why = "that is a test signal from somebody's drawing: change it in the circuit text"; return false; } if (! spice::number (w[3].text, y) && w[3].text.front() != '{') at = 4; }
    }
    if (at < w.size()) putWord (l, at, value); else l.insert (w.back().to, " " + value); next.deck = textOf (v); next.edits = withoutPart (next.edits, name, false); if (! fine (t, next, why)) return false; t = next; return true;
}
std::string valueOf (const Text& t0, const std::string& name)
{
    auto t = t0; for (const auto& l : linesOf (t.edits)) { const auto w = wordsOf (l); if (w.size() > 2 && w[0] == "set" && lower (w[1]) == lower (name)) return {}; } joinLines (t.deck); const auto d = spice::read (t.deck); const int line = lineOfPart (d, name); if (line <= 0) return {}; const auto& p = d.parts[(size_t) d.part (name)]; const auto w = spans (linesOf (t.deck)[(size_t) line - 1]);
    size_t at = p.kind == 'E' || p.kind == 'G' ? 5 : p.kind == 'S' ? 4 : 3; if ((p.kind == 'V' || p.kind == 'I') && w.size() > 3) { double y; if (! spice::number (w[3].text, y) && w[3].text.front() != '{') at = 4; } if (! p.model.empty()) return p.model; auto s = at < w.size() ? w[at].text : std::string(); if (s.size() > 2 && s.front() == '{' && s.back() == '}') s = s.substr (1, s.size() - 2); return s;
}
bool add (Text& t, const std::string& line, std::string& why)
{
    auto next = t; joinLines (next.deck); auto v = linesOf (next.deck); const auto in = insideSub (v); size_t at = v.size(); size_t last = 0; const auto title = titleLine (v);
    for (size_t i = 0; i < v.size(); ++i) { const auto w = spans (v[i]); if (w.empty()) continue; if (lower (w[0].text) == ".end") { at = i; break; } if (i != title && ! in[i] && (std::isalpha ((unsigned char) w[0].text[0]) || last == 0)) last = i + 1; } if (last > 0) at = std::min (at, last); v.insert (v.begin() + (long) at, line); next.deck = textOf (v); if (! fine (t, next, why)) return false; t = next; return true;
}
bool hearAt (Text& t, const std::string& node, std::string& why)
{
    auto v = linesOf (t.deck); const auto title = titleLine (v); for (size_t i = 0; i < v.size(); ++i) { const auto w = spans (v[i]); if (i == title || w.size() < 2 || lower (w[0].text) != ".out") continue; auto next = t; putWord (v[i], 1, node); if (w.size() > 2) putWord (v[i], 2, "0"); next.deck = textOf (v); if (! fine (t, next, why)) return false; t = next; return true; }
    return add (t, ".out " + node + " 0 1", why);
}
std::string freshNode (const Deck& d, int skip) { for (int i = 1;; ++i) { const auto n = "n" + std::to_string (i); if (d.find (n) < 0 && skip-- <= 0) return n; } }
std::string freshName (const Deck& d, const std::string& start) { for (int i = 1;; ++i) { const auto n = start + std::to_string (i); if (d.part (n) < 0) return n; } }
std::string rail (const Deck& d, bool negative)
{
    std::string best; for (const auto& n : d.nodes) if (railKind (n) == (negative ? -1 : 1) && best.empty()) best = n; if (! best.empty()) return best;
    for (const auto& p : d.parts) if (p.kind == 'V' && p.n.size() == 2 && p.n[1] == 0 && (p.sig == spice::sSupply || p.sig == spice::sOne) && p.value.plain() && (p.value.code[0].x < 0) == negative) return d.nodes[(size_t) p.n[0]]; return "0";
}
std::string newLine (const Deck& d, const std::string& kind, const std::string& value, const std::vector<std::string>& n, std::string* name)
{
    static const std::map<std::string, std::string> letters { { "NPN", "Q" }, { "PNP", "Q" }, { "NJF", "J" }, { "PJF", "J" }, { "NMOS", "M" }, { "PMOS", "M" }, { "TRIODE", "X" }, { "OPAMP", "X" }, { "OTA", "X" }, { "NORTON", "X" }, { "OPTO", "X" }, { "D", "D" } }; const auto l = letters.find (kind); const auto start = l != letters.end() ? l->second : kind.substr (0, 1); const auto called = freshName (d, start); if (name != nullptr) *name = called; std::string s = called;
    std::vector<std::string> order = n; if (kind == "OPAMP" && n.size() == 5) order = { n[1], n[2], n[3], n[4], n[0] }; if (kind == "OTA" && n.size() == 6) order = { n[1], n[2], n[3], n[5], n[4], n[0] }; if (kind == "NORTON" && n.size() == 5) order = { n[1], n[2], n[4], n[3], n[0] }; if ((kind == "NMOS" || kind == "PMOS") && n.size() == 3) order.push_back (n[2]); for (const auto& x : order) s += " " + x; s += " " + value; if (kind == "E") s += " LIM=9"; return s;
}
} // namespace schema
