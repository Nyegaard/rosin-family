// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Four circuits at once: every number in the solver is a V, one lane per voice. On a PC (and an Intel Mac) a V is one AVX2 register,
// on an Apple or other 64-bit ARM processor two NEON ones. Everything below the first page is written on top of these few.
#include <cmath>
#include <cstdint>

#if defined (__aarch64__)
 #define SPICE_NEON 1
 #include <arm_neon.h>
#else
 #include <immintrin.h>
#endif

#if defined (_MSC_VER) && ! defined (__clang__)
 #define SPICE_INLINE __forceinline
 #define SPICE_FLAT [[msvc::forceinline]]      // the same for a lambda
#else
 #define SPICE_INLINE inline __attribute__ ((always_inline))
 #define SPICE_FLAT __attribute__ ((always_inline))
#endif

namespace spice
{
#ifdef SPICE_NEON
struct V
{
    float64x2_t p, q;
    V() = default;
    V (float64x2_t x, float64x2_t y) : p (x), q (y) {}
    V (double x) : p (vdupq_n_f64 (x)), q (vdupq_n_f64 (x)) {}
    V (double a, double b, double c, double d) { const double t[4] { a, b, c, d }; p = vld1q_f64 (t); q = vld1q_f64 (t + 2); }
    double operator[] (int i) const { double t[4]; vst1q_f64 (t, p); vst1q_f64 (t + 2, q); return t[i]; }
    void set (int i, double x) { double t[4]; vst1q_f64 (t, p); vst1q_f64 (t + 2, q); t[i] = x; p = vld1q_f64 (t); q = vld1q_f64 (t + 2); }
};
namespace half
{
SPICE_INLINE float64x2_t asNumber (uint64x2_t x) { return vreinterpretq_f64_u64 (x); }
SPICE_INLINE uint64x2_t asBits (float64x2_t x) { return vreinterpretq_u64_f64 (x); }
}
SPICE_INLINE V operator+ (V a, V b) { return { vaddq_f64 (a.p, b.p), vaddq_f64 (a.q, b.q) }; }
SPICE_INLINE V operator- (V a, V b) { return { vsubq_f64 (a.p, b.p), vsubq_f64 (a.q, b.q) }; }
SPICE_INLINE V operator* (V a, V b) { return { vmulq_f64 (a.p, b.p), vmulq_f64 (a.q, b.q) }; }
SPICE_INLINE V operator/ (V a, V b) { return { vdivq_f64 (a.p, b.p), vdivq_f64 (a.q, b.q) }; }
SPICE_INLINE V operator- (V a) { return { vnegq_f64 (a.p), vnegq_f64 (a.q) }; }
SPICE_INLINE V fma (V a, V b, V c) { return { vfmaq_f64 (c.p, a.p, b.p), vfmaq_f64 (c.q, a.q, b.q) }; }      // a b + c
SPICE_INLINE V fnma (V a, V b, V c) { return { vfmsq_f64 (c.p, a.p, b.p), vfmsq_f64 (c.q, a.q, b.q) }; }     // c - a b
SPICE_INLINE V lt (V a, V b) { return { half::asNumber (vcltq_f64 (a.p, b.p)), half::asNumber (vcltq_f64 (a.q, b.q)) }; }
SPICE_INLINE V gt (V a, V b) { return { half::asNumber (vcgtq_f64 (a.p, b.p)), half::asNumber (vcgtq_f64 (a.q, b.q)) }; }
SPICE_INLINE V ge (V a, V b) { return { half::asNumber (vcgeq_f64 (a.p, b.p)), half::asNumber (vcgeq_f64 (a.q, b.q)) }; }
SPICE_INLINE V both (V a, V b) { return { half::asNumber (vandq_u64 (half::asBits (a.p), half::asBits (b.p))), half::asNumber (vandq_u64 (half::asBits (a.q), half::asBits (b.q))) }; }
SPICE_INLINE V sel (V mask, V yes, V no) { return { vbslq_f64 (half::asBits (mask.p), yes.p, no.p), vbslq_f64 (half::asBits (mask.q), yes.q, no.q) }; }
SPICE_INLINE int bits (V mask) { const auto x = vshrq_n_u64 (half::asBits (mask.p), 63), y = vshrq_n_u64 (half::asBits (mask.q), 63); return (int) (vgetq_lane_u64 (x, 0) | vgetq_lane_u64 (x, 1) << 1 | vgetq_lane_u64 (y, 0) << 2 | vgetq_lane_u64 (y, 1) << 3); }
SPICE_INLINE V vmin (V a, V b) { return sel (lt (a, b), a, b); }      // the second one if the first isn't a number, as on a PC: the limits in the solver count on it
SPICE_INLINE V vmax (V a, V b) { return sel (gt (a, b), a, b); }
SPICE_INLINE V vabs (V a) { return { vabsq_f64 (a.p), vabsq_f64 (a.q) }; }
SPICE_INLINE V vsqrt (V a) { return { vsqrtq_f64 (a.p), vsqrtq_f64 (a.q) }; }
SPICE_INLINE V vfloor (V a) { return { vrndmq_f64 (a.p), vrndmq_f64 (a.q) }; }
SPICE_INLINE void unpack (V a, double* t) { vst1q_f64 (t, a.p); vst1q_f64 (t + 2, a.q); }
SPICE_INLINE V only (int lane) { const std::uint64_t t[4] { lane == 0 ? ~0ull : 0, lane == 1 ? ~0ull : 0, lane == 2 ? ~0ull : 0, lane == 3 ? ~0ull : 0 }; return { half::asNumber (vld1q_u64 (t)), half::asNumber (vld1q_u64 (t + 2)) }; }      // a mask with one lane in it

struct Noise      // xorshift128+, four at a time
{
    uint64x2_t a[2], b[2];
    void seed (const std::uint64_t* x, const std::uint64_t* y) { for (int i = 0; i < 2; ++i) { a[i] = vld1q_u64 (x + 2 * i); b[i] = vld1q_u64 (y + 2 * i); } }
    SPICE_INLINE V next()      // from -1 to 1
    {
        float64x2_t out[2];
        for (int i = 0; i < 2; ++i) { uint64x2_t t = a[i]; const uint64x2_t u = b[i], r = vaddq_u64 (t, u); a[i] = u; t = veorq_u64 (t, vshlq_n_u64 (t, 23)); b[i] = veorq_u64 (veorq_u64 (t, u), veorq_u64 (vshrq_n_u64 (t, 18), vshrq_n_u64 (u, 5))); out[i] = half::asNumber (vorrq_u64 (vshrq_n_u64 (r, 12), vdupq_n_u64 (0x4000000000000000ull))); }
        return V (out[0], out[1]) - V (3.0);
    }
};
SPICE_INLINE float dot (const float* x, const float* y, int n) { float32x4_t s = vdupq_n_f32 (0), t = s; int k = 0; for (; k + 8 <= n; k += 8) { s = vfmaq_f32 (s, vld1q_f32 (x + k), vld1q_f32 (y + k)); t = vfmaq_f32 (t, vld1q_f32 (x + k + 4), vld1q_f32 (y + k + 4)); } float sum = vaddvq_f32 (vaddq_f32 (s, t)); for (; k < n; ++k) sum += x[k] * y[k]; return sum; }
inline void noTinyNumbers() { std::uint64_t r; __asm__ __volatile__ ("mrs %0, fpcr" : "=r" (r)); r |= 1ull << 24; __asm__ __volatile__ ("msr fpcr, %0" : : "r" (r)); }      // numbers too small to matter count as nothing: they are slow
SPICE_INLINE void breathe() { __asm__ __volatile__ ("yield"); }      // while waiting for another core
#else
struct V
{
    __m256d v;
    V() = default;
    V (__m256d x) : v (x) {}
    V (double x) : v (_mm256_set1_pd (x)) {}
    V (double a, double b, double c, double d) : v (_mm256_setr_pd (a, b, c, d)) {}
    double operator[] (int i) const { alignas (32) double t[4]; _mm256_store_pd (t, v); return t[i]; }
    void set (int i, double x) { alignas (32) double t[4]; _mm256_store_pd (t, v); t[i] = x; v = _mm256_load_pd (t); }
};
SPICE_INLINE V operator+ (V a, V b) { return _mm256_add_pd (a.v, b.v); }
SPICE_INLINE V operator- (V a, V b) { return _mm256_sub_pd (a.v, b.v); }
SPICE_INLINE V operator* (V a, V b) { return _mm256_mul_pd (a.v, b.v); }
SPICE_INLINE V operator/ (V a, V b) { return _mm256_div_pd (a.v, b.v); }
SPICE_INLINE V operator- (V a) { return _mm256_xor_pd (a.v, _mm256_set1_pd (-0.0)); }
SPICE_INLINE V fma (V a, V b, V c) { return _mm256_fmadd_pd (a.v, b.v, c.v); }      // a b + c
SPICE_INLINE V fnma (V a, V b, V c) { return _mm256_fnmadd_pd (a.v, b.v, c.v); }    // c - a b
SPICE_INLINE V lt (V a, V b) { return _mm256_cmp_pd (a.v, b.v, _CMP_LT_OQ); }
SPICE_INLINE V gt (V a, V b) { return _mm256_cmp_pd (a.v, b.v, _CMP_GT_OQ); }
SPICE_INLINE V ge (V a, V b) { return _mm256_cmp_pd (a.v, b.v, _CMP_GE_OQ); }
SPICE_INLINE V both (V a, V b) { return _mm256_and_pd (a.v, b.v); }
SPICE_INLINE V sel (V mask, V yes, V no) { return _mm256_blendv_pd (no.v, yes.v, mask.v); }
SPICE_INLINE int bits (V mask) { return _mm256_movemask_pd (mask.v); }
SPICE_INLINE V vmin (V a, V b) { return _mm256_min_pd (a.v, b.v); }
SPICE_INLINE V vmax (V a, V b) { return _mm256_max_pd (a.v, b.v); }
SPICE_INLINE V vabs (V a) { return _mm256_andnot_pd (_mm256_set1_pd (-0.0), a.v); }
SPICE_INLINE V vsqrt (V a) { return _mm256_sqrt_pd (a.v); }
SPICE_INLINE V vfloor (V a) { return _mm256_floor_pd (a.v); }
SPICE_INLINE void unpack (V a, double* t) { _mm256_store_pd (t, a.v); }
SPICE_INLINE V only (int lane) { return _mm256_castsi256_pd (_mm256_setr_epi64x (lane == 0 ? -1 : 0, lane == 1 ? -1 : 0, lane == 2 ? -1 : 0, lane == 3 ? -1 : 0)); }      // a mask with one lane in it

struct Noise      // xorshift128+, four at a time
{
    __m256i a, b;
    void seed (const std::uint64_t* x, const std::uint64_t* y) { a = _mm256_loadu_si256 ((const __m256i*) x); b = _mm256_loadu_si256 ((const __m256i*) y); }
    SPICE_INLINE V next()      // from -1 to 1
    {
        __m256i t = a; const __m256i u = b, r = _mm256_add_epi64 (t, u); a = u; t = _mm256_xor_si256 (t, _mm256_slli_epi64 (t, 23)); b = _mm256_xor_si256 (_mm256_xor_si256 (t, u), _mm256_xor_si256 (_mm256_srli_epi64 (t, 18), _mm256_srli_epi64 (u, 5)));
        return V (_mm256_castsi256_pd (_mm256_or_si256 (_mm256_srli_epi64 (r, 12), _mm256_set1_epi64x (0x4000000000000000LL)))) - V (3.0);
    }
};
SPICE_INLINE float dot (const float* x, const float* y, int n) { __m256 s = _mm256_setzero_ps(); int k = 0; for (; k + 8 <= n; k += 8) s = _mm256_fmadd_ps (_mm256_loadu_ps (x + k), _mm256_loadu_ps (y + k), s); alignas (32) float t[8]; _mm256_store_ps (t, s); float sum = t[0] + t[1] + t[2] + t[3] + t[4] + t[5] + t[6] + t[7]; for (; k < n; ++k) sum += x[k] * y[k]; return sum; }
inline void noTinyNumbers() { _mm_setcsr (_mm_getcsr() | 0x8040); }      // numbers too small to matter count as nothing: they are slow
SPICE_INLINE void breathe() { _mm_pause(); }      // while waiting for another core
#endif

SPICE_INLINE V& operator+= (V& a, V b) { a = a + b; return a; }
SPICE_INLINE V& operator-= (V& a, V b) { a = a - b; return a; }
SPICE_INLINE V& operator*= (V& a, V b) { a = a * b; return a; }

SPICE_INLINE V clampv (V x, V lo, V hi) { return vmin (vmax (x, lo), hi); }
SPICE_INLINE double sum (V a) { alignas (32) double t[4]; unpack (a, t); return t[0] + t[1] + t[2] + t[3]; }
SPICE_INLINE double largest (V a) { alignas (32) double t[4]; unpack (a, t); return std::fmax (std::fmax (t[0], t[1]), std::fmax (t[2], t[3])); }

// Two of them side by side. A long sum on one V leaves the processor waiting for each answer; two parts at once fill the gaps
struct Twin
{
    V a, b;
    Twin() = default;
    Twin (V x) : a (x), b (x) {}
    Twin (double x) : a (x), b (x) {}
    Twin (V x, V y) : a (x), b (y) {}
};
SPICE_INLINE Twin operator+ (Twin x, Twin y) { return { x.a + y.a, x.b + y.b }; }
SPICE_INLINE Twin operator- (Twin x, Twin y) { return { x.a - y.a, x.b - y.b }; }
SPICE_INLINE Twin operator* (Twin x, Twin y) { return { x.a * y.a, x.b * y.b }; }
SPICE_INLINE Twin operator/ (Twin x, Twin y) { return { x.a / y.a, x.b / y.b }; }
SPICE_INLINE Twin operator- (Twin x) { return { -x.a, -x.b }; }
SPICE_INLINE Twin& operator+= (Twin& x, Twin y) { x = x + y; return x; }
SPICE_INLINE Twin& operator-= (Twin& x, Twin y) { x = x - y; return x; }
SPICE_INLINE Twin fma (Twin x, Twin y, Twin z) { return { fma (x.a, y.a, z.a), fma (x.b, y.b, z.b) }; }
SPICE_INLINE Twin fnma (Twin x, Twin y, Twin z) { return { fnma (x.a, y.a, z.a), fnma (x.b, y.b, z.b) }; }
SPICE_INLINE Twin lt (Twin x, Twin y) { return { lt (x.a, y.a), lt (x.b, y.b) }; }
SPICE_INLINE Twin gt (Twin x, Twin y) { return { gt (x.a, y.a), gt (x.b, y.b) }; }
SPICE_INLINE Twin sel (Twin m, Twin x, Twin y) { return { sel (m.a, x.a, y.a), sel (m.b, x.b, y.b) }; }
SPICE_INLINE int bits (Twin m) { return bits (m.a) | bits (m.b) << 4; }
SPICE_INLINE Twin vmin (Twin x, Twin y) { return { vmin (x.a, y.a), vmin (x.b, y.b) }; }
SPICE_INLINE Twin vmax (Twin x, Twin y) { return { vmax (x.a, y.a), vmax (x.b, y.b) }; }
SPICE_INLINE Twin vabs (Twin x) { return { vabs (x.a), vabs (x.b) }; }
SPICE_INLINE Twin vsqrt (Twin x) { return { vsqrt (x.a), vsqrt (x.b) }; }
SPICE_INLINE Twin clampv (Twin x, Twin lo, Twin hi) { return vmin (vmax (x, lo), hi); }
template <class T> T from (const V& x, const V& y);
template <> SPICE_INLINE V from<V> (const V& x, const V&) { return x; }
template <> SPICE_INLINE Twin from<Twin> (const V& x, const V& y) { return { x, y }; }

namespace bitwise
{
#ifdef SPICE_NEON
SPICE_INLINE V whole (V x) { return { vrndnq_f64 (x.p), vrndnq_f64 (x.q) }; }
SPICE_INLINE float64x2_t twice (float64x2_t p, float64x2_t k) { const auto n = half::asBits (vaddq_f64 (k, vdupq_n_f64 (6755399441055744.0))); return half::asNumber (vaddq_u64 (half::asBits (p), vshlq_n_u64 (n, 52))); }
SPICE_INLINE V twice (V p, V k) { return { twice (p.p, k.p), twice (p.q, k.q) }; }      // p doubled k times
SPICE_INLINE float64x2_t power (float64x2_t x) { return half::asNumber (vorrq_u64 (vshrq_n_u64 (half::asBits (x), 52), half::asBits (vdupq_n_f64 (4503599627370496.0)))); }
SPICE_INLINE V power (V x) { return V (power (x.p), power (x.q)) - V (4503599627370496.0 + 1023.0); }
SPICE_INLINE float64x2_t rest (float64x2_t x) { return half::asNumber (vorrq_u64 (vandq_u64 (half::asBits (x), vdupq_n_u64 (0x000fffffffffffffull)), half::asBits (vdupq_n_f64 (1.0)))); }
SPICE_INLINE V rest (V x) { return { rest (x.p), rest (x.q) }; }
#else
SPICE_INLINE V whole (V x) { return _mm256_round_pd (x.v, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC); }
SPICE_INLINE V twice (V p, V k) { const __m256i n = _mm256_castpd_si256 (_mm256_add_pd (k.v, _mm256_set1_pd (6755399441055744.0))); return _mm256_castsi256_pd (_mm256_add_epi64 (_mm256_castpd_si256 (p.v), _mm256_slli_epi64 (n, 52))); }      // p doubled k times
SPICE_INLINE V power (V x) { return V (_mm256_castsi256_pd (_mm256_or_si256 (_mm256_srli_epi64 (_mm256_castpd_si256 (x.v), 52), _mm256_castpd_si256 (_mm256_set1_pd (4503599627370496.0))))) - V (4503599627370496.0 + 1023.0); }
SPICE_INLINE V rest (V x) { return _mm256_castsi256_pd (_mm256_or_si256 (_mm256_and_si256 (_mm256_castpd_si256 (x.v), _mm256_set1_epi64x (0x000fffffffffffffLL)), _mm256_castpd_si256 (_mm256_set1_pd (1.0)))); }
#endif
SPICE_INLINE Twin whole (Twin x) { return { whole (x.a), whole (x.b) }; }
SPICE_INLINE Twin twice (Twin p, Twin k) { return { twice (p.a, k.a), twice (p.b, k.b) }; }
SPICE_INLINE Twin power (Twin x) { return { power (x.a), power (x.b) }; }
SPICE_INLINE Twin rest (Twin x) { return { rest (x.a), rest (x.b) }; }
}

// e to the x, good to about 1e-11: far finer than any step gets
template <class T> SPICE_INLINE T vexp (T x)
{
    x = clampv (x, T (-690.0), T (690.0));
    const T k = bitwise::whole (x * T (1.4426950408889634074)), r = fnma (k, T (1.90821492927058770002e-10), fnma (k, T (6.93147180369123816490e-01), x)), r2 = r * r, r4 = r2 * r2;
    const T a = fma (T (1.0), r, T (1.0)), b = fma (T (1.66666666666666666667e-01), r, T (0.5)), c = fma (T (8.33333333333333333333e-03), r, T (4.16666666666666666667e-02)), d = fma (T (1.98412698412698412698e-04), r, T (1.38888888888888888889e-03)), e = fma (T (2.75573192239858906526e-06), r, T (2.48015873015873015873e-05));
    return bitwise::twice (fma (e, r4 * r4, fma (fma (d, r2, c), r4, fma (b, r2, a))), k);
}
// natural logarithm of positive numbers, as good
template <class T> SPICE_INLINE T vlog (T x)
{
    x = vmax (x, T (1e-300)); T e = bitwise::power (x), m = bitwise::rest (x); const T big = gt (m, T (1.41421356237309504880)); m = sel (big, m * T (0.5), m); e = sel (big, e + T (1.0), e);
    const T s = (m - T (1.0)) / (m + T (1.0)), z = s * s, z2 = z * z;
    const T p = fma (fma (T (1.0 / 13.0), z2, fma (T (1.0 / 11.0), z, T (1.0 / 9.0))), z2 * z2, fma (fma (T (1.0 / 7.0), z, T (1.0 / 5.0)), z2, fma (T (1.0 / 3.0), z, T (1.0))));
    return fma (e, T (0.69314718055994530942), s * p * T (2.0));
}
template <class T> SPICE_INLINE T vpow (T x, T y) { return vexp (vlog (x) * y); }
SPICE_INLINE V vexp2 (V x) { return vexp (x * 0.69314718055994530942); }

// tanh and its slope
SPICE_INLINE V vtanh (V x, V& slope)
{
    const V e = vexp (clampv (x, -20.0, 20.0) * 2.0), t = (e - 1.0) / (e + 1.0);
    slope = 1.0 - t * t;
    return t;
}
} // namespace spice
