/*
 * native_w01603480.c -- the hot function of GT5's cockpit job w01603480 (EBOOT vaddr 0x01603480 in 01.00; the same
 * function is at another place in the job image of 2.01, 2.11 and 2.17: native_ports.txt).
 *
 * 0x6378(r3 out, r4 list, r5 columns, r6 rows, r7 scales, r8 matrices, r9 column records, r10 row records, r11 table,
 *        r12 view): the colours of a grid of vertices, a word each.
 *   list        words: where each row's heights start (row r: heights A = word r + 1, those of the next row B = word r + 2);
 *               a height is the first halfword (signed) of 8 bytes
 *   records     32 bytes: four matrix offsets, four weights; a vertex is moved by the four matrices at
 *               r8 + column offset k + row offset k, with weight column weight k * row weight k
 *   matrices    64 bytes: three rows for directions, the fourth the position
 *   scales      +0x10 height difference to slope (x, y, and 0), +0x20 height sum to light
 *   view        +0 a pointer to the camera (+0x320 its rotation, a quaternion), +0x30 the eye's position
 *   table       64 x 64 colours of 4 bytes, looked up by the direction of the mirrored view
 * For each vertex: slope from the heights, the normal by the four matrices, the view mirrored in it, turned by the
 * camera, looked up; each byte of the colour times min(1, (light * (2 A + A' + B))^2).
 *
 * As lifted code four vertices a pass with a vertex in a register, 620 instructions and as many range checks. Here: eight
 * vertices at a time, one component in a register, the PS3's operations on every number that reaches the output in the
 * PS3's order (the results of the host's operations are the SPU's as long as nothing leaves the host's range, which the
 * limits below on what goes in make sure of; the comments on floats in native_common.h). The heights of a row are
 * unpacked once for the two rows that use them, the matrices once for all the vertices in a row that share them.
 *
 * The function's last pass (four vertices) is left to the lifted code, which is entered at its loop with the registers and
 * the stack frame as the PS3 has them there: so everything the function leaves behind is the lifted code's own.
 *
 * The lifted function does it all when GT5_GRID=0, an interrupt is pending, a local-store diagnostic is on, the code or
 * its constants are not the ones this was written for, under eight passes, or a shape or number is not as expected;
 * what was stored until then is what it stores again. GT5_GRID=1 native (default), 2 both run and compared:
 * "[grid] compared N, MISMATCH M".
 *
 * 0x4360(r3 = a picture: +0x480 its address, +0x484 its width, +0x486 its height; r4 a brightness): darkens the picture's
 * edge in place. The three colours of a pixel are multiplied by a factor, the first byte becomes the brightness * 256. The
 * factor is a power of the pixel's distance from the middle: nothing but the place in the picture and the picture's size
 * go into it. Here: the factors of a size are worked out once, with the PS3's operations one after the other, and kept;
 * then eight pixels at a time. The last pixel is left to the lifted code as above.
 *
 * AVX2 (GT5_NATIVE_AVX2_ONLY in CMakeLists.txt): a build for an older processor leaves this file out.
 */
#include "spu_recomp.h"
#include "spu_helpers.h"
#include "spu_context.h"
#include "native_geo.h"
#include <immintrin.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma clang fp contract(off)
#if !defined(__AVX2__) || !defined(__FMA__)
#error "native_w01603480.c must be built like the lifted SPU code of an avx2 build: -mavx2 -mfma"
#endif

/* where the function and its first constant are (another image's: native_ports.py) */
#ifndef NK_AT
#define NK_AT 0x6378u
#endif
#ifndef NK_K
#define NK_K 0x7640u
#endif

#ifndef NE_AT
#define NE_AT 0x4360u
#endif
#ifndef NE_K
#define NE_K 0x7430u
#endif

#ifdef NATIVE_HOOKED
SPU_SV void gt5_w01603480_spu_func_00006378_orig_sv(spu_context* ctx);
SPU_SV void gt5_w01603480_spu_func_00004360_orig_sv(spu_context* ctx);
#  define NK_ORIG   gt5_w01603480_spu_func_00006378_orig_sv
#  define NK_NATIVE gt5_w01603480_spu_func_00006378_sv
#  define NE_ORIG   gt5_w01603480_spu_func_00004360_orig_sv
#  define NE_NATIVE gt5_w01603480_spu_func_00004360_sv
#else
#  define NK_ORIG   gt5_w01603480_spu_func_00006378_sv
#  define NK_NATIVE gt5_w01603480_native_00006378_sv
#  define NE_ORIG   gt5_w01603480_spu_func_00004360_sv
#  define NE_NATIVE gt5_w01603480_native_00004360_sv
#endif
#ifndef NK_HARNESS
int gt5_fineglass_on(void);                    /* gt5_fineglass.cpp: the windows' water drawn finer beside this, GT5_FINE_GLASS=1 */
void gt5_fineglass_rows(const uint8_t* ls, const uint32_t* r);
#endif
SPU_SV void gt5_w01603480_spu_func_00006550_sv(spu_context* ctx);
SPU_SV void gt5_w01603480_spu_func_000043D0_sv(spu_context* ctx);

#define NK_LIKELY(x)   __builtin_expect(!!(x), 1)
#define NK_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define NK_INLINE static inline __attribute__((always_inline))
#define NK_MAXN 1024u                                          /* columns */

NK_INLINE uint32_t nk_be32(const uint8_t* ls, uint32_t a) { uint32_t v; memcpy(&v, ls + a, 4); return __builtin_bswap32(v); }
NK_INLINE __m256 nk_ps(__m256i x) { return _mm256_castsi256_ps(x); }
NK_INLINE __m256i nk_si(__m256 x) { return _mm256_castps_si256(x); }

static int g_nk_on = -1;
static volatile long long g_nk_cmp, g_nk_bad;
#ifdef NK_HARNESS                          /* a test program: told of every call (0-2 the grid: called, done natively, left to the lifted code; 3-5 the edge) */
extern void nk_seen(spu_context* ctx, int what);
#  define NK_STAT(i) nk_seen(ctx, i)
void nk_mode(int m) { g_nk_on = m; }
#else
#  define NK_STAT(i) ((void)0)
#endif
static __attribute__((noinline)) int nk_init(void)
{
    const char* e = getenv("GT5_GRID");
    g_nk_on = (e && e[0] == '0') ? 0 : (e && e[0] == '2') ? 2 : 1;
    if (g_nk_on != 1) { fprintf(stderr, "[grid] GT5_GRID=%d%s\n", g_nk_on, g_nk_on == 2 ? " (both run, compared)" : " (lifted)"); fflush(stderr); }
    return g_nk_on;
}

/* ---- the image: the function's instructions and those of the one it calls, and their constants, once ---------------- */
#define NK_LEN 0xCE4u                      /* bytes of the function */
#define NK_SUB 0x124u                      /* its call of the quaternion routine */
#define NK_SUB_LEN 0x114u
static const uint16_t nk_places[][2] = {   /* loads of constants: at (from the function's start), which (from NK_K) */
    { 0x1C4, 0x00 }, { 0x76C, 0x10 }, { 0x784, 0x20 }, { 0x7BC, 0x30 }, { 0x7DC, 0x40 }, { 0x7F4, 0x50 }, { 0x8C4, 0x60 },
    { 0xA54, 0x70 }, { 0xA60, 0x80 }, { 0xA78, 0x90 }, { 0xA88, 0xA0 } };
static const int16_t nk_sub_places[][2] = {
    { 0x14, -0x160 }, { 0x30, -0x140 }, { 0x34, -0x130 }, { 0x3C, -0x120 }, { 0x44, -0x110 }, { 0xC0, -0x100 }, { 0xCC, -0xF0 },
    { 0xD4, -0xE0 }, { 0xDC, -0x150 } };
NK_INLINE uint64_t nk_mix(uint64_t h, uint32_t w) { h = (h ^ w) * 0x9E3779B97F4A7C15ull; return h ^ (h >> 29); }
#define NK_CODE_HASH  0xFC7114D14A4A7372ull
#define NK_CONST_HASH 0x4DE48F36112F780Bull
static __attribute__((noinline)) int nk_image(const uint8_t* ls, uint64_t out[2])
{
    uint64_t h = 1;
    const uint32_t bl = nk_be32(ls, NK_AT + NK_SUB);                                              /* brsl r0 */
    if ((bl & 0xFF80007Fu) != 0x33000000u) return 0;
    const uint32_t sub = (NK_AT + NK_SUB + (((bl >> 7) & 0xFFFFu) << 2)) & (SPU_LS_SIZE - 4u);
#define NK_LQR(at, k) ({ const uint32_t _w = nk_be32(ls, (at)); (_w & 0xFF800000u) == 0x33800000u && (((at) + (((_w >> 7) & 0xFFFFu) << 2)) & (SPU_LS_SIZE - 1u)) == (uint32_t)(k); })
    unsigned p = 0;
    for (uint32_t o = 0; o < NK_LEN; o += 4) {
        uint32_t w = nk_be32(ls, NK_AT + o);
        if (o == NK_SUB) w = 0;
        else if (p < sizeof nk_places / sizeof nk_places[0] && nk_places[p][0] == o) {
            if (!NK_LQR(NK_AT + o, NK_K + nk_places[p][1])) return 0;
            w &= 0xFF80007Fu; p++;
        }
        /* the hints for the branch predictor (hbr, hbra, hbrr) name places too, and do nothing */
        else if (w >> 25 == 0x08 || w >> 25 == 0x09 || w >> 21 == 0x1AC) w = 1;
        h = nk_mix(h, w);
    }
    p = 0;
    if (sub > SPU_LS_SIZE - NK_SUB_LEN) return 0;
    for (uint32_t o = 0; o < NK_SUB_LEN; o += 4) {
        uint32_t w = nk_be32(ls, sub + o);
        if (p < sizeof nk_sub_places / sizeof nk_sub_places[0] && (uint32_t)nk_sub_places[p][0] == o) {
            if (!NK_LQR(sub + o, NK_K + nk_sub_places[p][1])) return 0;
            w &= 0xFF80007Fu; p++;
        } else if (w >> 25 == 0x08 || w >> 25 == 0x09 || w >> 21 == 0x1AC) w = 1;
        h = nk_mix(h, w);
    }
#undef NK_LQR
    out[0] = h; h = 1;
    for (uint32_t a = NK_K - 0x160u; a < NK_K + 0xB0u; a += 4) if (a < NK_K - 0xD0u || a >= NK_K) h = nk_mix(h, nk_be32(ls, a));
    out[1] = h;
    return 1;
}
static int g_nk_image;                                         /* 0 not looked at, 1 the one, -1 another */
static __attribute__((noinline)) int nk_image_ok(const spu_context* ctx)
{
    uint64_t h[2] = { 0, 0 };
    const int ok = nk_image(ctx->ls, h) && h[0] == NK_CODE_HASH && h[1] == NK_CONST_HASH;
#ifdef NK_HARNESS
    if (!ok) fprintf(stderr, "[grid] code %016llX constants %016llX\n", (unsigned long long)h[0], (unsigned long long)h[1]);
#endif
    if (!ok) { fprintf(stderr, "[grid] other code than expected: the lifted function runs\n"); fflush(stderr); }
    return g_nk_image = ok ? 1 : -1;
}

/* ---- the pieces ------------------------------------------------------------------------------------------------- */
/* heights: n of them (a multiple of 8 is written), as integers */
static __attribute__((noinline)) void nk_heights(int32_t* h, const uint8_t* s, uint32_t n)
{
    const __m256i top = _mm256_setr_epi8(-1, -1, 1, 0, -1, -1, 5, 4, -1, -1, 9, 8, -1, -1, 13, 12, -1, -1, 1, 0, -1, -1, 5, 4, -1, -1, 9, 8, -1, -1, 13, 12);
    for (uint32_t j = 0; j < n; j += 8) {
        const __m256 a = _mm256_loadu_ps((const float*)(s + 8u * j)), b = _mm256_loadu_ps((const float*)(s + 8u * j + 32));
        const __m256i e = _mm256_permute4x64_epi64(nk_si(_mm256_shuffle_ps(a, b, 0x88)), 0xD8);
        _mm256_storeu_si256((__m256i*)(h + j), _mm256_srai_epi32(_mm256_shuffle_epi8(e, top), 16));
    }
}
/* 1 / sqrt(x) as frsqest and fi leave it, for x > 0 with an exponent the host has. Every row of the estimate's table
 * keeps fi's sum at 1 or more over the whole step (checked for all 64), so nothing is ever moved up by a bit. */
NK_INLINE __m256 nk_rsqrt(__m256 xf)
{
    const __m256i x = nk_si(xf), idx = _mm256_srli_epi32(x, 18);                                  /* the low six bits count */
    const __m256i* const lut = (const __m256i*)spu_frsqest_fraction_lut;
#define NK_P(i) nk_ps(_mm256_permutevar8x32_epi32(_mm256_loadu_si256(lut + (i)), idx))
    const __m256 b3 = nk_ps(_mm256_slli_epi32(x, 10)), b4 = nk_ps(_mm256_slli_epi32(x, 9)), b5 = nk_ps(_mm256_slli_epi32(x, 8));
    const __m256 q0 = _mm256_blendv_ps(NK_P(0), NK_P(1), b3), q1 = _mm256_blendv_ps(NK_P(2), NK_P(3), b3);
    const __m256 q2 = _mm256_blendv_ps(NK_P(4), NK_P(5), b3), q3 = _mm256_blendv_ps(NK_P(6), NK_P(7), b3);
#undef NK_P
    const __m256i f = nk_si(_mm256_blendv_ps(_mm256_blendv_ps(q0, q1, b4), _mm256_blendv_ps(q2, q3, b4), b5));
    const __m256i sy = _mm256_mullo_epi32(_mm256_and_si256(f, _mm256_set1_epi32(0x3FF)), _mm256_and_si256(x, _mm256_set1_epi32(0x7FFFF)));
    const __m256i base = _mm256_slli_epi32(_mm256_srli_epi32(f, 10), 19);
    const __m256i frac = _mm256_srli_epi32(_mm256_sub_epi32(base, sy), 9);
    /* exponent 190 - (e + 1) / 2 */
    const __m256i e = _mm256_slli_epi32(_mm256_srli_epi32(_mm256_add_epi32(x, _mm256_set1_epi32(1 << 23)), 24), 23);
    return nk_ps(_mm256_add_epi32(_mm256_sub_epi32(_mm256_set1_epi32(190 << 23), e), frac));
}

/* the four matrices of eight vertices, every number over eight lanes: [matrix][row][x y z] */
typedef struct { __m256 m[4][4][3]; uint32_t key[4]; int one; } nk_mats;
/* What is allowed in: directions below 2^8, positions, the eye and the scales below 2^20, weights below 2. Then with the
 * normal's estimate (<= 1) no product or sum here reaches 2^115, and nothing has to be looked at on the way. */
#define NK_LIM_DIR 0x43800000
#define NK_LIM_POS 0x49800000
NK_INLINE __m256i nk_abs(__m256i x) { return _mm256_and_si256(x, _mm256_set1_epi32(0x7FFFFFFF)); }
static __attribute__((noinline)) int nk_mats_one(nk_mats* E, const uint8_t* ls, const uint32_t a[4])
{
    const __m256i cx = _mm256_set1_epi32(0x00010203), cy = _mm256_set1_epi32(0x04050607), cz = _mm256_set1_epi32(0x08090A0B);
    __m256i dir = _mm256_setzero_si256(), pos = dir;
    for (int k = 0; k < 4; k++) for (int r = 0; r < 4; r++) {
        const __m256i q = _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)(ls + a[k] + 16 * r)));
        const __m256i x = _mm256_shuffle_epi8(q, cx), y = _mm256_shuffle_epi8(q, cy), z = _mm256_shuffle_epi8(q, cz);
        const __m256i t = _mm256_max_epi32(_mm256_max_epi32(nk_abs(x), nk_abs(y)), nk_abs(z));
        if (r < 3) dir = _mm256_max_epi32(dir, t); else pos = _mm256_max_epi32(pos, t);
        E->m[k][r][0] = nk_ps(x); E->m[k][r][1] = nk_ps(y); E->m[k][r][2] = nk_ps(z);
    }
    memcpy(E->key, a, 16); E->one = 1;
    return _mm256_testz_si256(_mm256_cmpgt_epi32(dir, _mm256_set1_epi32(NK_LIM_DIR)), _mm256_set1_epi32(-1)) &
           _mm256_testz_si256(_mm256_cmpgt_epi32(pos, _mm256_set1_epi32(NK_LIM_POS)), _mm256_set1_epi32(-1));
}
/* ... when they have not all the same: a[matrix][vertex] */
static __attribute__((noinline)) int nk_mats_each(nk_mats* E, const uint8_t* ls, uint32_t a[4][8])
{
    const __m256i bsw = _mm256_broadcastsi128_si256(_mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12));
    __m256i dir = _mm256_setzero_si256(), pos = dir;
    for (int k = 0; k < 4; k++) for (int r = 0; r < 4; r++) {
#define NK_Q(v) _mm256_shuffle_epi8(_mm256_inserti128_si256(_mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)(ls + a[k][v] + 16 * r))), \
                                                            _mm_loadu_si128((const __m128i*)(ls + a[k][(v) + 4] + 16 * r)), 1), bsw)
        const __m256i q0 = NK_Q(0), q1 = NK_Q(1), q2 = NK_Q(2), q3 = NK_Q(3);
#undef NK_Q
        const __m256i l0 = _mm256_unpacklo_epi32(q0, q1), l1 = _mm256_unpacklo_epi32(q2, q3), h0 = _mm256_unpackhi_epi32(q0, q1), h1 = _mm256_unpackhi_epi32(q2, q3);
        const __m256i x = _mm256_unpacklo_epi64(l0, l1), y = _mm256_unpackhi_epi64(l0, l1), z = _mm256_unpacklo_epi64(h0, h1);
        const __m256i t = _mm256_max_epi32(_mm256_max_epi32(nk_abs(x), nk_abs(y)), nk_abs(z));
        if (r < 3) dir = _mm256_max_epi32(dir, t); else pos = _mm256_max_epi32(pos, t);
        E->m[k][r][0] = nk_ps(x); E->m[k][r][1] = nk_ps(y); E->m[k][r][2] = nk_ps(z);
    }
    E->one = 0;
    return _mm256_testz_si256(_mm256_cmpgt_epi32(dir, _mm256_set1_epi32(NK_LIM_DIR)), _mm256_set1_epi32(-1)) &
           _mm256_testz_si256(_mm256_cmpgt_epi32(pos, _mm256_set1_epi32(NK_LIM_POS)), _mm256_set1_epi32(-1));
}

/* where the function writes: a matrix there would change on the way */
typedef struct {
    float cw[4][NK_MAXN + 8];                                  /* the columns' weights */
    uint32_t ca[(NK_MAXN + 8) / 8][5];                         /* a group's four offsets, and whether all eight have them */
    int32_t h[2][NK_MAXN + 24];                                /* two rows of heights */
    float eye[3], view[3][3], sx, sy, light;                   /* the scales with the heights' 2^-24 in them */
    const uint8_t* table;
    uint32_t out, outn, sp;                                    /* what is written: the colours, the frame */
} nk_work;

/* eight vertices; 0 when a length is 0 (its estimate is no number for the host) */
NK_INLINE int nk_eight(uint8_t* out, const nk_work* k, const nk_mats* E, const float* ew, const int32_t* A, const int32_t* B, uint32_t j, int half)
{
#define NK_B(x) _mm256_broadcast_ss(&(x))
#define NK_MUL _mm256_mul_ps
#define NK_ADD _mm256_add_ps
#define NK_FMA _mm256_fmadd_ps
    const __m256 one = _mm256_set1_ps(1.0f);
    const __m256i a0 = _mm256_loadu_si256((const __m256i*)(A + j)), a1 = _mm256_loadu_si256((const __m256i*)(A + j + 1)), b0 = _mm256_loadu_si256((const __m256i*)(B + j));
    const __m256 nx = NK_MUL(_mm256_cvtepi32_ps(_mm256_sub_epi32(a0, a1)), NK_B(k->sx)), ny = NK_MUL(_mm256_cvtepi32_ps(_mm256_sub_epi32(b0, a0)), NK_B(k->sy));
    __m256 light = NK_MUL(_mm256_cvtepi32_ps(_mm256_add_epi32(_mm256_add_epi32(a0, a0), _mm256_add_epi32(a1, b0))), NK_B(k->light));
    light = _mm256_min_ps(NK_MUL(light, light), one);
    const __m256 f = nk_rsqrt(NK_ADD(NK_ADD(NK_MUL(nx, nx), NK_MUL(ny, ny)), one));
    const __m256 n0 = NK_MUL(nx, f), n1 = NK_MUL(ny, f);                                            /* the third is f */
    const __m256 w0 = NK_MUL(_mm256_loadu_ps(k->cw[0] + j), NK_B(ew[0])), w1 = NK_MUL(_mm256_loadu_ps(k->cw[1] + j), NK_B(ew[1]));
    const __m256 w2 = NK_MUL(_mm256_loadu_ps(k->cw[2] + j), NK_B(ew[2])), w3 = NK_MUL(_mm256_loadu_ps(k->cw[3] + j), NK_B(ew[3]));
    __m256 N[3], V[3];
    for (int c = 0; c < 3; c++) {
#define NK_DIR(b) NK_FMA(E->m[b][2][c], f, NK_FMA(E->m[b][1][c], n1, NK_MUL(E->m[b][0][c], n0)))
        N[c] = NK_FMA(w3, NK_DIR(3), NK_FMA(w2, NK_DIR(2), NK_FMA(w1, NK_DIR(1), NK_MUL(w0, NK_DIR(0)))));
#undef NK_DIR
        V[c] = _mm256_sub_ps(NK_B(k->eye[c]), NK_FMA(w3, E->m[3][3][c], NK_FMA(w2, E->m[2][3][c], NK_FMA(w1, E->m[1][3][c], NK_MUL(w0, E->m[0][3][c])))));
    }
    const __m256 d = NK_ADD(NK_ADD(NK_MUL(V[0], N[0]), NK_MUL(V[1], N[1])), NK_MUL(V[2], N[2]));
    __m256 R[3], T[3];
    for (int c = 0; c < 3; c++) R[c] = _mm256_fnmsub_ps(d, N[c], V[c]);
    const __m256 rr = NK_ADD(NK_ADD(NK_MUL(R[0], R[0]), NK_MUL(R[1], R[1])), NK_MUL(R[2], R[2]));
    const __m256 g = nk_rsqrt(_mm256_blendv_ps(one, rr, _mm256_cmp_ps(rr, _mm256_setzero_ps(), _CMP_GT_OQ)));
    for (int c = 0; c < 3; c++) R[c] = NK_MUL(R[c], g);
    for (int c = 0; c < 3; c++) T[c] = NK_FMA(NK_B(k->view[2][c]), R[2], NK_FMA(NK_B(k->view[1][c]), R[1], NK_MUL(NK_B(k->view[0][c]), R[0])));
    const __m256 up = NK_ADD(T[1], one);
    const __m256 s = NK_ADD(NK_ADD(NK_MUL(T[0], T[0]), NK_MUL(up, up)), NK_MUL(T[2], T[2]));
    if (NK_UNLIKELY(_mm256_movemask_ps(_mm256_cmp_ps(s, _mm256_setzero_ps(), _CMP_EQ_OQ)) & (half ? 0x0F : 0xFF))) return 0;
    const __m256 h = nk_rsqrt(s), top = _mm256_set1_ps(63.0f), zero = _mm256_setzero_ps();
    const __m256 u = NK_MUL(NK_FMA(T[0], h, one), _mm256_set1_ps(32.0f)), v = NK_MUL(NK_FMA(T[2], h, _mm256_set1_ps(-1.0f)), _mm256_set1_ps(-32.0f));
    const __m256i iu = _mm256_cvttps_epi32(_mm256_min_ps(_mm256_max_ps(u, zero), top)), iv = _mm256_cvttps_epi32(_mm256_min_ps(_mm256_max_ps(v, zero), top));
    uint32_t o[8] __attribute__((aligned(32)));
    _mm256_store_si256((__m256i*)o, _mm256_add_epi32(iu, _mm256_slli_epi32(iv, 6)));
    const int* const tab = (const int*)k->table;
#define NK_T(i) _mm_insert_epi32(_mm_insert_epi32(_mm_insert_epi32(_mm_cvtsi32_si128(tab[o[i]]), tab[o[(i) + 1]], 1), tab[o[(i) + 2]], 2), tab[o[(i) + 3]], 3)
    const __m256i t = _mm256_inserti128_si256(_mm256_castsi128_si256(NK_T(0)), NK_T(4), 1), ff = _mm256_set1_epi32(0xFF);
#undef NK_T
#define NK_C(x) _mm256_cvttps_epi32(NK_MUL(light, _mm256_cvtepi32_ps(x)))
    const __m256i c0 = NK_C(_mm256_and_si256(t, ff)), c1 = NK_C(_mm256_and_si256(_mm256_srli_epi32(t, 8), ff));
    const __m256i c2 = NK_C(_mm256_and_si256(_mm256_srli_epi32(t, 16), ff)), c3 = NK_C(_mm256_srli_epi32(t, 24));
#undef NK_C
    const __m256i r = _mm256_or_si256(_mm256_or_si256(c0, _mm256_slli_epi32(c1, 8)), _mm256_or_si256(_mm256_slli_epi32(c2, 16), _mm256_slli_epi32(c3, 24)));
    if (NK_UNLIKELY(half)) _mm_storeu_si128((__m128i*)out, _mm256_castsi256_si128(r)); else _mm256_storeu_si256((__m256i*)out, r);
    return 1;
#undef NK_B
#undef NK_MUL
#undef NK_ADD
#undef NK_FMA
}

NK_INLINE int nk_mat_at(const nk_work* k, uint32_t a)
{
    return !(a & 15u) && a <= SPU_LS_SIZE - 64u && (a + 64u <= k->out || a >= k->out + k->outn) && (a + 64u <= k->sp || a >= k->sp + 0x3E0u);
}
/* One row's groups. n: vertices to do (a multiple of 4). */
static __attribute__((noinline)) int nk_row(uint8_t* ls, uint32_t out, const nk_work* k, nk_mats* E, uint32_t col, uint32_t ent, uint32_t base,
                                            const int32_t* A, const int32_t* B, uint32_t n)
{
    uint32_t off[4]; float ew[4];
    for (int q = 0; q < 4; q++) { off[q] = nk_be32(ls, ent + 4u * q) + base; const uint32_t w = nk_be32(ls, ent + 16u + 4u * q); if (w & 0x40000000u) return 0; memcpy(&ew[q], &w, 4); }
    for (uint32_t j = 0; j < n; j += 8) {
        const uint32_t* const ca = k->ca[j / 8u];
        const uint32_t half = n - j < 8u;
        if (NK_LIKELY(ca[4])) {
            const uint32_t a[4] = { ca[0] + off[0], ca[1] + off[1], ca[2] + off[2], ca[3] + off[3] };
            if (NK_UNLIKELY(!E->one || memcmp(a, E->key, 16))) {
                if (!nk_mat_at(k, a[0]) || !nk_mat_at(k, a[1]) || !nk_mat_at(k, a[2]) || !nk_mat_at(k, a[3]) || !nk_mats_one(E, ls, a)) return 0;
            }
        } else {
            uint32_t a[4][8], bad = 0;
            for (uint32_t v = 0; v < 8; v++) for (uint32_t q = 0; q < 4; q++) {
                const uint32_t x = nk_be32(ls, col + 32u * (j + (half ? v & 3u : v)) + 4u * q) + off[q];
                a[q][v] = x; bad |= (uint32_t)!nk_mat_at(k, x);
            }
            if (bad || !nk_mats_each(E, ls, a)) return 0;
        }
        if (!nk_eight(ls + out + 4u * j, k, E, ew, A, B, j, (int)half)) return 0;
    }
    return 1;
}

/* the columns' records, turned round once: a multiple of 4 vertices */
static __attribute__((noinline)) int nk_columns(nk_work* k, const uint8_t* ls, uint32_t col, uint32_t n)
{
    const __m256i bsw = _mm256_broadcastsi128_si256(_mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12));
    __m256i any = _mm256_setzero_si256();
    for (uint32_t j = 0; j < n; j += 8) {
        const uint8_t* const s = ls + col + 32u * j;
        const uint32_t up = n - j < 8u ? 0u : 128u;            /* four left: twice */
#define NK_Q(v) _mm256_shuffle_epi8(_mm256_inserti128_si256(_mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)(s + 32 * (v) + 16))), \
                                                            _mm_loadu_si128((const __m128i*)(s + up + 32 * (v) + 16)), 1), bsw)
        const __m256i q0 = NK_Q(0), q1 = NK_Q(1), q2 = NK_Q(2), q3 = NK_Q(3);
#undef NK_Q
        const __m256i l0 = _mm256_unpacklo_epi32(q0, q1), l1 = _mm256_unpacklo_epi32(q2, q3), h0 = _mm256_unpackhi_epi32(q0, q1), h1 = _mm256_unpackhi_epi32(q2, q3);
        const __m256i w0 = _mm256_unpacklo_epi64(l0, l1), w1 = _mm256_unpackhi_epi64(l0, l1), w2 = _mm256_unpacklo_epi64(h0, h1), w3 = _mm256_unpackhi_epi64(h0, h1);
        any = _mm256_or_si256(any, _mm256_or_si256(_mm256_or_si256(w0, w1), _mm256_or_si256(w2, w3)));
        _mm256_storeu_ps(k->cw[0] + j, nk_ps(w0)); _mm256_storeu_ps(k->cw[1] + j, nk_ps(w1));
        _mm256_storeu_ps(k->cw[2] + j, nk_ps(w2)); _mm256_storeu_ps(k->cw[3] + j, nk_ps(w3));
        const __m128i i0 = _mm_loadu_si128((const __m128i*)s);
        __m128i ne = _mm_setzero_si128();
        for (uint32_t v = 1; v < 4; v++) ne = _mm_or_si128(ne, _mm_xor_si128(i0, _mm_loadu_si128((const __m128i*)(s + 32u * v))));
        for (uint32_t v = 0; v < 4; v++) ne = _mm_or_si128(ne, _mm_xor_si128(i0, _mm_loadu_si128((const __m128i*)(s + up + 32u * v))));
        _mm_storeu_si128((__m128i*)k->ca[j / 8u], _mm_shuffle_epi8(i0, _mm256_castsi256_si128(bsw)));
        k->ca[j / 8u][4] = (uint32_t)_mm_testz_si128(ne, ne);
    }
    return _mm256_testz_si256(any, _mm256_set1_epi32(0x40000000));                                 /* every weight below 2 */
}

static inline u128 nk_words(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { u128 r; r._u32[0] = a; r._u32[1] = b; r._u32[2] = c; r._u32[3] = d; return r; }
NK_INLINE int nk_below(uint32_t w, uint32_t lim) { return (w & 0x7FFFFFFFu) < lim; }

/* The function up to its last pass. 1: the registers and the frame are those of the loop's head (NK_AT + 0x1D8) before that
 * pass. 0: nothing but what the lifted function stores too was stored, and no register changed. */
static __attribute__((noinline)) int nk_run(spu_context* ctx)
{
    uint8_t* const ls = ctx->ls;
#define NK_R(n) (ctx->gpr[n]._u32[0])
    const uint32_t out = NK_R(3), list = NK_R(4), n = NK_R(5) & 0xFFFFu, rows = NK_R(6) & 0xFFFFu, scl = NK_R(7), base = NK_R(8), col = NK_R(9), ent = NK_R(10);
    const uint32_t tab = NK_R(11), vw = NK_R(12), sp = NK_R(1) - 960u;
    const uint32_t passes = (n + 3u) / 4u, wide = 4u * passes;
    if (!rows || !n || n > NK_MAXN || rows > 0x1000u || rows * passes < 8u || ((out | col | ent | scl | vw | sp) & 15u) || ((list | tab) & 3u)) return 0;
#define NK_IN(a, len) ((a) <= SPU_LS_SIZE && (len) <= SPU_LS_SIZE - (a))
    const uint32_t outn = 16u * rows * passes;
    if (!NK_IN(out, outn) || !NK_IN(col, 32u * wide) || !NK_IN(ent, 32u * rows) || !NK_IN(scl, 0x30u) || !NK_IN(vw, 0x40u) || !NK_IN(sp, 0x3E0u) ||
        !NK_IN(list, 4u * rows + 8u) || !NK_IN(tab, 0x4000u)) return 0;
    const uint32_t cam = nk_be32(ls, vw) & ~15u;
    if (!NK_IN(cam, 0x330u)) return 0;
    /* what is written (the colours and the frame) is nothing that is read */
#define NK_APART(a, an, b, bn) ((a) + (an) <= (b) || (b) + (bn) <= (a))
#define NK_READ(a, len) (NK_APART(out, outn, (a), (len)) && NK_APART(sp, 0x3E0u, (a), (len)))
    if (!NK_APART(out, outn, sp, 0x3E0u) || !NK_READ(col, 32u * wide) || !NK_READ(ent, 32u * rows) || !NK_READ(scl, 0x30u) || !NK_READ(vw, 0x40u) ||
        !NK_READ(list, 4u * rows + 8u) || !NK_READ(tab, 0x4000u) || !NK_READ(cam, 0x330u) || !NK_READ(NK_K - 0x160u, 0x210u)) return 0;
    const u128 s1 = spu_ls_read128(ctx, scl + 0x10u), s2 = spu_ls_read128(ctx, scl + 0x20u), eye = spu_ls_read128(ctx, vw + 0x30u), q = spu_ls_read128(ctx, cam + 0x320u);
    /* a scale is 0 or between 2^-60 and 2^20 (times 2^-24 is then exact); the slopes' third is 0 */
#define NK_SCALE(w) (!((w) & 0x7FFFFFFFu) || (nk_below(w, NK_LIM_POS) && !nk_below(w, 0x21800000u)))
    if (!NK_SCALE(s1._u32[0]) || !NK_SCALE(s1._u32[1]) || (s1._u32[2] & 0x7FFFFFFFu) || !NK_SCALE(s2._u32[0])) return 0;
    if (!nk_below(eye._u32[0], NK_LIM_POS) || !nk_below(eye._u32[1], NK_LIM_POS) || !nk_below(eye._u32[2], NK_LIM_POS)) return 0;
    for (int i = 0; i < 4; i++) if (!nk_below(q._u32[i], 0x40800000u)) return 0;                     /* below 4: its matrix below 2^7 */
    for (uint32_t r = 0; r < rows + 1u; r++) {                                                      /* the rows' heights */
        const uint32_t a = nk_be32(ls, list + 4u + 4u * r) & ~15u, len = 8u * wide + 64u;
        if (!NK_IN(a, len) || !NK_READ(a, len)) return 0;
    }
    /* the quaternion's matrix (0x5FC0) */
    u128 m[3];
    {
        const u128 two = spu_fm(q, spu_ilhu(0x4000)), one = spu_ilhu(0x3F80);
#define NK_S(v, i) spu_splat_u32((v)._u32[i])
#define NK_W(x) ((x)._u32[0])
        const u128 X = spu_fm(NK_S(q, 0), two), Y = spu_fm(NK_S(q, 1), two), Z = spu_fm(NK_S(q, 2), two);
        const u128 dia = spu_fs(spu_fs(spu_fs(spu_fa(nk_words(X._u32[0], Y._u32[1], Z._u32[2], 0), one), NK_S(X, 0)), NK_S(Y, 1)), NK_S(Z, 2));
        /* xy zx yz + and - the products with the fourth */
        const u128 off = nk_words(X._u32[1], X._u32[2], Y._u32[2], 0), w = nk_words(Z._u32[3], Y._u32[3], X._u32[3], 0);
        const u128 p = spu_fa(off, w), d = spu_fs(off, w);
        m[0] = nk_words(dia._u32[0], p._u32[0], d._u32[1], 0);
        m[1] = nk_words(d._u32[0], dia._u32[1], p._u32[2], 0);
        m[2] = nk_words(p._u32[1], d._u32[2], dia._u32[2], 0);
    }
    nk_work k; nk_mats E;
    E.one = 0;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) memcpy(&k.view[r][c], &m[r]._u32[c], 4);
    for (int c = 0; c < 3; c++) memcpy(&k.eye[c], &eye._u32[c], 4);
    { float f[3]; memcpy(&f[0], &s1._u32[0], 4); memcpy(&f[1], &s1._u32[1], 4); memcpy(&f[2], &s2._u32[0], 4);
      k.sx = f[0] * 0x1p-24f; k.sy = f[1] * 0x1p-24f; k.light = f[2] * 0x1p-24f; }
    k.table = ls + tab; k.out = out; k.outn = outn; k.sp = sp;
    if (!nk_columns(&k, ls, col, wide)) return 0;
    /* The frame: the registers kept there, then what the function keeps for itself. */
    const u128 r1 = ctx->gpr[1], nr1 = spu_a(r1, spu_splat_u32(0u - 960u));
    for (uint32_t i = 80; i < 128; i++) spu_ls_write128(ctx, sp + 960u - 16u * (i - 79u), ctx->gpr[i]);
    spu_ls_write128(ctx, sp + 960u + 0x10u, ctx->gpr[0]);
    spu_ls_write128(ctx, sp, r1);
    for (uint32_t i = 0; i < 3; i++) spu_ls_write128(ctx, sp + 0x20u + 16u * i, m[i]);
    spu_ls_write128(ctx, sp + 0x50u, spu_ls_read128(ctx, NK_K - 0x150u));
    spu_ls_write128(ctx, sp + 0x60u, NK_S(ctx->gpr[8], 0));
    spu_ls_write128(ctx, sp + 0x70u, spu_splat_u32(rows - 1u));
    spu_ls_write128(ctx, sp + 0x80u, spu_and(ctx->gpr[6], spu_splat_u32(0xFFFFu)));
    spu_ls_write128(ctx, sp + 0x90u, ctx->gpr[5]);
    spu_ls_write128(ctx, sp + 0xA0u, ctx->gpr[9]);
    spu_ls_write128(ctx, sp + 0xB0u, spu_a(ctx->gpr[10], spu_splat_u32(32u * (rows - 1u))));
    /* the rows */
    uint32_t ha = 0xFFFFFFFFu; int cur = 0;
    for (uint32_t r = 0; r < rows; r++) {
        const uint32_t a = nk_be32(ls, list + 4u + 4u * r) & ~15u, b = nk_be32(ls, list + 8u + 4u * r) & ~15u;
        if (a != ha) nk_heights(k.h[cur], ls + a, wide + 1u);
        nk_heights(k.h[cur ^ 1], ls + b, wide + 1u);
        if (!nk_row(ls, out + 16u * passes * r, &k, &E, col, ent + 32u * r, base, k.h[cur], k.h[cur ^ 1], r + 1u < rows ? wide : wide - 4u)) return 0;
        cur ^= 1; ha = b;
    }
    /* the loop's registers before the last pass (it sets every other one, or the end of the function loads it) */
    const uint32_t last = rows - 1u, lp = passes - 1u, e = ent + 32u * last;
#define NK_ADDW(r, v) spu_a(ctx->gpr[r], spu_splat_u32(v))
    const u128 r125 = NK_ADDW(4, 4u * last), r107 = NK_ADDW(9, 128u * lp), r121 = NK_ADDW(3, 16u * (rows * passes - 1u));
#undef NK_ADDW
    const u128 r110 = spu_rotqby(spu_ls_read128(ctx, r125._u32[0] + 4u), spu_ai(r125, 4)), r111 = spu_rotqby(spu_ls_read128(ctx, r125._u32[0] + 8u), spu_ai(r125, 8));
    const u128 r112 = spu_a(spu_ls_read128(ctx, e), NK_S(ctx->gpr[8], 0)), r127 = spu_and(ctx->gpr[5], spu_splat_u32(0xFFFFu));
    ctx->gpr[108] = ctx->gpr[11];
    ctx->gpr[1] = nr1;
    ctx->gpr[106] = spu_splat_u32(0x00010203u); ctx->gpr[107] = r107; ctx->gpr[109] = spu_splat_u32(0);
    ctx->gpr[110] = r110; ctx->gpr[111] = r111; ctx->gpr[112] = r112; ctx->gpr[113] = spu_ls_read128(ctx, e + 16u);
    ctx->gpr[114] = spu_csflt(spu_xshw(spu_rotqmbyi(spu_ls_read128(ctx, r110._u32[0] + 32u * lp), -2)), 131);
    ctx->gpr[115] = m[0]; ctx->gpr[116] = m[1]; ctx->gpr[117] = m[2]; ctx->gpr[118] = s2; ctx->gpr[119] = s1; ctx->gpr[120] = eye;
    ctx->gpr[121] = r121; ctx->gpr[122] = spu_cwd(nr1, 4); ctx->gpr[123] = spu_ls_read128(ctx, NK_K);
    ctx->gpr[124] = spu_splat_u32(4u * lp); ctx->gpr[125] = r125; ctx->gpr[127] = r127;
    return 1;
}

/* ---- 0x4360: the picture's edge ----------------------------------------------------------------------------------- */
#define NE_LEN 0x344u
#define NE_CODE_HASH 0xC5050F28B273EEBBull
static int g_ne_image;                                         /* 0 not looked at, 1 the one, -1 another */
static __attribute__((noinline)) int ne_image_ok(const spu_context* ctx)
{
    static const uint16_t places[3][2] = { { 0x84, 0x00 }, { 0x214, 0x10 }, { 0x218, 0x20 } };
    const uint8_t* const ls = ctx->ls;
    uint64_t h = 1; int ok = 1; unsigned p = 0;
    for (uint32_t o = 0; o < NE_LEN; o += 4) {
        uint32_t w = nk_be32(ls, NE_AT + o);
        if (p < 3 && places[p][0] == o) {                      /* lqr of a constant */
            ok &= (w & 0xFF800000u) == 0x33800000u && ((NE_AT + o + (((w >> 7) & 0xFFFFu) << 2)) & (SPU_LS_SIZE - 1u)) == NE_K + places[p][1];
            w &= 0xFF80007Fu; p++;
        } else if (w >> 25 == 0x08 || w >> 25 == 0x09 || w >> 21 == 0x1AC) w = 1;
        h = nk_mix(h, w);
    }
    for (uint32_t a = NE_K; a < NE_K + 0x30u; a += 4) h = nk_mix(h, nk_be32(ls, a));
    ok &= h == NE_CODE_HASH;
#ifdef NK_HARNESS
    if (!ok) fprintf(stderr, "[grid] edge: code %016llX\n", (unsigned long long)h);
#endif
    if (!ok) { fprintf(stderr, "[grid] other code than expected: the lifted function runs\n"); fflush(stderr); }
    return g_ne_image = ok ? 1 : -1;
}
/* a / b as the PS3 code does it: the estimate, then one step */
static u128 ne_div(u128 a, u128 b)
{
    const u128 e = spu_fi(b, spu_frest(b)), q = spu_fm(a, e);
    return spu_fma(spu_fnms(q, b, a), e, q);
}
/* the distance from the middle along one side: ((i + 0.5) / n - 0.5) * 2 */
static u128 ne_side(uint32_t i, u128 n)
{
    const u128 half = spu_ilhu(0x3F00), d = spu_fs(ne_div(spu_fa(spu_cuflt(spu_splat_u32(i), 155), half), spu_csflt(n, 155)), half);
    return spu_fa(d, d);
}
/* the factor: 1 / (max(x x + y y, 3/4) / (3/4)) ^ 16, by the logarithm and the power the PS3's library has */
static u128 ne_factor(u128 x, u128 yy)
{
#define NE_F(w) spu_splat_u32(w)
    const u128 zero = spu_il(0), one = NE_F(0x3F800000u), lim = NE_F(0x3F400000u);
    const u128 dd = spu_fma(x, x, yy), d = ne_div(spu_selb(dd, lim, spu_fcgt(lim, dd)), lim);
    /* log2 */
    const u128 a = spu_andc(d, NE_F(0x80000000u)), m = spu_selb(a, NE_F(0x3F000000u), NE_F(0x7F800000u)), ex = spu_rotmi(spu_and(a, NE_F(0x7F800000u)), -23);
    const u128 low = spu_fcgt(NE_F(0x3F3504F3u), m), m2 = spu_selb(m, spu_fa(m, m), low), e = spu_csflt(spu_selb(spu_ai(ex, -126), spu_ai(ex, -127), low), 155);
    const u128 s = spu_fa(m2, one), f = spu_fs(m2, one), ri = spu_fi(s, spu_frest(s)), z0 = spu_fm(f, ri);
    const u128 z = spu_fma(spu_fnms(s, ri, NE_F(0x3F800001u)), z0, z0), zz = spu_fm(z, z);
    const u128 k = spu_fma(spu_fma(zz, NE_F(0x3E990214u), NE_F(0x3ECCAE10u)), zz, NE_F(0x3F2AAABFu));
    const u128 lg = spu_fma(f, NE_F(0x32A5705Fu), spu_fm(spu_fm(z, spu_fms(k, zz, f)), NE_F(0x3FB8AA3Bu)));
    const u128 none = spu_fceq(a, zero), l = spu_selb(spu_fa(spu_fma(f, NE_F(0x3FB8AA3Au), e), lg), none, none);
    /* 2 ^ (16 l) */
    const u128 t = spu_fm(l, NE_F(0x41800000u));
    const u128 i = spu_cflts(spu_fa(t, spu_andc(NE_F(0x3F7FFFFFu), spu_rotmai(t, -31))), 173), h = spu_shli(spu_ai(i, 126), 23);
    const u128 g = spu_fm(spu_fs(spu_csflt(i, 155), t), NE_F(0x3F317217u)), g2 = spu_fm(g, g);
    const u128 p0 = spu_fma(g, spu_fma(g, spu_fma(g, NE_F(0xB9142E40u), NE_F(0x3AAE4F6Fu)), NE_F(0xBC08026Du)), NE_F(0x3D2AA0E5u));
    const u128 p1 = spu_fma(g, spu_fma(g, spu_fma(g, NE_F(0xBE2AAA4Fu), NE_F(0x3EFFFFFDu)), NE_F(0xBF800000u)), one);
    u128 v = spu_fm(spu_fma(spu_fm(g2, g2), p0, p1), spu_fa(h, h));
    v = spu_selb(v, NE_F(0x7FFFFFFFu), spu_fcgt(t, NE_F(0x4300FFFFu)));
    v = spu_selb(spu_selb(v, zero, spu_fcgt(NE_F(0xC2FC0000u), t)), zero, spu_fceq(d, zero));
    return ne_div(one, v);
#undef NE_F
}
/* The factors by size. The game has one size; a few more are kept, any other is the lifted code's. */
#define NE_SIZES 4
#define NE_MAXPIX 0x4000u
static struct { uint32_t size; float* f; } g_ne_tab[NE_SIZES];
static volatile long g_ne_lock;
static __attribute__((noinline)) const float* ne_table_new(uint32_t w, uint32_t h)
{
    if (w * h > NE_MAXPIX || __atomic_exchange_n(&g_ne_lock, 1, __ATOMIC_ACQUIRE)) return NULL;
    float* f = NULL; int i = 0;
    while (i < NE_SIZES && __atomic_load_n(&g_ne_tab[i].size, __ATOMIC_ACQUIRE) && g_ne_tab[i].size != (w << 16 | h)) i++;
    if (i < NE_SIZES && g_ne_tab[i].size) f = g_ne_tab[i].f;
    else if (i < NE_SIZES && (f = (float*)malloc(((size_t)w * h + 8u) * 4u)) != NULL) {
        int ok = 1;
        for (uint32_t y = 0; y < h; y++) {
            const u128 sy = ne_side(y, spu_splat_u32(h)), yy = spu_fm(sy, sy);
            for (uint32_t x = 0; x < w; x++) {
                uint32_t v = ne_factor(ne_side(x, spu_splat_u32(w)), yy)._u32[0];
                ok &= v <= 0x7FFFFFFFu;                        /* never below 0 */
                if (v > 0x53800000u) v = 0x53800000u;          /* 2^40 does what more would do: every byte is full */
                memcpy(&f[y * w + x], &v, 4);
            }
        }
        for (uint32_t x = 0; x < 8; x++) f[w * h + x] = 0.0f;
        if (ok) { g_ne_tab[i].f = f; __atomic_store_n(&g_ne_tab[i].size, w << 16 | h, __ATOMIC_RELEASE); }
        else { free(f); f = NULL; g_ne_image = -1; }
    }
    __atomic_store_n(&g_ne_lock, 0, __ATOMIC_RELEASE);
    return f;
}
NK_INLINE const float* ne_table(uint32_t w, uint32_t h)
{
    for (int i = 0; i < NE_SIZES; i++) if (__atomic_load_n(&g_ne_tab[i].size, __ATOMIC_ACQUIRE) == (w << 16 | h)) return g_ne_tab[i].f;
    return ne_table_new(w, h);
}
NK_INLINE __m256i ne_pixels(__m256i px, const float* f, __m256i first)
{
    const __m256 k = _mm256_loadu_ps(f), full = _mm256_set1_ps(2147483648.0f);
    const __m256i ff = _mm256_set1_epi32(0xFF);
    __m256i o = first;
#define NE_C(sh) do { const __m256 p = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_and_si256(_mm256_srli_epi32(px, sh), ff)), k); \
        const __m256i i = _mm256_or_si256(_mm256_cvttps_epi32(p), nk_si(_mm256_cmp_ps(p, full, _CMP_GE_OQ))); \
        o = _mm256_or_si256(o, _mm256_slli_epi32(_mm256_and_si256(i, ff), sh)); } while (0)
    NE_C(8); NE_C(16); NE_C(24);
#undef NE_C
    return o;
}
/* The function up to its last pixel; 1: the registers are the loop head's (NE_AT + 0x70) there. 0: nothing was changed. */
static __attribute__((noinline)) int ne_run(spu_context* ctx)
{
    uint8_t* const ls = ctx->ls;
    const u128 r3 = ctx->gpr[3];
    const uint32_t s = r3._u32[0];
    if (s > SPU_LS_SIZE - 0x490u) return 0;
    /* as the function reads them */
    const u128 r41 = spu_rotqby(spu_ls_read128(ctx, s + 1158u), spu_ai(spu_a(r3, spu_il(1158)), 14)), r37 = spu_rotqby(spu_ls_read128(ctx, s + 1156u), spu_ai(spu_a(r3, spu_il(1156)), 14));
    const u128 r38 = spu_rotqby(spu_ls_read128(ctx, s + 0x480u), r3);
    const uint32_t w = r37._u32[0] & 0xFFFFu, h = r41._u32[0] & 0xFFFFu, to = r38._u32[0], n = w * h;
    if (!w || !h || w > 0x4000u || h > 0x4000u || n < 8u || (to & 3u) || !NK_IN(to, 4u * n) || !NK_APART(to, 4u * n, NE_K, 0x30u)) return 0;
    const float* const f = ne_table(w, h);
    if (!f) return 0;
    const u128 a = spu_cflts(spu_splat_u32(ctx->gpr[4]._u32[0]), 165), b = spu_and(a, spu_cgti(a, 0)), r36 = spu_selb(spu_il(255), b, spu_cgt(spu_il(255), b));
    const __m256i first = _mm256_set1_epi32((int)(r36._u32[0] & 0xFFu));
    uint32_t i = 0;
    uint8_t* const p = ls + to;
    for (; i + 8u < n; i += 8) _mm256_storeu_si256((__m256i*)(p + 4u * i), ne_pixels(_mm256_loadu_si256((const __m256i*)(p + 4u * i)), f + i, first));
    if (i + 1u < n) {                                          /* up to seven more, not the last */
        const __m256i m = _mm256_cmpgt_epi32(_mm256_set1_epi32((int)(n - 1u - i)), _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7));
        _mm256_maskstore_epi32((int*)(p + 4u * i), m, ne_pixels(_mm256_maskload_epi32((const int*)(p + 4u * i), m), f + i, first));
    }
    const uint32_t x = w - 1u, y = h - 1u;
    const u128 low = spu_splat_u32(0xFFFFu), row = spu_a(r38, spu_splat_u32(4u * w * y)), sy = ne_side(y, spu_and(r41, low));    /* the other lanes too */
    ctx->gpr[31] = spu_a(row, spu_splat_u32(4u * x));
    ctx->gpr[32] = spu_splat_u32(x << 16 | x); ctx->gpr[33] = spu_fm(sy, sy); ctx->gpr[35] = spu_csflt(spu_and(r37, low), 155);
    ctx->gpr[36] = r36; ctx->gpr[37] = r37; ctx->gpr[38] = row; ctx->gpr[39] = spu_splat_u32(y << 16 | y);
    ctx->gpr[40] = r37; ctx->gpr[41] = r41; ctx->gpr[42] = r41;
    return 1;
}

/* GT5_GRID=2: the native way (run, then the lifted code from "rest") and the lifted one from the same start; registers and
 * the whole local store compared; the lifted result stays. */
typedef SPU_SV void (*nk_fn)(spu_context*);
static __attribute__((noinline)) void nk_compare(spu_context* ctx, int (*run)(spu_context*), nk_fn rest, nk_fn orig)
{
    uint8_t* const save = (uint8_t*)malloc(2u * SPU_LS_SIZE);
    if (!save) { orig(ctx); return; }
    static u128 g0[128], g1[128];                              /* one thread at a time: below */
    static volatile long busy;
    if (__atomic_exchange_n(&busy, 1, __ATOMIC_ACQUIRE)) { free(save); orig(ctx); return; }
    const uint32_t steps = ctx->steps;
    memcpy(save, ctx->ls, SPU_LS_SIZE); memcpy(g0, ctx->gpr, sizeof g0);
    ctx->steps = 0; g_spu_trampoline_fn = 0;
    const int took = run(ctx);
    if (took) {
        rest(ctx);
        while (g_spu_trampoline_fn && (ctx->pc & SPU_LS_MASK) != (g0[0]._u32[0] & SPU_LS_MASK)) { void (*const f)(spu_context*) = g_spu_trampoline_fn; g_spu_trampoline_fn = 0; f(ctx); }
        memcpy(save + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE); memcpy(g1, ctx->gpr, sizeof g1);
    }
    memcpy(ctx->ls, save, SPU_LS_SIZE); memcpy(ctx->gpr, g0, sizeof g0);
    ctx->steps = steps; g_spu_trampoline_fn = 0;
    orig(ctx);
    if (took && !g_spu_trampoline_fn) {                        /* not when an interrupt took it away on the way */
        const long long c = __atomic_add_fetch(&g_nk_cmp, 1, __ATOMIC_RELAXED);
        const int regs = memcmp(g1, ctx->gpr, sizeof g1), store = memcmp(save + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE);
        if (regs || store) {
            const long long bad = __atomic_add_fetch(&g_nk_bad, 1, __ATOMIC_RELAXED);
            int r = 0; uint32_t o = 0;
            while (r < 128 && !memcmp(&g1[r], &ctx->gpr[r], 16)) r++;
            while (o < SPU_LS_SIZE && save[SPU_LS_SIZE + o] == ctx->ls[o]) o++;
            if (bad <= 8) fprintf(stderr, "[grid] MISMATCH: first register %d, first byte %05X\n", r, o);
        }
        if ((c & 0xFF) == 0) { fprintf(stderr, "[grid] compared %lld, MISMATCH %lld\n", c, (long long)g_nk_bad); fflush(stderr); }
    }
    __atomic_store_n(&busy, 0, __ATOMIC_RELEASE);
    free(save);
}

SPU_SV void NK_NATIVE(spu_context* ctx)
{
    int on = g_nk_on;
    if (NK_UNLIKELY(on < 0)) on = nk_init();
    NK_STAT(0);
#ifndef NK_HARNESS
    if (NK_UNLIKELY(gt5_fineglass_on())) {
        uint32_t r[10];
        for (int i = 0; i < 10; i++) r[i] = NK_R(3 + i);
        gt5_fineglass_rows(ctx->ls, r);
    }
#endif
    if (NK_LIKELY(on) && !NATIVE_GEO_IRQ_PENDING(ctx) && (g_spu_ls_rdiag | g_spu_ls_wdiag) == 0 && (_mm_getcsr() & SPU_MXCSR_RZFZ) == SPU_MXCSR_RZFZ &&
        (NK_LIKELY(g_nk_image > 0) || (g_nk_image == 0 && nk_image_ok(ctx) > 0))) {
        if (NK_UNLIKELY(on == 2)) { nk_compare(ctx, nk_run, gt5_w01603480_spu_func_00006550_sv, NK_ORIG); return; }
        if (NK_LIKELY(nk_run(ctx))) { NK_STAT(1); ctx->pc = NK_AT + 0x1D8u; __attribute__((musttail)) return gt5_w01603480_spu_func_00006550_sv(ctx); }
        NK_STAT(2);
    }
    __attribute__((musttail)) return NK_ORIG(ctx);
}

SPU_SV void NE_NATIVE(spu_context* ctx)
{
    int on = g_nk_on;
    if (NK_UNLIKELY(on < 0)) on = nk_init();
    NK_STAT(3);
    if (NK_LIKELY(on) && !NATIVE_GEO_IRQ_PENDING(ctx) && (g_spu_ls_rdiag | g_spu_ls_wdiag) == 0 && (_mm_getcsr() & SPU_MXCSR_RZFZ) == SPU_MXCSR_RZFZ &&
        (NK_LIKELY(g_ne_image > 0) || (g_ne_image == 0 && ne_image_ok(ctx) > 0))) {
        if (NK_UNLIKELY(on == 2)) { nk_compare(ctx, ne_run, gt5_w01603480_spu_func_000043D0_sv, NE_ORIG); return; }
        if (NK_LIKELY(ne_run(ctx))) { NK_STAT(4); ctx->pc = NE_AT + 0x70u; __attribute__((musttail)) return gt5_w01603480_spu_func_000043D0_sv(ctx); }
        NK_STAT(5);
    }
    __attribute__((musttail)) return NE_ORIG(ctx);
}
