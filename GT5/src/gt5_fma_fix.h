/* gt5_fma_fix.h -- the fused multiply-add of a build without FMA (GT5_CPU=avx, sse42), as the FMA instruction
 * gives it. Force-included (CMakeLists.txt: /FI, -include) into the game code of those levels only: the lifted
 * PPU and SPU code, the natives and the SPU interpreter; the avx2 and avx-fma builds never see this file.
 *
 * Without -mfma, fma() / fmaf() are the C library's. On a processor without FMA3 the library takes its software
 * path, which gets every value right (in the rounding mode in force) but returns +0 where the instruction gives
 * -0: a nonzero result that rounds or flushes to zero (fma(0x1.8187e2f157e7fp-167, -0x1.eec80fd0b21d5p-966, +0),
 * wip_v0102/perf19/review/tests/ucrt_fma.c). The PPU's fmadd family (ppu_fmadd_core, 364 sites in GT5), the
 * SPU's double fma (spu__dfmx) and native_fma.h's _mm_fmadd_pd call fma(); vmx_fmaf calls fmaf(). The
 * generated files can't change (the lifter is fingerprinted), so the name changes instead: fma and fmaf are
 * macros for the forms below, which
 *   - read MXCSR: denormals-are-zero makes a denormal operand a zero of its sign, as the instruction does;
 *   - call the library with DAZ and FTZ off (the rounding mode kept), so nothing inside it is flushed;
 *   - leave a normal or infinite result as the library gives it; give a NaN result the instruction's NaN (the
 *     first NaN operand quieted, else the default NaN; for two NaN operands the instruction's own choice depends
 *     on the form the compiler picks, here a, b, c; every caller replaces NaNs anyway);
 *   - flush a denormal result to a zero of its sign under flush-to-zero, as the instruction does;
 *   - give a zero result the instruction's sign: the exact value's when it is nonzero (worked out where nothing
 *     underflows), else IEEE's rule for an exact zero (+0, -0 rounding down; two zeros of one sign keep it).
 * The library's software path is slow (15 % of all SPU work on a Xeon E3-1240 V2, #237), so ordinary doubles, the
 * common case, never go there: gt5_fma_whole works the sum out in whole numbers.
 * Tests: wip_v0102/perf19/noavx2/followup2/test/test_fma_fix.c (against the FMA instruction, the library's
 * software path forced). The MXCSR writes are fenced by empty asm statements, as spu_helpers.h's
 * SPU__DP_RN* are, so the compiler can't move the library call out of them. */
#ifndef GT5_FMA_FIX_H
#define GT5_FMA_FIX_H
#if !defined(__FMA__) && (defined(__x86_64__) || defined(_M_X64)) && (defined(__clang__) || defined(__GNUC__))
#ifdef __cplusplus
#include <cmath>              /* every declaration of fma / fmaf before the macros below */
#endif
#include <math.h>
#include <xmmintrin.h>

#define GT5_FMA_DAZ 0x0040u
#define GT5_FMA_FTZ 0x8000u
#define GT5_FMA_RC  0x6000u   /* rounding control: 0x2000 down, 0x4000 up, 0x6000 toward zero */
#define GT5_FMA_INL static inline __attribute__((always_inline))
#define GT5_FMA_FENCE3(a, b, c) __asm__ __volatile__("" : "+x"(a), "+x"(b), "+x"(c))
#define GT5_FMA_FENCE1(r) __asm__ __volatile__("" : "+x"(r))

GT5_FMA_INL unsigned long long gt5_fma_u(double x) { unsigned long long u; __builtin_memcpy(&u, &x, 8); return u; }
GT5_FMA_INL double gt5_fma_d(unsigned long long u) { double x; __builtin_memcpy(&x, &u, 8); return x; }
GT5_FMA_INL unsigned gt5_fmaf_u(float x) { unsigned u; __builtin_memcpy(&u, &x, 4); return u; }
GT5_FMA_INL float gt5_fmaf_f(unsigned u) { float x; __builtin_memcpy(&x, &u, 4); return x; }

/* ---- double ---- */
GT5_FMA_INL double gt5_fma_daz(double x)
{
    const unsigned long long u = gt5_fma_u(x);
    return (u & 0x7FF0000000000000ull) ? x : gt5_fma_d(u & 0x8000000000000000ull);
}
/* A NaN result: the first NaN operand quieted, else the default NaN (negative) for an invalid operation, as the
 * instruction gives them (for two NaN operands it takes the first in its own operand order, which depends on the
 * form the compiler picked; here a, b, c). The library's software path gives other payloads. */
static __attribute__((noinline, unused)) double gt5_fma_nan(double a, double b, double c)
{
    const unsigned long long q = 0x0008000000000000ull;
    if (a != a) return gt5_fma_d(gt5_fma_u(a) | q);
    if (b != b) return gt5_fma_d(gt5_fma_u(b) | q);
    if (c != c) return gt5_fma_d(gt5_fma_u(c) | q);
    return gt5_fma_d(0xFFF8000000000000ull);
}
/* the library's fma with MXCSR m less DAZ and FTZ */
GT5_FMA_INL double gt5_fma_lib(double a, double b, double c, unsigned m)
{
    double r;
    if (m & (GT5_FMA_DAZ | GT5_FMA_FTZ)) {
        _mm_setcsr(m & ~(GT5_FMA_DAZ | GT5_FMA_FTZ));
        GT5_FMA_FENCE3(a, b, c);
        r = (fma)(a, b, c);
        GT5_FMA_FENCE1(r);
        _mm_setcsr(m);
    } else {
        r = (fma)(a, b, c);
    }
    return r;
}
/* a zero or denormal result r of finite a, b, c (DAZ applied): what the instruction gives */
static __attribute__((noinline, unused)) double gt5_fma_tiny(double a, double b, double c, double r, unsigned m)
{
    const unsigned long long ur = gt5_fma_u(r);
    if (ur & 0x000FFFFFFFFFFFFFull)                                    /* denormal */
        return (m & GT5_FMA_FTZ) ? gt5_fma_d(ur & 0x8000000000000000ull) : r;
    const int sa = (int)(gt5_fma_u(a) >> 63), sb = (int)(gt5_fma_u(b) >> 63), sc = (int)(gt5_fma_u(c) >> 63);
    const int down = (m & GT5_FMA_RC) == 0x2000u;
    int neg;
    if (a == 0.0 || b == 0.0) {                       /* the product is a zero of sign sa ^ sb; so is c, else r = c */
        if (c != 0.0) return r;
        neg = (sa ^ sb) == sc ? sc : down;
    } else if (c == 0.0) {
        neg = sa ^ sb;                                /* a nonzero product rounded or flushed to zero: its sign */
    } else {
        /* a nonzero product and a nonzero c: the exact sum scaled by 2^-(ea+eb), where nothing underflows (the
         * factors in [0.5, 1), c beside them); its sign, or exactly zero. Round to nearest, no DAZ / FTZ. */
        _mm_setcsr(m & ~(GT5_FMA_DAZ | GT5_FMA_FTZ | GT5_FMA_RC));
        GT5_FMA_FENCE3(a, b, c);
        int ea, eb;
        const double fa = frexp(a, &ea), fb = frexp(b, &eb);
        const double cs = ldexp(c, -(ea + eb));
        double z = (cs == cs && cs - cs == 0.0) ? (fma)(fa, fb, cs) : c;   /* c's scale overflowed: c wins */
        GT5_FMA_FENCE1(z);
        _mm_setcsr(m);
        neg = z != 0.0 ? (int)(gt5_fma_u(z) >> 63) : down;
    }
    return neg ? -0.0 : 0.0;
}
/* r = +-2^-1022 under flush-to-zero: the instruction flushes when the result rounded to 53 bits with an unbounded
 * exponent is below 2^-1022 (tininess after rounding, measured on this PC: test/ftz_edge.c), where rounding to the
 * denormal grid can still give 2^-1022 (2^-1022 (1 - 2^-53) does in round to nearest). That rounding is the
 * library's own on the operands scaled by 2^-(ea+eb), where nothing underflows. */
static __attribute__((noinline, unused)) double gt5_fma_edge(double a, double b, double c, double r, unsigned m)
{
    if (a == 0.0 || b == 0.0) return r;                                /* the result is c itself */
    _mm_setcsr(m & ~(GT5_FMA_DAZ | GT5_FMA_FTZ));                      /* the rounding mode kept */
    GT5_FMA_FENCE3(a, b, c);
    int ea, eb;
    const double fa = frexp(a, &ea), fb = frexp(b, &eb);
    const double cs = ldexp(c, -(ea + eb)), t = ldexp(0x1p-1022, -(ea + eb));
    double z = (cs - cs == 0.0) ? (fma)(fa, fb, cs) : c;               /* c's scale overflowed: c (= +-2^-1022) wins */
    GT5_FMA_FENCE1(z);
    const int tiny = (cs - cs == 0.0) && fabs(z) < t;
    _mm_setcsr(m);
    return tiny ? gt5_fma_d(gt5_fma_u(r) & 0x8000000000000000ull) : r;
}
/* a*b + c for normal a and b, c normal or zero, and a result well inside the normal range: the exact sum in 128 bits
 * (what falls off below stays as a set lowest bit), rounded once as MXCSR says. 0: not such a case. */
GT5_FMA_INL int gt5_fma_whole(double a, double b, double c, unsigned m, double* out)
{
    typedef unsigned __int128 u128_;
    typedef unsigned long long u64_;
    const u64_ ua = gt5_fma_u(a), ub = gt5_fma_u(b), uc = gt5_fma_u(c), f = 0x000FFFFFFFFFFFFFull, one = 0x0010000000000000ull;
    const int ea = (int)(ua >> 52 & 0x7FF), eb = (int)(ub >> 52 & 0x7FF), ec = (int)(uc >> 52 & 0x7FF);
    const int none = !(uc << 1);
    if ((unsigned)(ea - 1) >= 2046u || (unsigned)(eb - 1) >= 2046u || (!none && (unsigned)(ec - 1) >= 2046u)) return 0;
    u128_ p = (u128_)(((ua & f) | one) << 10) * (((ub & f) | one) << 10), q = 0;   /* 2^124 .. 2^126 */
    int w = ea + eb - 2170;                                                    /* the lowest bit is 2^w */
    if (!none) {
        const int s = ec - 1075 - w;
        const u64_ mc = (uc & f) | one;
        if (__builtin_expect((unsigned)s <= 73u, 1)) q = (u128_)mc << s;
        else if (s < 0) q = s <= -53 ? 1 : (mc >> -s) | ((mc << (64 + s)) != 0);
        else {                                                                 /* c is far above the product */
            const int d = s - 73;
            q = (u128_)mc << 73; w += d;
            p = d >= 126 ? 1 : (p >> d) | (((p >> d) << d) != p);
        }
    }
    u64_ sign = (ua ^ ub) & 0x8000000000000000ull;
    const u128_ less = (u128_)0 - (u128_)((sign ^ uc) >> 63 & (u64_)!none);    /* the two have opposite signs: all ones */
    p += (q ^ less) - less;
    const u128_ under = (u128_)0 - (p >> 127);                                 /* c was the bigger one */
    p = (p ^ under) - under;
    sign ^= (u64_)under & 0x8000000000000000ull;
    u64_ hi = (u64_)(p >> 64), lo = (u64_)p;
    if (__builtin_expect(!hi, 0)) { if (!lo) return 0; hi = lo; lo = 0; w -= 64; }
    const int up = __builtin_clzll(hi), e = 1150 - up + w;
    if (e < 2 || e > 2045) return 0;
    if (up) { hi = hi << up | lo >> (64 - up); lo <<= up; }
    u64_ r = hi >> 11;
    const u64_ rest = (hi & 0x7FF) | (lo != 0);
    const unsigned rc = m & GT5_FMA_RC;
    if (!rc) r += rest + (r & 1) > 0x400;
    else if (rc != 0x6000u) r += rest && (rc == 0x2000u) == (sign != 0);
    *out = gt5_fma_d(sign | (((u64_)(e - 1) << 52) + r));
    return 1;
}
GT5_FMA_INL double gt5_fma_fixed(double a, double b, double c)
{
    const unsigned m = _mm_getcsr();
    if (m & GT5_FMA_DAZ) { a = gt5_fma_daz(a); b = gt5_fma_daz(b); c = gt5_fma_daz(c); }
    double whole;
    if (__builtin_expect(gt5_fma_whole(a, b, c, m, &whole), 1)) return whole;
    const double r = gt5_fma_lib(a, b, c, m);
    const unsigned long long ur = gt5_fma_u(r) & 0x7FFFFFFFFFFFFFFFull;
    if (ur > 0x7FF0000000000000ull) return gt5_fma_nan(a, b, c);       /* NaN: the instruction's */
    if (ur > 0x0010000000000000ull) return r;                          /* normal above 2^-1022, Inf */
    if (ur == 0x0010000000000000ull) return (m & GT5_FMA_FTZ) ? gt5_fma_edge(a, b, c, r, m) : r;
    return gt5_fma_tiny(a, b, c, r, m);                                 /* zero or denormal */
}

/* ---- float ---- */
GT5_FMA_INL float gt5_fmaf_daz(float x)
{
    const unsigned u = gt5_fmaf_u(x);
    return (u & 0x7F800000u) ? x : gt5_fmaf_f(u & 0x80000000u);
}
static __attribute__((noinline, unused)) float gt5_fmaf_nan(float a, float b, float c)
{
    if (a != a) return gt5_fmaf_f(gt5_fmaf_u(a) | 0x00400000u);
    if (b != b) return gt5_fmaf_f(gt5_fmaf_u(b) | 0x00400000u);
    if (c != c) return gt5_fmaf_f(gt5_fmaf_u(c) | 0x00400000u);
    return gt5_fmaf_f(0xFFC00000u);
}
GT5_FMA_INL float gt5_fmaf_lib(float a, float b, float c, unsigned m)
{
    float r;
    if (m & (GT5_FMA_DAZ | GT5_FMA_FTZ)) {
        _mm_setcsr(m & ~(GT5_FMA_DAZ | GT5_FMA_FTZ));
        GT5_FMA_FENCE3(a, b, c);
        r = (fmaf)(a, b, c);
        GT5_FMA_FENCE1(r);
        _mm_setcsr(m);
    } else {
        r = (fmaf)(a, b, c);
    }
    return r;
}
static __attribute__((noinline, unused)) float gt5_fmaf_tiny(float a, float b, float c, float r, unsigned m)
{
    const unsigned ur = gt5_fmaf_u(r);
    if (ur & 0x007FFFFFu)                                              /* denormal */
        return (m & GT5_FMA_FTZ) ? gt5_fmaf_f(ur & 0x80000000u) : r;
    /* zero: the sum in double has the exact value's sign (the product of two floats is exact there and a nonzero
     * sum is far above double's underflow), and IEEE's sign for an exact zero in the rounding mode in force */
    _mm_setcsr(m & ~(GT5_FMA_DAZ | GT5_FMA_FTZ));
    GT5_FMA_FENCE3(a, b, c);
    double s = (double)a * (double)b + (double)c;
    GT5_FMA_FENCE1(s);
    _mm_setcsr(m);
    return (gt5_fma_u(s) >> 63) ? -0.0f : 0.0f;
}
static __attribute__((noinline, unused)) float gt5_fmaf_edge(float a, float b, float c, float r, unsigned m)   /* as gt5_fma_edge */
{
    if (a == 0.0f || b == 0.0f) return r;
    _mm_setcsr(m & ~(GT5_FMA_DAZ | GT5_FMA_FTZ));
    GT5_FMA_FENCE3(a, b, c);
    int ea, eb;
    const float fa = frexpf(a, &ea), fb = frexpf(b, &eb);
    const float cs = ldexpf(c, -(ea + eb)), t = ldexpf(0x1p-126f, -(ea + eb));
    float z = (cs - cs == 0.0f) ? (fmaf)(fa, fb, cs) : c;
    GT5_FMA_FENCE1(z);
    const int tiny = (cs - cs == 0.0f) && fabsf(z) < t;
    _mm_setcsr(m);
    return tiny ? gt5_fmaf_f(gt5_fmaf_u(r) & 0x80000000u) : r;
}
GT5_FMA_INL float gt5_fmaf_fixed(float a, float b, float c)
{
    const unsigned m = _mm_getcsr();
    if (m & GT5_FMA_DAZ) { a = gt5_fmaf_daz(a); b = gt5_fmaf_daz(b); c = gt5_fmaf_daz(c); }
    const float r = gt5_fmaf_lib(a, b, c, m);
    const unsigned ur = gt5_fmaf_u(r) & 0x7FFFFFFFu;
    if (ur > 0x7F800000u) return gt5_fmaf_nan(a, b, c);
    if (ur > 0x00800000u) return r;
    if (ur == 0x00800000u) return (m & GT5_FMA_FTZ) ? gt5_fmaf_edge(a, b, c, r, m) : r;
    return gt5_fmaf_tiny(a, b, c, r, m);
}

#ifdef __cplusplus
/* fma(float, float, float) in C++ is the float one, as <cmath>'s overload is; std::fma names these too */
GT5_FMA_INL float gt5_fma_fixed(float a, float b, float c) { return gt5_fmaf_fixed(a, b, c); }
namespace std { using ::gt5_fma_fixed; using ::gt5_fmaf_fixed; }
#endif
#define fma(a, b, c)  gt5_fma_fixed((a), (b), (c))
#define fmaf(a, b, c) gt5_fmaf_fixed((a), (b), (c))
#endif
#endif
