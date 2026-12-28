// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// What comes after the circuits: a chorus of two bucket brigades, an echo and a room. Ordinary sound code, not solved circuits.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace db
{
struct Delay
{
    std::vector<float> d; int at = 0, mask = 0;
    void size (int least) { int n = 1; while (n < least + 4) n <<= 1; d.assign ((size_t) n, 0.f); mask = n - 1; at = 0; }
    void put (float x) { d[(size_t) at] = x; at = (at + 1) & mask; }
    float get (int back) const { return d[(size_t) ((at - back) & mask)]; }                 // 1 = the last one put in
    float get (float back) const { const int i = (int) back; const float f = back - (float) i; const float a = get (i - 1 < 1 ? 1 : i - 1), b = get (i < 1 ? 1 : i), c = get (i + 1), e = get (i + 2); return b + 0.5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - e + f * (3 * (b - c) + e - a))); }
};

class Space
{
public:
    void prepare (double rate)
    {
        sr = (float) rate; for (auto& x : bbd) x.size ((int) (0.03 * rate)); for (auto& x : echo) x.size ((int) (3.2 * rate)); static constexpr double ms[8] { 31.7, 37.1, 41.9, 47.3, 53.9, 61.1, 68.3, 73.7 }, ap[4] { 4.77, 3.59, 12.73, 9.31 };
        for (int i = 0; i < 8; ++i) { len[(size_t) i] = (int) (ms[i] * 0.001 * rate); line[(size_t) i].size (len[(size_t) i] + 64); low[(size_t) i] = 0; }
        for (int i = 0; i < 4; ++i) for (int s = 0; s < 2; ++s) { diffLen[s][i] = (int) (ap[i] * (s ? 1.07 : 1) * 0.001 * rate); diff[s][i].size (diffLen[s][i]); }
        for (auto& x : lp) x = 0; for (auto& x : hp) x = 0; for (auto& x : el) x = 0; for (auto& x : eh) x = 0; turn = 0; eTime = 0; cAmt = eAmt = rAmt = 0; backNow = -1;
    }
    void run (float* L, float* R, int n, float chorus, float echoMix, float echoSeconds, float back, float room, float seconds)
    {
        const float want = std::clamp (echoSeconds, 0.02f, 3.f) * sr; if (eTime <= 0) eTime = want; const bool roomOn = room > 0.0005f || rAmt > 0.0005f, echoOn = echoMix > 0.0005f || eAmt > 0.0005f, chorusOn = chorus > 0.0005f || cAmt > 0.0005f;
        std::array<float, 8> g; for (size_t i = 0; i < 8; ++i) g[i] = std::pow (10.f, -3.f * (float) len[i] / sr / std::max (0.1f, seconds)); const float damp = std::exp (-6.2831853f * 5200.f / sr), ease = 1 - std::exp (-1.f / (0.02f * sr)), slide = 1 - std::exp (-1.f / (0.12f * sr)), cl = 1 - std::exp (-6.2831853f * 7000.f / sr), tl = 1 - std::exp (-6.2831853f * 3600.f / sr), th = 1 - std::exp (-6.2831853f * 90.f / sr), rh = 1 - std::exp (-6.2831853f * 180.f / sr); if (backNow < 0) { backNow = back; gNow = g; }
        for (int i = 0; i < n; ++i)
        {
            cAmt += (chorus - cAmt) * ease; eAmt += (echoMix - eAmt) * ease; rAmt += (room - rAmt) * ease; backNow += (back - backNow) * ease; for (size_t k = 0; k < 8; ++k) gNow[k] += (g[k] - gNow[k]) * ease; float l = L[i], r = R[i];      // a room that changes its size does it in a few hundredths of a second
            if (chorusOn)
            {
                turn += 0.62f / sr; if (turn >= 1) turn -= 1; const float tri = 1 - 4 * std::abs (turn - 0.5f), mono = 0.5f * (l + r); bbd[0].put (l * 0.6f + mono * 0.4f); bbd[1].put (r * 0.6f + mono * 0.4f);
                float a = bbd[0].get ((0.0042f + 0.0019f * tri) * sr), b = bbd[1].get ((0.0042f - 0.0019f * tri) * sr); lp[0] += cl * (a - lp[0]); lp[1] += cl * (b - lp[1]); lp[2] += cl * (lp[0] - lp[2]); lp[3] += cl * (lp[1] - lp[3]);
                const float w = cAmt * 0.9f, k = 1 / std::sqrt (1 + w * w); l = (l + w * lp[2]) * k; r = (r + w * lp[3]) * k;
            }
            if (echoOn)
            {
                eTime += (want - eTime) * slide; const float a = echo[0].get (eTime), b = echo[1].get (eTime * 1.0f); el[0] += tl * (a - el[0]); el[1] += tl * (b - el[1]); eh[0] += th * (el[0] - eh[0]); eh[1] += th * (el[1] - eh[1]); const float x = el[0] - eh[0], y = el[1] - eh[1];
                echo[0].put (soft (0.5f * (l + r) + backNow * y)); echo[1].put (soft (backNow * x)); l += eAmt * x; r += eAmt * y;      // from side to side
            }
            if (roomOn)
            {
                float x[2] { l, r }; for (int s = 0; s < 2; ++s) { hp[s] += rh * (x[s] - hp[s]); x[s] -= hp[s]; for (int k = 0; k < 4; ++k) { auto& d = diff[s][k]; const float z = d.get (diffLen[s][k]), y = z - 0.62f * x[s]; d.put (x[s] + 0.62f * y); x[s] = y; } }
                std::array<float, 8> v; for (size_t k = 0; k < 8; ++k) { const float z = line[k].get (len[k]); low[k] = z + damp * (low[k] - z); v[k] = low[k] * gNow[k]; }
                const float wl = (v[0] - v[2] + v[4] - v[6]) * 0.5f, wr = (v[1] - v[3] + v[5] - v[7]) * 0.5f;
                for (size_t h = 1; h < 8; h <<= 1) for (size_t a = 0; a < 8; a += h << 1) for (size_t k = a; k < a + h; ++k) { const float p = v[k], q = v[k + h]; v[k] = p + q; v[k + h] = p - q; }
                for (size_t k = 0; k < 8; ++k) line[k].put (v[k] * 0.35355339f + x[k & 1] * 0.5f); l += rAmt * wl; r += rAmt * wr;
            }
            L[i] = l; R[i] = r;
        }
    }

private:
    static float soft (float x) { return x > 1.5f ? 1.f : x < -1.5f ? -1.f : x - x * x * x * 0.148148f; }
    float sr = 48000, turn = 0, eTime = 0, cAmt = 0, eAmt = 0, rAmt = 0, backNow = -1; std::array<float, 8> gNow {}; std::array<Delay, 2> bbd, echo; std::array<Delay, 8> line; Delay diff[2][4]; int diffLen[2][4] {}; std::array<int, 8> len {}; std::array<float, 8> low {}; std::array<float, 4> lp {}; std::array<float, 2> hp {}, el {}, eh {};
};
} // namespace db
