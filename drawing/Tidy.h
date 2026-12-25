// SPDX-License-Identifier: GPL-3.0-or-later
//
// Arranges and wires a circuit the way an engineer draws it: signals run left to right, parts stand beside the pins they
// serve, supplies and grounds are symbols, near pins are joined by wires and far ones by labels.
//
// This is a translation to C++ of part of Kelvin, https://github.com/hridaya423/kelvin
//   crates/engine/src/core/sch_tidy/world.rs, layout.rs and layout/flank.rs, at commit 8db0db8d (25 December 2026)
//   Copyright (C) 2026 the Kelvin authors. GPL-3.0-or-later.
// Changed on 25 December 2026 for Rosin: translated from Rust; "settle", "together", "room", "cramped", "cut", "squeeze" and the wire search
// in "maze" are new (they keep a drawing somebody has already arranged, and add what is missing); fitting to a sheet of paper is left out.
//
// Everything is counted in cells. A Rect counts in half cells, so that a body can end between two of them.
#pragma once
#include <array>
#include <climits>
#include <compare>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace tidy
{
struct Pt { int x = 0, y = 0; auto operator<=> (const Pt&) const = default; };
inline constexpr Pt Right { 1, 0 }, Down { 0, 1 }, Left { -1, 0 }, Up { 0, -1 };
inline constexpr std::array<Pt, 4> Dirs { Right, Down, Left, Up };
constexpr Pt add (Pt a, Pt b) { return { a.x + b.x, a.y + b.y }; }
constexpr Pt sub (Pt a, Pt b) { return { a.x - b.x, a.y - b.y }; }
constexpr Pt times (Pt a, int by) { return { a.x * by, a.y * by }; }
constexpr Pt back (Pt a) { return { -a.x, -a.y }; }
constexpr int distance (Pt a, Pt b) { return (a.x > b.x ? a.x - b.x : b.x - a.x) + (a.y > b.y ? a.y - b.y : b.y - a.y); }
constexpr int dirIndex (Pt d) { for (int i = 0; i < 4; ++i) if (Dirs[(size_t) i] == d) return i; return 0; }

struct Rect
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool operator== (const Rect&) const = default;
    Rect shift (Pt by) const { return { x0 + 2 * by.x, y0 + 2 * by.y, x1 + 2 * by.x, y1 + 2 * by.y }; }
    bool overlaps (const Rect& o) const { return x0 < o.x1 && o.x0 < x1 && y0 < o.y1 && o.y0 < y1; }
    bool holds (Pt half) const { return half.x > x0 && half.x < x1 && half.y > y0 && half.y < y1; }
    Rect merge (const Rect& o) const { return { x0 < o.x0 ? x0 : o.x0, y0 < o.y0 ? y0 : o.y0, x1 > o.x1 ? x1 : o.x1, y1 > o.y1 ? y1 : o.y1 }; }
    static Rect point (Pt at) { return { 2 * at.x, 2 * at.y, 2 * at.x, 2 * at.y }; }
};

enum class NetKind { Signal, Ground, Supply };
struct Mark { std::vector<Pt> path; std::vector<Rect> solids; int symbol = 0; };           // a label or a power symbol, on a short lead
struct Net
{
    NetKind kind = NetKind::Signal;
    bool tagged = false;            // every pin gets its own mark, and no wires between them
    bool named = false;             // its name is shown even when wires join it all
    bool negative = false, driven = false;
    std::array<std::vector<Mark>, 4> marks;      // for a pin that points right, down, left, up
};
struct Lead { Pt at, outward; };
struct Shape { std::vector<Lead> pins; std::vector<Rect> solids; int penalty = 0; };        // one way of turning a part
inline constexpr int kByHand = 1000;                                                       // a penalty from here on: only somebody's hand turns it so
enum class Role { Chip, Port, Small };
struct Part { std::vector<Shape> shapes; std::vector<int> nets; Role role = Role::Small; bool input = false, series = false; };      // nets: -1 is none

struct Placed { int part = 0, shape = 0; Pt at; };
struct Marked { int net = 0; Pt at; int outward = 0, mark = 0; };
struct Wire { int net = 0; Pt a, b; };
struct Drawing
{
    std::vector<Placed> parts;
    std::vector<Marked> marks;
    std::vector<Wire> wires;
    std::vector<Pt> junctions;
    std::optional<Rect> bounds;
    void shift (Pt by);
    const Placed* find (int part) const { for (const auto& p : parts) if (p.part == part) return &p; return nullptr; }
};

std::vector<Drawing> draw (const std::vector<Part>&, const std::vector<Net>&);              // from nothing: one drawing for each piece that hangs together
Drawing together (std::vector<Drawing>, int width);                                         // on one sheet, about this many cells wide

// Keeps what is placed and wired, puts down what isn't yet, and joins what belongs together. Wires that no longer fit are left out.
// "only": wires are looked for in these nets alone, which is quick enough to do while somebody drags a part.
Drawing settle (const std::vector<Part>&, const std::vector<Net>&, const Drawing& kept, const std::set<int>* only = nullptr);

// Ours too: a part with a pin so hemmed in that its sign has to lie on something, or -1. It wants to be moved a little, see room(), and "away" is the way that helps.
int cramped (const std::vector<Part>&, const std::vector<Net>&, const Drawing&, Pt& away, int* under = nullptr);
// Takes away the wires that lead to this part (up to the next junction or pin), so it can move
void unhook (Drawing&, const std::vector<Part>&, const std::vector<Net>&, int part);
// The free place nearest to where it was put down
Pt room (const std::vector<Part>&, const std::vector<Net>&, const Drawing& others, int part, int shape, Pt wanted);
// The pins of one net that wires join to each other: one list for each group, as { part, pin }
std::vector<std::vector<std::pair<int, int>>> groups (const std::vector<Part>&, const Drawing&, int net);
// What hangs on each end of a wire once it is cut: the pins, and whether a label or a symbol is there
struct Side { std::vector<std::pair<int, int>> pins; bool marked = false; };
struct Cut { Side a, b; bool apart = false; };                                             // apart: false when they are still joined another way
Cut cut (const std::vector<Part>&, const Drawing&, int wire);
} // namespace tidy
