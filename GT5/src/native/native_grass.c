/*
 * native_grass.c -- the grass job (w0163C080; w017A5980 in the 2.xx versions, native_grass_2xx.c), one page of tufts
 * at a time: hooked at the head of the loop over a page's tufts, it does the page and goes on after the drawing.
 *
 * The job runs once a picture and was one of its longest pieces: 7.5 to 8.8 ms on players' PCs on tracks with grass,
 * alone on its SPU, and the picture waits for it. A page (16 KB of local store) holds up to 511 tufts. For each the
 * game's code tests distance, direction and picture edge, works out how far it sways and how much each car's air
 * bends it (all cars, one after another, however far), then sorts the page by distance and writes six vertices a
 * tuft (three in the distance) through a routine called once a vertex. Here:
 *   - eight tufts at a time;
 *   - a car is looked at only where its air reaches: 40 m, tested against the box around the page's visible tufts;
 *   - the order comes from a radix sort; the vertices are put together once a tuft and written straight into the
 *     list's buffer. The vertex that fills a buffer still goes through the game's own routine, which sends it.
 *
 * What comes out is the game's grass: the same tufts, in the same order, with the same positions, colours and
 * texture coordinates but for the last bits of a float (the SPU's estimates of 1/x and 1/sqrt are not repeated) and
 * the order of two tufts at the same distance (closer than 0.02 mm). wip_v0102\deck1221\pmt compares it with the
 * game's code on real jobs.
 *
 * Page (LS): u16 @0 tufts, u16 @2 phase; from +32, 32 bytes each: position (3 floats), colour (3 bytes), kind (byte),
 * normal (3 signed bytes), shade (byte), height, yaw (floats), 4 bytes. Block (LS; the job's state): see NG_ below.
 *
 * GT5_GRASS=0: the game's own code. Log: "[grass] ..." after 3000 pages, then ever more rarely.
 * Anything unusual (more tufts than a page holds, an unknown kind of tuft) goes to the game's code. Built with the job's flags (round toward zero, as the lifted code runs).
 */
#include "spu_recomp.h"
#include "spu_helpers.h"
#include "spu_context.h"
#include "native_geo.h"
#include "native_common.h"
#include <stdlib.h>
#include <math.h>
#include <time.h>

/* ---- where things are: version 1.00 (native_grass_2xx.c defines the others) */
#ifndef NG_2XX
#  define NG_2XX 0
#  define NG_ORIG_SV   gt5_w0163C080_spu_func_000063A0_orig_sv     /* the loop over the page's tufts */
#  define NG_NATIVE_SV gt5_w0163C080_spu_func_000063A0_sv
#  define NG_AFTER(ctx) SPU_DIRECT_SV(ctx, 0x7040, gt5_w0163C080_spu_func_00007040)   /* on after the page's drawing */
#  define NG_VERTEX_SV gt5_w0163C080_spu_func_00004AE0_sv          /* one vertex into the list */
#  define NG_VERTEX    0x4AE0u
#  define NG_LINK      0x5974u                                     /* after a call of it: the link the game's code leaves */
#  define NG_R_BLOCK 83
#  define NG_R_PAGE  87
#  define NG_R_COUNT 97
#  define NG_R_TIME  116
#  define NG_S_WIND  0x130u                                      /* on the stack: the wind over this page */
SPU_SV void gt5_w0163C080_spu_func_000063A0_orig_sv(spu_context* ctx);
#endif
#define NG_R_INDEX 86
#define NG_R_SEEN  90

/* the block's fields */
#define NG_EDGE_A   0x040u      /* the picture's edges */
#define NG_EDGE_B   0x050u
#define NG_ROWS     0x060u      /* world -> view, four rows */
#define NG_SHADE    0x0A0u
#define NG_HEAD     0x0C4u      /* -> the tile's header: 32 bytes a kind of tuft */
#define NG_DRAWN    0x0CCu
#define NG_CAMERA   0x0F0u
#define NG_VIEWDIR  0x100u
#define NG_HEIGHT   0x120u      /* height scale, fade start, farthest, time scale */
#define NG_CARPOS   0x140u
#define NG_CARDIR   0x240u
#define NG_CARAIR   0x340u
#define NG_CARS     0x380u      /* count, 0 = the nearest first */
#define NG_FLAGS    0x390u      /* page, tangents, view as normal, shade and colour as they are */
#define NG_LIST     0x3A4u
#define NG_COLOUR   0x3E0u
#define NG_UV       0x3F0u
#define NG_NORMAL   0x400u
#define NG_TANGENT  0x410u

#define NG_MAX 511u             /* tufts a 16 KB page can hold */
typedef struct { __attribute__((aligned(32))) float v[NG_MAX + 9]; } ng_arr;
typedef struct { __attribute__((aligned(32))) uint32_t v[NG_MAX + 9]; } ng_arri;

/* one page's work space: about 100 KB would not fit a fibre's stack safely, so one a thread */
typedef struct {
    ng_arr x, y, z, dx, dy, dz, inv, h, yaw;
    ng_arri idx, col, nrm;
    __attribute__((aligned(16))) __m128i tl[NG_MAX + 9], tr[NG_MAX + 9], bl[NG_MAX + 9], br[NG_MAX + 9], nt0[NG_MAX + 9], nt1[NG_MAX + 9];
    uint32_t key[NG_MAX + 9];
    uint16_t ord[2][NG_MAX + 9];
    uint8_t far_[NG_MAX + 9];
} ng_work;
static SPU_THREAD_LOCAL ng_work* t_ng;

static float ng_sin150[160];                       /* sin(2 pi k / 150) */
static uint8_t ng_pack[256][8];                    /* the lanes of a mask's set bits, first */
static volatile int ng_on = -1;
static volatile long long ng_pages, ng_tufts, ng_shown, ng_next = 3000;
static volatile long long ng_ns;

static N4_NOINLINE void ng_init(void)
{
    static volatile int lock;
    while (__atomic_exchange_n(&lock, 1, __ATOMIC_ACQUIRE)) _mm_pause();
    if (ng_on < 0) {
        for (int k = 0; k < 160; k++) ng_sin150[k] = (float)sin(k * 6.283185307179586 / 150.0);
        for (int m = 0; m < 256; m++) { int n = 0; for (int b = 0; b < 8; b++) if (m >> b & 1) ng_pack[m][n++] = (uint8_t)b; while (n < 8) ng_pack[m][n++] = 0; }
        const char* e = getenv("GT5_GRASS");
        const int on = !(e && *e == '0');
        fprintf(stderr, "[grass] the grass job's pages: %s\n", on ? "native code (GT5_GRASS=0: the game's own)" : "the game's own code (GT5_GRASS=0)");
        fflush(stderr);
        __atomic_store_n(&ng_on, on, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&lock, 0, __ATOMIC_RELEASE);
}

N4_INLINE uint32_t ng_w(const uint8_t* ls, uint32_t a) { uint32_t v; memcpy(&v, ls + (a & (SPU_LS_MASK & ~3u)), 4); return __builtin_bswap32(v); }
N4_INLINE float ng_fl(const uint8_t* ls, uint32_t a) { const uint32_t v = ng_w(ls, a); float f; memcpy(&f, &v, 4); return f; }
N4_INLINE void ng_sw(uint8_t* ls, uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(ls + (a & (SPU_LS_MASK & ~3u)), &v, 4); }
N4_INLINE __m256 ng_1(float f) { return _mm256_set1_ps(f); }
/* 1 / sqrt(v), good to the last bit or two */
N4_INLINE __m256 ng_rsqrt(__m256 v)
{
    const __m256 e = _mm256_rsqrt_ps(v);
    return _mm256_fmadd_ps(_mm256_mul_ps(e, ng_1(0.5f)), _mm256_fnmadd_ps(_mm256_mul_ps(v, e), e, ng_1(1.0f)), e);
}
N4_INLINE __m256 ng_dot(__m256 ax, __m256 ay, __m256 az, __m256 bx, __m256 by, __m256 bz)
{
    return _mm256_fmadd_ps(az, bz, _mm256_fmadd_ps(ay, by, _mm256_mul_ps(ax, bx)));
}
/* sin and cos of any angle the job meets (the job's own polynomials) */
N4_INLINE void ng_sincos(__m256 x, __m256* s, __m256* c)
{
    const __m256i n = _mm256_cvtps_epi32(_mm256_round_ps(_mm256_mul_ps(x, ng_1(0.63661975f)), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC));
    const __m256 nf = _mm256_cvtepi32_ps(n);
    const __m256 r = _mm256_fnmadd_ps(nf, ng_1(7.5497894e-8f), _mm256_fnmadd_ps(nf, ng_1(1.5707962513f), x));
    const __m256 r2 = _mm256_mul_ps(r, r);
    const __m256 ps = _mm256_fmadd_ps(_mm256_fmadd_ps(_mm256_fmadd_ps(r2, ng_1(-0.000195152956f), ng_1(0.00833216123f)), r2, ng_1(-0.166666552f)), _mm256_mul_ps(r2, r), r);
    const __m256 pc = _mm256_fmadd_ps(_mm256_fmadd_ps(_mm256_fmadd_ps(r2, ng_1(-0.00136027730f), ng_1(0.0416566208f)), r2, ng_1(-0.499999017f)), r2, ng_1(1.0f));
    const __m256 odd = _mm256_castsi256_ps(_mm256_slli_epi32(n, 31));
    const __m256 sg = _mm256_castsi256_ps(_mm256_slli_epi32(_mm256_srli_epi32(n, 1), 31));
    const __m256 cg = _mm256_castsi256_ps(_mm256_slli_epi32(_mm256_srli_epi32(_mm256_add_epi32(n, _mm256_set1_epi32(1)), 1), 31));
    *s = _mm256_xor_ps(_mm256_blendv_ps(ps, pc, odd), sg);
    *c = _mm256_xor_ps(_mm256_blendv_ps(pc, ps, odd), cg);
}
/* eight records of 32 bytes: word k of all eight in r[k] */
N4_INLINE void ng_transpose(__m256i r[8])
{
    const __m256i a0 = _mm256_unpacklo_epi32(r[0], r[1]), a1 = _mm256_unpackhi_epi32(r[0], r[1]), a2 = _mm256_unpacklo_epi32(r[2], r[3]), a3 = _mm256_unpackhi_epi32(r[2], r[3]);
    const __m256i a4 = _mm256_unpacklo_epi32(r[4], r[5]), a5 = _mm256_unpackhi_epi32(r[4], r[5]), a6 = _mm256_unpacklo_epi32(r[6], r[7]), a7 = _mm256_unpackhi_epi32(r[6], r[7]);
    const __m256i b0 = _mm256_unpacklo_epi64(a0, a2), b1 = _mm256_unpackhi_epi64(a0, a2), b2 = _mm256_unpacklo_epi64(a1, a3), b3 = _mm256_unpackhi_epi64(a1, a3);
    const __m256i b4 = _mm256_unpacklo_epi64(a4, a6), b5 = _mm256_unpackhi_epi64(a4, a6), b6 = _mm256_unpacklo_epi64(a5, a7), b7 = _mm256_unpackhi_epi64(a5, a7);
    r[0] = _mm256_permute2x128_si256(b0, b4, 0x20); r[1] = _mm256_permute2x128_si256(b1, b5, 0x20); r[2] = _mm256_permute2x128_si256(b2, b6, 0x20); r[3] = _mm256_permute2x128_si256(b3, b7, 0x20);
    r[4] = _mm256_permute2x128_si256(b0, b4, 0x31); r[5] = _mm256_permute2x128_si256(b1, b5, 0x31); r[6] = _mm256_permute2x128_si256(b2, b6, 0x31); r[7] = _mm256_permute2x128_si256(b3, b7, 0x31);
}
/* four arrays of eight words -> eight quadwords as the local store has them */
N4_INLINE void ng_quads(__m128i* out, __m256 a, __m256 b, __m256 c, __m256 d)
{
    const __m256i sw = _mm256_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12, 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
    const __m256 ab0 = _mm256_unpacklo_ps(a, b), ab1 = _mm256_unpackhi_ps(a, b), cd0 = _mm256_unpacklo_ps(c, d), cd1 = _mm256_unpackhi_ps(c, d);
    const __m256i q0 = _mm256_shuffle_epi8(_mm256_castps_si256(_mm256_shuffle_ps(ab0, cd0, 0x44)), sw), q1 = _mm256_shuffle_epi8(_mm256_castps_si256(_mm256_shuffle_ps(ab0, cd0, 0xEE)), sw);
    const __m256i q2 = _mm256_shuffle_epi8(_mm256_castps_si256(_mm256_shuffle_ps(ab1, cd1, 0x44)), sw), q3 = _mm256_shuffle_epi8(_mm256_castps_si256(_mm256_shuffle_ps(ab1, cd1, 0xEE)), sw);
    _mm_storeu_si128(out + 0, _mm256_castsi256_si128(q0)); _mm_storeu_si128(out + 1, _mm256_castsi256_si128(q1)); _mm_storeu_si128(out + 2, _mm256_castsi256_si128(q2)); _mm_storeu_si128(out + 3, _mm256_castsi256_si128(q3));
    _mm_storeu_si128(out + 4, _mm256_extracti128_si256(q0, 1)); _mm_storeu_si128(out + 5, _mm256_extracti128_si256(q1, 1)); _mm_storeu_si128(out + 6, _mm256_extracti128_si256(q2, 1)); _mm_storeu_si128(out + 7, _mm256_extracti128_si256(q3, 1));
}

/* a kind of tuft, from the tile's header */
typedef struct { float w, h, u, v, du, dv; uint32_t turned; __m128i uv[5]; } ng_kind;   /* uv: 0 0, u 0, 0 v, u v, half-u v */

/* The page's tufts that can be seen, eight at a time, into the work space. Returns how many. */
static N4_NOINLINE uint32_t ng_look(const uint8_t* ls, uint32_t page, uint32_t blk, uint32_t count, ng_work* w)
{
    const __m256i sw = _mm256_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12, 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
    const __m256 cx = ng_1(ng_fl(ls, blk + NG_CAMERA)), cy = ng_1(ng_fl(ls, blk + NG_CAMERA + 4)), cz = ng_1(ng_fl(ls, blk + NG_CAMERA + 8));
    const __m256 vx = ng_1(ng_fl(ls, blk + NG_VIEWDIR)), vy = ng_1(ng_fl(ls, blk + NG_VIEWDIR + 4)), vz = ng_1(ng_fl(ls, blk + NG_VIEWDIR + 8));
    const __m256 hs = ng_1(ng_fl(ls, blk + NG_HEIGHT)), rmax = ng_1(1.0f / ng_fl(ls, blk + NG_HEIGHT + 8));
    const __m256 a1 = ng_1(ng_fl(ls, blk + NG_EDGE_A + 4)), a2 = ng_1(ng_fl(ls, blk + NG_EDGE_A + 8)), a3 = ng_1(ng_fl(ls, blk + NG_EDGE_A + 12));
    const __m256 b0 = ng_1(ng_fl(ls, blk + NG_EDGE_B)), b1 = ng_1(ng_fl(ls, blk + NG_EDGE_B + 4)), b2 = ng_1(ng_fl(ls, blk + NG_EDGE_B + 8)), b3 = ng_1(ng_fl(ls, blk + NG_EDGE_B + 12));
    __m256 m[4][3];
    for (int r = 0; r < 4; r++) for (int c = 0; c < 3; c++) m[r][c] = ng_1(ng_fl(ls, blk + NG_ROWS + 16 * r + 4 * c));
    const __m256 one = ng_1(1.0f), zero = _mm256_setzero_ps(), sign = ng_1(-0.0f);
    uint32_t n = 0;
    for (uint32_t i = 0; i < count; i += 8) {
        const uint8_t* p = ls + page + 32 + 32 * i;
        __m256i r[8];
        const uint32_t k = count - i < 8 ? count - i : 8;
        for (uint32_t j = 0; j < 8; j++) r[j] = _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)(p + 32 * (j < k ? j : 0))), sw);
        ng_transpose(r);
        const __m256 x = _mm256_castsi256_ps(r[0]), y = _mm256_castsi256_ps(r[1]), z = _mm256_castsi256_ps(r[2]);
        const __m256 dx = _mm256_sub_ps(x, cx), dy = _mm256_sub_ps(y, cy), dz = _mm256_sub_ps(z, cz);
        const __m256 inv = ng_rsqrt(ng_dot(dx, dy, dz, dx, dy, dz));
        const __m256 ux = _mm256_mul_ps(dx, inv), uy = _mm256_mul_ps(dy, inv), uz = _mm256_mul_ps(dz, inv);
        /* nearer than a metre, too far, behind the camera */
        __m256 in = _mm256_and_ps(_mm256_cmp_ps(inv, one, _CMP_LT_OQ), _mm256_cmp_ps(inv, rmax, _CMP_GT_OQ));
        in = _mm256_and_ps(in, _mm256_cmp_ps(ng_dot(ux, uy, uz, vx, vy, vz), zero, _CMP_GE_OQ));
        const __m256 h = _mm256_mul_ps(_mm256_castsi256_ps(r[5]), hs);
        /* outside the picture */
        __m256 c[3];
        for (int q = 0; q < 3; q++) c[q] = _mm256_fmadd_ps(z, m[2][q], _mm256_fmadd_ps(y, m[1][q], _mm256_fmadd_ps(x, m[0][q], m[3][q])));
        const __m256 R = _mm256_mul_ps(c[2], b1), nR = _mm256_xor_ps(R, sign), U = _mm256_fmadd_ps(c[2], b2, a2), V = _mm256_fmadd_ps(c[2], b3, b0);
        in = _mm256_andnot_ps(_mm256_cmp_ps(_mm256_fmadd_ps(_mm256_add_ps(c[0], h), a1, U), nR, _CMP_LT_OQ), in);
        in = _mm256_andnot_ps(_mm256_cmp_ps(_mm256_fmadd_ps(_mm256_sub_ps(c[1], h), a3, V), R, _CMP_GT_OQ), in);
        in = _mm256_andnot_ps(_mm256_cmp_ps(_mm256_fmadd_ps(_mm256_add_ps(c[1], h), a3, V), nR, _CMP_LT_OQ), in);
        in = _mm256_andnot_ps(_mm256_cmp_ps(_mm256_fmadd_ps(_mm256_sub_ps(c[0], h), a1, U), R, _CMP_GT_OQ), in);
        const uint32_t mask = (uint32_t)_mm256_movemask_ps(in) & (0xFFu >> (8 - k));
        if (!mask) continue;
        const __m256i sel = _mm256_cvtepu8_epi32(_mm_loadl_epi64((const __m128i*)ng_pack[mask]));
#define NG_PUT(A, V) _mm256_storeu_ps(w->A.v + n, _mm256_permutevar8x32_ps((V), sel))
        NG_PUT(x, x); NG_PUT(y, y); NG_PUT(z, z); NG_PUT(dx, ux); NG_PUT(dy, uy); NG_PUT(dz, uz); NG_PUT(inv, inv); NG_PUT(h, h);
        NG_PUT(yaw, _mm256_castsi256_ps(r[6]));
#undef NG_PUT
#define NG_PUTI(A, V) _mm256_storeu_si256((__m256i*)(w->A.v + n), _mm256_permutevar8x32_epi32((V), sel))
        NG_PUTI(col, r[3]); NG_PUTI(nrm, r[4]);
        NG_PUTI(idx, _mm256_add_epi32(_mm256_set1_epi32((int)i), _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7)));
#undef NG_PUTI
        n += (uint32_t)__builtin_popcount(mask);
    }
    return n;
}

typedef struct { __m256 x, y, z, dx, dy, dz, air; int moves; } ng_car;

/* The seen tufts' four corners, normal and tangent, colour, and their distance as a sort key. */
static N4_NOINLINE void ng_shape(const uint8_t* ls, uint32_t blk, uint32_t wind, uint32_t n, float t, ng_work* w, const ng_kind* kinds)
{
    const __m256 zero = _mm256_setzero_ps(), one = ng_1(1.0f), half = ng_1(0.5f), sign = ng_1(-0.0f);
    /* the page's wind, as the game's code before the loop left it on the stack */
    const __m256 wx = ng_1(ng_fl(ls, wind)), wy = ng_1(ng_fl(ls, wind + 4)), wz = ng_1(ng_fl(ls, wind + 8));
    const __m256 vx = ng_1(ng_fl(ls, blk + NG_VIEWDIR)), vy = ng_1(ng_fl(ls, blk + NG_VIEWDIR + 4)), vz = ng_1(ng_fl(ls, blk + NG_VIEWDIR + 8));
    /* pad to eight with the last one: then every lane holds a real tuft */
    for (uint32_t i = n; i & 7; i++) {
        w->x.v[i] = w->x.v[n - 1]; w->y.v[i] = w->y.v[n - 1]; w->z.v[i] = w->z.v[n - 1]; w->dx.v[i] = w->dx.v[n - 1]; w->dy.v[i] = w->dy.v[n - 1]; w->dz.v[i] = w->dz.v[n - 1];
        w->inv.v[i] = w->inv.v[n - 1]; w->h.v[i] = w->h.v[n - 1]; w->yaw.v[i] = w->yaw.v[n - 1]; w->idx.v[i] = w->idx.v[n - 1]; w->col.v[i] = w->col.v[n - 1]; w->nrm.v[i] = w->nrm.v[n - 1];
    }
    /* the cars whose air reaches the box around these tufts */
    ng_car car[16];
    int cars = 0;
    const uint32_t nc = ng_w(ls, blk + NG_CARS);
    if (nc) {
        __m256 lx = _mm256_load_ps(w->x.v), hx = lx, ly = _mm256_load_ps(w->y.v), hy = ly, lz = _mm256_load_ps(w->z.v), hz = lz;
        for (uint32_t i = 8; i < n; i += 8) {
            const __m256 x = _mm256_load_ps(w->x.v + i), y = _mm256_load_ps(w->y.v + i), z = _mm256_load_ps(w->z.v + i);
            lx = _mm256_min_ps(lx, x); hx = _mm256_max_ps(hx, x); ly = _mm256_min_ps(ly, y); hy = _mm256_max_ps(hy, y); lz = _mm256_min_ps(lz, z); hz = _mm256_max_ps(hz, z);
        }
        float lo[3], hi[3];
        __attribute__((aligned(32))) float q[8];
#define NG_FOLD(V, F, OUT) do { _mm256_store_ps(q, (V)); float f_ = q[0]; for (int j = 1; j < 8; j++) f_ = F(f_, q[j]); (OUT) = f_; } while (0)
        NG_FOLD(lx, fminf, lo[0]); NG_FOLD(ly, fminf, lo[1]); NG_FOLD(lz, fminf, lo[2]); NG_FOLD(hx, fmaxf, hi[0]); NG_FOLD(hy, fmaxf, hi[1]); NG_FOLD(hz, fmaxf, hi[2]);
#undef NG_FOLD
        for (uint32_t c = 0; c < nc; c++) {
            const float air = ng_fl(ls, blk + NG_CARAIR + 4 * c);
            const int moves = air > 1e-6f;
            if (!moves && !NG_2XX) continue;
            float d2 = 0, p[3];
            for (int k = 0; k < 3; k++) { p[k] = ng_fl(ls, blk + NG_CARPOS + 16 * c + 4 * k); const float d = p[k] < lo[k] ? lo[k] - p[k] : p[k] > hi[k] ? p[k] - hi[k] : 0; d2 += d * d; }
            if (!(d2 < (moves ? 1600.1f : 2.26f))) continue;
            ng_car* o = &car[cars++];
            o->x = ng_1(p[0]); o->y = ng_1(p[1]); o->z = ng_1(p[2]); o->air = ng_1(air); o->moves = moves;
            o->dx = ng_1(ng_fl(ls, blk + NG_CARDIR + 16 * c)); o->dy = ng_1(ng_fl(ls, blk + NG_CARDIR + 16 * c + 4)); o->dz = ng_1(ng_fl(ls, blk + NG_CARDIR + 16 * c + 8));
        }
    }
    const uint32_t tangents = ng_w(ls, blk + NG_FLAGS + 4), viewnormal = ng_w(ls, blk + NG_FLAGS + 8), raw = ng_w(ls, blk + NG_FLAGS + 12);
    const float fade = ng_fl(ls, blk + NG_HEIGHT + 4), farthest = ng_fl(ls, blk + NG_HEIGHT + 8);
    const __m256 fade8 = ng_1(fade), rfade = ng_1(1.0f / (farthest - fade)), keyscale = ng_1(16777200.0f / farthest);
    const __m256 shade = ng_1(ng_fl(ls, blk + NG_SHADE) * (1.0f / 255.0f)), r255 = ng_1(1.0f / 255.0f), k255 = ng_1(255.0f), r127 = ng_1(0.00787401572f);
    const __m256i ff = _mm256_set1_epi32(255);
    __attribute__((aligned(32))) float kw[24], kh[24], kt[24];                    /* 16 kinds: two tables of eight */
    int anyturned = 0;
    for (int k = 0; k < 16; k++) { kw[k] = kinds[k].w; kh[k] = kinds[k].h; kt[k] = kinds[k].turned ? -1.0f : 1.0f; anyturned |= kinds[k].turned != 0; }
    const __m256 kw0 = _mm256_load_ps(kw), kw1 = _mm256_load_ps(kw + 8), kh0 = _mm256_load_ps(kh), kh1 = _mm256_load_ps(kh + 8), kt0 = _mm256_load_ps(kt), kt1 = _mm256_load_ps(kt + 8);
    const __m256 fx = ng_1(ng_fl(ls, blk + NG_NORMAL)), fy = ng_1(ng_fl(ls, blk + NG_NORMAL + 4)), fz = ng_1(ng_fl(ls, blk + NG_NORMAL + 8));
    const __m256 gx = ng_1(ng_fl(ls, blk + NG_TANGENT)), gy = ng_1(ng_fl(ls, blk + NG_TANGENT + 4)), gz = ng_1(ng_fl(ls, blk + NG_TANGENT + 8));

    for (uint32_t i = 0; i < n; i += 8) {
        const __m256 x = _mm256_load_ps(w->x.v + i), y = _mm256_load_ps(w->y.v + i), z = _mm256_load_ps(w->z.v + i);
        const __m256 dx = _mm256_load_ps(w->dx.v + i), dy = _mm256_load_ps(w->dy.v + i), dz = _mm256_load_ps(w->dz.v + i);
        __m256 h = _mm256_load_ps(w->h.v + i);
        /* its own sway: a step of 150 of a turn */
        const __m256i st = _mm256_cvttps_epi32(_mm256_fmadd_ps(_mm256_cvtepi32_ps(_mm256_load_si256((const __m256i*)(w->idx.v + i))), ng_1(62.35f), ng_1(t)));
        const __m256i sa = _mm256_abs_epi32(st), k150 = _mm256_set1_epi32(150);
        __m256i rem = _mm256_sub_epi32(sa, _mm256_mullo_epi32(_mm256_cvttps_epi32(_mm256_mul_ps(_mm256_cvtepi32_ps(sa), ng_1(1.0f / 150.0f))), k150));
        rem = _mm256_add_epi32(rem, _mm256_and_si256(_mm256_srai_epi32(rem, 31), k150));
        rem = _mm256_sub_epi32(rem, _mm256_andnot_si256(_mm256_cmpgt_epi32(k150, rem), k150));
        rem = _mm256_min_epu32(rem, _mm256_set1_epi32(159));
        const __m256 s = _mm256_xor_ps(_mm256_i32gather_ps(ng_sin150, rem, 4), _mm256_and_ps(_mm256_castsi256_ps(st), sign));
        /* the wind, and the air of the cars near it */
        __m256 ax = wx, ay = wy, az = wz;
        for (int c = 0; c < cars; c++) {
            const ng_car* o = &car[c];
            const __m256 ex = _mm256_sub_ps(x, o->x), ey = _mm256_sub_ps(y, o->y), ez = _mm256_sub_ps(z, o->z);
            const __m256 q2 = ng_dot(ex, ey, ez, ex, ey, ez), q = ng_rsqrt(q2);
#if NG_2XX
            /* right beside a car (about a metre and a half) the grass is pushed away and down */
            const __m256 by = o->moves ? _mm256_cmp_ps(q, ng_1(0.67f), _CMP_GT_OQ) : _mm256_cmp_ps(q2, ng_1(2.25f), _CMP_LT_OQ);
            if (_mm256_movemask_ps(by)) {
                const __m256 f = _mm256_mul_ps(_mm256_mul_ps(q2, q), ng_1(0.67f)), g = _mm256_and_ps(_mm256_sub_ps(one, f), by);
                h = _mm256_blendv_ps(h, _mm256_mul_ps(h, f), by);
                ax = _mm256_fmadd_ps(ex, g, ax); ay = _mm256_fmadd_ps(ey, g, ay); az = _mm256_fmadd_ps(ez, g, az);
            }
            if (!o->moves) continue;
            const __m256 in = _mm256_andnot_ps(by, _mm256_cmp_ps(q, ng_1(0.025f), _CMP_GT_OQ));
#else
            const __m256 in = _mm256_cmp_ps(q, ng_1(0.025f), _CMP_GT_OQ);
#endif
            if (!_mm256_movemask_ps(in)) continue;
            const __m256 q4 = _mm256_min_ps(q, ng_1(0.25f));
            const __m256 ux = _mm256_mul_ps(ex, q4), uy = _mm256_mul_ps(ey, q4), uz = _mm256_mul_ps(ez, q4);
            const __m256 behind = _mm256_max_ps(_mm256_mul_ps(_mm256_add_ps(ng_dot(ux, uy, uz, o->dx, o->dy, o->dz), ng_1(0.1f)), ng_1(-2.0f)), zero);
            const __m256 near_ = _mm256_mul_ps(_mm256_min_ps(_mm256_mul_ps(_mm256_sub_ps(q4, ng_1(0.025f)), ng_1(3.0f)), one), o->air);
            const __m256 g = _mm256_and_ps(_mm256_mul_ps(behind, near_), in);
            ax = _mm256_fmadd_ps(ux, g, ax); ay = _mm256_fmadd_ps(uy, g, ay); az = _mm256_fmadd_ps(uz, g, az);
        }
        const __m256i nr = _mm256_load_si256((const __m256i*)(w->nrm.v + i)), co = _mm256_load_si256((const __m256i*)(w->col.v + i));
        const __m256 nx = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_srai_epi32(nr, 24)), r127), ny = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_srai_epi32(_mm256_slli_epi32(nr, 8), 24)), r127);
        const __m256 nz = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_srai_epi32(_mm256_slli_epi32(nr, 16), 24)), r127);
        const __m256i kind = _mm256_and_si256(co, ff);
        const __m256 k8 = _mm256_castsi256_ps(_mm256_slli_epi32(kind, 28));       /* kinds 8 to 15: the second table */
#define NG_KIND(T) _mm256_blendv_ps(_mm256_permutevar8x32_ps(T##0, kind), _mm256_permutevar8x32_ps(T##1, kind), k8)
        /* across: at right angles to the normal and the look, or the tuft's own turn */
        __m256 tx = _mm256_fmsub_ps(ny, dz, _mm256_mul_ps(nz, dy)), ty = _mm256_fmsub_ps(nz, dx, _mm256_mul_ps(nx, dz)), tz = _mm256_fmsub_ps(nx, dy, _mm256_mul_ps(ny, dx));
        if (anyturned) {
            const __m256 own = NG_KIND(kt);
            if (_mm256_movemask_ps(own)) {
                __m256 sn, cs;
                ng_sincos(_mm256_mul_ps(_mm256_load_ps(w->yaw.v + i), half), &sn, &cs);
                const __m256 qx = _mm256_mul_ps(nx, sn), qy = _mm256_mul_ps(ny, sn), qz = _mm256_mul_ps(nz, sn);
                __m256 ox = _mm256_fnmadd_ps(qz, qz, _mm256_fnmadd_ps(qy, qy, _mm256_fmadd_ps(qx, qx, _mm256_mul_ps(cs, cs))));
                __m256 oy = _mm256_fmadd_ps(qx, qy, _mm256_mul_ps(qz, cs)), oz = _mm256_fmsub_ps(qx, qz, _mm256_mul_ps(qy, cs));
                oy = _mm256_add_ps(oy, oy); oz = _mm256_add_ps(oz, oz);
                const __m256 flip = _mm256_and_ps(_mm256_cmp_ps(ng_dot(tx, ty, tz, ox, oy, oz), zero, _CMP_LT_OQ), sign);
                tx = _mm256_blendv_ps(tx, _mm256_xor_ps(ox, flip), own); ty = _mm256_blendv_ps(ty, _mm256_xor_ps(oy, flip), own); tz = _mm256_blendv_ps(tz, _mm256_xor_ps(oz, flip), own);
            }
        }
        const __m256 tl = ng_rsqrt(ng_dot(tx, ty, tz, tx, ty, tz));
        tx = _mm256_mul_ps(tx, tl); ty = _mm256_mul_ps(ty, tl); tz = _mm256_mul_ps(tz, tl);
        const __m256 inv = _mm256_load_ps(w->inv.v + i);
        const __m256 ex = _mm256_sub_ps(x, ng_1(ng_fl(ls, blk + NG_CAMERA))), ey = _mm256_sub_ps(y, ng_1(ng_fl(ls, blk + NG_CAMERA + 4))), ez = _mm256_sub_ps(z, ng_1(ng_fl(ls, blk + NG_CAMERA + 8)));
        const __m256 dist = _mm256_mul_ps(ng_dot(ex, ey, ez, ex, ey, ez), inv);
        const __m256 isfar = _mm256_cmp_ps(dist, fade8, _CMP_GT_OQ);
        _mm256_storeu_si256((__m256i*)(w->key + i), _mm256_cvttps_epi32(_mm256_mul_ps(dist, keyscale)));
        { const uint32_t f = (uint32_t)_mm256_movemask_ps(isfar); for (int j = 0; j < 8; j++) w->far_[i + j] = f >> j & 1; }
        /* colour: the shade and the second colour byte for the shader to light, or the tuft's lit here; it fades with the distance and where it is seen from above */
        const __m256 sh = _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_and_si256(nr, ff)), shade);
#define NG_CH(SH) _mm256_cvttps_epi32(_mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(_mm256_fmadd_ps(_mm256_cvtepi32_ps(_mm256_and_si256(_mm256_srli_epi32(co, SH), ff)), r255, sh), zero), one), k255))
        __m256i rgb;
        if (raw) rgb = _mm256_or_si256(_mm256_slli_epi32(nr, 24), _mm256_and_si256(co, _mm256_set1_epi32(0x00FF0000)));
        else rgb = _mm256_or_si256(_mm256_or_si256(_mm256_slli_epi32(NG_CH(24), 24), _mm256_slli_epi32(NG_CH(16), 16)), _mm256_slli_epi32(NG_CH(8), 8));
#undef NG_CH
        const __m256 nv = _mm256_andnot_ps(sign, ng_dot(nx, ny, nz, vx, vy, vz));
        const __m256 al = _mm256_mul_ps(_mm256_mul_ps(_mm256_fnmadd_ps(_mm256_sub_ps(dist, fade8), rfade, one), k255), _mm256_sub_ps(one, nv));
        const __m256i ca = _mm256_cvttps_epi32(_mm256_max_ps(_mm256_min_ps(al, k255), zero));
        const __m256 colour = _mm256_castsi256_ps(_mm256_or_si256(rgb, ca));
        /* the four corners: the tuft's foot to both sides, its top moved by the wind. In the distance one triangle. */
        const __m256 W = _mm256_mul_ps(h, NG_KIND(kw)), H = _mm256_mul_ps(h, NG_KIND(kh)), sw7 = _mm256_mul_ps(s, ng_1(0.07f));
#undef NG_KIND
        const __m256 near65 = _mm256_mul_ps(W, ng_1(0.65f));
#if NG_2XX
        const __m256 W2 = _mm256_blendv_ps(near65, W, isfar), nh = _mm256_blendv_ps(H, one, isfar);      /* the normal counts by the height */
#else
        const __m256 W2 = _mm256_blendv_ps(_mm256_mul_ps(near65, W), W, isfar), nh = one;
#endif
        const __m256 fs = _mm256_and_ps(_mm256_mul_ps(sw7, W), isfar);
        const __m256 px = _mm256_fmadd_ps(tx, fs, _mm256_fmadd_ps(nx, nh, ax)), py = _mm256_fmadd_ps(ty, fs, _mm256_fmadd_ps(ny, nh, ay)), pz = _mm256_fmadd_ps(tz, fs, _mm256_fmadd_ps(nz, nh, az));
        /* the top's own sway: the side it leans to goes twice as far */
        const __m256 sneg = _mm256_cmp_ps(sw7, zero, _CMP_LT_OQ), hs = _mm256_mul_ps(sw7, half), sl = _mm256_blendv_ps(hs, sw7, sneg), sr = _mm256_blendv_ps(sw7, hs, sneg);
        __m256 pl = _mm256_mul_ps(ng_rsqrt(ng_dot(px, py, pz, px, py, pz)), H);
#if NG_2XX
        const __m256 sway = near65;
#else
        pl = _mm256_blendv_ps(H, pl, isfar);
        const __m256 sway = _mm256_mul_ps(near65, H);
#endif
        const __m256 qx = _mm256_fmadd_ps(px, pl, x), qy = _mm256_fmadd_ps(py, pl, y), qz = _mm256_fmadd_ps(pz, pl, z);
        const __m256 la = _mm256_andnot_ps(isfar, _mm256_fmsub_ps(sway, sl, W2)), lb = _mm256_andnot_ps(isfar, _mm256_fmadd_ps(sway, sr, W2));
        const __m256 bx = _mm256_mul_ps(tx, W2), by = _mm256_mul_ps(ty, W2), bz = _mm256_mul_ps(tz, W2);
        ng_quads(w->tl + i, _mm256_fmadd_ps(tx, la, qx), _mm256_fmadd_ps(ty, la, qy), _mm256_fmadd_ps(tz, la, qz), colour);
        ng_quads(w->tr + i, _mm256_fmadd_ps(tx, lb, qx), _mm256_fmadd_ps(ty, lb, qy), _mm256_fmadd_ps(tz, lb, qz), colour);
        ng_quads(w->bl + i, _mm256_sub_ps(x, bx), _mm256_sub_ps(y, by), _mm256_sub_ps(z, bz), colour);
        ng_quads(w->br + i, _mm256_add_ps(x, bx), _mm256_add_ps(y, by), _mm256_add_ps(z, bz), colour);
        /* what the shader gets as normal and tangent */
        __m256 ox = fx, oy = fy, oz = fz, rx = gx, ry = gy, rz = gz;
        if (tangents) {
            rx = tx; ry = ty; rz = tz;
            if (viewnormal) { ox = _mm256_xor_ps(dx, sign); oy = _mm256_xor_ps(dy, sign); oz = _mm256_xor_ps(dz, sign); }
            else { ox = nx; oy = ny; oz = nz; }
        }
        ng_quads(w->nt0 + i, zero, zero, ox, oy);
        ng_quads(w->nt1 + i, oz, rx, ry, rz);
    }
}

/* near to far (stable), by the 24-bit keys */
static const uint16_t* ng_sort(ng_work* w, uint32_t n)
{
    uint16_t cnt[3][256];
    memset(cnt, 0, sizeof cnt);
    for (uint32_t i = 0; i < n; i++) { const uint32_t k = w->key[i]; cnt[0][k & 255]++; cnt[1][k >> 8 & 255]++; cnt[2][k >> 16 & 255]++; }
    uint16_t *a = w->ord[0], *b = w->ord[1];
    for (uint32_t i = 0; i < n; i++) a[i] = (uint16_t)i;
    for (int d = 0; d < 3; d++) {
        uint32_t at = 0;
        for (int k = 0; k < 256; k++) { const uint32_t c = cnt[d][k]; cnt[d][k] = (uint16_t)at; at += c; }
        const int sh = 8 * d;
        for (uint32_t i = 0; i < n; i++) { const uint16_t o = a[i]; b[cnt[d][w->key[o] >> sh & 255]++] = o; }
        uint16_t* s = a; a = b; b = s;
    }
    return a;
}

/* the vertex that fills the list's buffer, or any while the list is nearly full: the game's own routine */
static N4_NOINLINE void ng_vertex(spu_context* ctx, uint32_t list, __m128i pos, __m128i uv, __m128i nt0, __m128i nt1)
{
    const __m128i p = n4_bswap(pos), t = n4_bswap(uv), a = n4_bswap(nt0), b = n4_bswap(nt1);     /* registers hold host words */
    ctx->gpr[0] = spu_link(NG_LINK);
    n4_p(ctx, 3, _mm_setr_epi32((int)list, 0, 0, 0));
    n4_p(ctx, 4, p);
    n4_p(ctx, 5, _mm_shuffle_epi32(p, 0xFF));                                                   /* colour in every word */
    n4_p(ctx, 6, t);
    n4_p(ctx, 7, _mm_blend_epi16(_mm_shuffle_epi32(a, _MM_SHUFFLE(3, 3, 3, 2)), _mm_shuffle_epi32(b, _MM_SHUFFLE(0, 0, 0, 0)), 0xF0));   /* x y z z */
    n4_p(ctx, 8, _mm_shuffle_epi32(b, _MM_SHUFFLE(3, 3, 2, 1)));
    ctx->pc = NG_VERTEX;
    { const int32_t si = (int32_t)ctx->image_id; ctx->host_depth++; NG_VERTEX_SV(ctx); spu_drain_call(ctx, NG_LINK); ctx->host_depth--; spu_img_restore(ctx, si); }
}

#ifdef NG_TRACE         /* the tests: which rule gave a page to the game's code; other values in the block (NG_POKE) */
#  define NG_NO(k) do { fprintf(stderr, "[grass] page left to the game's code: rule %d\n", (k)); return 0; } while (0)
static void ng_poke(spu_context* ctx)
{
    if (n4_g0(ctx, NG_R_INDEX)) return;
    const uint32_t blk = n4_g0(ctx, NG_R_BLOCK), head = ng_w(ctx->ls, blk + NG_HEAD);
    static int said; if (!said++) for (uint32_t k = 0; k < 16; k++) fprintf(stderr, "[grass] kind %u: %.3f x %.3f, uv %.3f %.3f + %.3f %.3f, flags %X\n", k, ng_fl(ctx->ls, head + 32 * k), ng_fl(ctx->ls, head + 32 * k + 4),
        ng_fl(ctx->ls, head + 32 * k + 8), ng_fl(ctx->ls, head + 32 * k + 12), ng_fl(ctx->ls, head + 32 * k + 16), ng_fl(ctx->ls, head + 32 * k + 20), ng_w(ctx->ls, head + 32 * k + 24));
    for (const char* e = getenv("NG_POKE"); e && *e;) {
        unsigned a, v; int n = 0;
        if (sscanf(e, "%x=%x%n", &a, &v, &n) != 2) break;
        if (a < 0x1000) ng_sw(ctx->ls, blk + a, v); else for (uint32_t k = 0; k < 16; k++) ng_sw(ctx->ls, head + 32 * k + (a & 31), v);       /* 1xxx: a field of every kind */
        e += n; if (*e == ',') e++;
    }
}
#else
#  define NG_NO(k) return 0
#endif
/* The page. 1: done; 0: nothing was changed, the game's code is to do it. */
static N4_NOINLINE int ng_page(spu_context* ctx, uint32_t* looked, uint32_t* shown)
{
    uint8_t* const ls = ctx->ls;
    const uint32_t blk = n4_g0(ctx, NG_R_BLOCK), page = n4_g0(ctx, NG_R_PAGE), count = n4_g0(ctx, NG_R_COUNT);
    if (n4_g0(ctx, NG_R_INDEX) || n4_g0(ctx, NG_R_SEEN) || !count || count > NG_MAX) NG_NO(1);
    if ((blk | page) & 15u || blk > SPU_LS_SIZE - 0x480u || page > SPU_LS_SIZE - 0x4000u) NG_NO(2);
    if (ng_w(ls, blk + NG_CARS) > 16) NG_NO(3);
    const uint32_t head = ng_w(ls, blk + NG_HEAD), list = blk + NG_LIST;
    const float fade = ng_fl(ls, blk + NG_HEIGHT + 4), farthest = ng_fl(ls, blk + NG_HEIGHT + 8);
    if ((head & 15u) || head > SPU_LS_SIZE - 0x200u || !(farthest > fade) || !(farthest > 1.0f) || !(farthest < 1e6f)) NG_NO(4);
    for (uint32_t i = 0, a = page + 32 + 15; i < count; i++, a += 32) if (ls[a] > 15) NG_NO(5);
    const float t = ctx->gpr[NG_R_TIME]._f32[0];
    ng_work* w = t_ng;
    if (!w) { w = (ng_work*)_mm_malloc(sizeof *w, 64); if (!w) return 0; t_ng = w; }

    *looked = count;
    const uint32_t n = ng_look(ls, page, blk, count, w);
    if (!n) return 1;
    ng_kind kinds[16];
    for (uint32_t k = 0; k < 16; k++) {
        const uint32_t a = head + 32 * k; ng_kind* q = &kinds[k];
        q->w = ng_fl(ls, a); q->h = ng_fl(ls, a + 4); q->u = ng_fl(ls, a + 8); q->v = ng_fl(ls, a + 12); q->du = ng_fl(ls, a + 16); q->dv = ng_fl(ls, a + 20);
        q->turned = ng_w(ls, a + 24) & 1u;
        const float u1 = q->u + q->du, v1 = q->v + q->dv, uh = (q->u + u1) * 0.5f;
        q->uv[0] = n4_bswap(n4_i(_mm_setr_ps(q->u, q->v, 0, 0))); q->uv[1] = n4_bswap(n4_i(_mm_setr_ps(u1, q->v, 0, 0)));
        q->uv[2] = n4_bswap(n4_i(_mm_setr_ps(q->u, v1, 0, 0))); q->uv[3] = n4_bswap(n4_i(_mm_setr_ps(u1, v1, 0, 0))); q->uv[4] = n4_bswap(n4_i(_mm_setr_ps(uh, v1, 0, 0)));
    }
    ng_shape(ls, blk, n4_g0(ctx, 1) + NG_S_WIND, n, t, w, kinds);
    const uint16_t* ord = ng_sort(w, n);
    const int away = ng_w(ls, blk + NG_CARS + 4) == 0;                            /* the nearest first */

    uint32_t drawn = 0;
    uint32_t total = ng_w(ls, list), in = ng_w(ls, list + 4);
    const uint32_t most = ng_w(ls, list + 8), cap = ng_w(ls, list + 12);
    uint32_t buf = ng_w(ls, list + 0x18 + 4 * (ng_w(ls, list + 0x20) & 1u));
    for (uint32_t k = 0; k < n; k++) {
        if (!(most > total)) break;                                               /* the list is full */
        const uint32_t i = away ? ord[k] : ord[n - 1 - k];
        const ng_kind* q = &kinds[w->col.v[i] & 15u];
        __m128i pos[6], uv[6];
        const int far_ = w->far_[i], nv = far_ ? 3 : 6;
        if (far_) { pos[0] = w->tl[i]; pos[1] = w->br[i]; pos[2] = w->bl[i]; uv[0] = q->uv[4]; uv[1] = q->uv[0]; uv[2] = q->uv[1]; }
        else {
            pos[0] = pos[3] = w->tl[i]; pos[1] = pos[5] = w->br[i]; pos[2] = w->bl[i]; pos[4] = w->tr[i];
            uv[0] = uv[3] = q->uv[3]; uv[1] = uv[5] = q->uv[0]; uv[2] = q->uv[1]; uv[4] = q->uv[2];
        }
        const __m128i nt0 = w->nt0[i], nt1 = w->nt1[i];
        if (N4_LIKELY(in + (uint32_t)nv < cap && total + (uint32_t)nv <= most && !(buf & 15u) && buf + 48u * cap <= SPU_LS_SIZE)) {
            __m128i* o = (__m128i*)(ls + buf + 48u * in);
            for (int v = 0; v < nv; v++, o += 3) { _mm_storeu_si128(o, pos[v]); _mm_storeu_si128(o + 1, _mm_blend_epi16(uv[v], nt0, 0xF0)); _mm_storeu_si128(o + 2, nt1); }
            in += (uint32_t)nv; total += (uint32_t)nv;
        } else {
            ng_sw(ls, list, total); ng_sw(ls, list + 4, in);
            for (int v = 0; v < nv; v++) ng_vertex(ctx, list, pos[v], uv[v], nt0, nt1);
            total = ng_w(ls, list); in = ng_w(ls, list + 4);
            buf = ng_w(ls, list + 0x18 + 4 * (ng_w(ls, list + 0x20) & 1u));
        }
        drawn++;
        if (k + 1 == n || !(most > total)) {                                      /* the last one's values stay in the block */
            n4_sq(ls, blk + NG_COLOUR, _mm_shuffle_epi32(n4_bswap(pos[0]), 0xFF));
            if (ng_w(ls, blk + NG_FLAGS + 4)) {
                const __m128i a = n4_bswap(nt0), b = n4_bswap(nt1);
                n4_sq(ls, blk + NG_NORMAL, _mm_blend_epi16(_mm_shuffle_epi32(a, _MM_SHUFFLE(3, 3, 3, 2)), _mm_shuffle_epi32(b, 0), 0xF0));
                n4_sq(ls, blk + NG_TANGENT, _mm_shuffle_epi32(b, _MM_SHUFFLE(3, 3, 2, 1)));
            }
        }
    }
    ng_sw(ls, list, total); ng_sw(ls, list + 4, in);
    ng_sw(ls, blk + NG_DRAWN, ng_w(ls, blk + NG_DRAWN) + drawn);
    *shown = drawn;
    return 1;
}

static N4_NOINLINE void ng_log(void)
{
    const long long p = ng_pages, nx = ng_next;
    if (p < nx || !__sync_bool_compare_and_swap(&ng_next, nx, nx * 10)) return;
    fprintf(stderr, "[grass] %lld pages of grass by native code: %.1f us a page, %lld tufts looked at, %lld drawn (GT5_GRASS=0: the game's own)\n",
            p, (double)ng_ns / 1000.0 / (double)p, ng_tufts, ng_shown);
    fflush(stderr);
}

SPU_SV void NG_NATIVE_SV(spu_context* ctx)
{
    if (N4_UNLIKELY(ng_on < 0)) { const unsigned csr = _mm_getcsr(); _mm_setcsr(0x1F80); ng_init(); _mm_setcsr(csr); }
#ifdef NG_TRACE
    ng_poke(ctx);
#endif
    uint32_t looked = 0, shown = 0;
    struct timespec a, b;
    if (ng_on > 0) timespec_get(&a, TIME_UTC);
    if (!(ng_on > 0) || !ng_page(ctx, &looked, &shown)) { __attribute__((musttail)) return NG_ORIG_SV(ctx); }
    timespec_get(&b, TIME_UTC);
    __atomic_add_fetch(&ng_ns, (b.tv_sec - a.tv_sec) * 1000000000LL + (b.tv_nsec - a.tv_nsec), __ATOMIC_RELAXED);
    __atomic_add_fetch(&ng_tufts, looked, __ATOMIC_RELAXED);
    __atomic_add_fetch(&ng_shown, shown, __ATOMIC_RELAXED);
    if (__atomic_add_fetch(&ng_pages, 1, __ATOMIC_RELAXED) >= ng_next) ng_log();
    ctx->gpr[NG_R_SEEN]._u32[0] = ctx->gpr[NG_R_SEEN]._u32[1] = ctx->gpr[NG_R_SEEN]._u32[2] = ctx->gpr[NG_R_SEEN]._u32[3] = 0;
    NG_AFTER(ctx);
}
