// SPDX-License-Identifier: GPL-3.0-or-later
//
// This is a translation to C++ of part of Kelvin, https://github.com/hridaya423/kelvin
//   crates/engine/src/core/sch_tidy/world.rs, layout.rs and layout/flank.rs, at commit 8db0db8d (25 December 2026)
//   Copyright (C) 2026 the Kelvin authors. GPL-3.0-or-later.
// What was changed for Rosin, and when, is in Tidy.h.
#include "Tidy.h"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <map>
#include <queue>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace tidy
{
namespace
{
constexpr int kNobody = INT_MAX;                    // the net of a pin that has none
constexpr int kCross = 8, kBend = 3, kNearest = 10; // what a crossing and a corner cost, in cells
constexpr int kReach = 22, kUnwired = 45, kPortGap = 6;
int half (int v) { return v >> 1; }                 // rounds down, also below zero

struct Hash { size_t operator() (Pt p) const { std::uint64_t h = (std::uint64_t) (std::uint32_t) p.x * 0x9e3779b97f4a7c15ull ^ (std::uint64_t) (std::uint32_t) p.y * 0xc2b2ae3d27d4eb4full; return (size_t) (h ^ (h >> 29)); } };
using Path = std::vector<Pt>;
using Goals = std::map<Pt, std::optional<Pt>>;      // where a wire may end, and which way the pin there points
using Edge = std::pair<Pt, Pt>;
struct Extra { std::vector<Rect> solids; std::vector<std::pair<Pt, int>> pins; std::vector<std::pair<int, Path>> wires; };

Pt stepOf (Pt a, Pt b) { return { (b.x > a.x) - (b.x < a.x), (b.y > a.y) - (b.y < a.y) }; }
Edge edgeOf (Pt a, Pt b) { return a <= b ? Edge { a, b } : Edge { b, a }; }
int turned (Pt points, Pt wanted) { return points == wanted ? 0 : points == back (wanted) ? 40 : 12; }

template <class F> bool everyCell (const Rect& r, F&& ok)      // the cells inside, not those on its edge
{
    for (int y = half (r.y0) + 1; y <= half (r.y1 - 1); ++y) for (int x = half (r.x0) + 1; x <= half (r.x1 - 1); ++x) if (! ok (Pt { x, y })) return false;
    return true;
}
Path cellsOf (const Path& path)
{
    Path cells { path[0] };
    for (size_t i = 1; i < path.size(); ++i) { const Pt step = stepOf (path[i - 1], path[i]); for (Pt at = path[i - 1]; at != path[i];) { at = add (at, step); cells.push_back (at); } }
    return cells;
}
bool onPath (const Path& path, Pt c)
{
    for (size_t i = 1; i < path.size(); ++i)
    {
        const Pt a = path[i - 1], b = path[i];
        if (c.x >= std::min (a.x, b.x) && c.x <= std::max (a.x, b.x) && c.y >= std::min (a.y, b.y) && c.y <= std::max (a.y, b.y)) return true;
    }
    return false;
}

// ------------------------------------------------------------------ world.rs: what is where, and finding a way through it
struct World
{
    std::vector<Rect> solids;
    std::unordered_map<Pt, std::vector<Rect>, Hash> near;
    std::unordered_set<Pt, Hash> blocked;                                   // in half cells
    std::unordered_map<Pt, int, Hash> pins, reserved;
    std::unordered_map<Pt, std::vector<std::pair<int, std::uint8_t>>, Hash> wires;     // at each cell: which nets, and which ways they go on
    std::map<Edge, int> edges;

    template <class F> static bool everyBucket (const Rect& r, F&& ok) { for (int y = r.y0 >> 5; y <= r.y1 >> 5; ++y) for (int x = r.x0 >> 5; x <= r.x1 >> 5; ++x) if (! ok (Pt { x, y })) return false; return true; }

    void addSolid (const Rect& r)
    {
        for (int y = r.y0 + 1; y < r.y1; ++y) for (int x = r.x0 + 1; x < r.x1; ++x) blocked.insert ({ x, y });
        solids.push_back (r); everyBucket (r, [&] (Pt b) { near[b].push_back (r); return true; });
    }
    void reserve (Pt at, int net) { reserved.try_emplace (at, net); }
    void touch (Pt at, int net, Pt toward)
    {
        const auto bit = (std::uint8_t) (1 << dirIndex (toward)); auto& list = wires[at];
        for (auto& [held, mask] : list) if (held == net) { mask |= bit; return; }
        list.push_back ({ net, bit });
    }
    void addPath (int net, const Path& path)
    {
        for (size_t i = 1; i < path.size(); ++i)
        {
            const Pt step = stepOf (path[i - 1], path[i]);
            for (Pt at = path[i - 1]; at != path[i];) { const Pt next = add (at, step); if (edges.insert_or_assign (edgeOf (at, next), net).second) { touch (at, net, step); touch (next, net, back (step)); } at = next; }
        }
    }
    void removeEdge (Edge e)
    {
        const auto it = edges.find (e); if (it == edges.end()) return; const int net = it->second; edges.erase (it);
        const auto clear = [&] (Pt at, Pt toward) { auto& list = wires[at]; for (size_t i = 0; i < list.size(); ++i) if (list[i].first == net) { list[i].second &= (std::uint8_t) ~(1 << dirIndex (toward)); if (list[i].second == 0) list.erase (list.begin() + (long) i); break; } if (list.empty()) wires.erase (at); };
        const Pt step = stepOf (e.first, e.second); clear (e.first, step); clear (e.second, back (step));
    }
    std::uint8_t mask (Pt at, int net) const { const auto it = wires.find (at); if (it != wires.end()) for (const auto& [held, m] : it->second) if (held == net) return m; return 0; }
    bool hasWire (Pt at) const { return wires.count (at) != 0; }
    std::vector<Pt> wireCells (int net) const { std::vector<Pt> v; for (const auto& [at, list] : wires) for (const auto& w : list) if (w.first == net) v.push_back (at); std::sort (v.begin(), v.end()); return v; }
    bool freeFor (Pt at, int net) const { const auto it = reserved.find (at); return it == reserved.end() || it->second == net; }
    bool solidFits (const Rect& r, int net) const
    {
        return everyBucket (r, [&] (Pt b) { const auto it = near.find (b); return it == near.end() || std::none_of (it->second.begin(), it->second.end(), [&] (const Rect& o) { return o.overlaps (r); }); })
            && everyCell (r, [&] (Pt c) { return ! hasWire (c) && pins.count (c) == 0 && freeFor (c, net); });
    }
    bool pinFits (Pt at, int net) const { return blocked.count (times (at, 2)) == 0 && pins.count (at) == 0 && ! hasWire (at) && freeFor (at, net); }

    static std::vector<std::uint8_t> extraMasks (const Extra& extra, int net, Pt at)
    {
        std::vector<std::uint8_t> v; for (const auto& [held, path] : extra.wires) if (held != net)
        {
            std::uint8_t m = 0; for (size_t i = 1; i < path.size(); ++i) { const Pt a = path[i - 1], b = path[i], step = stepOf (a, b); if (! onPath ({ a, b }, at)) continue; if (at != b) m |= (std::uint8_t) (1 << dirIndex (step)); if (at != a) m |= (std::uint8_t) (1 << dirIndex (back (step))); }
            if (m != 0) v.push_back (m);
        }
        return v;
    }
    std::optional<std::pair<Path, int>> walk (int net, const Path& corners, Pt outward, const Goals& goals, const Extra& extra) const
    {
        Path path { corners[0] }; int price = 0, crossings = 0; std::optional<Pt> came; const Pt goalAt = corners.back();
        for (size_t i = 1; i < corners.size(); ++i)
        {
            const Pt step = stepOf (corners[i - 1], corners[i]);
            for (Pt at = corners[i - 1]; at != corners[i];)
            {
                const Pt next = add (at, step); const bool turn = came && *came != step;
                if ((came && *came == back (step)) || (! came && step == back (outward))) return {};
                price += 1 + (turn ? kBend : 0) + (! came && step != outward ? 2 : 0);
                const auto here = goals.find (next); const bool goal = next == goalAt && here != goals.end(); if (! goal && here != goals.end()) return {};
                if (goal && here->second) { if (step == *here->second) return {}; if (step != back (*here->second)) price += 2; }
                const Pt mid = add (times (at, 2), step), end = times (next, 2); const auto inside = [&] (Pt p) { return blocked.count (p) != 0 || std::any_of (extra.solids.begin(), extra.solids.end(), [&] (const Rect& r) { return r.holds (p); }); };
                if (inside (mid)) return {};
                if (! goal && (inside (end) || pins.count (next) != 0 || std::any_of (extra.pins.begin(), extra.pins.end(), [&] (const auto& p) { return p.first == next; }) || ! freeFor (next, net))) return {};
                if (turn) if (const auto it = wires.find (at); it != wires.end()) for (const auto& w : it->second) if (w.first != net) return {};
                const int across = 0b1111 & ~(1 << dirIndex (step) | 1 << dirIndex (back (step)));
                const auto crosses = [&] (int m) { if (m != across || goal) return false; ++crossings; price += kCross; return true; };
                if (const auto it = wires.find (next); it != wires.end()) for (const auto& w : it->second) if (w.first != net && ! crosses (w.second)) return {};
                if (! extra.wires.empty()) for (const auto m : extraMasks (extra, net, next)) if (! crosses (m)) return {};
                if (crossings > 1) return {};
                came = step; at = next; path.push_back (at);
            }
        }
        return std::pair { path, price };
    }
    static std::vector<Path> shapes (Pt from, Pt outward, Pt goal, const std::optional<Pt>& facing)
    {
        if (from.x == goal.x || from.y == goal.y) return { { from, goal } };
        std::vector<Path> list { { from, { goal.x, from.y }, goal }, { from, { from.x, goal.y }, goal } }; const bool level = outward.y == 0;
        const int start = level ? from.x : from.y, end = level ? goal.x : goal.y; std::vector<int> middles { (start + end) / 2, start + 2 * (outward.x + outward.y) }; if (facing) middles.push_back (end + 2 * (facing->x + facing->y));
        for (int m : middles) if (level) list.push_back ({ from, { m, from.y }, { m, goal.y }, goal }); else list.push_back ({ from, { from.x, m }, { goal.x, m }, goal });
        return list;
    }
    std::optional<std::pair<Path, int>> route (int net, Pt from, Pt outward, const Goals& goals, const Extra& extra, int limit) const
    {
        std::vector<std::pair<int, Pt>> close; for (const auto& g : goals) if (g.first != from) if (const int d = distance (from, g.first); d <= limit) close.push_back ({ d, g.first });
        std::sort (close.begin(), close.end()); std::optional<std::pair<Path, int>> best;
        for (size_t i = 0; i < close.size() && i < (size_t) kNearest; ++i)
        {
            if (best && close[i].first >= best->second) break;
            for (const auto& corners : shapes (from, outward, close[i].second, goals.at (close[i].second)))
                if (auto found = walk (net, corners, outward, goals, extra); found && found->second <= limit + kBend * 2 && (! best || found->second < best->second)) best = std::move (found);
        }
        return best;
    }

    // New for Rosin: any way through, by Dijkstra's method, for when none of the plain shapes above fits
    std::optional<std::pair<Path, int>> maze (int net, Pt from, Pt outward, const Goals& goals, Rect box, int limit) const
    {
        if (goals.empty()) return {};
        for (const auto& g : goals) box = box.merge (Rect::point (g.first)); box = box.merge (Rect::point (from)); const int x0 = half (box.x0) - 8, y0 = half (box.y0) - 8, w = half (box.x1) + 9 - x0, h = half (box.y1) + 9 - y0; if ((long long) w * h > 200000) return {};
        std::vector<int> price ((size_t) (w * h * 4), INT_MAX), before ((size_t) (w * h * 4), -1); using Item = std::pair<int, int>; std::priority_queue<Item, std::vector<Item>, std::greater<>> open;
        const auto key = [&] (Pt p, int d) { return ((p.y - y0) * w + (p.x - x0)) * 4 + d; };
        const auto step = [&] (Pt at, int cost, int cameDir, int source)
        {
            for (int d = 0; d < 4; ++d)
            {
                const Pt dir = Dirs[(size_t) d], next = add (at, dir); if (next.x < x0 || next.y < y0 || next.x >= x0 + w || next.y >= y0 + h) continue;
                if (cameDir >= 0 ? dir == back (Dirs[(size_t) cameDir]) : dir == back (outward)) continue;
                const bool turn = cameDir >= 0 && cameDir != d; int c = cost + 1 + (turn ? kBend : 0) + (cameDir < 0 && dir != outward ? 2 : 0);
                const auto here = goals.find (next); const bool goal = here != goals.end(); if (goal && here->second) { if (dir == *here->second) continue; if (dir != back (*here->second)) c += 2; }
                if (blocked.count (add (times (at, 2), dir)) != 0 || (! goal && (blocked.count (times (next, 2)) != 0 || pins.count (next) != 0))) continue; if (! goal && ! freeFor (next, net)) c += 4;
                bool bad = false; if (turn) if (const auto it = wires.find (at); it != wires.end()) for (const auto& o : it->second) bad = bad || o.first != net;
                const int across = 0b1111 & ~(1 << d | 1 << dirIndex (back (dir))); if (const auto it = wires.find (next); it != wires.end()) for (const auto& o : it->second) if (o.first != net) { if (o.second != across || goal) bad = true; c += kCross; }
                if (bad || c > limit) continue; const int k = key (next, d); if (c < price[(size_t) k]) { price[(size_t) k] = c; before[(size_t) k] = source; open.push ({ c, k }); }
            }
        };
        step (from, 0, -1, -2);
        while (! open.empty())
        {
            const auto [c, k] = open.top(); open.pop(); if (c > price[(size_t) k]) continue; const Pt at { (k / 4) % w + x0, (k / 4) / w + y0 };
            if (goals.count (at) != 0) { Path path { at }; for (int b = before[(size_t) k]; b >= 0; b = before[(size_t) b]) path.push_back ({ (b / 4) % w + x0, (b / 4) / w + y0 }); path.push_back (from); std::reverse (path.begin(), path.end()); return std::pair { path, c }; }
            step (at, c, k % 4, k);
        }
        return {};
    }
};

// ------------------------------------------------------------------ layout.rs: one part after another, each to its best place
struct Pin { int part, index; Pt at, outward; int group; };
struct Trial { int shape = 0; Pt at; Extra extra; std::vector<Marked> marked; struct Spoken { int pin; Marked mark; Extra room; }; std::vector<Spoken> spoken; };
struct Routed { int net, pin; Path path; };
using Row = std::tuple<int, int, int>;                  // the upper net, the lower net, the part
using PinId = std::pair<int, int>;

struct Island
{
    const std::vector<Part>& parts; const std::vector<Net>& nets; World world; std::vector<Placed> placed; std::set<int> done; std::map<int, std::vector<Pin>> pins; std::vector<Marked> marks; std::vector<int> groups;
    std::set<PinId> labelled, crowded; std::map<int, std::pair<Marked, Extra>> spoken;
    Island (const std::vector<Part>& p, const std::vector<Net>& n, std::set<PinId> l) : parts (p), nets (n), labelled (std::move (l)) {}

    const Net& net (int n) const { return nets[(size_t) n]; }
    int root (int g) const { while (groups[(size_t) g] != g) g = groups[(size_t) g]; return g; }
    void join (int one, int other) { const int a = root (one), b = root (other); groups[(size_t) std::max (a, b)] = std::min (a, b); }
    Goals goalsOf (int n) const { Goals g; for (Pt c : world.wireCells (n)) g.emplace (c, std::nullopt); if (const auto it = pins.find (n); it != pins.end()) for (const auto& p : it->second) g[p.at] = p.outward; return g; }
    std::optional<Rect> bounds() const { std::optional<Rect> b; const auto grow = [&] (const Rect& r) { b = b ? b->merge (r) : r; }; for (const auto& s : world.solids) grow (s); for (const auto& e : world.edges) { grow (Rect::point (e.first.first)); grow (Rect::point (e.first.second)); } for (const auto& p : world.pins) grow (Rect::point (p.first)); return b; }
    static Rect bodyOf (const Shape& s) { std::optional<Rect> b; for (const auto& r : s.solids) b = b ? b->merge (r) : r; return b.value_or (Rect {}); }

    std::optional<Extra> markExtra (int n, Pt at, const Mark& m) const
    {
        Extra e; for (const auto& r : m.solids) { e.solids.push_back (r.shift (at)); if (! world.solidFits (e.solids.back(), n)) return {}; }
        Path path { at }; for (Pt p : m.path) path.push_back (add (at, p)); const auto cells = cellsOf (path); for (size_t i = 1; i < cells.size(); ++i) if (! world.pinFits (cells[i], n)) return {};
        if (path.size() > 1) e.wires.push_back ({ n, path }); return e;
    }
    void keep (const Extra& e) { for (const auto& r : e.solids) world.addSolid (r); for (const auto& [at, n] : e.pins) world.pins.insert_or_assign (at, n); for (const auto& [n, path] : e.wires) world.addPath (n, path); }
    std::optional<std::pair<int, Extra>> chooseMark (int n, Pt at, Pt outward, const Extra& held) const
    {
        const auto& list = net (n).marks[(size_t) dirIndex (outward)];
        for (size_t i = 0; i < list.size(); ++i)
        {
            auto e = markExtra (n, at, list[i]); if (! e) continue;
            const auto pinAt = [&] (Pt c) { return std::any_of (held.pins.begin(), held.pins.end(), [&] (const auto& p) { return p.first == c; }); };
            const bool solidsClear = std::all_of (e->solids.begin(), e->solids.end(), [&] (const Rect& r) { return std::none_of (held.solids.begin(), held.solids.end(), [&] (const Rect& o) { return o.overlaps (r); }) && everyCell (r, [&] (Pt c) { return ! pinAt (c) && std::none_of (held.wires.begin(), held.wires.end(), [&] (const auto& w) { return onPath (w.second, c); }); }); });
            if (! solidsClear) continue; bool clear = true;
            for (const auto& [other, path] : e->wires) { const auto cells = cellsOf (path); for (size_t k = 1; k < cells.size() && clear; ++k) clear = std::none_of (held.solids.begin(), held.solids.end(), [&] (const Rect& r) { return r.holds (times (cells[k], 2)); }) && ! pinAt (cells[k]) && std::none_of (held.wires.begin(), held.wires.end(), [&] (const auto& w) { return w.first != n && onPath (w.second, cells[k]); }); }
            if (clear) return std::pair { (int) i, std::move (*e) };
        }
        return {};
    }
    bool markCluster (int n, Pt outward, const std::vector<Pt>& at, Extra& extra, std::vector<Marked>& marked) const
    {
        Pt anchor = at[0], facing = outward; const size_t held = extra.wires.size();
        if (at.size() > 1)
        {
            const Pt natural = net (n).kind == NetKind::Supply ? Up : Down; std::vector<Pt> bus; for (Pt p : at) bus.push_back (add (p, times (outward, 2)));
            for (Pt b : bus) if (! world.pinFits (b, n)) return false; for (size_t i = 0; i < at.size(); ++i) extra.wires.push_back ({ n, { at[i], bus[i] } }); const Pt first = bus.front(), last = bus.back(); extra.wires.push_back ({ n, { first, last } });
            const Pt lower = std::pair { last.y, last.x } > std::pair { first.y, first.x } ? last : first, upper = lower == last ? first : last; anchor = natural == Up ? upper : lower; facing = outward.x == 0 ? outward : natural;
        }
        auto found = chooseMark (n, anchor, facing, extra); if (! found) { extra.wires.resize (held); return false; }
        extra.solids.insert (extra.solids.end(), found->second.solids.begin(), found->second.solids.end()); extra.wires.insert (extra.wires.end(), found->second.wires.begin(), found->second.wires.end()); marked.push_back ({ n, anchor, dirIndex (facing), found->first }); return true;
    }
    struct Cluster { int net; Pt outward; std::vector<Pt> pins; };
    std::vector<Cluster> clusters (int part, int shape, Pt at) const      // pins of the same supply, side by side, share one symbol
    {
        const auto& p = parts[(size_t) part]; const auto& s = p.shapes[(size_t) shape]; std::vector<std::tuple<Pt, int, int, int, Pt>> list;
        for (size_t i = 0; i < s.pins.size(); ++i) if (const int n = p.nets[i]; n >= 0) { const Pt c = add (at, s.pins[i].at), o = s.pins[i].outward; list.push_back ({ o, o.x == 0 ? c.y : c.x, o.x == 0 ? c.x : c.y, n, c }); }
        std::sort (list.begin(), list.end()); std::vector<Cluster> out; std::optional<std::tuple<Pt, int, int, int>> last;
        for (const auto& [o, across, along, n, c] : list)
        {
            const bool joins = net (n).kind != NetKind::Signal && last && std::get<0> (*last) == o && std::get<1> (*last) == across && std::get<3> (*last) == n && along - std::get<2> (*last) <= 4; last = { o, across, along, n }; if (! net (n).tagged) continue;
            if (joins && ! out.empty()) out.back().pins.push_back (c); else out.push_back ({ n, o, { c } });
        }
        return out;
    }
    std::optional<Trial> trial (int part, int shape, Pt at) const
    {
        const auto& p = parts[(size_t) part]; const auto& s = p.shapes[(size_t) shape]; Trial t; t.shape = shape; t.at = at;
        for (const auto& r : s.solids) { t.extra.solids.push_back (r.shift (at)); if (! world.solidFits (t.extra.solids.back(), -1)) return {}; }
        for (size_t i = 0; i < s.pins.size(); ++i) { const Pt c = add (at, s.pins[i].at); if (! world.pinFits (c, p.nets[i])) return {}; t.extra.pins.push_back ({ c, p.nets[i] < 0 ? kNobody : p.nets[i] }); }
        for (const auto& c : clusters (part, shape, at)) if (! markCluster (c.net, c.outward, c.pins, t.extra, t.marked)) for (Pt one : c.pins) if (! markCluster (c.net, c.outward, { one }, t.extra, t.marked)) return {};
        for (size_t i = 0; i < s.pins.size(); ++i)
        {
            const int n = p.nets[i]; if (n < 0 || net (n).tagged || labelled.count ({ part, (int) i }) == 0) continue; const Pt c = add (at, s.pins[i].at); auto found = chooseMark (n, c, s.pins[i].outward, t.extra); if (! found) return {};
            t.extra.solids.insert (t.extra.solids.end(), found->second.solids.begin(), found->second.solids.end()); t.extra.wires.insert (t.extra.wires.end(), found->second.wires.begin(), found->second.wires.end()); t.spoken.push_back ({ (int) i, { n, c, dirIndex (s.pins[i].outward), found->first }, found->second });
        }
        return t;
    }
    std::set<Pt> connected (int n, const std::vector<Pt>& starts) const
    {
        std::set<Pt> seen (starts.begin(), starts.end()); auto open = starts;
        while (! open.empty()) { const Pt at = open.back(); open.pop_back(); const int m = world.mask (at, n); for (int d = 0; d < 4; ++d) if ((m & (1 << d)) != 0) if (const Pt next = add (at, Dirs[(size_t) d]); seen.insert (next).second) open.push_back (next); }
        return seen;
    }
    bool groupHas (int n, int group, Pt cell) const { const int r = root (group); std::vector<Pt> starts; for (const auto& p : pins.at (n)) if (root (p.group) == r) starts.push_back (p.at); return connected (n, starts).count (cell) != 0; }

    void settlePart (int part, Trial t, const std::vector<Routed>& routes)
    {
        const auto& p = parts[(size_t) part]; const auto& s = p.shapes[(size_t) t.shape];
        for (const auto& sp : t.spoken) for (const auto& w : sp.room.wires) t.extra.wires.erase (std::remove (t.extra.wires.begin(), t.extra.wires.end(), w), t.extra.wires.end());
        keep (t.extra); marks.insert (marks.end(), t.marked.begin(), t.marked.end()); const int first = (int) groups.size();
        for (size_t i = 0; i < s.pins.size(); ++i) { groups.push_back (first + (int) i); if (p.nets[i] >= 0) pins[p.nets[i]].push_back ({ part, (int) i, add (t.at, s.pins[i].at), s.pins[i].outward, first + (int) i }); }
        for (const auto& sp : t.spoken) { for (const auto& [n, path] : sp.room.wires) for (Pt c : cellsOf (path)) world.reserve (c, n); spoken[first + sp.pin] = { sp.mark, sp.room }; }
        for (const auto& r : routes)
        {
            const Pt end = r.path.back(); int touched = -1; for (const auto& o : pins[r.net]) if (o.group != first + r.pin && (o.at == end || groupHas (r.net, o.group, end))) { touched = o.group; break; }
            world.addPath (r.net, r.path); if (touched >= 0) join (first + r.pin, touched);
        }
        for (size_t i = 0; i < s.pins.size(); ++i) if (const int n = p.nets[i]; n >= 0 && ! net (n).tagged) { const Pt c = add (t.at, s.pins[i].at); if (world.mask (c, n) == 0) { world.reserve (add (c, s.pins[i].outward), n); world.reserve (add (c, times (s.pins[i].outward, 2)), n); } }
        done.insert (part); placed.push_back ({ part, t.shape, t.at });
    }

    int orientationCost (int part, int shape, size_t via, Pt from) const
    {
        const auto& p = parts[(size_t) part]; const auto& s = p.shapes[(size_t) shape]; int cost = s.penalty;
        if (p.role == Role::Small && s.pins.size() == 2)
        {
            const size_t other = 1 - via; const Pt points = s.pins[other].outward; const int n = p.nets[other];
            if (n >= 0 && net (n).kind == NetKind::Ground) cost += 2 * turned (points, Down); else if (n >= 0 && net (n).kind == NetKind::Supply && ! p.series) cost += 2 * turned (points, Up);
            else { const bool level = points.y == 0, facing = from.y != 0 || s.pins[via].outward == back (from); cost += ! level ? 8 : ! facing ? 10 : 0; }
        }
        else if (s.pins[via].outward != back (from)) cost += 8;
        return cost;
    }
    std::vector<std::pair<int, int>> links (int part) const { std::vector<std::pair<int, int>> v; const auto& p = parts[(size_t) part]; for (size_t i = 0; i < p.nets.size(); ++i) if (const int n = p.nets[i]; n >= 0 && ! net (n).tagged && pins.count (n) != 0) v.push_back ({ (int) i, n }); return v; }

    struct Spot { int cost, shape; Pt at; auto operator<=> (const Spot&) const = default; };
    std::vector<Spot> candidates (int part) const
    {
        const auto& p = parts[(size_t) part]; const auto ties = links (part); std::vector<Spot> list;
        for (size_t shape = 0; shape < p.shapes.size(); ++shape)
        {
            const auto& s = p.shapes[shape]; if (s.penalty >= kByHand) continue; std::unordered_map<Pt, int, Hash> best;
            for (const auto& [via, n] : ties)
            {
                const auto& targets = pins.at (n); const Pt offset = s.pins[(size_t) via].at;
                for (size_t back1 = 0; back1 < targets.size() && back1 < 4; ++back1)
                {
                    const auto& target = targets[targets.size() - 1 - back1]; const Pt from = target.outward, side { std::abs (from.y), std::abs (from.x) }; const int turn = orientationCost (part, (int) shape, (size_t) via, from);
                    for (int ahead = -4; ahead <= 16; ++ahead) for (int aside = -10; aside <= 10; ++aside)
                    {
                        if (aside % 2 != 0 && std::abs (aside) > 1) continue; const Pt end = add (target.at, add (times (from, ahead), times (side, aside))), at = sub (end, offset); int cost = turn + distance (end, target.at) + (ahead != 0 && aside != 0 ? 3 : 0);
                        if (ahead < 2) cost += 6 + 2 * (2 - ahead); if (p.role == Role::Port) cost += 3 * std::max (0, kPortGap - ahead);
                        if (p.role == Role::Small && s.pins.size() == 2 && ! p.series) if (const int o = p.nets[1 - (size_t) via]; o >= 0) if ((net (o).kind == NetKind::Ground && end.y < target.at.y) || (net (o).kind == NetKind::Supply && end.y > target.at.y)) cost += 8;
                        if (ahead >= 2 && ahead < 4) cost += 4 - ahead;
                        for (const auto& [pin, other] : ties) if (pin != via) { const Pt cell = add (at, s.pins[(size_t) pin].at); int least = INT_MAX; for (const auto& one : pins.at (other)) least = std::min (least, distance (one.at, cell) + (one.at.x != cell.x && one.at.y != cell.y ? 3 : 0)); cost += least == INT_MAX ? 0 : least; }
                        const auto [it, fresh] = best.try_emplace (at, cost); if (! fresh) it->second = std::min (it->second, cost);
                    }
                }
            }
            for (const auto& [at, cost] : best) list.push_back ({ cost, (int) shape, at });
        }
        std::sort (list.begin(), list.end()); return list;
    }
    bool placeLinked (int part)
    {
        const auto ties = links (part); struct Found { int cost; Trial trial; std::vector<Routed> routes; }; std::optional<Found> found; int tried = 0; std::map<int, Goals> goals; for (const auto& [pin, n] : ties) goals[n] = goalsOf (n);
        for (const auto& spot : candidates (part))
        {
            if ((found && (spot.cost >= found->cost || tried > 150)) || tried > 600) break;
            auto t = trial (part, spot.shape, spot.at); if (! t) continue; ++tried; int cost = spot.cost; std::vector<Routed> routes; const auto& s = parts[(size_t) part].shapes[(size_t) spot.shape];
            for (const auto& [pin, n] : ties)
            {
                const Pt from = add (spot.at, s.pins[(size_t) pin].at); const auto& g = goals[n]; int straight = INT_MAX; for (const auto& one : g) straight = std::min (straight, distance (one.first, from)); if (straight == INT_MAX) straight = 0;
                if (auto way = world.route (n, from, s.pins[(size_t) pin].outward, g, t->extra, kReach)) { cost += way->second - straight; t->extra.wires.push_back ({ n, way->first }); routes.push_back ({ n, pin, std::move (way->first) }); } else cost += kUnwired;
            }
            if (routes.empty()) continue;
            for (const auto& r : routes) t->extra.wires.erase (std::remove (t->extra.wires.begin(), t->extra.wires.end(), std::pair { r.net, r.path }), t->extra.wires.end());
            if (! found || cost < found->cost) found = Found { cost, std::move (*t), std::move (routes) };
        }
        if (! found) return false; settlePart (part, std::move (found->trial), found->routes); return true;
    }
    int uprightShape (int part) const
    {
        const auto& p = parts[(size_t) part]; int best = 0, least = INT_MAX;
        for (size_t k = 0; k < p.shapes.size(); ++k) { const auto& s = p.shapes[k]; int cost = s.penalty; for (size_t i = 0; i < s.pins.size(); ++i) { const int n = p.nets[i]; const Pt o = s.pins[i].outward; cost += n >= 0 && net (n).kind == NetKind::Ground ? turned (o, Down) : n >= 0 && net (n).kind == NetKind::Supply ? turned (o, Up) : p.input ? std::min (10, turned (o, Right)) : 0; } if (cost < least) { least = cost; best = (int) k; } }
        return best;
    }
    void force (int part, int shape, Pt at, bool withMarks)      // there, whatever is in the way
    {
        const auto& p = parts[(size_t) part]; const auto& s = p.shapes[(size_t) shape]; Trial t; t.shape = shape; t.at = at; for (const auto& r : s.solids) t.extra.solids.push_back (r.shift (at)); for (size_t i = 0; i < s.pins.size(); ++i) t.extra.pins.push_back ({ add (at, s.pins[i].at), p.nets[i] < 0 ? kNobody : p.nets[i] });
        if (withMarks) for (const auto& c : clusters (part, shape, at)) for (Pt one : c.pins) t.marked.push_back ({ c.net, one, dirIndex (c.outward), 0 }); settlePart (part, std::move (t), {});
    }
    void placeFree (int part)
    {
        const int shape = uprightShape (part); const Rect own = bodyOf (parts[(size_t) part].shapes[(size_t) shape]), around = bounds().value_or (Rect {}); const bool wide = around.x1 - around.x0 > 2 * 150;
        for (int gap = 0; gap < 400; ++gap)
        {
            const Pt at = wide ? Pt { half (around.x0) - half (own.x0) + 6, half (around.y1) - half (own.y0) + 6 + gap } : Pt { half (around.x1) - half (own.x0) + 8 + gap, half (around.y0) - half (own.y0) + 2 };
            if (auto t = trial (part, shape, at)) { settlePart (part, std::move (*t), {}); return; }
        }
        force (part, shape, { half (around.x0), half (around.y1) - half (own.y0) + 410 }, true);
    }
    std::tuple<int, int, int> rank (int part) const
    {
        const auto& p = parts[(size_t) part]; const auto ties = links (part); int kind = p.role == Role::Chip ? 3 : p.role == Role::Port ? 4 : 2;
        if (p.role == Role::Small) { if (ties.size() >= 2) kind = 0; else for (int n : p.nets) if (n >= 0 && net (n).kind == NetKind::Signal && pins.count (n) == 0 && ! net (n).tagged) kind = 1; }
        int order = INT_MAX; for (const auto& tie : ties) { const auto& list = pins.at (tie.second); if (list.empty()) continue; for (size_t i = 0; i < placed.size(); ++i) if (placed[i].part == list.front().part) { order = std::min (order, (int) i); break; } }
        return { kind, order, part };
    }
    void grow (const std::vector<int>& members, bool begun = false)
    {
        if (! begun)
        {
            int start = -1; for (int m : members) if (parts[(size_t) m].role == Role::Chip && (start < 0 || parts[(size_t) m].nets.size() > parts[(size_t) start].nets.size())) start = m;
            if (start < 0) for (int m : members) if (parts[(size_t) m].input) { start = m; break; } if (start < 0) for (int m : members) if (parts[(size_t) m].role == Role::Port) { start = m; break; } placeFree (start < 0 ? members[0] : start);
        }
        std::map<int, size_t> failed;
        for (;;)
        {
            std::vector<int> waiting; for (int m : members) if (done.count (m) == 0) waiting.push_back (m); if (waiting.empty()) return;
            std::vector<std::pair<std::tuple<bool, std::tuple<int, int, int>>, int>> order; for (int m : waiting) order.push_back ({ { links (m).empty(), rank (m) }, m }); std::sort (order.begin(), order.end()); bool any = false;
            for (const auto& o : order) { const int part = o.second; size_t targets = 0; for (const auto& tie : links (part)) targets += pins.at (tie.second).size(); const auto f = failed.find (part); if (targets == 0 || (f != failed.end() && f->second == targets)) continue; if (placeLinked (part)) { any = true; break; } failed[part] = targets; }
            if (! any) placeFree (order.front().second);
        }
    }
    void row (const std::vector<Row>& list, std::optional<int> below)      // what only stands between two rails, in a row
    {
        if (list.empty()) return; const Rect around = bounds().value_or (Rect {}); int left = half (around.x0); if (below) for (const auto& p : placed) if (p.part == *below) left = p.at.x - 6;
        std::vector<int> shapes; std::vector<Rect> boxes; int pitch = 8, highest = INT_MAX;
        for (const auto& [upper, lower, part] : list)
        {
            const auto& p = parts[(size_t) part]; int best = 0, least = INT_MAX; for (size_t k = 0; k < p.shapes.size(); ++k) { int cost = p.shapes[k].penalty; for (size_t i = 0; i < p.nets.size(); ++i) cost += turned (p.shapes[k].pins[i].outward, p.nets[i] == upper ? Up : Down); if (cost < least) { least = cost; best = (int) k; } }
            shapes.push_back (best); boxes.push_back (bodyOf (p.shapes[(size_t) best])); pitch = std::max (pitch, (boxes.back().x1 - boxes.back().x0 + 1) / 2 + 3); highest = std::min (highest, half (boxes.back().y0));
        }
        pitch += pitch % 2; const int top = half (around.y1) + 8 - highest; std::map<std::pair<int, Pt>, std::vector<Pt>> rails;
        for (size_t i = 0; i < list.size(); ++i)
        {
            const int part = std::get<2> (list[i]); const auto& p = parts[(size_t) part]; const auto& s = p.shapes[(size_t) shapes[i]]; const Pt at { left + pitch * (int) i, top }; Extra e; for (const auto& r : s.solids) e.solids.push_back (r.shift (at)); for (size_t k = 0; k < s.pins.size(); ++k) e.pins.push_back ({ add (at, s.pins[k].at), p.nets[k] < 0 ? kNobody : p.nets[k] }); keep (e);
            for (size_t k = 0; k < s.pins.size(); ++k) if (p.nets[k] >= 0) rails[{ p.nets[k], s.pins[k].outward }].push_back (add (at, s.pins[k].at)); done.insert (part); placed.push_back ({ part, shapes[i], at });
        }
        for (const auto& [key, at] : rails)
        {
            const auto& [n, outward] = key; int line = outward == Up ? INT_MAX : INT_MIN; for (Pt p : at) line = outward == Up ? std::min (line, p.y - 1) : std::max (line, p.y + 1); for (Pt p : at) world.addPath (n, { p, { p.x, line } }); if (at.front().x != at.back().x) world.addPath (n, { { at.front().x, line }, { at.back().x, line } });
            Marked m { n, { at.front().x, line }, dirIndex (outward), 0 }; for (Pt p : at) if (auto found = chooseMark (n, { p.x, line }, outward, {})) { m.at = { p.x, line }; m.mark = found->first; keep (found->second); break; } marks.push_back (m);
        }
    }
    void flank (int chip, const std::vector<int>& list, bool rightward)      // layout/flank.rs
    {
        for (int part : list)
        {
            int level = INT_MIN; for (const auto& p : placed) if (p.part == chip) level = p.at.y; if (level == INT_MIN) return; const auto& p = parts[(size_t) part]; const Pt facing = rightward ? Left : Right; int shape = 0; std::pair<int, int> least { INT_MAX, INT_MAX };
            for (size_t k = 0; k < p.shapes.size(); ++k) { int wrong = 0; for (size_t i = 0; i < p.nets.size(); ++i) { const Pt o = p.shapes[k].pins[i].outward; wrong += p.role == Role::Port ? o != facing : p.nets[i] >= 0 && net (p.nets[i]).kind == NetKind::Supply && o != Up; } if (const std::pair c { wrong, p.shapes[k].penalty }; c < least) { least = c; shape = (int) k; } }
            const Rect own = bodyOf (p.shapes[(size_t) shape]), around = bounds().value_or (Rect {}); bool found = false;
            for (int gap = 0; gap < 200 && ! found; ++gap) if (auto t = trial (part, shape, { rightward ? half (around.x1) - half (own.x0) + 3 + gap : half (around.x0) - half (own.x1) - 3 - gap, level })) { settlePart (part, std::move (*t), {}); found = true; }
            if (! found) placeFree (part);
        }
    }

    // New for Rosin: which pins hang together, worked out from the wires; and a way between those that don't yet
    void regroup (int n) { auto& list = pins[n]; for (auto& p : list) groups[(size_t) p.group] = p.group; for (auto& p : list) { if (root (p.group) != p.group) continue; const auto cells = connected (n, { p.at }); for (auto& q : list) if (cells.count (q.at) != 0) join (p.group, q.group); } }
    void complete (int limit, const std::set<int>* only = nullptr)
    {
        const Rect box = bounds().value_or (Rect {});
        for (auto& [n, list] : pins)
        {
            if (net (n).tagged || (only != nullptr && only->count (n) == 0)) continue; regroup (n);
            for (;;)
            {
                std::map<int, std::vector<const Pin*>> by; for (const auto& p : list) by[root (p.group)].push_back (&p); if (by.size() < 2) break; std::map<int, std::set<Pt>> reach; for (const auto& [r, g] : by) { std::vector<Pt> s; for (auto* p : g) s.push_back (p->at); reach[r] = connected (n, s); }
                std::vector<std::pair<size_t, int>> order; for (const auto& [r, g] : by) order.push_back ({ g.size(), r }); std::sort (order.begin(), order.end()); std::optional<std::pair<Path, int>> best;
                for (const auto& o : order)
                {
                    Goals goals; for (const auto& [r, cells] : reach) if (r != o.second) { for (Pt c : cells) goals.emplace (c, std::nullopt); for (auto* p : by[r]) goals[p->at] = p->outward; }
                    for (auto* p : by[o.second]) { auto way = world.route (n, p->at, p->outward, goals, {}, limit); if (! way) way = world.maze (n, p->at, p->outward, goals, box, limit + 30); if (way && (! best || way->second < best->second)) best = std::move (way); } if (best) break;
                }
                if (! best) break; world.addPath (n, best->first); regroup (n);
            }
        }
    }

    // Ours, not Kelvin's: where no sign fits, the one that covers least. Its line never touches another net's, and it only lies on a part when there is no other way
    std::vector<Pt> tight;      // where it had to lie on a part
    void squeeze (int n, const std::vector<Lead>& spots)
    {
        Marked best { n, spots[0].at, dirIndex (spots[0].outward), 0 }; Extra held; long least = LONG_MAX;
        for (const auto& s : spots)
        {
            const auto& of = net (n).marks[(size_t) dirIndex (s.outward)];
            for (size_t i = 0; i < of.size(); ++i)
            {
                Path path { s.at }; for (Pt p : of[i].path) path.push_back (add (s.at, p)); const auto cells = cellsOf (path); bool ok = true;
                for (size_t k = 1; k < cells.size() && ok; ++k) ok = world.blocked.count (times (cells[k], 2)) == 0 && world.pins.count (cells[k]) == 0 && ! world.hasWire (cells[k]);
                if (! ok) continue; long cost = (long) i; Extra e; if (path.size() > 1) e.wires.push_back ({ n, path });
                for (const auto& r : of[i].solids) { const auto b = r.shift (s.at); e.solids.push_back (b); for (const auto& o : world.solids) if (o.overlaps (b)) cost += 100000; everyCell (b, [&] (Pt c) { if (world.pins.count (c) != 0) cost += 20000; else if (world.hasWire (c)) cost += 2000; return true; }); }
                if (cost < least) { least = cost; best = { n, s.at, dirIndex (s.outward), (int) i }; held = std::move (e); }
            }
        }
        if (least >= 100000) tight.push_back (best.at);
        if (least >= 2000) held.solids.clear();      // it covers something already: the wires may still pass
        keep (held); marks.push_back (best);
    }

    void nameGroups()
    {
        for (const auto& [n, list] : pins)
        {
            if (net (n).tagged) continue; std::map<int, std::vector<Lead>> by; for (const auto& p : list) by[root (p.group)].push_back ({ p.at, p.outward }); if (by.size() < 2 && ! net (n).named) continue;
            for (const auto& [r, ends] : by)
            {
                bool had = false; for (const auto& [group, held] : spoken) if (root (group) == r && held.first.net == n) { for (const auto& [m, path] : held.second.wires) world.addPath (m, path); marks.push_back (held.first); had = true; break; } if (had) continue;
                std::vector<Pt> starts; for (const auto& e : ends) starts.push_back (e.at); std::vector<Lead> spots; for (const auto& e : ends) if (e.outward.y == 0) spots.push_back (e);
                for (Pt c : connected (n, starts))
                {
                    if (std::find (starts.begin(), starts.end(), c) != starts.end()) continue; const int m = world.mask (c, n);
                    if (m == 0b0101) { spots.push_back ({ c, Right }); spots.push_back ({ c, Left }); } else if (m == 0b0001) spots.push_back ({ c, Left }); else if (m == 0b0100) spots.push_back ({ c, Right }); else if (m == 0b0010) spots.push_back ({ c, Up }); else if (m == 0b1000) spots.push_back ({ c, Down });
                    else for (int d = 0; d < 4; ++d) if ((m & (1 << d)) == 0 && Dirs[(size_t) d].y == 0) spots.push_back ({ c, Dirs[(size_t) d] });
                }
                for (const auto& e : ends) if (e.outward.y != 0) spots.push_back (e); const size_t rounds = std::max<size_t> (1, std::max (net (n).marks[0].size(), net (n).marks[2].size())); bool found = false;
                for (size_t k = 0; k < rounds && ! found; ++k) for (const auto& s : spots) { const auto& of = net (n).marks[(size_t) dirIndex (s.outward)]; if (k >= of.size()) continue; if (auto e = markExtra (n, s.at, of[k])) { keep (*e); marks.push_back ({ n, s.at, dirIndex (s.outward), (int) k }); found = true; break; } }
                if (found) continue; Lead at = ends[0]; for (const auto& e : ends) if (e.outward.y == 0) { at = e; break; } if (at.outward.y != 0) at.outward = Left; spots.insert (spots.begin(), at); squeeze (n, spots); for (const auto& p : list) if (root (p.group) == r) crowded.insert ({ p.part, p.index });
            }
        }
    }

    Drawing drawing() const
    {
        std::set<Pt> stops; for (const auto& p : world.pins) stops.insert (p.first); for (const auto& m : marks) { const auto& of = net (m.net).marks[(size_t) m.outward]; Pt end = m.at; if ((size_t) m.mark < of.size() && ! of[(size_t) m.mark].path.empty()) end = add (m.at, of[(size_t) m.mark].path.back()); stops.insert (end); }
        Drawing d; std::set<Edge> used; const auto ours = [&] (Pt a, Pt b, int n) { const auto it = world.edges.find (edgeOf (a, b)); return it != world.edges.end() && it->second == n; };
        for (const auto& [e, n] : world.edges)
        {
            if (used.count (e) != 0) continue; const Pt step = sub (e.second, e.first); const int through = 1 << dirIndex (step) | 1 << dirIndex (back (step)); const auto straight = [&, n = n] (Pt at) { return world.mask (at, n) == through && stops.count (at) == 0; };
            Pt a = e.first; while (straight (a) && ours (sub (a, step), a, n)) a = sub (a, step); Pt b = add (a, step); used.insert ({ a, b }); while (straight (b) && ours (b, add (b, step), n)) { used.insert ({ b, add (b, step) }); b = add (b, step); } d.wires.push_back ({ n, a, b });
        }
        std::set<std::pair<Pt, int>> ends; for (const auto& w : d.wires) { ends.insert ({ w.a, w.net }); ends.insert ({ w.b, w.net }); }
        for (const auto& [at, n] : ends) { int count = 0; for (int m = world.mask (at, n); m != 0; m &= m - 1) ++count; if (count + (world.pins.count (at) != 0 ? 1 : 0) > 2) d.junctions.push_back (at); }
        d.parts = placed; d.marks = marks; d.bounds = bounds(); return d;
    }
};

std::optional<std::pair<int, int>> railsOnly (const Part& p, const std::vector<Net>& nets)
{
    if (p.role != Role::Small || p.nets.size() != 2 || p.nets[0] < 0 || p.nets[1] < 0) return {}; const int a = p.nets[0], b = p.nets[1]; const auto ka = nets[(size_t) a].kind, kb = nets[(size_t) b].kind;
    if (ka == NetKind::Supply && kb == NetKind::Ground) return std::pair { a, b }; if (ka == NetKind::Ground && kb == NetKind::Supply) return std::pair { b, a }; if (ka == NetKind::Ground && kb == NetKind::Ground && a != b) return nets[(size_t) a].negative ? std::pair { b, a } : std::pair { a, b }; return {};
}
using Rows = std::map<int, std::vector<Row>>; using Flanks = std::map<std::pair<int, bool>, std::vector<int>>;
Flanks flanksOf (const std::vector<Part>& parts, const std::vector<Net>& nets, Rows& rows)
{
    Flanks out; for (size_t i = 0; i < parts.size(); ++i)
    {
        const auto& p = parts[i]; if (p.role != Role::Port) continue; int rail = -1; bool only = true; for (int n : p.nets) if (n >= 0) { only = only && nets[(size_t) n].tagged && nets[(size_t) n].kind != NetKind::Signal; if (rail < 0 && nets[(size_t) n].kind == NetKind::Supply) rail = n; } if (! only || rail < 0) continue;
        int chip = -1; for (size_t k = 0; k < parts.size() && chip < 0; ++k) if (parts[k].role == Role::Chip && std::find (parts[k].nets.begin(), parts[k].nets.end(), rail) != parts[k].nets.end()) chip = (int) k; if (chip < 0) continue; auto& side = out[{ chip, nets[(size_t) rail].driven }];
        for (auto& r : rows) for (size_t k = 0; k < r.second.size();) if (std::get<0> (r.second[k]) == rail) { side.push_back (std::get<2> (r.second[k])); r.second.erase (r.second.begin() + (long) k); } else ++k; side.push_back ((int) i);
    }
    return out;
}
} // namespace

// ------------------------------------------------------------------ what the rest of the program sees
void Drawing::shift (Pt by) { for (auto& p : parts) p.at = add (p.at, by); for (auto& m : marks) m.at = add (m.at, by); for (auto& w : wires) { w.a = add (w.a, by); w.b = add (w.b, by); } for (auto& j : junctions) j = add (j, by); if (bounds) bounds = bounds->shift (by); }

std::vector<Drawing> draw (const std::vector<Part>& parts, const std::vector<Net>& nets)
{
    std::vector<int> island (parts.size()); for (size_t i = 0; i < parts.size(); ++i) island[i] = (int) i; const auto root = [&] (int at) { while (island[(size_t) at] != at) at = island[(size_t) at]; return at; }; std::map<int, int> owner;
    for (size_t i = 0; i < parts.size(); ++i) for (int n : parts[i].nets) if (n >= 0 && ! nets[(size_t) n].tagged) { const auto [it, fresh] = owner.try_emplace (n, (int) i); if (! fresh) { const int a = root (it->second), b = root ((int) i); island[(size_t) std::max (a, b)] = std::min (a, b); } }
    std::map<int, size_t> taken; Rows rows; std::map<std::pair<int, int>, std::vector<Row>> loose;
    for (size_t i = 0; i < parts.size(); ++i) if (const auto r = railsOnly (parts[i], nets))
    {
        const auto [supply, ground] = *r; const int rail = nets[(size_t) supply].kind == NetKind::Supply ? supply : ground; std::vector<int> chips; for (size_t k = 0; k < parts.size(); ++k) if (parts[k].role == Role::Chip) for (int n : parts[k].nets) if (n == rail) chips.push_back ((int) k);
        if (chips.empty()) loose[{ supply, ground }].push_back ({ supply, ground, (int) i }); else rows[chips[taken[rail]++ % chips.size()]].push_back ({ supply, ground, (int) i });
    }
    for (auto& r : rows) std::sort (r.second.begin(), r.second.end()); const auto beside = flanksOf (parts, nets, rows); std::set<int> inRows; for (const auto& r : rows) for (const auto& x : r.second) inRows.insert (std::get<2> (x)); for (const auto& r : loose) for (const auto& x : r.second) inRows.insert (std::get<2> (x)); for (const auto& f : beside) inRows.insert (f.second.begin(), f.second.end());
    std::map<int, std::vector<int>> members; for (size_t i = 0; i < parts.size(); ++i) if (inRows.count ((int) i) == 0) members[root ((int) i)].push_back ((int) i);
    struct Done { std::vector<int> members; Drawing drawing; }; std::vector<Done> all; const auto has = [] (const std::vector<int>& v, int x) { return std::find (v.begin(), v.end(), x) != v.end(); };
    for (const auto& [first, list] : members)
    {
        std::set<PinId> labelled; for (int tries = 1;; ++tries)
        {
            Island d (parts, nets, labelled); d.grow (list); for (const auto& [chip, r] : rows) if (has (list, chip)) d.row (r, chip); for (const auto& [side, held] : beside) if (has (list, side.first)) d.flank (side.first, held, side.second); d.complete (70); d.nameGroups();
            if (tries > 8 || std::includes (labelled.begin(), labelled.end(), d.crowded.begin(), d.crowded.end())) { all.push_back ({ list, d.drawing() }); break; } labelled.insert (d.crowded.begin(), d.crowded.end());
        }
    }
    for (const auto& [key, r] : loose) { Island d (parts, nets, {}); d.row (r, {}); d.nameGroups(); std::vector<int> m; for (const auto& x : r) m.push_back (std::get<2> (x)); all.push_back ({ m, d.drawing() }); }
    const auto order = [&] (const Done& d) { bool power = true, chips = false, input = false; for (int m : d.members) { const auto& p = parts[(size_t) m]; chips = chips || p.role == Role::Chip; input = input || p.input; for (int n : p.nets) if (n >= 0) power = power && nets[(size_t) n].tagged && nets[(size_t) n].kind != NetKind::Signal; } return std::tuple { power && ! chips, ! input, *std::min_element (d.members.begin(), d.members.end()) }; };
    std::sort (all.begin(), all.end(), [&] (const Done& a, const Done& b) { return order (a) < order (b); }); std::vector<Drawing> out; for (auto& d : all) out.push_back (std::move (d.drawing)); return out;
}

Drawing together (std::vector<Drawing> list, int width)
{
    Drawing all; int x = 0, y = 0, tall = 0, widest = width; for (const auto& d : list) if (d.bounds) widest = std::max (widest, (d.bounds->x1 - d.bounds->x0) / 2);
    for (auto& d : list)
    {
        const Rect b = d.bounds.value_or (Rect {}); const int w = (b.x1 - b.x0 + 1) / 2, h = (b.y1 - b.y0 + 1) / 2; if (x > 0 && x + w > widest) { x = 0; y += tall + 5; tall = 0; }
        d.shift ({ x - half (b.x0), y - half (b.y0) }); x += w + 6; tall = std::max (tall, h);
        all.parts.insert (all.parts.end(), d.parts.begin(), d.parts.end()); all.marks.insert (all.marks.end(), d.marks.begin(), d.marks.end()); all.wires.insert (all.wires.end(), d.wires.begin(), d.wires.end()); all.junctions.insert (all.junctions.end(), d.junctions.begin(), d.junctions.end()); if (d.bounds) all.bounds = all.bounds ? all.bounds->merge (*d.bounds) : *d.bounds;
    }
    return all;
}

static std::map<int, std::vector<std::tuple<Pt, int, int>>> pinsOf (const std::vector<Part>& parts, const Drawing& d) { std::map<int, std::vector<std::tuple<Pt, int, int>>> m; for (const auto& p : d.parts) { const auto& of = parts[(size_t) p.part]; for (size_t i = 0; i < of.nets.size(); ++i) if (of.nets[i] >= 0) m[of.nets[i]].push_back ({ add (p.at, of.shapes[(size_t) p.shape].pins[i].at), p.part, (int) i }); } return m; }

static Drawing settleOnce (const std::vector<Part>& parts, const std::vector<Net>& nets, const Drawing& kept, const std::set<int>* only, std::vector<Pt>& tight)
{
    Island d (parts, nets, {}); for (const auto& p : kept.parts) if (d.done.count (p.part) == 0) d.force (p.part, p.shape, p.at, false);
    // what every symbol of a rail stands on, as it was: one whose pin has moved away is not kept
    World was; for (const auto& w : kept.wires) was.addPath (w.net, { w.a, w.b }); const auto stands = [&] (const Marked& m) { std::set<Pt> seen { m.at }; std::vector<Pt> open { m.at }; while (! open.empty()) { const Pt at = open.back(); open.pop_back(); const auto it = d.world.pins.find (at); if (it != d.world.pins.end() && it->second == m.net) return true; const int k = was.mask (at, m.net); for (int i = 0; i < 4; ++i) if ((k & (1 << i)) != 0) if (const Pt n = add (at, Dirs[(size_t) i]); seen.insert (n).second) open.push_back (n); } return false; };
    for (const auto& m : kept.marks) { const auto& of = nets[(size_t) m.net].marks[(size_t) m.outward]; if (! nets[(size_t) m.net].tagged || (size_t) m.mark >= of.size() || ! stands (m)) continue; if (auto e = d.markExtra (m.net, m.at, of[(size_t) m.mark])) { d.keep (*e); d.marks.push_back (m); } }
    for (const auto& w : kept.wires)
    {
        const auto cells = cellsOf ({ w.a, w.b }); bool ok = true; for (size_t i = 0; i < cells.size() && ok; ++i)
        {
            const Pt c = cells[i]; const auto pin = d.world.pins.find (c); ok = pin != d.world.pins.end() ? pin->second == w.net && (i == 0 || i + 1 == cells.size()) : d.world.blocked.count (times (c, 2)) == 0; if (ok && i > 0) ok = d.world.blocked.count (add (times (cells[i - 1], 2), sub (c, cells[i - 1]))) == 0;
            if (const auto it = d.world.edges.find (i > 0 ? edgeOf (cells[i - 1], c) : Edge { c, c }); it != d.world.edges.end() && it->second != w.net) ok = false;
        }
        if (ok) d.world.addPath (w.net, { w.a, w.b });
    }
    {   // loose ends off, until there are none
        std::set<std::pair<int, Pt>> ends; for (const auto& p : d.pins) for (const auto& q : p.second) ends.insert ({ p.first, q.at }); for (const auto& m : d.marks) { const auto& path = nets[(size_t) m.net].marks[(size_t) m.outward][(size_t) m.mark].path; ends.insert ({ m.net, path.empty() ? m.at : add (m.at, path.back()) }); }
        for (bool again = true; again;) { again = false; std::vector<Edge> off; for (const auto& [e, n] : d.world.edges) for (Pt c : { e.first, e.second }) if (const int k = d.world.mask (c, n); (k & (k - 1)) == 0 && ends.count ({ n, c }) == 0) { off.push_back (e); break; } for (const auto& e : off) { d.world.removeEdge (e); again = true; } }
    }
    std::vector<int> left; for (size_t i = 0; i < parts.size(); ++i) if (d.done.count ((int) i) == 0) left.push_back ((int) i);
    for (auto& [n, list] : d.pins) if (nets[(size_t) n].tagged) for (const auto& p : list)
    {
        const auto cells = d.connected (n, { p.at }); if (std::any_of (d.marks.begin(), d.marks.end(), [&, n = n] (const Marked& m) { return m.net == n && cells.count (m.at) != 0; })) continue;
        if (auto found = d.chooseMark (n, p.at, p.outward, {})) { d.keep (found->second); d.marks.push_back ({ n, p.at, dirIndex (p.outward), found->first }); } else
        {   // or off its wire, wherever that has a free side
            int join = 0; for (int k = 1; k <= 6 && join == 0; ++k) { const Pt c = add (p.at, times (p.outward, k)); const auto pin = d.world.pins.find (c); if (d.world.mask (c, n) != 0 || (pin != d.world.pins.end() && pin->second == n)) join = k; else if (pin != d.world.pins.end() || d.world.hasWire (c) || d.world.blocked.count (times (c, 2)) != 0) break; }
            if (join > 0 && cells.count (add (p.at, times (p.outward, join))) == 0) { d.world.addPath (n, { p.at, add (p.at, times (p.outward, join)) }); continue; }      // or straight on to the same rail, just ahead
            std::vector<Lead> spots { { p.at, p.outward } }; for (Pt c : cells) if (d.world.pins.count (c) == 0) { const int m = d.world.mask (c, n); for (int k = 0; k < 4; ++k) if ((m & (1 << k)) == 0) spots.push_back ({ c, Dirs[(size_t) k] }); }
            bool put = false; for (const auto& s : spots) if (auto e = d.chooseMark (n, s.at, s.outward, {})) { d.keep (e->second); d.marks.push_back ({ n, s.at, dirIndex (s.outward), e->first }); put = true; break; } if (! put) d.squeeze (n, spots);
        }
    }
    for (auto& p : d.pins) d.regroup (p.first); if (! left.empty()) d.grow (left, ! kept.parts.empty()); d.complete (70, only); d.spoken.clear(); d.nameGroups(); tight = d.tight; return d.drawing();
}
Drawing settle (const std::vector<Part>& parts, const std::vector<Net>& nets, const Drawing& kept, const std::set<int>* only)
{
    std::vector<Pt> tight; Drawing best = settleOnce (parts, nets, kept, only, tight); if (only != nullptr) return best;
    // a sign lies on a part: up with the wires around it, a little further each time, and lay them once more
    size_t least = tight.size(); auto spots = tight; Drawing less = kept; for (int reach : { 4, 12 })
    {
        if (least == 0) break; const auto close = [&] (Pt a, Pt b) { return std::any_of (spots.begin(), spots.end(), [&] (Pt p) { return p.x >= std::min (a.x, b.x) - reach && p.x <= std::max (a.x, b.x) + reach && p.y >= std::min (a.y, b.y) - reach && p.y <= std::max (a.y, b.y) + reach; }); };
        less.wires.erase (std::remove_if (less.wires.begin(), less.wires.end(), [&] (const Wire& w) { return close (w.a, w.b); }), less.wires.end()); less.marks.erase (std::remove_if (less.marks.begin(), less.marks.end(), [&] (const Marked& m) { return close (m.at, m.at); }), less.marks.end());
        auto next = settleOnce (parts, nets, less, nullptr, tight); if (tight.size() < least) { least = tight.size(); best = std::move (next); } spots.insert (spots.end(), tight.begin(), tight.end());
    }
    return best;
}

int cramped (const std::vector<Part>& parts, const std::vector<Net>& nets, const Drawing& d, Pt& away, int* under)
{
    const auto pins = pinsOf (parts, d); for (const auto& m : d.marks)
    {
        const auto& of = nets[(size_t) m.net].marks[(size_t) m.outward]; if ((size_t) m.mark >= of.size()) continue; bool lies = false; int covered = -1;
        for (const auto& r : of[(size_t) m.mark].solids) for (const auto& p : d.parts) for (const auto& o : parts[(size_t) p.part].shapes[(size_t) p.shape].solids) if (r.shift (m.at).overlaps (o.shift (p.at))) { lies = true; covered = p.part; }
        const auto it = pins.find (m.net); if (! lies || it == pins.end()) continue; int best = -1, least = INT_MAX; for (const auto& [at, part, pin] : it->second) if (const int far = std::abs (at.x - m.at.x) + std::abs (at.y - m.at.y); far < least) { least = far; best = part; } if (best >= 0) { away = back (Dirs[(size_t) m.outward]); if (under != nullptr) *under = covered; return best; }
    }
    return -1;
}

void unhook (Drawing& d, const std::vector<Part>& parts, const std::vector<Net>& nets, int part)
{
    const auto* p = d.find (part); if (p == nullptr) return; World w; for (const auto& x : d.wires) w.addPath (x.net, { x.a, x.b }); const auto& of = parts[(size_t) part]; std::set<std::pair<int, Pt>> pinAt; for (const auto& [n, list] : pinsOf (parts, d)) for (const auto& q : list) pinAt.insert ({ n, std::get<0> (q) });
    for (size_t i = 0; i < of.nets.size(); ++i)
    {
        const int n = of.nets[i]; if (n < 0) continue; const Pt from = add (p->at, of.shapes[(size_t) p->shape].pins[i].at);
        if (nets[(size_t) n].tagged)      // with its symbol
        {
            std::set<Pt> seen { from }; std::vector<Pt> open { from }; std::vector<Edge> off; while (! open.empty()) { const Pt at = open.back(); open.pop_back(); const int m = w.mask (at, n); for (int k = 0; k < 4; ++k) if ((m & (1 << k)) != 0) { const Pt next = add (at, Dirs[(size_t) k]); off.push_back (edgeOf (at, next)); if (seen.insert (next).second) open.push_back (next); } }
            for (const auto& e : off) w.removeEdge (e); d.marks.erase (std::remove_if (d.marks.begin(), d.marks.end(), [&] (const Marked& m) { return m.net == n && seen.count (m.at) != 0; }), d.marks.end()); continue;
        }
        for (int k = 0; k < 4; ++k) if ((w.mask (from, n) & (1 << k)) != 0)
        {
            Pt at = from; int dir = k; for (;;) { const Pt next = add (at, Dirs[(size_t) dir]); w.removeEdge (edgeOf (at, next)); at = next; const int m = w.mask (at, n); if (m == 0 || (m & (m - 1)) != 0 || pinAt.count ({ n, at }) != 0) break; dir = m == 1 ? 0 : m == 2 ? 1 : m == 4 ? 2 : 3; }
        }
    }
    d.wires.clear(); for (const auto& [e, n] : w.edges) d.wires.push_back ({ n, e.first, e.second });
}

Pt room (const std::vector<Part>& parts, const std::vector<Net>& nets, const Drawing& others, int part, int shape, Pt wanted)
{
    Island d (parts, nets, {}); for (const auto& p : others.parts) if (p.part != part) d.force (p.part, p.shape, p.at, false); const auto& s = parts[(size_t) part].shapes[(size_t) shape]; std::vector<Rect> signs; for (const auto& m : others.marks) { const auto& of = nets[(size_t) m.net].marks[(size_t) m.outward]; if ((size_t) m.mark < of.size()) for (const auto& r : of[(size_t) m.mark].solids) signs.push_back (r.shift (m.at)); }
    const auto fits = [&] (Pt at) { for (const auto& r : s.solids) { const auto o = r.shift (at); if (! d.world.solidFits (o, -1)) return false; for (const auto& g : signs) if (o.overlaps (g)) return false; } for (const auto& q : s.pins) if (d.world.blocked.count (times (add (at, q.at), 2)) != 0 || d.world.pins.count (add (at, q.at)) != 0) return false; return true; };
    // and close by, rather a place where every pin has a way out: this part's own, and those of the parts around it
    const auto& own = parts[(size_t) part].nets; const auto open = [&] (Pt at)
    {
        Extra body; for (const auto& r : s.solids) body.solids.push_back (r.shift (at)); for (const auto& g : signs) body.solids.push_back (g); for (size_t i = 0; i < s.pins.size(); ++i) body.pins.push_back ({ add (at, s.pins[i].at), own[i] < 0 ? kNobody : own[i] });
        for (size_t i = 0; i < s.pins.size(); ++i)
        {
            const Pt from = add (at, s.pins[i].at), o = s.pins[i].outward; if (own[i] >= 0 && nets[(size_t) own[i]].tagged && ! d.chooseMark (own[i], from, o, body)) return false;
            for (int k = 1; k <= 2; ++k) { const Pt c = add (from, times (o, k)); if (const auto it = d.world.pins.find (c); it != d.world.pins.end()) { if (it->second != own[i]) return false; break; } if (d.world.blocked.count (times (c, 2)) != 0) return false; }
        }
        for (const auto& [n, list] : d.pins) for (const auto& q : list) for (int k = 1; k <= 2; ++k)
        {
            const Pt c = add (q.at, times (q.outward, k)); bool met = false; for (const auto& [mine, net] : body.pins) if (mine == c) { if (net != n) return false; met = true; } if (met) break;
            for (size_t i = 0; i < s.solids.size(); ++i) if (body.solids[i].holds (times (c, 2))) return false;
        }
        return true;
    };
    d.world.reserved.clear(); for (int pass = 0; pass < 2; ++pass) for (int far = 0; far < (pass == 0 ? 10 : 60); ++far) { std::optional<Pt> best; int least = INT_MAX; for (int x = -far; x <= far; ++x) for (int y : { far - std::abs (x), std::abs (x) - far }) { const Pt at { wanted.x + x, wanted.y + y }; if (const int longer = std::max (std::abs (x), std::abs (y)); longer < least && fits (at) && (pass == 1 || open (at))) { least = longer; best = at; } } if (best) return *best; } return wanted;
}

std::vector<std::vector<std::pair<int, int>>> groups (const std::vector<Part>& parts, const Drawing& d, int net)
{
    World w; for (const auto& x : d.wires) if (x.net == net) w.addPath (net, { x.a, x.b }); auto all = pinsOf (parts, d); auto& list = all[net]; std::vector<std::vector<std::pair<int, int>>> out; std::set<std::pair<int, int>> done;
    for (const auto& [at, part, pin] : list)
    {
        if (done.count ({ part, pin }) != 0) continue; std::set<Pt> seen { at }; std::vector<Pt> open { at }; while (! open.empty()) { const Pt c = open.back(); open.pop_back(); const int m = w.mask (c, net); for (int k = 0; k < 4; ++k) if ((m & (1 << k)) != 0) if (const Pt n = add (c, Dirs[(size_t) k]); seen.insert (n).second) open.push_back (n); }
        out.emplace_back(); for (const auto& [at2, part2, pin2] : list) if (seen.count (at2) != 0 && done.insert ({ part2, pin2 }).second) out.back().push_back ({ part2, pin2 });
    }
    return out;
}

Cut cut (const std::vector<Part>& parts, const Drawing& d, int wire)
{
    Cut c; if (wire < 0 || (size_t) wire >= d.wires.size()) return c; const auto gone = d.wires[(size_t) wire]; World w; for (size_t i = 0; i < d.wires.size(); ++i) if (i != (size_t) wire && d.wires[i].net == gone.net) w.addPath (gone.net, { d.wires[i].a, d.wires[i].b }); auto all = pinsOf (parts, d); const auto& list = all[gone.net];
    const auto side = [&] (Pt from, Side& s, Pt other) { std::set<Pt> seen { from }; std::vector<Pt> open { from }; while (! open.empty()) { const Pt at = open.back(); open.pop_back(); const int m = w.mask (at, gone.net); for (int k = 0; k < 4; ++k) if ((m & (1 << k)) != 0) if (const Pt n = add (at, Dirs[(size_t) k]); seen.insert (n).second) open.push_back (n); } for (const auto& [at, part, pin] : list) if (seen.count (at) != 0) s.pins.push_back ({ part, pin }); for (const auto& m : d.marks) s.marked = s.marked || (m.net == gone.net && seen.count (m.at) != 0); return seen.count (other) == 0; };
    c.apart = side (gone.a, c.a, gone.b); side (gone.b, c.b, gone.a); return c;
}
} // namespace tidy
