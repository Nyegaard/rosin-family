// SPDX-License-Identifier: GPL-3.0-or-later
// The shapes of parts. Builder and the first dozen of them after Kelvin's crates/render/src/model3d/synth (mesh, axial, radial, transistors,
// leaded, bands, palette), rewritten from Rust; see Shapes.h
#include "Shapes.h"
#include <cstdint>
#include <unordered_map>

namespace solid
{
namespace
{
constexpr float kTurn = 6.2831853f, kHalf = 3.14159265f;
Finish plain (unsigned rgb, float rough) { return { ink (rgb), 0, rough, 1 }; }
Finish metal (unsigned rgb, float rough) { return { ink (rgb), 1, rough, 1 }; }
Finish glass (unsigned rgb, float rough, float solid) { return { ink (rgb), 0, rough, solid }; }
// Kelvin's palette, the part of it that is used here
const Finish epoxy = plain (0x1e1e20, 0.55f), dimple = plain (0x48484c, 0.40f), tin = metal (0xceCEc8, 0.34f), copper = metal (0xc68058, 0.35f), aluminium = metal (0xd6d8dc, 0.28f), brass = metal (0xccac66, 0.33f), steel = metal (0xacacae, 0.32f), sleeveBlue = plain (0x1e2e70, 0.34f), sleeveStripe = plain (0xd0d2d6, 0.40f), rubber = plain (0x242222, 0.90f), carbon = plain (0xd0ae7e, 0.42f), disc = plain (0xcc7028, 0.45f), diode = plain (0x1c1c1e, 0.42f), ferrite = plain (0x3e3e42, 0.70f), cavity = plain (0x080809, 0.85f), ringBlack = plain (0x121212, 0.45f);
// and our own
const Finish film = plain (0xdf6a30, 0.36f), potted = plain (0x274a6b, 0.34f), bakelite = plain (0x1d1714, 0.38f), ceramic = plain (0xa89c86, 0.50f), mica = glass (0xb8ad8c, 0.35f, 0.50f), envelope = glass (0xdfe8ea, 0.04f, 0.10f), getter = metal (0xb9bcc0, 0.10f), plate = plain (0x34373a, 0.62f), nickel = metal (0xa8aaa6, 0.42f), ember = plain (0xff7a22, 0.6f), lens = glass (0xd02018, 0.08f, 0.72f), white = plain (0xffffff, 0.5f), yellow = plain (0xf0c21c, 0.38f), skin = plain (0xe0a184, 0.55f), nail = plain (0xf0c4b4, 0.18f);

float area (const Ring& r) { float s = 0; for (size_t i = 0; i < r.size(); ++i) { const auto &a = r[i], &b = r[(i + 1) % r.size()]; s += a[0] * b[1] - b[0] * a[1]; } return s * 0.5f; }
Ring leftwards (Ring r) { if (area (r) < 0) std::reverse (r.begin(), r.end()); return r; }
Ring moved (Ring r, P2 by) { for (auto& p : r) { p[0] += by[0]; p[1] += by[1]; } return r; }
P2 unit2 (P2 a) { const float l = std::max (1e-9f, std::hypot (a[0], a[1])); return { a[0] / l, a[1] / l }; }
}

// ------------------------------------------------------------------ building
std::vector<std::array<V3, 3>>& Builder::group (const Finish& f, Tint t) { for (auto& g : groups) if (g.finish == f && g.tint == t) return g.triangles; groups.push_back ({ f, t, {} }); return groups.back().triangles; }
void Builder::triangle (const Finish& f, Tint t, V3 a, V3 b, V3 c) { if (length (across (b - a, c - a)) > 1e-7f) group (f, t).push_back ({ a, b, c }); }
void Builder::quad (const Finish& f, Tint t, V3 a, V3 b, V3 c, V3 d) { triangle (f, t, a, b, c); triangle (f, t, a, c, d); }
void Builder::loft (const Finish& f, Tint t, const Stand& s, const std::vector<std::pair<Ring, float>>& rings, bool capLow, bool capHigh)
{
    const bool other = s.mirrored(); const auto put = [&] (V3 a, V3 b, V3 c) { if (other) triangle (f, t, s (a), s (c), s (b)); else triangle (f, t, s (a), s (b), s (c)); }; const auto up = [] (P2 p, float z) { return V3 { p[0], p[1], z }; };
    for (size_t r = 0; r + 1 < rings.size(); ++r) { const auto &[low, z0] = rings[r]; const auto &[high, z1] = rings[r + 1]; const size_t n = low.size(); for (size_t i = 0; i < n; ++i) { const size_t j = (i + 1) % n; const V3 a = up (low[i], z0), b = up (low[j], z0), c = up (high[j], z1), d = up (high[i], z1); put (a, b, c); put (a, c, d); } }
    const auto lid = [&] (const Ring& r, float z, bool top) { P2 m { 0, 0 }; for (const auto& p : r) { m[0] += p[0] / (float) r.size(); m[1] += p[1] / (float) r.size(); } for (size_t i = 0; i < r.size(); ++i) { const V3 a = up (r[i], z), b = up (r[(i + 1) % r.size()], z); if (top) put (up (m, z), a, b); else put (up (m, z), b, a); } };      // none of these rings has a hollow side
    if (capLow) lid (rings.front().first, rings.front().second, false); if (capHigh) lid (rings.back().first, rings.back().second, true);
}
void Builder::extrude (const Finish& f, Tint t, const Stand& s, const Ring& outline, float z0, float z1) { const auto r = leftwards (outline); loft (f, t, s, { { r, z0 }, { r, z1 } }, true, true); }
void Builder::box (const Finish& f, Tint t, const Stand& s, V3 a, V3 b) { extrude (f, t, s, { { a.x, a.y }, { b.x, a.y }, { b.x, b.y }, { a.x, b.y } }, a.z, b.z); }
void Builder::body (const Finish& f, Tint t, const Stand& s, P2 centre, P2 size, float z0, float z1, float corner, float bevel)
{
    bevel = std::max (0.f, std::min ({ bevel, (z1 - z0) * 0.45f, size[0] * 0.2f, size[1] * 0.2f })); corner = std::min ({ corner, size[0] * 0.45f, size[1] * 0.45f }); const auto ring = [&] (float in) { return moved (rounded (size[0] - 2 * in, size[1] - 2 * in, std::max (corner - in, corner * 0.3f), 5), centre); };
    if (bevel > 0) loft (f, t, s, { { ring (bevel), z0 }, { ring (0), z0 + bevel }, { ring (0), z1 - bevel }, { ring (bevel), z1 } }, true, true); else loft (f, t, s, { { ring (0), z0 }, { ring (0), z1 } }, true, true);
}
void Builder::revolve (const Finish& f, Tint t, const Stand& s, const std::vector<P2>& profile, int sides, bool closed)
{
    std::vector<std::pair<Ring, float>> rings; for (const auto& p : profile) rings.push_back ({ circle (std::max (0.f, p[0]), sides), p[1] }); loft (f, t, s, rings, closed && profile.front()[0] > 0, closed && profile.back()[0] > 0);
}
void Builder::shell (const Finish& f, Tint t, const Stand& s, float radius, float z0, float z1, float from, float to, int steps)
{
    const auto p = [&] (int i, float z) { const float a = from + (to - from) * (float) i / (float) steps; return s ({ std::cos (a) * radius, std::sin (a) * radius, z }); }; for (int i = 0; i < steps; ++i) quad (f, t, p (i, z0), p (i + 1, z0), p (i + 1, z1), p (i, z1));
}
void Builder::tube (const Finish& f, Tint t, const std::vector<V3>& path, float radius, int sides) { std::vector<Corner> c; solid::tube (c, path, radius, sides); for (size_t i = 0; i + 2 < c.size(); i += 3) triangle (f, t, c[i].at, c[i + 1].at, c[i + 2].at); }
void Builder::ribbon (const Finish& f, Tint t, const Stand& s, const std::vector<P2>& path, float thick, float wide)
{
    if (path.size() < 2) return; std::vector<P2> step; for (size_t i = 0; i + 1 < path.size(); ++i) step.push_back (unit2 ({ path[i + 1][0] - path[i][0], path[i + 1][1] - path[i][1] })); std::vector<std::array<P2, 2>> side;
    for (size_t i = 0; i < path.size(); ++i) { const P2 in = step[i == 0 ? 0 : i - 1], out = step[std::min (i, step.size() - 1)], w = unit2 ({ in[0] + out[0], in[1] + out[1] }); const float k = 0.5f * thick / std::max (0.5f, w[0] * in[0] + w[1] * in[1]); side.push_back ({ P2 { path[i][0] - w[1] * k, path[i][1] + w[0] * k }, P2 { path[i][0] + w[1] * k, path[i][1] - w[0] * k } }); }
    const bool other = s.mirrored(); const float a = -wide / 2, b = wide / 2; const auto up = [] (P2 p, float z) { return V3 { p[0], p[1], z }; }; const auto put = [&] (V3 p, V3 q, V3 r, V3 u) { if (other) quad (f, t, s (p), s (u), s (r), s (q)); else quad (f, t, s (p), s (q), s (r), s (u)); };
    for (size_t i = 0; i + 1 < side.size(); ++i) { const auto [l, r] = side[i]; const auto [l2, r2] = side[i + 1]; put (up (l, a), up (l2, a), up (l2, b), up (l, b)); put (up (r, b), up (r2, b), up (r2, a), up (r, a)); put (up (r, b), up (l, b), up (l2, b), up (r2, b)); put (up (l, a), up (r, a), up (r2, a), up (l2, a)); }
    { const auto [l, r] = side.front(); put (up (r, a), up (l, a), up (l, b), up (r, b)); } { const auto [l, r] = side.back(); put (up (l, a), up (r, a), up (r, b), up (l, b)); }
}
Shape Builder::done() const
{
    Shape s; s.low = { 1e9f, 1e9f, 1e9f }; s.high = -s.low;
    for (const auto& g : groups)
    {
        // corners that lie together share a direction, unless an edge runs between them
        const auto key = [] (V3 p) { const auto q = [] (float v) { return (std::uint64_t) ((std::int64_t) std::lround (v * 1e4f) + (1 << 20)) & 0x1fffff; }; return q (p.x) | (q (p.y) << 21) | (q (p.z) << 42); }; std::unordered_map<std::uint64_t, std::vector<V3>> touching; std::vector<V3> face;
        for (const auto& t : g.triangles) { face.push_back (across (t[1] - t[0], t[2] - t[0])); for (V3 p : t) touching[key (p)].push_back (face.back()); }
        Piece piece; piece.finish = g.finish; piece.tint = g.tint; for (size_t i = 0; i < g.triangles.size(); ++i) for (V3 p : g.triangles[i])
        {
            const V3 mine = unit (face[i]); V3 sum; for (V3 o : touching[key (p)]) if (dot (mine, unit (o)) >= 0.766f) sum += o; piece.corners.push_back ({ p, length (sum) > 0 ? unit (sum) : mine });
            s.low = { std::min (s.low.x, p.x), std::min (s.low.y, p.y), std::min (s.low.z, p.z) }; s.high = { std::max (s.high.x, p.x), std::max (s.high.y, p.y), std::max (s.high.z, p.z) };
        }
        if (! piece.corners.empty()) s.pieces.push_back (std::move (piece));
    }
    return s;
}

Ring circle (float radius, int sides) { Ring r; for (int i = 0; i < sides; ++i) { const float a = kTurn * (float) i / (float) sides; r.push_back ({ std::cos (a) * radius, std::sin (a) * radius }); } return r; }
Ring rounded (float wide, float tall, float radius, int steps)
{
    const float w = std::max (0.f, wide) / 2, h = std::max (0.f, tall) / 2; radius = std::clamp (radius, 0.f, std::min (w, h)); if (radius <= 1e-4f) steps = 0; const float at[4][3] { { w - radius, h - radius, 0 }, { -w + radius, h - radius, 1 }, { -w + radius, -h + radius, 2 }, { w - radius, -h + radius, 3 } };
    Ring r; for (const auto& c : at) for (int i = 0; i <= steps; ++i) { const float a = (c[2] + (steps > 0 ? (float) i / (float) steps : 0.f)) * kHalf / 2; r.push_back ({ c[0] + std::cos (a) * radius, c[1] + std::sin (a) * radius }); } return r;
}
void tube (std::vector<Corner>& out, const std::vector<V3>& path, float radius, int sides)
{
    if (path.size() < 2) return; const auto step = [&] (size_t i) { return unit (path[i + 1] - path[i]); }; std::vector<std::vector<Corner>> rings; V3 side; bool first = true;
    for (size_t i = 0; i < path.size(); ++i)
    {
        const V3 in = step (i == 0 ? 0 : i - 1), on = step (std::min (i, path.size() - 2)), t = unit (in + on); side = first ? unit (across (std::abs (t.z) < 0.9f ? V3 { 0, 0, 1 } : V3 { 1, 0, 0 }, t)) : unit (side - t * dot (side, t)); first = false; const V3 up = across (t, side);
        std::vector<Corner> r; for (int k = 0; k <= sides; ++k) { const float a = kTurn * (float) (k % sides) / (float) sides; const V3 n = side * std::cos (a) + up * std::sin (a); r.push_back ({ path[i] + n * radius, n }); } rings.push_back (std::move (r));
    }
    for (size_t i = 0; i + 1 < rings.size(); ++i) for (size_t k = 0; k < (size_t) sides; ++k) { const auto &a = rings[i][k], &b = rings[i][k + 1], &c = rings[i + 1][k + 1], &d = rings[i + 1][k]; for (const auto& q : { a, b, c, a, c, d }) out.push_back (q); }
    for (int e = 0; e < 2; ++e) { const auto& r = e == 0 ? rings.front() : rings.back(); const V3 n = e == 0 ? -step (0) : step (path.size() - 2), m = e == 0 ? path.front() : path.back(); for (size_t k = 0; k < (size_t) sides; ++k) { const V3 a = r[k].at, b = r[k + 1].at; for (V3 p : { m, e == 0 ? b : a, e == 0 ? a : b }) out.push_back ({ p, n }); } }
}
std::vector<V3> bent (const std::vector<V3>& c, float radius)
{
    if (c.size() < 3) return c; std::vector<V3> r { c.front() };
    for (size_t i = 1; i + 1 < c.size(); ++i) { const float a = length (c[i] - c[i - 1]), b = length (c[i + 1] - c[i]), k = std::min ({ radius, a * 0.48f, b * 0.48f }); if (k < 1e-3f) continue; const V3 p = c[i] + unit (c[i - 1] - c[i]) * k, q = c[i] + unit (c[i + 1] - c[i]) * k; for (int s = 0; s <= 5; ++s) { const float t = (float) s / 5; r.push_back (mix (mix (p, c[i], t), mix (c[i], q, t), t)); } }
    r.push_back (c.back()); return r;
}

// ------------------------------------------------------------------ colours that mean something
V3 band (int digit) { static const unsigned c[] { 0x121212, 0x70401c, 0xc8241e, 0xf07814, 0xf0d21e, 0x288c40, 0x2454be, 0x8238a6, 0x7c7c7c, 0xecece8 }; return ink (c[std::clamp (digit, 0, 9)]); }
std::array<V3, 4> bands (double ohms)
{
    const V3 gold = ink (0xc49e4c), silver = ink (0xc4c4c8); ohms = std::clamp (std::isfinite (ohms) ? ohms : 0.0, 0.1, 9.9e10); int e = (int) std::floor (std::log10 (ohms) + 1e-9) - 1; int two = (int) std::lround (ohms / std::pow (10.0, e)); if (two > 99) { two /= 10; ++e; } return { band (two / 10), band (two % 10), e == -1 ? gold : e < -1 ? silver : band (e), gold };
}

// ------------------------------------------------------------------ the parts
static void barrel (Builder& b, const Finish& f, Tint t, const Stand& s, float radius, float from, float to, int sides = 28) { const float round = std::min (radius * 0.18f, (to - from) * 0.2f); b.revolve (f, t, s, { { radius - round, from }, { radius, from + round }, { radius, to - round }, { radius - round, to } }, sides); }
static std::vector<P2> dome (float radius, float z, int steps) { std::vector<P2> p; for (int i = 1; i <= steps; ++i) { const float a = kHalf / 2 * (float) i / (float) steps; p.push_back ({ i == steps ? 0.f : radius * std::cos (a), z + radius * std::sin (a) }); } return p; }
static const Stand kLying = Stand::along ({}, { 1, 0, 0 });

static void resistor (Builder& b)
{
    const float l = 6.3f, r = 1.2f, h = l / 2; b.revolve (carbon, kSkin, kLying, { { r * 0.55f, -h }, { r * 0.92f, -h + 0.09f }, { r, -h + 0.28f }, { r, -h + l * 0.22f }, { r * 0.86f, -h + l * 0.28f }, { r * 0.86f, h - l * 0.28f }, { r, h - l * 0.22f }, { r, h - 0.28f }, { r * 0.92f, h - 0.09f }, { r * 0.55f, h } }, 28);
    const auto thick = [&] (float at) { const float end = h - std::abs (at); return end < l * 0.22f ? r : end < l * 0.28f ? r * (0.86f + 0.14f * (l * 0.28f - end) / (l * 0.06f)) : r * 0.86f; }; const float at[4] { -0.3f, -0.16f, -0.02f, 0.3f }, wide = l * 0.075f;
    for (int i = 0; i < 4; ++i) { const float c = at[i] * l; std::vector<P2> ring { { thick (c - wide / 2) - 0.05f, c - wide / 2 } }; for (int k = 0; k <= 3; ++k) { const float z = c - wide / 2 + wide * (float) k / 3; ring.push_back ({ thick (z) + 0.016f, z }); } ring.push_back ({ thick (c + wide / 2) - 0.05f, c + wide / 2 }); Finish f = ringBlack; if (i == 3) { f.metal = 1; f.rough = 0.4f; } b.revolve (f, (Tint) (kBand1 + i), kLying, ring, 28); }
}
static void electrolytic (Builder& b)      // lying down, the minus end on the right
{
    const float l = 6.4f, r = 1.45f, h = l / 2, groove = -h + l * 0.14f; b.revolve (sleeveBlue, kSkin, kLying, { { r - 0.18f, -h }, { r, -h + 0.2f }, { r, groove - 0.3f }, { r - 0.2f, groove }, { r, groove + 0.3f }, { r, h - 0.2f }, { r - 0.18f, h } }, 32);
    barrel (b, aluminium, kOwn, kLying, r - 0.3f, -h - 0.02f, -h + 0.05f); barrel (b, rubber, kOwn, kLying, r - 0.3f, h - 0.05f, h + 0.02f); barrel (b, sleeveStripe, kOwn, kLying, r + 0.014f, h - l * 0.22f, h - l * 0.1f, 32);
}
static void ceramicDisc (Builder& b)       // on its edge, like a coin that stands
{
    const float r = 1.95f, h = 0.75f; const Stand s { {}, { 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 } }; b.revolve (disc, kSkin, s, { { r * 0.7f, -h }, { r * 0.9f, -h * 0.82f }, { r, -h * 0.3f }, { r, h * 0.3f }, { r * 0.9f, h * 0.82f }, { r * 0.7f, h } }, 32);
}
static void coil (Builder& b)
{
    const float r = 2.5f, tall = 4.4f, flange = 0.8f; b.revolve (ferrite, kOwn, {}, { { r - 0.15f, -tall / 2 }, { r, -tall / 2 + 0.15f }, { r, -tall / 2 + flange } }, 32); b.revolve (ferrite, kOwn, {}, { { r, tall / 2 - flange }, { r, tall / 2 - 0.15f }, { r - 0.15f, tall / 2 } }, 32); b.revolve (ferrite, kOwn, {}, { { 0.7f, tall / 2 + 0.001f }, { 0.55f, tall / 2 + 0.02f } }, 20);
    std::vector<P2> turns; const int n = 9; for (int i = 0; i < n; ++i) for (int k = 0; k <= 3; ++k) { const float a = kHalf * (float) k / 3; turns.push_back ({ r * 0.84f + 0.15f * std::sin (a), -tall / 2 + flange + (tall - 2 * flange) * ((float) i + 0.5f - 0.5f * std::cos (a)) / (float) n }); } b.revolve (copper, kOwn, {}, turns, 32, false);
}
static void led (Builder& b)
{
    const float r = 1.75f, shoulder = 2.9f; Ring flange = circle (r + 0.3f, 36); for (auto& p : flange) p[0] = std::min (p[0], r + 0.04f); b.loft (lens, kSkin, {}, { { flange, 0.05f }, { flange, 0.75f } }, true, true); std::vector<P2> p { { r, 0.74f }, { r, shoulder } }; for (auto q : dome (r, shoulder, 9)) p.push_back (q); b.revolve (lens, kSkin, {}, p, 36);
    b.box (steel, kOwn, {}, { 0.12f, -0.2f, 0.9f }, { r * 0.6f, 0.2f, shoulder * 0.72f }); b.box (steel, kOwn, {}, { -r * 0.45f, -0.12f, 0.9f }, { -0.12f, 0.12f, shoulder * 0.8f }); b.revolve (white, kGlow, { { 0.32f, 0, shoulder * 0.72f } }, { { 0.42f, 0 }, { 0.30f, 0.22f } }, 14);
}
static void transistor (Builder& b)        // the flat side looks along y
{
    const float r = 2.4f, chord = 1.35f, start = std::asin (chord / r); Ring d; for (int i = 0; i <= 28; ++i) { const float a = kHalf - start + (kHalf + 2 * start) * (float) i / 28; d.push_back ({ std::cos (a) * r, std::sin (a) * r }); } const Ring in = [&] { Ring q = d; for (auto& p : q) { p[0] *= 0.94f; p[1] = std::min (p[1] * 0.94f, chord - 0.1f); } return q; }();
    b.loft (epoxy, kOwn, {}, { { leftwards (d), 0.f }, { leftwards (d), size::transistorTall - 0.14f }, { leftwards (in), size::transistorTall } }, true, true);
}
static void can (Builder& b, float r, float tall)
{
    b.revolve (aluminium, kSkin, {}, { { r + 0.35f, 0 }, { r + 0.35f, 0.32f }, { r + 0.05f, 0.42f }, { r, 0.6f }, { r, tall - 0.35f }, { r - 0.1f, tall - 0.1f }, { r - 0.35f, tall } }, 36); const Stand s = Stand::turned ({}, 0.785f); b.box (aluminium, kSkin, s, { r + 0.1f, -0.35f, 0.02f }, { r + 1.0f, 0.35f, 0.3f });
}
static void powerCan (Builder& b)          // the big flat one with two screw holes
{
    Ring diamond; const float far = 4.1f, r = 2.6f, small = 0.75f; for (int side = 0; side < 2; ++side) { const float w = side == 0 ? 0.f : kHalf; for (int i = 0; i <= 8; ++i) { const float a = w - 0.9f + 1.8f * (float) i / 8; diamond.push_back ({ std::cos (w) * far + small * std::cos (a), small * std::sin (a) }); } for (int i = 0; i <= 12; ++i) { const float a = w + 0.62f + (kHalf - 1.24f) * (float) i / 12; diamond.push_back ({ r * std::cos (a), r * std::sin (a) }); } }
    b.extrude (aluminium, kSkin, {}, diamond, 0, 0.6f); b.revolve (aluminium, kSkin, {}, { { 2.25f, 0.6f }, { 2.2f, 2.5f }, { 2.0f, 2.75f }, { 1.7f, 2.85f } }, 36); for (float x : { -far, far }) b.revolve (cavity, kOwn, { { x * 0.97f, 0, 0 } }, { { 0.36f, 0.6f }, { 0.36f, 0.612f } }, 16);
}
static void chip (Builder& b)              // on its back with its legs in the air. Along x: four on each side
{
    const float w = size::chipWide, l = size::chipLong, tall = size::chipTall; const Stand flat { {}, { 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 } }; b.body (epoxy, kOwn, flat, { 0, 0 }, { w, l }, 0, tall, 0.15f, 0.3f);
    b.revolve (dimple, kOwn, { { -l / 2 + 1.5f, 0, tall } }, { { 0.8f, 0 }, { 0.75f, 0.006f } }, 20); b.revolve (dimple, kOwn, { { l / 2 - 1.5f, 0, tall } }, { { 0.8f, 0 }, { 0.75f, 0.006f } }, 20);
    for (int side : { -1, 1 }) for (int i = 0; i < 4; ++i) { const float x = ((float) i - 1.5f) * 2.4f; const Stand s { { x, 0, 0 }, { 0, (float) side, 0 }, { 0, 0, 1 }, { (float) side, 0, 0 } }; const float mid = tall * 0.5f, reach = w / 2 + 0.75f; b.ribbon (tin, kOwn, s, { { w / 2 - 0.05f, mid }, { reach - 0.28f, mid }, { reach, mid + 0.32f }, { reach, mid + 1.3f } }, 0.26f, 1.3f); b.ribbon (tin, kOwn, s, { { reach, mid + 1.25f }, { reach + 0.1f, mid + 2.4f }, { reach + 0.35f, mid + 3.1f } }, 0.26f, 0.5f); }
}
static void valve (Builder& b, int kind)   // 0: the small one with nine pins. 1: the older one on a foot. 2: the big one, shaped like a bottle
{
    const float foot = kind == 0 ? 0.9f : kind == 1 ? 4.0f : 4.6f; const int round = 40;
    if (kind == 0) { b.revolve (ceramic, kOwn, {}, { { 3.3f, -1.0f }, { 3.5f, -0.8f }, { 3.5f, 0.1f }, { 3.3f, 0.3f }, { 2.6f, 0.3f }, { 2.5f, 0.1f } }, round); for (int i = 0; i < 9; ++i) { const float a = kTurn * ((float) i + 0.5f) / 10; b.tube (tin, kOwn, { { 1.75f * std::cos (a), 1.75f * std::sin (a), 0 }, { 1.75f * std::cos (a), 1.75f * std::sin (a), foot + 0.5f } }, 0.14f, 8); } }
    else { b.revolve (bakelite, kOwn, {}, { { 3.5f, -1.0f }, { 3.7f, -0.8f }, { 3.7f, 0.0f }, { 3.4f, 0.12f }, { 3.05f, 0.14f }, { 3.05f, 0.4f }, { 3.15f, 0.6f }, { 3.15f, foot - 0.7f }, { 3.0f, foot - 0.45f }, { 2.6f, foot - 0.4f } }, round); b.revolve (brass, kOwn, {}, { { 3.17f, 0.62f }, { 3.19f, 0.7f }, { 3.19f, 1.0f }, { 3.17f, 1.08f } }, round, false); }
    // the glass
    std::vector<P2> bulb; float top = 0, wide = 0; if (kind == 0) { wide = 2.95f; top = 12.2f; bulb = { { 1.2f, 0.5f }, { 2.3f, 0.55f }, { 2.8f, 0.8f }, { wide, 1.3f }, { wide, top - 1.7f }, { 2.85f, top - 1.2f }, { 2.5f, top - 0.7f }, { 1.8f, top - 0.3f }, { 0.9f, top - 0.12f }, { 0.55f, top + 0.1f }, { 0.4f, top + 0.7f }, { 0.16f, top + 1.15f }, { 0, top + 1.25f } }; }
    else if (kind == 1) { wide = 2.95f; top = 15.4f; bulb = { { 2.6f, foot - 0.6f }, { wide, foot - 0.2f }, { wide, top - 2.4f }, { 2.85f, top - 1.7f }, { 2.5f, top - 1.0f }, { 1.9f, top - 0.45f }, { 1.1f, top - 0.1f }, { 0, top } }; }
    else { wide = 3.9f; top = 18.4f; bulb = { { 2.6f, foot - 0.6f }, { 2.75f, foot }, { 3.0f, foot + 0.9f }, { 3.6f, foot + 2.2f }, { 3.88f, foot + 3.6f }, { wide, foot + 4.8f }, { 3.75f, foot + 6.2f }, { 3.3f, foot + 7.6f }, { 2.7f, foot + 8.8f }, { 2.45f, foot + 10.0f }, { 2.4f, top - 2.2f }, { 2.25f, top - 1.3f }, { 1.75f, top - 0.55f }, { 1.0f, top - 0.12f }, { 0, top } }; }
    b.revolve (envelope, kOwn, {}, bulb, round, false);
    // a mirror of barium inside the top: what is left of the air sticks to it
    { std::vector<P2> cap; const float from = top - (kind == 0 ? 1.55f : 2.6f); for (const auto& p : bulb) if (p[1] > from && p[1] <= top) cap.push_back ({ std::max (0.f, p[0] - 0.07f), p[1] - 0.04f }); if (cap.size() > 1) b.revolve (getter, kOwn, {}, cap, round, false); }
    // what is in there: two discs of mica, plates between them, and something hot in the middle of each
    const float low = foot + (kind == 0 ? 1.2f : 1.6f), high = top - (kind == 0 ? 2.6f : kind == 1 ? 3.6f : 5.0f), disc2 = kind == 2 ? 2.2f : 2.55f; for (float z : { low, high }) b.revolve (mica, kOwn, {}, { { disc2, z }, { disc2, z + 0.12f } }, 24);
    for (int i = 0; i < 4; ++i) { const float a = kTurn * ((float) i + 0.5f) / 4, r = disc2 * 0.86f; b.tube (nickel, kOwn, { { r * std::cos (a), r * std::sin (a), foot - 0.4f }, { r * std::cos (a), r * std::sin (a), high + 0.35f } }, 0.075f, 6); }
    const auto anode = [&] (float x, float w, float deep) { const float z0 = low + 0.55f, z1 = high - 0.45f, d = deep / 2; for (float s : { -1.f, 1.f }) { b.box (plate, kOwn, {}, { x - w / 2, s > 0 ? d - 0.1f : -d, z0 }, { x - w * 0.14f, s > 0 ? d : -d + 0.1f, z1 }); b.box (plate, kOwn, {}, { x + w * 0.14f, s > 0 ? d - 0.1f : -d, z0 }, { x + w / 2, s > 0 ? d : -d + 0.1f, z1 }); for (int k = 0; k < 4; ++k) { const float z = z0 + (z1 - z0) * (float) k / 3 - (k == 3 ? 0.35f : 0.f); b.box (plate, kOwn, {}, { x - w / 2, s > 0 ? d - 0.02f : -d - 0.10f, z }, { x + w / 2, s > 0 ? d + 0.10f : -d + 0.02f, z + 0.35f }); } } for (float s : { -1.f, 1.f }) b.box (plate, kOwn, {}, { x + s * w / 2 - 0.05f, -d, z0 }, { x + s * w / 2 + 0.05f, d, z1 }); b.tube (ember, kGlow, { { x, 0, low + 0.1f }, { x, 0, high + 0.45f } }, 0.20f, 10); b.tube (nickel, kOwn, { { x, d * 0.55f, low - 0.2f }, { x, d * 0.55f, high + 0.5f } }, 0.06f, 6); b.tube (nickel, kOwn, { { x, -d * 0.55f, low - 0.2f }, { x, -d * 0.55f, high + 0.5f } }, 0.06f, 6); };
    if (kind != 2) { anode (-1.12f, 1.8f, 2.0f); anode (1.12f, 1.8f, 2.0f); } else { const float z0 = low + 0.7f, z1 = high - 0.5f; for (float s : { -1.f, 1.f }) { b.box (plate, kOwn, {}, { -1.7f, s > 0 ? 0.62f : -0.72f, z0 }, { 1.7f, s > 0 ? 0.72f : -0.62f, z1 }); for (int k = 0; k < 5; ++k) { const float x = -1.5f + 0.75f * (float) k; b.box (plate, kOwn, {}, { x - 0.05f, s > 0 ? 0.7f : -0.95f, z0 + 0.3f }, { x + 0.05f, s > 0 ? 0.95f : -0.7f, z1 - 0.3f }); } } std::vector<V3> wire; for (int k = 0; k < 5; ++k) { const float x = -1.2f + 0.6f * (float) k; wire.push_back ({ x, 0, k % 2 ? high + 0.6f : low - 0.5f }); } b.tube (ember, kGlow, wire, 0.10f, 8); }
    b.tube (nickel, kOwn, { { 0, disc2 * 0.4f, high }, { 0, disc2 * 0.4f, high + 0.8f }, { 0, 0, high + 1.0f } }, 0.06f, 6);
}
static void module (Builder& b)            // something whole in a blue block
{
    b.body (potted, kSkin, {}, { 0, 0 }, { size::moduleWide, size::moduleDeep }, 0, size::moduleTall, 0.7f, 0.35f);
}
static void source (Builder& b) { const float r = 2.3f, h = size::sourceTall / 2; b.revolve (brass, kSkin, {}, { { r - 0.25f, -h }, { r, -h + 0.2f }, { r, h - 0.2f }, { r - 0.25f, h }, { r - 0.45f, h }, { r - 0.55f, h - 0.12f } }, 40); }
static void jack (Builder& b)
{
    const Ring six = circle (2.35f, 6); b.loft (steel, kOwn, {}, { { circle (2.7f, 36), 0.f }, { circle (2.7f, 36), 0.18f } }, false, true); b.loft (steel, kOwn, {}, { { six, 0.18f }, { six, 0.95f }, { circle (2.05f, 6), 1.15f } }, false, true);
    std::vector<P2> thread; for (int i = 0; i <= 10; ++i) { const float z = 1.1f + 0.26f * (float) i; thread.push_back ({ 1.62f, z }); thread.push_back ({ 1.52f, z + 0.13f }); } b.revolve (steel, kOwn, {}, thread, 32, false); b.revolve (steel, kOwn, {}, { { 1.7f, 3.7f }, { 1.9f, 3.85f }, { 1.9f, 5.1f }, { 1.78f, 5.25f }, { 1.45f, 5.25f } }, 36); b.revolve (white, kSkin, {}, { { 1.45f, 5.2f }, { 1.4f, 5.45f }, { 0.75f, 5.45f }, { 0.72f, 5.3f } }, 32, false); b.revolve (cavity, kOwn, {}, { { 0.74f, 5.28f }, { 0.70f, 5.30f } }, 20);
}
static void pot (Builder& b)               // a potentiometer with its shaft up: a can, and on it a dial from 0 to 10. y is away from you
{
    const float r = size::potWide, top = size::potTall; b.revolve (steel, kOwn, {}, { { r - 0.55f, -2.3f }, { r - 0.25f, -2.0f }, { r - 0.25f, top - 0.75f }, { r - 0.1f, top - 0.6f } }, 44); b.revolve (epoxy, kOwn, {}, { { r - 0.1f, top - 0.6f }, { r, top - 0.45f }, { r, top - 0.1f }, { r - 0.12f, top } }, 48);
    for (int i = 0; i <= 10; ++i) { const float a = 2.356f * ((float) i / 5 - 1); const bool big = i % 5 == 0; const V3 out { std::sin (a), std::cos (a), 0 }; b.box (white, kOwn, { out * (r - 0.62f) + V3 { 0, 0, top }, out, across ({ 0, 0, 1 }, out), { 0, 0, 1 } }, { big ? -0.34f : -0.2f, big ? -0.13f : -0.08f, -0.05f }, { 0.36f, big ? 0.13f : 0.08f, 0.02f }); }
}
static void cap (Builder& b)               // what the hand turns. It points along y, and stands on the dial
{
    const int teeth = 18; Ring low, high; for (int i = 0; i < teeth * 4; ++i) { const float a = kTurn * (float) i / (float) (teeth * 4), dip = (i & 3) < 2 ? 0.f : 0.13f; low.push_back ({ (1.92f - dip) * std::cos (a), (1.92f - dip) * std::sin (a) }); high.push_back ({ (1.78f - dip) * std::cos (a), (1.78f - dip) * std::sin (a) }); }
    b.revolve (bakelite, kOwn, {}, { { 2.02f, 0.05f }, { 2.08f, 0.12f }, { 2.08f, 0.45f }, { 1.95f, 0.55f } }, 40); b.loft (bakelite, kOwn, {}, { { low, 0.5f }, { high, 2.9f } }, false, true); b.revolve (aluminium, kOwn, {}, { { 1.42f, 2.86f }, { 1.42f, 2.96f }, { 1.34f, 3.0f } }, 36);
    b.box (white, kSkin, {}, { -0.2f, 0.25f, 2.9f }, { 0.2f, 1.62f, 3.08f }); b.box (white, kSkin, {}, { -0.17f, 1.55f, 0.6f }, { 0.17f, 1.98f, 3.08f }); b.box (white, kSkin, {}, { -0.17f, 1.8f, 0.3f }, { 0.17f, 2.12f, 0.62f });
}
static void probe (Builder& b)             // its point is at the origin, and it goes up from there
{
    b.revolve (steel, kOwn, {}, { { 0.03f, 0 }, { 0.13f, 0.5f }, { 0.19f, 1.6f }, { 0.22f, 3.6f } }, 16, false); b.revolve (yellow, kOwn, {}, { { 0.35f, 3.3f }, { 0.75f, 3.9f }, { 0.95f, 5.2f }, { 1.35f, 5.4f }, { 1.4f, 5.7f }, { 1.05f, 5.95f }, { 0.95f, 7 }, { 1.0f, 13 }, { 0.9f, 15.4f }, { 0.6f, 16 } }, 24); b.revolve (rubber, kOwn, {}, { { 0.55f, 15.8f }, { 0.5f, 18.5f }, { 0.36f, 19 } }, 16);
}

static void finger (Builder& b)            // a fingertip, pointing down at the origin
{
    std::vector<P2> p { { 0, 0 } }; for (int i = 1; i <= 9; ++i) { const float a = kHalf / 2 * (float) i / 9; p.push_back ({ 2.6f * std::sin (a), 2.6f - 2.6f * std::cos (a) }); } for (auto q : std::initializer_list<P2> { { 2.85f, 5.5f }, { 2.9f, 8 }, { 2.75f, 11 }, { 2.95f, 13.5f }, { 3.0f, 20 } }) p.push_back (q); b.revolve (skin, kSkin, {}, p, 28);
    const Stand s { { 0, -2.05f, 3.9f }, { 1, 0, 0 }, { 0, 0.12f, 0.993f }, { 0, -0.993f, 0.12f } }; b.body (nail, kOwn, s, { 0, 0 }, { 3.0f, 4.0f }, 0, 0.95f, 1.2f, 0.35f);
}

const Shape& shape (Kind k)
{
    static const auto all = []
    {
        std::array<Shape, kKinds> s; const auto make = [&] (Kind which, auto&& how) { Builder b; how (b); s[(size_t) which] = b.done(); };
        make (kResistor, resistor); make (kFilm, [] (Builder& b) { b.body (film, kSkin, {}, { 0, 0 }, { size::filmWide, size::filmDeep }, -size::filmTall * 0.35f, size::filmTall * 0.65f, 0.55f, 0.32f); }); make (kDisc, ceramicDisc); make (kElectrolytic, electrolytic); make (kCoil, coil);
        make (kGlassDiode, [] (Builder& b) { const float r = 0.95f, h = 2.0f; barrel (b, glass (0xd6602a, 0.10f, 0.62f), kSkin, kLying, r, -h, h); barrel (b, diode, kOwn, kLying, r * 0.42f, -h * 0.28f, h * 0.28f); barrel (b, copper, kOwn, kLying, r * 0.26f, -h + 0.02f, -h * 0.28f); barrel (b, copper, kOwn, kLying, r * 0.26f, h * 0.28f, h - 0.02f); barrel (b, ringBlack, kOwn, kLying, r + 0.014f, h - 4 * 0.30f, h - 4 * 0.14f); });
        make (kPlasticDiode, [] (Builder& b) { const float r = 1.0f, h = 2.1f; barrel (b, diode, kSkin, kLying, r, -h, h); barrel (b, sleeveStripe, kOwn, kLying, r + 0.014f, h - 4.2f * 0.28f, h - 4.2f * 0.14f); });
        make (kLed, led); make (kTransistor, transistor); make (kCan, [] (Builder& b) { can (b, 2.15f, size::canTall); }); make (kPowerCan, powerCan); make (kChip, chip); make (kNoval, [] (Builder& b) { valve (b, 0); }); make (kOctal, [] (Builder& b) { valve (b, 1); }); make (kBottle, [] (Builder& b) { valve (b, 2); }); make (kModule, module); make (kSource, source); make (kJack, jack); make (kPot, pot); make (kCap, cap);
        make (kSolder, [] (Builder& b) { std::vector<P2> p { { 0, -0.46f } }; for (int i = 1; i < 10; ++i) { const float a = kHalf * (float) i / 10; p.push_back ({ 0.60f * std::sin (a), -0.46f * std::cos (a) }); } p.push_back ({ 0, 0.46f }); b.revolve (tin, kSkin, {}, p, 18); });
        make (kBlob, [] (Builder& b) { b.revolve (tin, kSkin, {}, { { 1.25f, 0 }, { 1.0f, 0.10f }, { 0.72f, 0.32f }, { 0.46f, 0.72f }, { 0.30f, 1.1f }, { 0, 1.25f } }, 22); }); make (kHole, [] (Builder& b) { b.revolve (rubber, kSkin, {}, { { 0.95f, 0 }, { 0.92f, 0.3f }, { 0.75f, 0.45f }, { 0.55f, 0.4f }, { 0.45f, 0.2f } }, 22); }); make (kProbe, probe); make (kFinger, finger);
        const auto sheet = [&] (int around) { Shape q; Piece p; p.finish = white; p.tint = kSkin; const int n = around ? 12 : 1; const auto spot = [&] (int i, float t) { const float k = (float) i / (float) n; if (around == 2) { const float a = (k - 0.5f) * kWrapAngle; return Corner { { std::sin (a), 0.5f - t, std::cos (a) }, { std::sin (a), 0, std::cos (a) }, k, t }; } const float a = (0.5f - k) * kCurveAngle; return around == 0 ? Corner { { t - 0.5f, 0.5f - k, 0 }, { 0, 0, 1 }, t, k } : Corner { { t - 0.5f, std::sin (a), std::cos (a) }, { 0, std::sin (a), std::cos (a) }, t, k }; };
            for (int i = 0; i < n; ++i) for (const auto& [j, t] : std::initializer_list<std::pair<int, float>> { { 1, 0.f }, { 1, 1.f }, { 0, 1.f }, { 1, 0.f }, { 0, 1.f }, { 0, 0.f } }) p.corners.push_back (around == 2 ? spot (i + 1 - j, 1 - t) : spot (i + j, t)); q.low = { 1e9f, 1e9f, 1e9f }; q.high = -q.low; for (const auto& c : p.corners) { q.low = { std::min (q.low.x, c.at.x), std::min (q.low.y, c.at.y), std::min (q.low.z, c.at.z) }; q.high = { std::max (q.high.x, c.at.x), std::max (q.high.y, c.at.y), std::max (q.high.z, c.at.z) }; } q.pieces.push_back (std::move (p)); return q; }; s[kSheet] = sheet (0); s[kCurve] = sheet (1); s[kWrap] = sheet (2); return s;
    }(); return all[(size_t) k];
}
} // namespace solid
