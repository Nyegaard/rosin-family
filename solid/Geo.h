// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The little bit of space a picture with depth needs. From Hexwire
#include <algorithm>
#include <array>
#include <cmath>

namespace solid
{
struct V3
{
    float x = 0, y = 0, z = 0;
    V3 operator+ (V3 o) const { return { x + o.x, y + o.y, z + o.z }; } V3 operator- (V3 o) const { return { x - o.x, y - o.y, z - o.z }; } V3 operator* (float k) const { return { x * k, y * k, z * k }; } V3 operator* (V3 o) const { return { x * o.x, y * o.y, z * o.z }; }
    V3& operator+= (V3 o) { return *this = *this + o; } V3 operator-() const { return { -x, -y, -z }; } bool operator== (const V3&) const = default;
};
inline float dot (V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 across (V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float length (V3 a) { return std::sqrt (dot (a, a)); }
inline V3 unit (V3 a) { const float l = length (a); return l > 1e-9f ? a * (1 / l) : V3 { 0, 0, 1 }; }
inline V3 mix (V3 a, V3 b, float t) { return a + (b - a) * t; }
inline V3 ink (unsigned rgb) { const auto c = [&] (int s) { return std::pow ((float) ((rgb >> s) & 255) / 255.f, 2.2f); }; return { c (16), c (8), c (0) }; }      // a colour as light, the way the shaders count

struct M4      // columns first, as the graphics card likes it
{
    std::array<float, 16> m { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    float& at (int row, int col) { return m[(size_t) (col * 4 + row)]; } float at (int row, int col) const { return m[(size_t) (col * 4 + row)]; }
    M4 operator* (const M4& o) const { M4 r; for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) { float s = 0; for (int k = 0; k < 4; ++k) s += at (i, k) * o.at (k, j); r.at (i, j) = s; } return r; }
    std::array<float, 4> operator() (V3 p) const { std::array<float, 4> r {}; for (int i = 0; i < 4; ++i) r[(size_t) i] = at (i, 0) * p.x + at (i, 1) * p.y + at (i, 2) * p.z + at (i, 3); return r; }

    static M4 look (V3 eye, V3 to, V3 up)
    {
        const V3 f = unit (to - eye), s = unit (across (f, up)), u = across (s, f); M4 r; r.at (0, 0) = s.x; r.at (0, 1) = s.y; r.at (0, 2) = s.z; r.at (1, 0) = u.x; r.at (1, 1) = u.y; r.at (1, 2) = u.z; r.at (2, 0) = -f.x; r.at (2, 1) = -f.y; r.at (2, 2) = -f.z; r.at (0, 3) = -dot (s, eye); r.at (1, 3) = -dot (u, eye); r.at (2, 3) = dot (f, eye); return r;
    }
    static M4 lens (float tall, float aspect, float close, float far)     // tall: how high it sees at distance 1, from the middle
    {
        M4 r; r.m.fill (0); r.at (0, 0) = 1 / (tall * aspect); r.at (1, 1) = 1 / tall; r.at (2, 2) = -(far + close) / (far - close); r.at (2, 3) = -2 * far * close / (far - close); r.at (3, 2) = -1; return r;
    }
    static M4 flat (float wide, float tall, float close, float far) { M4 r; r.at (0, 0) = 1 / wide; r.at (1, 1) = 1 / tall; r.at (2, 2) = -2 / (far - close); r.at (2, 3) = -(far + close) / (far - close); return r; }
};
} // namespace solid
