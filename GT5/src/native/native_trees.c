/*
 * native_trees.c -- the job that puts the trees beside a track together (w0163FE00; w017A9900 in 2.01 and w01534E80 in
 * 2.11 and 2.17, native_trees_201.c and native_trees_2xx.c), one group of trees at a time: hooked at the test of the loop
 * over a group's visible trees, it does all of them and goes on after the loop.
 *
 * The job runs several times a picture (view, mirrors, reflections, shadows) inside the list of jobs the picture waits
 * for. For each tree it turns the tree's corners to the camera, moves them to their place, finds out for each corner on
 * which side of the picture it lies, works out its light and drops the triangles that lie outside. The light is that of
 * the surroundings (nine numbers a colour) through the tree's own leaves (nine numbers): the game's code multiplies the
 * two sets out again for every corner, though only the last step, the corner's direction, differs. Here:
 *   - the product is made once a tree, the part that belongs to the light once a group;
 *   - two corners at a time, everything about a corner in one go.
 *
 * What comes out is the game's: the same trees, corners and triangles in the same order, with the same positions,
 * directions and colours but for the last bits of a float (the SPU's estimates of 1/sqrt and its power function are
 * not repeated). wip_v0102\deck1221\pmt\trees compares it with the game's code.
 *
 * GT5_TREE_JOB=0: the game's own code. Log: "[tree-job] ..." after 3000 groups, then ever more rarely.
 * Anything unusual (a tree with more corners than NT_MAX, an index outside of the tree's corners, memory that runs
 * short) goes to the game's code, tree by tree. Built with the job's flags (round toward zero, as the lifted code runs).
 */
#include "spu_recomp.h"
#include "spu_helpers.h"
#include "spu_context.h"
#include "native_geo.h"
#include "native_common.h"
#include <stdlib.h>
#include <math.h>
#include <time.h>

/* ---- where things are: version 1.00 (native_trees_201.c and native_trees_2xx.c define the others) */
#ifndef NT_VER
#  define NT_VER 100
#  define NT_ORIG_SV   gt5_w0163FE00_spu_func_000056C0_orig_sv     /* the test of the loop over a group's trees */
#  define NT_NATIVE_SV gt5_w0163FE00_spu_func_000056C0_sv
#  define NT_R_I      113         /* registers: the tree the loop is at, how many, -> its place in the list of trees */
#  define NT_R_N      120
#  define NT_R_LIST   107
#  define NT_R_BASE   96          /* corners and indices written so far */
#  define NT_R_NIDX   103
#  define NT_R_GROUP  105
#  define NT_R_VIEW   108
#  define NT_R_EYE    110
#  define NT_R_STRIDE 106         /* bytes a tree */
#  define NT_R_TREES  114
#  define NT_R_SRCV   116         /* corners (48 bytes), indices, extra bytes a corner: what came in, what goes out */
#  define NT_R_DSTV   115
#  define NT_R_DSTI   95
#  define NT_SRCI(ls, sp) n4_g0(ctx, 118)
#  define NT_R_SRCX   117
#  define NT_DSTX(ls, sp) n4_g0(ctx, 119)
#  define NT_G_EXTRA  72u         /* in the group: how many extra bytes a corner */
SPU_SV void gt5_w0163FE00_spu_func_000056C0_orig_sv(spu_context* ctx);
#endif

/* a tree (LS): position (3 floats), up (3 floats) @16, size (float) @28, then u16: @34 flags, @36 first index, @38 indices,
 * @40 first corner, @42 corners; with light of its own 9 x (colour's 3 numbers, the leaves' number) @48 */
#define NT_F_PLAIN 1u             /* the corners' own colour, no light */
#define NT_F_FACE  2u             /* turned to the camera about both axes, else about the trunk only */
#define NT_F_SIZE  0x20u          /* 1.00: the size comes from the distance */

/* the view block's fields */
#define NT_V_LIGHT  0x000u        /* 9 x colour */
#define NT_V_VIEW   0x090u        /* world -> view, four columns */
#define NT_V_PROJ   0x0D0u        /* view -> picture */
#define NT_V_POWER  0x110u        /* 1.00: exponent, factor, summand of NT_F_SIZE */
#define NT_V_MODE   0x144u        /* 2.11: 0x180 = no camera but a direction (@0x110) */

#define NT_MAX 4096u              /* corners a tree may have here */

/* the light's nine numbers times the leaves' nine: out[k] += c * (leaves[i] * light[j] + leaves[j] * light[i]), once for i == j.
 * The numbers are read out of the game's three programs (sh_table.py beside the tests): the same in all of them. */
typedef struct { uint8_t k, i, j; float c; } nt_term;
#define A0 0.28209478f
#define A1 0.21850968f
#define A2 0.12615663f
#define A3 0.25231326f
#define A4 0.18022375f
#define A5 0.15607835f
#define A6 0.09011188f
static const nt_term nt_terms[] = {
    {0,0,0,A0},{0,1,1,A0},{0,2,2,A0},{0,3,3,A0},{0,4,4,A0},{0,5,5,A0},{0,6,6,A0},{0,7,7,A0},{0,8,8,A0},
    {1,0,1,A0},{1,1,4,A1},{1,1,6,-A2},{1,2,5,A1},{1,3,8,A1},
    {2,0,2,A0},{2,1,5,A1},{2,2,6,A3},{2,3,7,A1},
    {3,0,3,A0},{3,1,8,A1},{3,2,7,A1},{3,3,4,-A1},{3,3,6,-A2},
    {4,0,4,A0},{4,1,1,A1},{4,3,3,-A1},{4,4,6,-A4},{4,5,5,A5},{4,7,7,-A5},
    {5,0,5,A0},{5,1,2,A1},{5,4,5,A5},{5,5,6,A6},{5,7,8,A5},
    {6,0,6,A0},{6,1,1,-A2},{6,2,2,A3},{6,3,3,-A2},{6,4,4,-A4},{6,5,5,A6},{6,6,6,A4},{6,7,7,A6},{6,8,8,-A4},
    {7,0,7,A0},{7,2,3,A1},{7,4,7,-A5},{7,5,8,A5},{7,6,7,A6},
    {8,0,8,A0},{8,1,3,A1},{8,5,7,A5},{8,6,8,-A4},
};
#undef A0
#undef A1
#undef A2
#undef A3
#undef A4
#undef A5
#undef A6

typedef struct {
    __attribute__((aligned(32))) float light[9][9][4];      /* [leaves' number][out][-, r, g, b]: made once a group */
    __attribute__((aligned(32))) float side[4][4];          /* distance to the picture's four sides: sum of side[0..2] * position + side[3] */
} nt_group;

static volatile int nt_on = -1;
static volatile long long nt_groups, nt_trees, nt_corners, nt_left, nt_next = 3000;
static volatile long long nt_ns;

N4_INLINE uint32_t nt_w(const uint8_t* ls, uint32_t a) { uint32_t v; memcpy(&v, ls + (a & (SPU_LS_MASK & ~3u)), 4); return __builtin_bswap32(v); }
N4_INLINE uint32_t nt_h(const uint8_t* ls, uint32_t a) { uint16_t v; memcpy(&v, ls + (a & (SPU_LS_MASK & ~1u)), 2); return __builtin_bswap16(v); }
N4_INLINE float nt_f(const uint8_t* ls, uint32_t a) { const uint32_t v = nt_w(ls, a); float f; memcpy(&f, &v, 4); return f; }
N4_INLINE void nt_put(spu_context* ctx, int r, uint32_t v) { n4_p(ctx, r, _mm_set1_epi32((int)v)); }

static N4_NOINLINE void nt_init(void)
{
    static volatile int lock;
    while (__atomic_exchange_n(&lock, 1, __ATOMIC_ACQUIRE)) _mm_pause();
    if (nt_on < 0) {
        const char* e = getenv("GT5_TREE_JOB");
        const int on = !(e && *e == '0');
        fprintf(stderr, "[tree-job] the trees' corners: %s\n", on ? "native code (GT5_TREE_JOB=0: the game's own)" : "the game's own code (GT5_TREE_JOB=0)");
        fflush(stderr);
        __atomic_store_n(&nt_on, on, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&lock, 0, __ATOMIC_RELEASE);
}

/* ---- once a group: the light's part of the product, the picture's four sides in the world */
static void nt_begin(const spu_context* ctx, uint32_t view, nt_group* g)
{
    const uint8_t* ls = ctx->ls;
    float L[9][3];
    memset(g->light, 0, sizeof g->light);
    for (int i = 0; i < 9; i++) for (int c = 0; c < 3; c++) L[i][c] = nt_f(ls, view + NT_V_LIGHT + 16 * i + 4 * c);
    for (size_t t = 0; t < sizeof nt_terms / sizeof *nt_terms; t++) {
        const nt_term* q = &nt_terms[t];
        for (int c = 0; c < 3; c++) {
            g->light[q->i][q->k][c + 1] += q->c * L[q->j][c];
            if (q->i != q->j) g->light[q->j][q->k][c + 1] += q->c * L[q->i][c];
        }
    }
    float side[4][4];                                       /* in view space: a corner is outside where one is below 0 */
#if NT_VER >= 210                                           /* 2.11: four planes, made ready on the stack */
    const uint32_t pl = n4_g0(ctx, NT_R_PLANES);
    for (int s = 0; s < 4; s++) for (int c = 0; c < 4; c++) side[s][c] = nt_f(ls, pl + 0x20 + 16 * s + 4 * c);
#else                                                       /* before: x and y against w, x = m00 x + m20 z + m30 and so on */
    const float m00 = nt_f(ls, view + NT_V_PROJ), m11 = nt_f(ls, view + NT_V_PROJ + 20), m20 = nt_f(ls, view + NT_V_PROJ + 32),
                m21 = nt_f(ls, view + NT_V_PROJ + 36), m23 = nt_f(ls, view + NT_V_PROJ + 44), m30 = nt_f(ls, view + NT_V_PROJ + 48),
                m31 = nt_f(ls, view + NT_V_PROJ + 52);
    const float a[4][4] = { { -m00, 0, m23 - m20, -m30 }, { m00, 0, m23 + m20, m30 }, { 0, -m11, m23 - m21, -m31 }, { 0, m11, m23 + m21, m31 } };
    memcpy(side, a, sizeof side);
#endif
    for (int s = 0; s < 4; s++) for (int r = 0; r < 4; r++) {
        double v = r == 3 ? side[s][3] : 0.0;
        for (int c = 0; c < 3; c++) v += (double)side[s][c] * nt_f(ls, view + NT_V_VIEW + 16 * r + 4 * c);
        g->side[r][s] = (float)v;
    }
}

typedef struct { float v[3]; } nt_v3;
N4_INLINE nt_v3 nt_cross(nt_v3 a, nt_v3 b)
{
    const nt_v3 r = { { a.v[1] * b.v[2] - a.v[2] * b.v[1], a.v[2] * b.v[0] - a.v[0] * b.v[2], a.v[0] * b.v[1] - a.v[1] * b.v[0] } };
    return r;
}
N4_INLINE nt_v3 nt_norm(nt_v3 a)
{
    const float q = a.v[0] * a.v[0] + a.v[1] * a.v[1] + a.v[2] * a.v[2];
    const float s = q > 0.0f ? 1.0f / _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(q))) : 0.0f;
    const nt_v3 r = { { a.v[0] * s, a.v[1] * s, a.v[2] * s } };
    return r;
}
N4_INLINE __m256 nt_2(const float* p) { return _mm256_broadcast_ps((const __m128*)p); }
N4_INLINE __m256i nt_load(const uint8_t* a, const uint8_t* b, __m256i sw)
{
    return _mm256_shuffle_epi8(_mm256_inserti128_si256(_mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)a)), _mm_loadu_si128((const __m128i*)b), 1), sw);
}

/* one tree; 0 = nothing was done, the game's code has to do it */
static int nt_tree(spu_context* ctx, const nt_group* g, uint32_t tree, uint32_t view, uint32_t extra, uint32_t* pbase, uint32_t* pidx)
{
    uint8_t* ls = ctx->ls;
    const uint32_t flags = nt_h(ls, tree + 34), i0 = nt_h(ls, tree + 36), ni = nt_h(ls, tree + 38), v0 = nt_h(ls, tree + 40), nv = nt_h(ls, tree + 42);
    const uint32_t base = *pbase, n0 = *pidx, tri = ni ? (ni - 1) / 3 + 1 : 0;
    const uint32_t sp = n4_g0(ctx, 1);
    const uint32_t srcv = n4_g0(ctx, NT_R_SRCV) + 48 * v0, dstv = n4_g0(ctx, NT_R_DSTV) + 48 * base;
    const uint32_t srci = NT_SRCI(ls, sp) + 2 * i0, dsti = n4_g0(ctx, NT_R_DSTI);
    const uint32_t srcx = n4_g0(ctx, NT_R_SRCX) + extra * v0, dstx = NT_DSTX(ls, sp) + extra * base;
    (void)sp; (void)view;
    if (N4_UNLIKELY(nv > NT_MAX || (tree & 15u) || (srcv & 15u) || (dstv & 15u) || (srci & 1u) || (dsti & 1u))) return 0;
    if (N4_UNLIKELY(tree + 192 > SPU_LS_SIZE || srcv + 48 * nv > SPU_LS_SIZE || dstv + 48 * nv > SPU_LS_SIZE || srci + 6 * tri > SPU_LS_SIZE
        || dsti + 2 * (n0 + 3 * tri) > SPU_LS_SIZE || srcx + extra * nv > SPU_LS_SIZE || dstx + extra * nv > SPU_LS_SIZE)) return 0;

    /* which way it stands */
    const __m128i eyei = n4_g(ctx, NT_R_EYE);
    float eye[4], pos[4];
    _mm_storeu_ps(eye, _mm_castsi128_ps(eyei));
    for (int c = 0; c < 3; c++) pos[c] = nt_f(ls, tree + 4 * c);
    pos[3] = nt_f(ls, tree + 12);
    const nt_v3 up = nt_norm((nt_v3){ { nt_f(ls, tree + 16), nt_f(ls, tree + 20), nt_f(ls, tree + 24) } });
    nt_v3 to = { { pos[0] - eye[0], pos[1] - eye[1], pos[2] - eye[2] } }, X, Y, Z;
#if NT_VER >= 210
    if (nt_w(ls, view + NT_V_MODE) & 0x180u) for (int c = 0; c < 3; c++) to.v[c] = -eye[c];
#endif
    float size = nt_f(ls, tree + 28);
    if (!(size > 0.0f)) size = 1.0f;
#if NT_VER == 100
    if (flags & NT_F_SIZE) {
        const float q = to.v[0] * to.v[0] + to.v[1] * to.v[1] + to.v[2] * to.v[2];
        const float p = q > 0.0f ? (float)exp2(log2((double)q) * nt_f(ls, view + NT_V_POWER)) : 0.0f;
        size = nt_f(ls, view + NT_V_POWER + 4) * p + nt_f(ls, view + NT_V_POWER + 8);
    }
#endif
    if (flags & NT_F_FACE) {
#if NT_VER < 210
        for (int c = 0; c < 3; c++) to.v[c] = -to.v[c];     /* these versions' trees look the other way */
#endif
        Z = nt_norm(to); X = nt_norm(nt_cross(up, Z)); Y = nt_cross(Z, X);
    } else {
        X = nt_norm(nt_cross(nt_norm(to), up)); Y = up; Z = nt_norm(nt_cross(up, X));
    }
    const float x4[4] = { X.v[0], X.v[1], X.v[2], 0 }, y4[4] = { Y.v[0], Y.v[1], Y.v[2], 0 }, z4[4] = { Z.v[0], Z.v[1], Z.v[2], 0 };
    const __m256 bx = nt_2(x4), by = nt_2(y4), bz = nt_2(z4), at = nt_2(pos), sz = _mm256_set1_ps(size);

    /* its light as a function of a direction (x, y, z): c0 + c1 y + c2 z + c3 x + c4 xy + c5 yz + c6 (3zz - 1) + c7 xz + c8 (xx - yy) */
    __attribute__((aligned(32))) float c9[9][4];
    const int plain = (flags & NT_F_PLAIN) != 0;
    if (!plain) {
        static const float dir[9] = { 0.88622695f, -1.0233267f, 1.0233267f, -1.0233267f, 0.85808553f, -0.85808553f, 0.24770795f, -0.85808553f, 0.42904277f };
        const __m128i swx = _mm_setr_epi8(-1, -1, -1, -1, 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8);
        __m256 s[4]; __m128 s8;
        for (int k = 0; k < 4; k++) s[k] = _mm256_castsi256_ps(_mm256_inserti128_si256(_mm256_castsi128_si256(
            _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(ls + tree + 48 + 32 * k)), swx)), _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(ls + tree + 64 + 32 * k)), swx), 1));
        s8 = _mm_castsi128_ps(_mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(ls + tree + 48 + 128)), swx));
        for (int i = 0; i < 9; i++) {
            const __m256 w = _mm256_set1_ps(nt_f(ls, tree + 48 + 16 * i + 12));
            const float* m = g->light[i][0];
            for (int k = 0; k < 4; k++) s[k] = _mm256_fmadd_ps(w, _mm256_load_ps(m + 8 * k), s[k]);
            s8 = _mm_fmadd_ps(_mm256_castps256_ps128(w), _mm_load_ps(m + 32), s8);
        }
        for (int k = 0; k < 4; k++) _mm256_store_ps(c9[2 * k], s[k]);
        _mm_store_ps(c9[8], s8);
        for (int k = 0; k < 9; k++) _mm_store_ps(c9[k], _mm_mul_ps(_mm_load_ps(c9[k]), _mm_set1_ps(dir[k])));
        _mm_store_ps(c9[0], _mm_sub_ps(_mm_load_ps(c9[0]), _mm_load_ps(c9[6])));
        _mm_store_ps(c9[6], _mm_mul_ps(_mm_load_ps(c9[6]), _mm_set1_ps(3.0f)));
    }

    /* the corners: position, direction, second direction, colour (3 floats each, 48 bytes), two at a time */
    uint8_t out[NT_MAX + 2];                                /* which sides a corner is beyond */
    const __m256i sw = _mm256_broadcastsi128_si256(_mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12));
    const __m256 s0 = nt_2(g->side[0]), s1 = nt_2(g->side[1]), s2 = nt_2(g->side[2]), s3 = nt_2(g->side[3]);
    const __m256 c0 = nt_2(c9[0]), c1 = nt_2(c9[1]), c2 = nt_2(c9[2]), c3 = nt_2(c9[3]), c4 = nt_2(c9[4]), c5 = nt_2(c9[5]), c6 = nt_2(c9[6]),
                 c7 = nt_2(c9[7]), c8 = nt_2(c9[8]);
    const uint8_t* p = ls + srcv; uint8_t* o = ls + dstv;
#define NT_SP(v, k) _mm256_permute_ps((v), (k) * 0x55)
    for (uint32_t v = 0; v < nv; v += 2, p += 96, o += 96) {
        const uint8_t* p1 = v + 1 < nv ? p + 48 : p;
        const __m256i q0 = nt_load(p, p1, sw), q1 = nt_load(p + 16, p1 + 16, sw), q2 = nt_load(p + 32, p1 + 32, sw);
        const __m256 a = _mm256_castsi256_ps(q0), b = _mm256_castsi256_ps(_mm256_alignr_epi8(q1, q0, 12)), t = _mm256_castsi256_ps(_mm256_alignr_epi8(q2, q1, 8));
        const __m256 P = _mm256_fmadd_ps(_mm256_fmadd_ps(bz, NT_SP(a, 2), _mm256_fmadd_ps(by, NT_SP(a, 1), _mm256_mul_ps(bx, NT_SP(a, 0)))), sz, at);
        const __m256 N = _mm256_fmadd_ps(bz, NT_SP(b, 2), _mm256_fmadd_ps(by, NT_SP(b, 1), _mm256_mul_ps(bx, NT_SP(b, 0))));
        const __m256 T = _mm256_fmadd_ps(bz, NT_SP(t, 2), _mm256_fmadd_ps(by, NT_SP(t, 1), _mm256_mul_ps(bx, NT_SP(t, 0))));
        const __m256 e = _mm256_fmadd_ps(s2, NT_SP(P, 2), _mm256_fmadd_ps(s1, NT_SP(P, 1), _mm256_fmadd_ps(s0, NT_SP(P, 0), s3)));
        const uint32_t m = (uint32_t)_mm256_movemask_ps(e);
        out[v] = (uint8_t)(m & 15u); out[v + 1] = (uint8_t)(m >> 4);
        __m256 col = _mm256_castsi256_ps(q2);
        if (!plain) {
            const __m256 x = NT_SP(N, 0), y = NT_SP(N, 1), z = NT_SP(N, 2);
            /* x (c3 + c4 y + c7 z + c8 x) + y (c1 + c5 z - c8 y) + z (c2 + c6 z) + c0 */
            const __m256 u = _mm256_fmadd_ps(x, _mm256_fmadd_ps(c4, y, _mm256_fmadd_ps(c7, z, _mm256_fmadd_ps(c8, x, c3))), c0);
            const __m256 w = _mm256_fmadd_ps(y, _mm256_fnmadd_ps(c8, y, _mm256_fmadd_ps(c5, z, c1)), _mm256_mul_ps(z, _mm256_fmadd_ps(c6, z, c2)));
            col = _mm256_mul_ps(col, _mm256_add_ps(u, w));
        }
        const __m256i o0 = _mm256_shuffle_epi8(_mm256_castps_si256(_mm256_blend_ps(P, NT_SP(N, 0), 0x88)), sw);
        const __m256i o1 = _mm256_shuffle_epi8(_mm256_castps_si256(_mm256_shuffle_ps(N, T, _MM_SHUFFLE(1, 0, 2, 1))), sw);
        const __m256i o2 = _mm256_shuffle_epi8(_mm256_castps_si256(_mm256_blend_ps(col, NT_SP(T, 2), 0x11)), sw);
        _mm_storeu_si128((__m128i*)o, _mm256_castsi256_si128(o0));
        _mm_storeu_si128((__m128i*)(o + 16), _mm256_castsi256_si128(o1));
        _mm_storeu_si128((__m128i*)(o + 32), _mm256_castsi256_si128(o2));
        if (v + 1 < nv) {
            _mm_storeu_si128((__m128i*)(o + 48), _mm256_extracti128_si256(o0, 1));
            _mm_storeu_si128((__m128i*)(o + 64), _mm256_extracti128_si256(o1, 1));
            _mm_storeu_si128((__m128i*)(o + 80), _mm256_extracti128_si256(o2, 1));
        }
    }
#undef NT_SP
    if (extra * nv) memcpy(ls + dstx, ls + srcx, (size_t)extra * nv);

    /* the triangles, but for those with all three corners beyond one side */
    const uint8_t* q = ls + srci; uint8_t* d = ls + dsti + 2 * n0; const uint8_t* const d0 = d;
    for (uint32_t k = 0; k < tri; k++, q += 6) {
        uint16_t w[3];
        memcpy(w, q, 6);
        const uint32_t a = __builtin_bswap16(w[0]) - v0, b = __builtin_bswap16(w[1]) - v0, c = __builtin_bswap16(w[2]) - v0;
        if (N4_UNLIKELY(a >= nv || b >= nv || c >= nv)) return 0;
        w[0] = __builtin_bswap16((uint16_t)(base + a)); w[1] = __builtin_bswap16((uint16_t)(base + b)); w[2] = __builtin_bswap16((uint16_t)(base + c));
        memcpy(d, w, 6);
        d += (out[a] & out[b] & out[c]) ? 0 : 6;
    }
    *pidx = n0 + (uint32_t)(d - d0) / 2;
#if NT_VER == 100
    *pbase = base + nv;
#else
    if (d != d0) *pbase = base + nv;                        /* a tree of which nothing is left takes no room */
#endif
    return 1;
}

static N4_NOINLINE void nt_log(void)
{
    const long long g = nt_groups, nx = nt_next;
    if (g < nx || !__sync_bool_compare_and_swap(&nt_next, nx, nx * 10)) return;
    fprintf(stderr, "[tree-job] %lld groups of trees by native code: %.1f us a group, %.1f trees and %.0f corners in it, %lld trees left to the game's code (GT5_TREE_JOB=0: the game's own)\n",
            g, (double)nt_ns / 1000.0 / (double)g, (double)nt_trees / (double)g, (double)nt_corners / (double)g, nt_left);
    fflush(stderr);
}

#if NT_VER > 100
/* how much of the frame's memory for trees is left: the game's own routine, which looks before every tree. Here it looks
 * once, a few microseconds before the group's part is taken (that looks again, as ever). A tree that would not fit goes
 * to the game's code, which ends the group there. */
static uint32_t nt_free(spu_context* ctx)
{
    ctx->gpr[0] = spu_link(NT_LINK);
    nt_put(ctx, 3, NT_ALLOC);
    n4_p(ctx, 4, n4_lq(ctx->ls, NT_TAG));
    ctx->pc = NT_FREE;
    { const int32_t si = (int32_t)ctx->image_id; ctx->host_depth++; NT_FREE_SV(ctx); spu_drain_call(ctx, NT_LINK); ctx->host_depth--; spu_img_restore(ctx, si); }
    return n4_g0(ctx, 3);
}
#endif

#ifdef NT_TEST          /* the tests: both ways in one program */
void gt5_tree_job_set(int on) { nt_on = on; }
void gt5_tree_job_get(long long* v) { v[0] = nt_trees; v[1] = nt_left; v[2] = nt_groups; v[3] = nt_ns; }
#endif

SPU_SV void NT_NATIVE_SV(spu_context* ctx)
{
    if (N4_UNLIKELY(nt_on < 0)) { const unsigned csr = _mm_getcsr(); _mm_setcsr(0x1F80); nt_init(); _mm_setcsr(csr); }
    const int32_t n = (int32_t)n4_g0(ctx, NT_R_N); int32_t i = (int32_t)n4_g0(ctx, NT_R_I);
    if (!(nt_on > 0) || i >= n || i < 0) { __attribute__((musttail)) return NT_ORIG_SV(ctx); }
    struct timespec ta, tb;
    timespec_get(&ta, TIME_UTC);
    nt_group g;
    const uint32_t view = n4_g0(ctx, NT_R_VIEW), group = n4_g0(ctx, NT_R_GROUP), stride = n4_g0(ctx, NT_R_STRIDE), trees = n4_g0(ctx, NT_R_TREES);
    const uint32_t extra = nt_w(ctx->ls, group + NT_G_EXTRA);
    uint32_t list = n4_g0(ctx, NT_R_LIST), base = n4_g0(ctx, NT_R_BASE), nidx = n4_g0(ctx, NT_R_NIDX);
    const uint32_t base0 = base; const int32_t i0 = i;
#if NT_VER > 100
    const uint32_t room = nt_free(ctx);
#endif
    nt_begin(ctx, view, &g);
    if (N4_LIKELY(extra <= 256u)) for (; i < n; i++, list += 4) {
        const uint32_t tree = trees + stride * nt_w(ctx->ls, list);
#if NT_VER > 100
        const uint32_t nb = base + nt_h(ctx->ls, tree + 42), need = 2 * (24 * nb + nidx + nt_h(ctx->ls, tree + 38)) + nb * extra;
        if (N4_UNLIKELY(room <= need)) break;
#endif
        if (!nt_tree(ctx, &g, tree, view, extra, &base, &nidx)) break;
    }
    nt_put(ctx, NT_R_I, (uint32_t)i); nt_put(ctx, NT_R_LIST, list); nt_put(ctx, NT_R_BASE, base); nt_put(ctx, NT_R_NIDX, nidx);
    timespec_get(&tb, TIME_UTC);
    __atomic_add_fetch(&nt_ns, (tb.tv_sec - ta.tv_sec) * 1000000000LL + (tb.tv_nsec - ta.tv_nsec), __ATOMIC_RELAXED);
    __atomic_add_fetch(&nt_trees, i - i0, __ATOMIC_RELAXED);
    __atomic_add_fetch(&nt_corners, base - base0, __ATOMIC_RELAXED);
    if (i < n) __atomic_add_fetch(&nt_left, 1, __ATOMIC_RELAXED);
    if (__atomic_add_fetch(&nt_groups, 1, __ATOMIC_RELAXED) >= nt_next) nt_log();
    __attribute__((musttail)) return NT_ORIG_SV(ctx);                /* the loop's test: over, or one tree the game's way */
}
