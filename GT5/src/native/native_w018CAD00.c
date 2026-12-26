/*
 * native_w018CAD00.c -- the triangle cull of GT5's per-batch geometry job w018CAD00 (workload 4,
 * "GPUSyncArray"), and who does it: the SPU code as on the PS3, or the graphics card.
 *
 * The job (an Edge-style geometry segment: one batch, one draw per job) transforms the batch's
 * vertices, culls its triangles at 0xAB00, packs the kept ones, optionally renumbers the vertices
 * the kept triangles use (vertex map), converts the list to 16-bit triples (0xDF00) and writes its
 * own draw into the command-buffer hole (0x1036C: vertex arrays, SET_INDEX_ARRAY_ADDRESS = ctx+0x11C,
 * BEGIN(TRIANGLES), DRAW_INDEX_ARRAY 3*kept, END, ring-buffer semaphores). It sets no cull, depth or
 * blend state: the draw keeps what the PPU's command stream set before the hole.
 *
 * 0xAB00(r3 list, r4 line, r5 view, r6 batch matrix|0, r7 line|0, r8 scratch, r9 map|0, r10 positions)
 *   list      8 bytes a triangle: i0 i1 i2 pad (u16), kept ones packed in place
 *   r4 line   word0 triangles, word1 vertices, OUT word2 kept, OUT word3 vertices used (map only)
 *   view      byte0 sample pattern, byte1 facing flip (signed > 0), u16 at +8..+15 scissor x w y h,
 *             +0x10 matrix V (rows), +0x50 viewport (scale x, offset x, scale y, offset y)
 *   r6        > 0: batch matrix B (rows); clip = V * B * (x y z 1): the position's w is not used
 *   r7        > 0: byte0 signed > 0 = two-sided (no facing test)
 *   r9        > 0: vertex map out: u16 old*16 per used vertex (4-vertex blocks from the top block
 *             down, ascending in a block); the kept list is renumbered, its pad halfwords zeroed
 * Rejected (measured on the lifted code with black-box runs): all three z < -w (in front of the
 * camera) or all three z > w; bounding box outside the scissor; facing (keeps area < 0 in screen space,
 * the flip byte the other one) unless two-sided; bounding box holding no sample position of the pattern
 * (byte0). Screen x = scale x * X/|W| + offset x - scissor x + ~0.48 (y alike). Behind the camera the
 * rules are not fully known (mode 2's model is approximate there); mode 1 never decides such a batch.
 *
 * That last test is right for the PS3's own picture only: GT5_CULL_SMALL (below, "triangles too small for the PS3").
 *
 * GT5_CULL (read once):
 *   0  (default) the PS3's cull: the lifted code, untouched.
 *   1  the graphics card culls. Per batch, from the bounding box of its vertices put through V*B:
 *        - wholly outside the screen (with margin, every corner in front of the camera): the PS3's
 *          result directly, nothing kept (no transform, no draw);
 *        - wholly inside the depth range (every corner 0 < w, |z| <= w): every triangle kept, the
 *          vertex map built for all of them; the draw is tagged (index address, count, first
 *          triangle, facing rule) for the renderer, which applies the SPU's facing rule as the draw's
 *          cull state when the game's own state does not already (rsx_dispatch.c, rsx_cull_tag_*);
 *        - anything else (a corner behind the camera or beyond a depth plane: the port clamps depth
 *          instead of clipping, so such triangles would show), an index >= vertices, a pointer or
 *          count it does not expect, other code at these addresses: the lifted cull, as the PS3.
 *   2  compare: the lifted cull runs as always; a native model counts what it rejects and why, the
 *      kept count it predicts is checked against the job's, and the draw is tagged so the renderer
 *      reports the game's cull state against the SPU's facing rule (it changes nothing).
 * Modes 1 and 2 print "[cull] ..." every 5 s. PS3_AB_PERIOD=10 PS3_AB_WHAT=cull alternates the mode with 0.
 * The draw is tagged at 0x1011C (the writer's draw emitter), when the index address is final; 0xF6C0
 * (the job's other cull routine, for batches with a record list at ctx+0x244) is not decided here, its draws
 * tagged report-only; it runs as native code from native_cad00.c (GT5_CAD00_NATIVE), the PS3's result exactly. GT5_CULL_DUMP=<folder> (modes 1, 2) writes real inputs of both routines.
 *
 * The job's output allocator (0x4650, 0x4330, 0x41E8, 0x40A0) runs as native code: GT5_ALLOC, see its
 * section below; so does its quadword copy 0x8F40 (GT5_MEMCPY). The build makes the lift take this image's
 * branches and calls to its own entries directly, as for every WWS job image (gt5_direct_bi.c: GT5_DIRECT_BI).
 *
 * Build: as the other natives (natives.txt `hooked` lines): -DNATIVE_HOOKED in the game; without it
 * (harness) the functions are gt5_w018CAD00_native_XXXXXXXX_sv and NC_LIFTED(A) names the lifted
 * function (the harness defines it to its own copy).
 */
#include "spu_recomp.h"
#include "spu_helpers.h"
#include "spu_context.h"
#include "native_geo.h"
#include <immintrin.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#  include <windows.h>
#else
#  include <sched.h>
#endif

#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_0000AB00_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0000F6C0_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0001036C_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0001011C_orig_sv(spu_context* ctx);
#  define NC_ORIG(A)   gt5_w018CAD00_spu_func_##A##_orig_sv
#  define NC_NATIVE(A) gt5_w018CAD00_spu_func_##A##_sv
#else
#  ifndef NC_LIFTED
#    define NC_LIFTED(A) gt5_w018CAD00_spu_func_##A##_sv
#  endif
SPU_SV void NC_LIFTED(0000AB00)(spu_context* ctx);
SPU_SV void NC_LIFTED(0000F6C0)(spu_context* ctx);
SPU_SV void NC_LIFTED(0001036C)(spu_context* ctx);
SPU_SV void NC_LIFTED(0001011C)(spu_context* ctx);
#  define NC_ORIG(A)   NC_LIFTED(A)
#  define NC_NATIVE(A) gt5_w018CAD00_native_##A##_sv
#endif

/* The renderer's side (ps3recomp libs/video/rsx_dispatch.c). The harness supplies its own. */
void rsx_cull_tag_put(uint32_t index_addr, uint32_t index_count, uint32_t first3, uint32_t rule);
/* GT5_DRAWLESS (ps3recomp libs/video/rsx_cull_tags.c): a draw's batch vertex count for the walker's vertex blocks
 * kept by content (rsx_live_draw.c, ld_dl_take). A hint only: see there. Called only in the game build (NATIVE_HOOKED). */
void rsx_drawless_tag_put(uint32_t index_addr, uint32_t index_count, uint32_t vertices, uint32_t type);
/* ... and with the batch's identity (GT5_DRAWLESS diagnostics: 0 = not followed) */
void rsx_drawless_tag_put_batch(uint32_t index_addr, uint32_t index_count, uint32_t vertices, uint32_t type, uint32_t batch);
/* GT5_DRAWLESS, the job's own half: its counters live in the runtime (rsx_cull_tags.c), which prints them. */
unsigned long long* rsx_drawless_job_counters(void);
/* ... and its table of op 42's programs (32 rows of 24 words: DLB_* below) */
unsigned long long* rsx_drawless_job_programs(void);

#define NC_LSM (SPU_LS_SIZE - 1u)
#define NC_LIKELY(x)   __builtin_expect(!!(x), 1)
#define NC_UNLIKELY(x) __builtin_expect(!!(x), 0)

static inline uint32_t nc_be32(const uint8_t* ls, uint32_t a) {
    a &= NC_LSM & ~3u;
    uint32_t v; memcpy(&v, ls + a, 4); return __builtin_bswap32(v);
}
static inline uint32_t nc_be16(const uint8_t* ls, uint32_t a) {
    a &= NC_LSM & ~1u;
    return ((uint32_t)ls[a] << 8) | ls[a + 1];
}
static inline void nc_st32(uint8_t* ls, uint32_t a, uint32_t v) {
    a &= NC_LSM & ~3u;
    v = __builtin_bswap32(v); memcpy(ls + a, &v, 4);
}
static inline float nc_f(const uint8_t* ls, uint32_t a) {
    const uint32_t u = nc_be32(ls, a); float f; memcpy(&f, &u, 4); return f;
}

/* ---- the direct branches of this image (and of every WWS job image) are the build's (spu_native_patch.py
 * --direct-bi, gt5_direct_bi.c: GT5_DIRECT_BI, GT5_DIRECT_BI_OFF); the allocator below polls their in-run A/B
 * (PS3_AB_PERIOD=<s> PS3_AB_WHAT=directbi), since it runs often whatever their mode. */
void gt5_dbi_ab_poll(void);
int ps3_ab_on(const char* what);

/* ---- the switch and the counters ---------------------------------------------------------------- */
/* PS3_AB_PERIOD=<s> PS3_AB_WHAT=cull (the runtime's in-run A/B, sys_ppu_thread.c): GT5_CULL's mode in
 * the "on" periods, 0 in the "off" ones, so both are measured under the same load ([ab] lines). */
int ps3_ab_on(const char* what);
static void nc_dump_init(void);
int g_nc_mode = -1;
static int g_nc_ab;
static __attribute__((noinline)) int nc_init(void)
{
    static volatile long said;
    const char* e = getenv("GT5_CULL");
    int m = 0;
    if (e && e[0] >= '0' && e[0] <= '2' && e[1] == 0) m = e[0] - '0';
    g_nc_ab = m != 0 && ps3_ab_on("cull") >= 0;
    if (m != 0) nc_dump_init();
    if (__atomic_exchange_n(&said, 1, __ATOMIC_SEQ_CST) == 0) {
        fprintf(stderr, "[cull] GT5_CULL=%d%s\n", m, g_nc_ab ? " (alternated with 0: PS3_AB_WHAT=cull)" : "");
        fflush(stderr);
    }
    g_nc_mode = m;
    return m;
}
static __attribute__((noinline)) int nc_ab_mode(int m)
{
    static SPU_THREAD_LOCAL unsigned n;
    static SPU_THREAD_LOCAL int on;
    if ((n++ & 63u) == 0) on = ps3_ab_on("cull") == 1;
    return on ? m : 0;
}
static inline int nc_mode(void)
{
    int m = g_nc_mode;
    if (NC_UNLIKELY(m < 0)) m = nc_init();
    return NC_LIKELY(!g_nc_ab) ? m : nc_ab_mode(m);
}

/* Counters (relaxed adds from the worker threads). */
enum {
    NC_CALLS, NC_TRIS, NC_LIFTED_CALLS,                    /* calls of 0xAB00, their triangles, given to the lifted cull */
    NC_WHY_GUARD, NC_WHY_SHAPE, NC_WHY_DEPTH, NC_WHY_INDEX,  /* why: irq/diag/image, pointers/counts, depth range, index >= vertices */
    NC_GPU_CALLS, NC_GPU_TRIS, NC_GPU_MAP,                 /* mode 1: batches kept whole, their triangles, with a vertex map */
    NC_OFF_CALLS, NC_OFF_TRIS,                             /* whole batch off screen: nothing kept */
    NC_TWO_SIDED, NC_FLIPPED,                              /* batches by facing rule (mode 1 kept + mode 2 all) */
    NC_REJ_NEAR, NC_REJ_FAR, NC_REJ_OFF, NC_REJ_FACE, NC_REJ_SMALL, NC_REJ_BEHIND,   /* mode 2: model's reasons */
    NC_MODEL_KEPT,                                         /* mode 2: triangles the model keeps */
    NC_CMP_DRAWS, NC_CMP_SAME, NC_CMP_DIFF, NC_CMP_ACT_KEPT,  /* mode 2: kept count checked at the command writer */
    NC_TAGS, NC_TAG_NOMATCH,                               /* draws tagged; command writers that found no pending batch */
    NC_VERTS_ALL, NC_VERTS_USED_PS3,                       /* map batches: vertices all triangles use / the PS3's kept ones use */
    NC_F6C0_CALLS, NC_F6C0_TRIS, NC_F6C0_KEPT,             /* the other cull routine (left to the lifted code) */
    NC_N
};
unsigned long long g_nc_stat[NC_N];
#define NC_ADD(k, n) __atomic_fetch_add(&g_nc_stat[k], (unsigned long long)(n), __ATOMIC_RELAXED)

static void nc_report(void)
{
#ifdef _WIN32
    static volatile LONG64 next;
    const LONG64 now = (LONG64)GetTickCount64();
    LONG64 t = next;
    if (now < t) return;
    if (InterlockedCompareExchange64(&next, now + 5000, t) != t) return;
    if (!t) return;                             /* the first call only arms the timer */
#else
    return;
#endif
    unsigned long long s[NC_N];
    for (int i = 0; i < NC_N; i++) s[i] = __atomic_load_n(&g_nc_stat[i], __ATOMIC_RELAXED);
    fprintf(stderr, "[cull] mode %d: batches %llu (triangles %llu) | lifted cull %llu (guard %llu, shape %llu, depth range %llu, index %llu) | "
            "kept whole %llu (triangles %llu, with vertex map %llu) | off screen %llu (triangles %llu) | two-sided %llu, flipped %llu | "
            "tagged draws %llu, writers without a batch %llu | 0xF6C0 (lifted, report only): batches %llu, triangles %llu, kept %llu\n",
            g_nc_mode, s[NC_CALLS], s[NC_TRIS], s[NC_LIFTED_CALLS], s[NC_WHY_GUARD], s[NC_WHY_SHAPE], s[NC_WHY_DEPTH], s[NC_WHY_INDEX],
            s[NC_GPU_CALLS], s[NC_GPU_TRIS], s[NC_GPU_MAP], s[NC_OFF_CALLS], s[NC_OFF_TRIS], s[NC_TWO_SIDED], s[NC_FLIPPED],
            s[NC_TAGS], s[NC_TAG_NOMATCH], s[NC_F6C0_CALLS], s[NC_F6C0_TRIS], s[NC_F6C0_KEPT]);
    if (g_nc_mode == 2)
        fprintf(stderr, "[cull] compare: model rejects near %llu, far %llu, off screen %llu, facing %llu, small %llu, behind %llu, keeps %llu | "
                "checked draws %llu: kept count as modelled %llu, not %llu; kept by the PS3 %llu | map batches: vertices used by all %llu, by the kept %llu\n",
                s[NC_REJ_NEAR], s[NC_REJ_FAR], s[NC_REJ_OFF], s[NC_REJ_FACE], s[NC_REJ_SMALL], s[NC_REJ_BEHIND], s[NC_MODEL_KEPT],
                s[NC_CMP_DRAWS], s[NC_CMP_SAME], s[NC_CMP_DIFF], s[NC_CMP_ACT_KEPT], s[NC_VERTS_ALL], s[NC_VERTS_USED_PS3]);
    fflush(stderr);
}

/* ---- the code these functions were written for ------------------------------------------------ */
/* Four words at each place the semantics above come from (entry, vertex loop, both triangle loops,
 * the map code, the command writer). Another image at these addresses keeps its lifted code. */
static const uint32_t k_words[][5] = {
    { 0xAB00, 0x411F5010u, 0x338CBD8Fu, 0x428101B4u, 0x3400020Bu },
    { 0xAD30, 0xE96D601Bu, 0xB372A490u, 0xE9901899u, 0xB332A491u },
    { 0xAFC0, 0xDA77B09Bu, 0x3B834D5Eu, 0x7C00003Du, 0x3F8216BEu },
    { 0xB240, 0x582C2A5Au, 0, 0, 0 },
    { 0xB5D8, 0x0F610B0Bu, 0x12000594u, 0x4080000Du, 0x00200000u },
    { 0x1036C, 0x24FFC0D0u, 0x340741D0u, 0x24FDC081u, 0x127FDC95u },
};
static inline int nc_image_ok(const uint8_t* ls)
{
    for (unsigned i = 0; i < sizeof k_words / sizeof k_words[0]; i++)
        for (int w = 0; w < 4; w++)
            if (k_words[i][1 + w] && nc_be32(ls, k_words[i][0] + 4u * (uint32_t)w) != k_words[i][1 + w]) return 0;
    return 1;
}

/* ---- one call's parameters ----------------------------------------------------------------------- */
typedef struct {
    uint32_t list, line, view, bmat, l7, map, pos;   /* LS addresses (0 = none for bmat / l7 / map) */
    uint32_t ntri, nvert;
    int two_sided, flip;
    float M[16];                                     /* V * B, rows */
    float vp[4];                                     /* scale x, offset x, scale y, offset y */
    float sc[4];                                     /* scissor x, w, y, h */
    uint32_t pattern;                                /* view byte 0 */
} nc_call;

/* the view block (c->view) and the batch matrix (c->bmat, 0: none) of c; 0: a number in them is not finite */
static int nc_view_load(const uint8_t* ls, nc_call* c)
{
    c->pattern = ls[c->view];
    c->flip = (int8_t)ls[c->view + 1] > 0;
    float V[16], B[16];
    for (int i = 0; i < 16; i++) V[i] = nc_f(ls, c->view + 0x10u + 4u * (uint32_t)i);
    if (c->bmat) for (int i = 0; i < 16; i++) B[i] = nc_f(ls, c->bmat + 4u * (uint32_t)i);
    else { memset(B, 0, sizeof B); B[0] = B[5] = B[10] = B[15] = 1.0f; }
    for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) {
        double s = 0; for (int j = 0; j < 4; j++) s += (double)V[r * 4 + j] * (double)B[j * 4 + k];
        c->M[r * 4 + k] = (float)s;
    }
    for (int i = 0; i < 4; i++) c->vp[i] = nc_f(ls, c->view + 0x50u + 4u * (uint32_t)i);
    for (int i = 0; i < 4; i++) c->sc[i] = (float)nc_be16(ls, c->view + 8u + 2u * (uint32_t)i);
    for (int i = 0; i < 16; i++) if (!isfinite(c->M[i])) return 0;
    for (int i = 0; i < 4; i++) if (!isfinite(c->vp[i])) return 0;
    return 1;
}
/* 0 = not a call this file handles (left to the lifted cull) */
static int nc_parse(const spu_context* ctx, nc_call* c)
{
    const uint8_t* ls = ctx->ls;
    c->list = ctx->gpr[3]._u32[0]; c->line = ctx->gpr[4]._u32[0] & NC_LSM & ~15u; c->view = ctx->gpr[5]._u32[0] & NC_LSM & ~15u;
    const uint32_t r6 = ctx->gpr[6]._u32[0], r7 = ctx->gpr[7]._u32[0], r9 = ctx->gpr[9]._u32[0];
    c->bmat = (int32_t)r6 > 0 ? (r6 & NC_LSM & ~15u) : 0;
    c->l7 = (int32_t)r7 > 0 ? (r7 & NC_LSM & ~15u) : 0;
    c->map = (int32_t)r9 > 0 ? r9 : 0;
    c->pos = ctx->gpr[10]._u32[0];
    if (((c->list | c->pos | c->map) & 15u) || c->list > NC_LSM || c->pos > NC_LSM || c->map > NC_LSM) return 0;
    c->ntri = nc_be32(ls, c->line); c->nvert = nc_be32(ls, c->line + 4);
    if (c->ntri == 0 || c->ntri > 0x8000u || c->nvert == 0 || c->nvert > 0x4000u) return 0;
    /* the buffers as the SPU walks them (rounded up to its passes) inside local store, no wrap */
    if (c->list + ((c->ntri * 8u + 31u) & ~31u) > SPU_LS_SIZE || c->pos + ((c->nvert + 3u) & ~3u) * 16u > SPU_LS_SIZE) return 0;
    if (c->map && c->map + ((c->nvert + 15u) & ~15u) * 2u > SPU_LS_SIZE) return 0;
    c->two_sided = c->l7 && (int8_t)ls[c->l7] > 0;
    return nc_view_load(ls, c);
}

/* The facing rule as the renderer reads it (rsx_dispatch.c): bit 0 two-sided, bit 1 flip, bit 2 the
 * SPU's viewport x scale is negative, bit 3 its y scale; bits 8-9 the mode (1 the card culls, 2
 * compare: report only). */
static inline uint32_t nc_rule(const nc_call* c, int mode)
{
    return (uint32_t)c->two_sided | ((uint32_t)c->flip << 1) | ((uint32_t)(c->vp[0] < 0.0f) << 2) |
           ((uint32_t)(c->vp[2] < 0.0f) << 3) | ((uint32_t)mode << 8);
}

/* ---- the batch's bounding box through V*B ------------------------------------------------------- */
enum { NC_BOX_MIXED = 0, NC_BOX_INSIDE = 1, NC_BOX_OFFSCREEN = 2 };
static int nc_box(const uint8_t* ls, const nc_call* c)
{
    /* positions: 16 bytes a vertex (x y z, w unused), big-endian, 16-byte aligned (nc_parse) */
    const __m128i bswap = _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
    const __m128 big = _mm_set1_ps(1e30f), absm = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
    __m128 vlo = _mm_set1_ps(INFINITY), vhi = _mm_set1_ps(-INFINITY), bad = _mm_setzero_ps();
    for (uint32_t i = 0; i < c->nvert; i++) {
        const __m128 v = _mm_castsi128_ps(_mm_shuffle_epi8(_mm_load_si128((const __m128i*)(ls + c->pos + 16u * i)), bswap));
        bad = _mm_or_ps(bad, _mm_cmpnle_ps(_mm_and_ps(v, absm), big));   /* NaN, Inf or near it: the lifted cull */
        vlo = _mm_min_ps(vlo, v); vhi = _mm_max_ps(vhi, v);
    }
    if (_mm_movemask_ps(bad) & 7) return NC_BOX_MIXED;
    float lo[4], hi[4];
    _mm_storeu_ps(lo, vlo); _mm_storeu_ps(hi, vhi);
    int depth_ok = 1, left = 1, right = 1, above = 1, below = 1;
    const float W = c->sc[1], H = c->sc[3];
    for (int k = 0; k < 8; k++) {
        const double p[4] = { (k & 1) ? hi[0] : lo[0], (k & 2) ? hi[1] : lo[1], (k & 4) ? hi[2] : lo[2], 1.0 };
        double q[4];
        for (int r = 0; r < 4; r++) q[r] = c->M[r * 4] * p[0] + c->M[r * 4 + 1] * p[1] + c->M[r * 4 + 2] * p[2] + c->M[r * 4 + 3];
        /* |z| <= w with a margin of 1/1000 of w, w clearly positive */
        if (!(q[3] > 1e-4) || !(q[2] <= q[3] * 0.999) || !(q[2] >= -q[3] * 0.999)) { depth_ok = 0; left = right = above = below = 0; break; }
        const double sx = c->vp[0] * (q[0] / q[3]) + c->vp[1] - c->sc[0];
        const double sy = c->vp[2] * (q[1] / q[3]) + c->vp[3] - c->sc[2];
        if (!(sx < -4.0)) left = 0;
        if (!(sx > W + 4.0)) right = 0;
        if (!(sy < -4.0)) above = 0;
        if (!(sy > H + 4.0)) below = 0;
        if (!(fabs(sx) < 1e7 && fabs(sy) < 1e7)) left = right = above = below = 0;   /* far from the fixed-point range: not sure */
    }
    if (left || right || above || below) return NC_BOX_OFFSCREEN;
    return depth_ok ? NC_BOX_INSIDE : NC_BOX_MIXED;
}

/* ---- every triangle kept: the result the lifted cull gives when all its tests pass ----------------- */
/* (checked against the lifted code: harness\keepall.c). Returns 0 when an index is >= the vertex count
 * (nothing written; the lifted cull takes the call). */
static uint8_t* nc_scratch(size_t n)
{
    static SPU_THREAD_LOCAL uint8_t* buf;
    static SPU_THREAD_LOCAL size_t cap;
    if (n > cap) { free(buf); cap = n < 65536 ? 65536 : n; buf = (uint8_t*)malloc(cap); if (!buf) cap = 0; }
    return buf;
}
static int nc_keep_all(uint8_t* ls, const nc_call* c, uint32_t* used_out)
{
    const uint32_t n = c->ntri, nv = c->nvert;
    uint8_t* const L = ls + c->list;                 /* 16-byte aligned, inside local store (nc_parse) */
    /* the largest index: triangles as big-endian u16 x4 */
    uint32_t mx = 0;
    for (uint32_t t = 0; t < n; t++) {
        uint64_t w; memcpy(&w, L + 8u * t, 8);
        const uint32_t i0 = __builtin_bswap16((uint16_t)w), i1 = __builtin_bswap16((uint16_t)(w >> 16)), i2 = __builtin_bswap16((uint16_t)(w >> 32));
        const uint32_t m = i0 > i1 ? i0 : i1; mx = m > mx ? m : mx; mx = i2 > mx ? i2 : mx;
    }
    if (mx >= nv) return 0;
    if (!c->map) {
        nc_st32(ls, c->line + 8, n);
        *used_out = 0;
        return 1;
    }
    /* marks, then numbers: 4-vertex blocks from the top block down, ascending inside a block */
    const uint32_t nv4 = (nv + 3u) & ~3u;
    uint16_t* num = (uint16_t*)nc_scratch(nv4 * sizeof(uint16_t));
    if (!num) return 0;
    memset(num, 0, nv4 * sizeof(uint16_t));
    for (uint32_t t = 0; t < n; t++) {
        uint64_t w; memcpy(&w, L + 8u * t, 8);
        num[__builtin_bswap16((uint16_t)w)] = 1; num[__builtin_bswap16((uint16_t)(w >> 16))] = 1; num[__builtin_bswap16((uint16_t)(w >> 32))] = 1;
    }
    uint32_t used = 0;
    uint8_t* const M = ls + c->map;
    for (int32_t b = (int32_t)(nv4 / 4u) - 1; b >= 0; b--)
        for (uint32_t i = 4u * (uint32_t)b; i < 4u * (uint32_t)b + 4u; i++)
            if (num[i]) { const uint16_t e = __builtin_bswap16((uint16_t)(i * 16u)); memcpy(M + 2u * used, &e, 2); num[i] = (uint16_t)used; used++; }
    for (uint32_t t = 0; t < n; t++) {
        uint64_t w; memcpy(&w, L + 8u * t, 8);
        const uint64_t a = __builtin_bswap16(num[__builtin_bswap16((uint16_t)w)]), b2 = __builtin_bswap16(num[__builtin_bswap16((uint16_t)(w >> 16))]),
                       d = __builtin_bswap16(num[__builtin_bswap16((uint16_t)(w >> 32))]);
        w = a | (b2 << 16) | (d << 32);                /* pad halfword zeroed, as the lifted renumbering does */
        memcpy(L + 8u * t, &w, 8);
    }
    nc_st32(ls, c->line + 8, n);
    nc_st32(ls, c->line + 12, used);
    *used_out = used;
    return 1;
}
/* nothing kept (the batch is off screen): what the lifted cull leaves that its callers read. With
 * nothing kept it does not reach the map code, so word3 stays as the caller left it. */
static void nc_keep_none(uint8_t* ls, const nc_call* c)
{
    nc_st32(ls, c->line + 8, 0);
}

/* ---- mode 2: a model of the tests, for counting ------------------------------------------------ */
typedef struct { float x, y; uint8_t near_, far_, behind; } nc_sv;
#ifdef NC_DIAG
uint8_t g_nc_diag[0x8000];
#endif
static uint32_t nc_model(const uint8_t* ls, const nc_call* c, uint32_t* used_all)
{
    nc_sv* v = (nc_sv*)nc_scratch(c->nvert * sizeof(nc_sv) + c->nvert);
    if (!v) return c->ntri;
    uint8_t* mark = (uint8_t*)(v + c->nvert);
    memset(mark, 0, c->nvert);
    const float bias = 0.0f;                                  /* pixel coordinates: sample k+0.5 = the centre */
    for (uint32_t i = 0; i < c->nvert; i++) {
        const uint32_t a = c->pos + 16u * i;
        const float p0 = nc_f(ls, a), p1 = nc_f(ls, a + 4), p2 = nc_f(ls, a + 8);
        float q[4];
        for (int r = 0; r < 4; r++) q[r] = c->M[r * 4] * p0 + c->M[r * 4 + 1] * p1 + c->M[r * 4 + 2] * p2 + c->M[r * 4 + 3];
        v[i].behind = !(q[3] > 0.0f);
        const float iw = 1.0f / fabsf(q[3]);                     /* the SPU divides by |w| */
        v[i].x = c->vp[0] * (q[0] * iw) + c->vp[1] - c->sc[0] + bias;
        v[i].y = c->vp[2] * (q[1] * iw) + c->vp[3] - c->sc[2] + bias;
        v[i].near_ = q[2] < -q[3]; v[i].far_ = q[2] > q[3];      /* clip space: the same as z/w for w > 0 */
    }
    /* sample offsets inside a pixel, by pattern (0: the centre; 1, 5: modelled as the centre) */
    /* sample positions inside a pixel and the half-width of the window around each that counts as a hit
     * (measured on the lifted code: harness\probe.c map2d / sweep): pattern 0 the centre, +-1/64; 2, 3,
     * 4, 6, 7 the 2x2 grid at .25/.75, +-1/64; 1, 5 a rotated grid (.375,.125) (.875,.375) (.125,.625)
     * (.625,.875), +-5/64. A triangle is kept when its bounding box meets one sample's window. */
    static const float k_s0[1][2] = { { 0.5f, 0.5f } };
    static const float k_s4[4][2] = { { 0.25f, 0.25f }, { 0.75f, 0.25f }, { 0.25f, 0.75f }, { 0.75f, 0.75f } };
    static const float k_sr[4][2] = { { 0.375f, 0.125f }, { 0.875f, 0.375f }, { 0.125f, 0.625f }, { 0.625f, 0.875f } };
    const int rot = c->pattern == 1 || c->pattern == 5, grid = !rot && c->pattern != 0;
    const float (*smp)[2] = rot ? k_sr : grid ? k_s4 : k_s0;
    const int nsmp = (rot || grid) ? 4 : 1;
    const float tol = rot ? 5.0f / 64.0f : 1.0f / 64.0f;
    uint32_t kept = 0, rej[6] = { 0 };
#ifdef NC_DIAG
#  define NC_D(r) (g_nc_diag[t & 0x7FFFu] = (uint8_t)(r))
#else
#  define NC_D(r) ((void)0)
#endif
    for (uint32_t t = 0; t < c->ntri; t++) {
        const uint32_t a = c->list + 8u * t;
        const uint32_t i0 = nc_be16(ls, a), i1 = nc_be16(ls, a + 2), i2 = nc_be16(ls, a + 4);
        if (i0 >= c->nvert || i1 >= c->nvert || i2 >= c->nvert) { NC_D(0); kept++; continue; }
        mark[i0] = mark[i1] = mark[i2] = 1;
        const nc_sv *A = &v[i0], *B = &v[i1], *C = &v[i2];
        /* depth: clip-space flags (z < -w, z > w); a vertex behind the camera (w <= 0) is near-flagged
         * but does not count for the near rejection: the SPU tests the projected positions instead */
        if (A->near_ && B->near_ && C->near_ && !A->behind && !B->behind && !C->behind) { NC_D(1); rej[0]++; continue; }
        if (A->far_ && B->far_ && C->far_) { NC_D(2); rej[1]++; continue; }
        const float x0 = fminf(A->x, fminf(B->x, C->x)), x1 = fmaxf(A->x, fmaxf(B->x, C->x));
        const float y0 = fminf(A->y, fminf(B->y, C->y)), y1 = fmaxf(A->y, fmaxf(B->y, C->y));
        if (x1 < -0.484f || y1 < -0.484f || x0 >= c->sc[1] - 0.484f || y0 >= c->sc[3] - 0.484f) { NC_D(3); rej[2]++; continue; }
        const float area = (B->x - A->x) * (C->y - A->y) - (C->x - A->x) * (B->y - A->y);
        /* wholly behind the camera: the SPU drops it unless the batch is two-sided (measured, not understood) */
        if (!c->two_sided && A->behind && B->behind && C->behind) { NC_D(7); rej[5]++; continue; }
        if (!c->two_sided && (c->flip ? area < 0.0f : area > 0.0f)) { NC_D(4); rej[3]++; continue; }
        if (area == 0.0f) { NC_D(5); rej[4]++; continue; }
        /* a sample window met by the bounding box: some pixel i has x0 <= i + sx + tol and x1 >= i + sx - tol */
        int cov = 0;
        for (int k = 0; k < nsmp && !cov; k++)
            cov = floorf(x1 - smp[k][0] + tol) >= ceilf(x0 - smp[k][0] - tol) &&
                  floorf(y1 - smp[k][1] + tol) >= ceilf(y0 - smp[k][1] - tol);
        if (!cov) { NC_D(6); rej[4]++; continue; }
        NC_D(0); kept++;
    }
    uint32_t ua = 0;
    for (uint32_t i = 0; i < c->nvert; i++) ua += mark[i];
    *used_all = ua;
    NC_ADD(NC_REJ_NEAR, rej[0]); NC_ADD(NC_REJ_FAR, rej[1]); NC_ADD(NC_REJ_OFF, rej[2]);
    NC_ADD(NC_REJ_FACE, rej[3]); NC_ADD(NC_REJ_SMALL, rej[4]); NC_ADD(NC_REJ_BEHIND, rej[5]); NC_ADD(NC_MODEL_KEPT, kept);
    return kept;
}

/* ---- the batch waiting for its draw: from the cull to the command writer of the same job --------- */
typedef struct {
    const spu_context* ctx;
    uint32_t list, ntri, kept, rule, model_kept, used_all, has_map;
    uint32_t base;      /* the job's context in LS, from the command writer's entry (0 = not there yet) */
} nc_pending;
static SPU_THREAD_LOCAL nc_pending t_pend;
/* a 0xF6C0 call whose result (ctx+0x114 - ctx+0x118 = 3 x kept, stored by its caller) is read at the next
 * hooked call of the same job: 0xAB00 or the command writer */
typedef struct { const spu_context* ctx; uint32_t base; } nc_f6_pending;
static SPU_THREAD_LOCAL nc_f6_pending t_f6;

/* ---- GT5_CULL_DUMP=<folder>: real inputs for the test harness ----------------------------------------
 * In modes 1 and 2, every GT5_CULL_DUMP_EVERY-th call (default 1009) of 0xAB00 and of 0xF6C0, 200 a
 * routine at most: <folder>/cull_<routine>_<n>.bin = "CUL1" (little-endian word), the routine's address,
 * 8 bytes 0, the 128 registers (2 KB), the whole local store (256 KB), as the call starts. */
static const char* g_nc_dump_dir;
static unsigned g_nc_dump_every = 1009;
static void nc_dump_init(void)
{
    const char* d = getenv("GT5_CULL_DUMP");
    if (d && *d) g_nc_dump_dir = d;
    const char* e = getenv("GT5_CULL_DUMP_EVERY");
    if (e && atoi(e) > 0) g_nc_dump_every = (unsigned)atoi(e);
}
static void nc_dump(const spu_context* ctx, uint32_t routine)
{
    static unsigned long long calls[2];
    static volatile long made[2];
    const int r = routine == 0xF6C0u;
    if (__atomic_add_fetch(&calls[r], 1ull, __ATOMIC_RELAXED) % g_nc_dump_every) return;
    const long n = __atomic_add_fetch(&made[r], 1, __ATOMIC_RELAXED);
    if (n > 200) return;
    char path[512];
    snprintf(path, sizeof path, "%s/cull_%04X_%03ld.bin", g_nc_dump_dir, routine, n);
    FILE* f = fopen(path, "wb");
    if (!f) return;
    const uint32_t head[4] = { 0x314C5543u, routine, 0, 0 };
    fwrite(head, 1, sizeof head, f);
    fwrite(ctx->gpr, 1, sizeof ctx->gpr, f);
    fwrite(ctx->ls, 1, SPU_LS_SIZE, f);
    fclose(f);
}

/* ---- GT5_JOB_DUMP=<folder>: real inputs of the programs the cull dumps do not reach ---------------------
 * Opcodes 9 (handler 0x8880), 12 (0x72A0) and 33 (0x8E80) of the job's program ran in no batch any recorded
 * race dumped (the cull dumps start at the cull: programs 39 42 0 and 37 39 42 0). With GT5_JOB_DUMP set,
 * every GT5_JOB_DUMP_EVERY-th call (default 1) of each of these handlers, 200 a handler at most:
 * <folder>/op<NN>_<handler>_<n>.bin, the cull dumps' layout ("CUL1", the handler's address, 8 bytes 0, the
 * 128 registers, the whole local store) as the handler starts, so a harness can run the job from there to
 * its end. "[job-dump] ..." once at the start. Off: one load and a branch a call of these three handlers. */
static int g_jd_on = -1;
static const char* g_jd_dir;
static unsigned g_jd_every = 1;
static __attribute__((noinline)) int jd_init(void)
{
    const char* d = getenv("GT5_JOB_DUMP");
    const char* e = getenv("GT5_JOB_DUMP_EVERY");
    if (e && atoi(e) > 0) g_jd_every = (unsigned)atoi(e);
    g_jd_dir = (d && *d) ? d : NULL;
    if (g_jd_dir) { fprintf(stderr, "[job-dump] opcodes 9 12 33 of w018CAD00 to %s, 1 call in %u, 200 a handler at most\n", g_jd_dir, g_jd_every); fflush(stderr); }
    g_jd_on = g_jd_dir != NULL;
    return g_jd_on;
}
static __attribute__((noinline)) void jd_dump(const spu_context* ctx, int k, int op, uint32_t handler)
{
    static unsigned long long calls[3];
    static volatile long made[3];
    if (__atomic_add_fetch(&calls[k], 1ull, __ATOMIC_RELAXED) % g_jd_every) return;
    const long n = __atomic_add_fetch(&made[k], 1, __ATOMIC_RELAXED);
    if (n > 200) return;
    char path[512];
    snprintf(path, sizeof path, "%s/op%02d_%04X_%03ld.bin", g_jd_dir, op, handler, n);
    FILE* f = fopen(path, "wb");
    if (!f) return;
    const uint32_t head[4] = { 0x314C5543u, handler, 0, 0 };
    fwrite(head, 1, sizeof head, f);
    fwrite(ctx->gpr, 1, sizeof ctx->gpr, f);
    fwrite(ctx->ls, 1, SPU_LS_SIZE, f);
    fclose(f);
}

/* ---- GT5_CULL_PROF=1: where a w018CAD00 job's time goes ------------------------------------------
 * The job is a small program: its interpreter (0x5340) calls one handler per opcode from the table at
 * 0x10A30. Every handler and a few helpers get a hook here that stamps the time stamp counter on the way
 * in and on the way out: the time from one stamp to the next on the same SPU context is booked to what
 * was running, a handler or helper from its entry to its return less the stamped calls it made (its own
 * time), the caller again after the return. Numbers are per job: the time booked over the jobs, and
 * calls a job. A job runs from its entry (0x107D8) to the return of its main function (0x10884); the job
 * manager's own time between jobs is not in it (its calls from inside a job are, in the caller's time). Also counted: the indirect branches the runtime dispatched during the job (the
 * runtime's t_spu_ib_count), and the program each job ran (its opcode sequence, the most frequent ones
 * printed). Only in a build made with the CMake option GT5_CULL_PROF=ON (natives_prof.txt adds the hooks,
 * GT5_CULL_PROF_HOOKS compiles them); a normal build has neither the hooks nor this code.
 * "[cull-prof]" every 5 s (cumulative): jobs, us a job, indirect branches a job, then per stamp: us a job
 * booked to it, calls a job, the runtime's indirect branches (dispatches) a job made while it ran. */
#ifdef _WIN32
#  include <intrin.h>
#  define NP_TSC() __rdtsc()
#else
#  include <x86intrin.h>
#  define NP_TSC() __rdtsc()
#endif
enum {
    NP_OPS = 45,                       /* 0..44: opcode handlers */
    NP_JOB = 45, NP_MAIN, NP_PROG, NP_AB00, NP_F6C0, NP_DF00, NP_RELOC, NP_ATOM, NP_FLUSH, NP_WRITER, NP_EMIT,
    NP_ALLOC, NP_END, NP_N
};
#ifdef GT5_CULL_PROF_HOOKS
extern SPU_THREAD_LOCAL unsigned long long t_spu_ib_count;   /* ps3recomp runtime/spu/spu_channels.c */
static const char* const k_np_name[NP_N] = {
    "op0 end/write", "op1", "op2", "op3", "op4", "op5", "op6", "op7", "op8", "op9", "op10", "op11", "op12", "op13",
    "op14", "op15", "op16", "op17", "op18", "op19", "op20", "op21", "op22", "op23", "op24", "op25", "op26", "op27",
    "op28", "op29", "op30", "op31", "op32", "op33", "op34", "op35", "op36", "op37 cull+map", "op38 cull",
    "op39 indices", "op40", "op41", "op42", "op43", "op44 mirror cull",
    "job entry", "main", "program", "0xAB00", "0xF6C0", "0xDF00", "relocate 0x4330", "ring atomic 0x41E8",
    "dma flush 0x40A0", "writer 0x1036C", "emitter 0x1011C", "out alloc 0x4650", "job end" };
static int g_np_on = -1;
static unsigned long long g_np_ticks[NP_N], g_np_calls[NP_N], g_np_ibs[NP_N], g_np_jobs, g_np_job_ticks, g_np_ib, g_np_unfinished;
typedef struct {
    const spu_context* ctx;
    unsigned long long t_job, t_last, ib0, ib_last;
    int last, nops, depth;
    int stk[16];                       /* what was running when a hooked call came in */
    unsigned char seq[24];
    unsigned long long ticks[NP_N], calls[NP_N], ibs[NP_N];
} np_thread;
static SPU_THREAD_LOCAL np_thread* t_np;
/* programs seen: a small table under a lock (profiling mode only) */
typedef struct { unsigned char seq[24]; int n; unsigned long long jobs, ticks; } np_prog;
static np_prog g_np_prog[48];
static volatile int g_np_lock;

static __attribute__((noinline)) int np_init(void)
{
    const char* e = getenv("GT5_CULL_PROF");
    const int on = e && e[0] == '1';
    if (on) { fprintf(stderr, "[cull-prof] on\n"); fflush(stderr); }
    g_np_on = on;
    return on;
}
static void np_report_ex(int force);
static void np_report(void) { np_report_ex(0); }
static void np_report_ex(int force)
{
#ifdef _WIN32
    static volatile LONG64 next;
    static double tps;
    static LARGE_INTEGER q0; static unsigned long long c0;
    LARGE_INTEGER q; QueryPerformanceCounter(&q);
    const unsigned long long c = NP_TSC();
    if (!c0) { q0 = q; c0 = c; }
    const LONG64 now = (LONG64)GetTickCount64();
    LONG64 t = next;
    if (!force && (now < t || InterlockedCompareExchange64(&next, now + 5000, t) != t || !t)) return;
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    if (q.QuadPart > q0.QuadPart) tps = (double)(c - c0) / ((double)(q.QuadPart - q0.QuadPart) / (double)f.QuadPart);
    if (force && tps <= 0) { /* no interval yet: the rate from a short wait */
        LARGE_INTEGER a, b; QueryPerformanceCounter(&a); const unsigned long long ca = NP_TSC(); Sleep(50);
        QueryPerformanceCounter(&b); const unsigned long long cb = NP_TSC();
        tps = (double)(cb - ca) / ((double)(b.QuadPart - a.QuadPart) / (double)f.QuadPart); }
    if (tps <= 0) return;
    const double jobs = (double)g_np_jobs;
    if (jobs < 1) return;
    char line[4096]; int o = 0;
    o += snprintf(line + o, sizeof line - o, "[cull-prof] jobs %.0f (unfinished %llu), %.2f us a job, %.1f indirect branches a job |", jobs,
                  g_np_unfinished, (double)g_np_job_ticks / tps * 1e6 / jobs, (double)g_np_ib / jobs);
    for (int k = 0; k < NP_N && o < (int)sizeof line - 80; k++)
        if (g_np_calls[k])
            o += snprintf(line + o, sizeof line - o, " %s %.2f us x%.2f ib%.1f;", k_np_name[k], (double)g_np_ticks[k] / tps * 1e6 / jobs,
                          (double)g_np_calls[k] / jobs, (double)g_np_ibs[k] / jobs);
    fprintf(stderr, "%s\n", line);
    /* the most frequent programs */
    while (__atomic_exchange_n(&g_np_lock, 1, __ATOMIC_ACQUIRE)) _mm_pause();
    int order[48], m = 0;
    for (int i = 0; i < 48; i++) if (g_np_prog[i].jobs) order[m++] = i;
    for (int i = 0; i < m; i++) for (int j = i + 1; j < m; j++) if (g_np_prog[order[j]].jobs > g_np_prog[order[i]].jobs) { const int x = order[i]; order[i] = order[j]; order[j] = x; }
    for (int i = 0; i < m && i < 8; i++) {
        const np_prog* p = &g_np_prog[order[i]];
        o = snprintf(line, sizeof line, "[cull-prof] program %d: %.1f %% of jobs, %.2f us a job, opcodes", i + 1, 100.0 * (double)p->jobs / jobs,
                     (double)p->ticks / tps * 1e6 / (double)p->jobs);
        for (int k = 0; k < p->n && k < 24; k++) o += snprintf(line + o, sizeof line - o, " %u", p->seq[k]);
        if (p->n > 24) o += snprintf(line + o, sizeof line - o, " ...(%d)", p->n);
        fprintf(stderr, "%s\n", line);
    }
    __atomic_store_n(&g_np_lock, 0, __ATOMIC_RELEASE);
    fflush(stderr);
#endif
}
static __attribute__((noinline)) void np_stamp(const spu_context* ctx, int ev)
{
    np_thread* s = t_np;
    if (!s) { s = (np_thread*)calloc(1, sizeof *s); if (!s) return; t_np = s; }
    const unsigned long long now = NP_TSC();
    if (ev == NP_JOB || (ev == NP_MAIN && s->ctx != ctx)) {        /* a job starts (main counts when the entry was not seen) */
        if (s->ctx) __atomic_fetch_add(&g_np_unfinished, 1ull, __ATOMIC_RELAXED);
        s->ctx = ctx; s->t_job = s->t_last = now; s->last = NP_JOB; s->ib0 = t_spu_ib_count; s->nops = 0; s->depth = 0;
        memset(s->ticks, 0, sizeof s->ticks); memset(s->calls, 0, sizeof s->calls); memset(s->ibs, 0, sizeof s->ibs);
        s->ib_last = t_spu_ib_count;
        s->calls[ev] = 1;
        return;
    }
    if (s->ctx != ctx) return;                                      /* not inside a job seen from its entry */
    s->ticks[s->last] += now - s->t_last;
    { const unsigned long long ib = t_spu_ib_count; s->ibs[s->last] += ib - s->ib_last; s->ib_last = ib; }
    s->t_last = now; s->last = ev; s->calls[ev]++;
    if (ev < NP_OPS) { if (s->nops < 24) s->seq[s->nops] = (unsigned char)ev; s->nops++; }
    if (ev != NP_END) return;
    /* the job is done: add it up */
    for (int k = 0; k < NP_N; k++) if (s->calls[k]) {
        __atomic_fetch_add(&g_np_ticks[k], s->ticks[k], __ATOMIC_RELAXED);
        __atomic_fetch_add(&g_np_ibs[k], s->ibs[k], __ATOMIC_RELAXED);
        __atomic_fetch_add(&g_np_calls[k], s->calls[k], __ATOMIC_RELAXED);
    }
    __atomic_fetch_add(&g_np_jobs, 1ull, __ATOMIC_RELAXED);
    __atomic_fetch_add(&g_np_job_ticks, now - s->t_job, __ATOMIC_RELAXED);
    __atomic_fetch_add(&g_np_ib, t_spu_ib_count - s->ib0, __ATOMIC_RELAXED);
    while (__atomic_exchange_n(&g_np_lock, 1, __ATOMIC_ACQUIRE)) _mm_pause();
    int slot = -1;
    for (int i = 0; i < 48; i++) {
        np_prog* p = &g_np_prog[i];
        if (p->jobs && p->n == s->nops && !memcmp(p->seq, s->seq, s->nops < 24 ? s->nops : 24)) { slot = i; break; }
        if (!p->jobs && slot < 0) { slot = i; p->n = s->nops; memcpy(p->seq, s->seq, 24); break; }
    }
    if (slot >= 0) { g_np_prog[slot].jobs++; g_np_prog[slot].ticks += now - s->t_job; }
    __atomic_store_n(&g_np_lock, 0, __ATOMIC_RELEASE);
    s->ctx = NULL;
    np_report();
}
#ifdef NC_DIAG
unsigned long long nc_np_jobs(void) { return g_np_jobs; }
unsigned long long nc_np_calls(int ev) { return g_np_calls[ev]; }
unsigned long long nc_np_ib(void) { return g_np_ib; }
#endif
#define NP_STAMP(ctx, ev) do { const int _o = g_np_on; if (__builtin_expect(_o != 0, 0) && (_o > 0 || np_init())) np_stamp((ctx), (ev)); } while (0)
static inline int np_on(void) { const int o = g_np_on; return __builtin_expect(o != 0, 0) && (o > 0 || np_init()); }
/* a hooked call comes in: what was running gets its time so far, the call is counted */
static __attribute__((noinline)) void np_enter(const spu_context* ctx, int ev)
{
    np_thread* s = t_np;
    if (!s || s->ctx != ctx) { np_stamp(ctx, ev); return; }
    const unsigned long long now = NP_TSC();
    s->ticks[s->last] += now - s->t_last;
    { const unsigned long long ib = t_spu_ib_count; s->ibs[s->last] += ib - s->ib_last; s->ib_last = ib; }
    s->t_last = now;
    if (s->depth < 16) s->stk[s->depth] = s->last;
    s->depth++;
    s->last = ev; s->calls[ev]++;
    if (ev < NP_OPS) { if (s->nops < 24) s->seq[s->nops] = (unsigned char)ev; s->nops++; }
}
/* ...and returns: its time is booked, the caller runs again */
static __attribute__((noinline)) void np_leave(const spu_context* ctx)
{
    np_thread* s = t_np;
    if (!s || s->ctx != ctx || s->depth <= 0) return;
    const unsigned long long now = NP_TSC();
    s->ticks[s->last] += now - s->t_last;
    { const unsigned long long ib = t_spu_ib_count; s->ibs[s->last] += ib - s->ib_last; s->ib_last = ib; }
    s->t_last = now;
    s->depth--;
    if (s->depth < 16) s->last = s->stk[s->depth];
}

#ifdef NC_HARNESS   /* atest job: a job starts at the cull and ends where the drain stops (0x10884) */
void nc_np_begin(const spu_context* ctx) { if (np_on()) np_stamp(ctx, NP_JOB); }
void nc_np_end(const spu_context* ctx) { if (np_on()) np_stamp(ctx, NP_END); }
void nc_np_report_now(void) { np_report_ex(1); }
void nc_np_reset(void)
{
    memset(g_np_ticks, 0, sizeof g_np_ticks); memset(g_np_calls, 0, sizeof g_np_calls); memset(g_np_ibs, 0, sizeof g_np_ibs);
    g_np_jobs = g_np_job_ticks = g_np_ib = g_np_unfinished = 0;
    memset(g_np_prog, 0, sizeof g_np_prog);
}
#endif
/* the hooks: stamp in, the lifted function, stamp out (NP_HOOK_PLAIN: the job's entry, main and end,
 * a stamp on the way in only). Off: a load and a branch, then the lifted function as a tail call. */
#ifdef NATIVE_HOOKED
#  define NP_LIFTED_NAME(A) gt5_w018CAD00_spu_func_##A##_orig_sv
#  define NP_HOOK_NAME(A)   gt5_w018CAD00_spu_func_##A##_sv
#else
#  define NP_LIFTED_NAME(A) NC_LIFTED(A)
#  define NP_HOOK_NAME(A)   gt5_w018CAD00_native_##A##_sv
#endif
#define NP_HOOK(A, EV) \
    SPU_SV void NP_LIFTED_NAME(A)(spu_context* ctx); \
    SPU_SV void NP_HOOK_NAME(A)(spu_context* ctx) { \
        if (__builtin_expect(np_on(), 0)) { np_enter(ctx, EV); NP_LIFTED_NAME(A)(ctx); np_leave(ctx); return; } \
        __attribute__((musttail)) return NP_LIFTED_NAME(A)(ctx); }
#define NP_HOOK_PLAIN(A, EV) \
    SPU_SV void NP_LIFTED_NAME(A)(spu_context* ctx); \
    SPU_SV void NP_HOOK_NAME(A)(spu_context* ctx) { NP_STAMP(ctx, EV); __attribute__((musttail)) return NP_LIFTED_NAME(A)(ctx); }
NP_HOOK(00007608, 0)  NP_HOOK(00005240, 1)  NP_HOOK(00005270, 2)  NP_HOOK(000052E8, 3)  NP_HOOK(000069E0, 4)
NP_HOOK(000069C8, 5)  NP_HOOK(000063A8, 6)  NP_HOOK(00006538, 7)  NP_HOOK(000068F8, 8)
NP_HOOK(00006ED0, 10) NP_HOOK(00006888, 11) NP_HOOK(000067B0, 13) NP_HOOK(00006798, 14)
NP_HOOK(00006780, 15) NP_HOOK(00006768, 18) NP_HOOK(00006750, 19) NP_HOOK(00006428, 20) NP_HOOK(00007298, 21)
NP_HOOK(00008C40, 24) NP_HOOK(00008800, 25) NP_HOOK(00007548, 26) NP_HOOK(00004D58, 27) NP_HOOK(000068C0, 28)
NP_HOOK(00004EB8, 29) NP_HOOK(000075B0, 30) NP_HOOK(000074A0, 31) NP_HOOK(00008428, 34)
NP_HOOK(00007610, 35) NP_HOOK(00007B08, 37) NP_HOOK(00007B00, 38) NP_HOOK(000062F0, 39) NP_HOOK(00005DD8, 40)
NP_HOOK(00005F68, 41) NP_HOOK(00005AE0, 42) NP_HOOK(00006718, 43) NP_HOOK(00007C98, 44)
NP_HOOK_PLAIN(000107D8, NP_JOB) NP_HOOK_PLAIN(00004A30, NP_MAIN) NP_HOOK(00005340, NP_PROG) NP_HOOK(0000DF00, NP_DF00)
NP_HOOK_PLAIN(00010884, NP_END)
#else   /* no profiler in this build */
#define NP_STAMP(ctx, ev) ((void)0)
static inline int np_on(void) { return 0; }
static inline void np_enter(const spu_context* ctx, int ev) { (void)ctx; (void)ev; }
static inline void np_leave(const spu_context* ctx) { (void)ctx; }
#endif

/* ---- the code the allocator, the copy and the triangle loop below were written for --------------------
 * Each runs only where the job's code is byte for byte that code (FNV-1a 64 of the range, the same in all
 * 400 dumps of R1b: no data in these ranges). Checked at a function's first calls in the process (the code
 * is in local store then: it is running); after 16 that differ the lifted code stays for the run:
 * "[cull-code] ... lifted". The direct branches need no such check: they take this lift's own entries. */
enum { NCC_ALLOC, NCC_COPY, NCC_LOOP, NCC_IMAGE, NCC_N };
static const struct { uint32_t a, e; uint64_t h; const char* what; } k_ncc[NCC_N] = {
    { 0x40A0u, 0x4848u, 0x3127E29A340EAC36ull, "allocator (0x40A0-0x4848)" },
    { 0x8F40u, 0x9080u, 0x53742DE88AE21ACFull, "copy (0x8F40-0x9080)" },
    { 0xAB00u, 0xB5D8u, 0x224606AA954AFDFCull, "cull (0xAB00-0xB5D8)" },
    /* GT5_DRAWLESS=3/4: the whole image but its job manager table at 0x118A0 (the same in the entry and exit local
     * store of all 24 jcap_race2 captures and in n_cad00\img\w018CAD00.bin) */
    { 0x4000u, 0x11800u, 0xFD61010A3CA308F7ull, "image (0x4000-0x11800)" },
};
static volatile int g_ncc[NCC_N];            /* 0 not checked yet, 1 the same, -n differed n times (-16: lifted) */
static __attribute__((noinline)) int ncc_check(const spu_context* ctx, int k)
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (uint32_t i = k_ncc[k].a; i < k_ncc[k].e; i++) h = (h ^ ctx->ls[i]) * 0x100000001B3ull;
    if (h == k_ncc[k].h) { g_ncc[k] = 1; return 1; }
    const int f = g_ncc[k] - 1;
    g_ncc[k] = f;
    if (f == -16) { fprintf(stderr, "[cull-code] the job's %s is not the code its native one was written for: lifted\n", k_ncc[k].what); fflush(stderr); }
    return 0;
}
static inline int ncc_ok(const spu_context* ctx, int k)
{
    const int v = g_ncc[k];
    return NC_LIKELY(v == 1) ? 1 : v <= -16 ? 0 : ncc_check(ctx, k);
}

/* ---- the recorder's hooks (GT5_JOB_DUMP above), with these handlers' profiler stamps ---------------- */
#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_00008880_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_000072A0_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_00008E80_orig_sv(spu_context* ctx);
#else
SPU_SV void NC_LIFTED(00008880)(spu_context* ctx);
SPU_SV void NC_LIFTED(000072A0)(spu_context* ctx);
SPU_SV void NC_LIFTED(00008E80)(spu_context* ctx);
#endif
#define JD_HOOK(A, K, OP) \
    SPU_SV void NC_NATIVE(A)(spu_context* ctx) { \
        const int _j = g_jd_on; \
        if (NC_UNLIKELY(_j != 0) && (_j > 0 || jd_init())) jd_dump(ctx, K, OP, 0x##A##u); \
        if (NC_UNLIKELY(np_on())) { np_enter(ctx, OP); NC_ORIG(A)(ctx); np_leave(ctx); return; } \
        __attribute__((musttail)) return NC_ORIG(A)(ctx); }
JD_HOOK(00008880, 0, 9)
JD_HOOK(000072A0, 1, 12)
/* what a job has in front of command 33, put aside for native_carbend.h (a job whose part is wanted sets on to 1; 2: done). mem: the positions, normals and
 * tangents (sets: how many of the three), then the rest at the places named here; mats: how many bytes of matrices are read */
static SPU_THREAD_LOCAL struct { int on; uint32_t g, sets, po, no, ta, pr, l5, l6, wt, bytes, mats; uint8_t* mem; } t_sk_note;
static void sk_note_one(const spu_context* ctx);
SPU_SV void NC_NATIVE(00008E80)(spu_context* ctx)
{
    const int j = g_jd_on;
    if (NC_UNLIKELY(j != 0) && (j > 0 || jd_init())) jd_dump(ctx, 2, 33, 0x8E80u);
    if (NC_UNLIKELY(t_sk_note.on == 1)) sk_note_one(ctx);
    if (NC_UNLIKELY(np_on())) { np_enter(ctx, 33); NC_ORIG(00008E80)(ctx); np_leave(ctx); return; }
    __attribute__((musttail)) return NC_ORIG(00008E80)(ctx);
}

/* ---- the job's output allocator as native code: 0x4650, 0x4330, 0x41E8, 0x40A0 -----------------------
 * ctx = the job's context in local store (0x1F000 in the game), P = W(ctx+0x1D0).
 *  0x4650 alloc(ctx, size, align, relptr, cursor) -> LS address. A bump allocator in one of two staging
 *     buffers of 30720 bytes: ctx+0xC0 buffer index 0/4, ctx+0xC4/0xC8 = tag << 24 | LS address,
 *     ctx+0xD0 next free byte, ctx+0xE0 start of what is not written out yet. relptr != 0: the word at
 *     relptr gets the allocation's offset in that window and goes on a 16-slot relocation list (ctx+0x430
 *     count, ctx+0x440 slots). A full buffer (or list) is written out first (0x4330, when relptr or cursor
 *     is set), then the other buffer is taken once its last PUT is done (a tag wait). A buffer whose
 *     descriptor is 0 comes from the job manager (LS table at 0x118A0: execute commands, buffer tag).
 *  0x4330 relocate(ctx, cursor): main-memory space for the window [start, next): at *cursor (which
 *     advances) when cursor != 0; else W(P+40) != 0: in this SPU's ring (ctx+0x80 start, +0x84 end, +0x88
 *     put, +0x8C the EA of the RSX's label, +0x98 a tag): the label is read by a 4-byte DMA into ctx+0 and
 *     the space taken when the RSX is clear of it, else 2400 decrementer reads and read again; W(P+40) == 0:
 *     the shared buffer (0x41E8). Every listed word += offset - W(P+20), the list emptied, then
 *     0x40A0(ctx, offset, 0).
 *  0x41E8 shared(ctx, size): GETLLAR/PUTLLC loop on the line at W(P+0x10) {put, +16 end, +0x20 bytes
 *     refused}: put += size, or when full: 0 and ctx+0x420 = -1 (then nothing is written out).
 *  0x40A0 flush(ctx, ea, keep): PUT the window to ea in 16 KB pieces with the buffer's tag; keep == 0 first
 *     moves start and next to the next 128-byte boundary; ctx+0x420 != 0: no PUT.
 * In the game (R2): W(P+40) != 0, so the ring; 0x41E8 never runs. Every DMA and tag poll sits between bid
 * and bie, and the lifted code goes back to the dispatcher for each of those: two indirect branches a DMA
 * or poll. Here: the same channel writes and reads through the runtime (spu_wrch / spu_rdch: the same
 * DMAs, PUTs, tags, in the same order), without the dispatcher; the shared line updated under its lock
 * once, the reservation, the notify and the commit hooks as a PUTLLC's. The stack frames the lifted
 * functions write are written alike; r3 (the whole quadword), r0, r1, r80-r127 and int_enable come out
 * as the lifted code leaves them, and their callers read no other register after these calls.
 * The lifted function runs instead, for the whole call, when: the job's code at 0x40A0-0x4848 is not the
 * code this was written for (ncc_ok), an interrupt is pending, an LS diagnostic
 * is on, the context or stack is not where expected, a buffer has to come from the job manager, a tag to
 * wait on has a parked list or is not done, the RSX is not clear of the ring space (the lifted code
 * waits for it), the shared line's page is not known committed. Inside 0x4650 a busy ring runs the
 * lifted 0x4330 and carries on.
 * GT5_ALLOC (read once): 0 the lifted functions (the default); 1 native; 2 native, every result checked
 * (inside the buffer, aligned, after the one before; ring space inside the ring, at the put pointer or
 * at the ring's start after a wrap, the label clear of it; the shared put grown by the size):
 * "[cull-alloc] CHECK ..." for the first 8 that fail; 3 the lifted functions with the ring-space checks of 2 on
 * what the lifted 0x4330 takes ("... (lifted)"): the same checks on the game's own code (the previous allocation
 * of the same ring is kept per ring, not per worker: see na_ring_check). SPU_LOCKSTEP set: 0.
 * GT5_CULL_PROF=1 or GT5_ALLOC_STAT=1: "[cull-alloc] ..." every 5 s (cumulative). PS3_AB_PERIOD=<s>
 * PS3_AB_WHAT=alloc: GT5_ALLOC's mode and 0 alternate ([ab] lines: frames and cores busy in each). */
#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_00004650_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_00004330_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_000041E8_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_000040A0_orig_sv(spu_context* ctx);
#else
SPU_SV void NC_LIFTED(00004650)(spu_context* ctx);
SPU_SV void NC_LIFTED(00004330)(spu_context* ctx);
SPU_SV void NC_LIFTED(000041E8)(spu_context* ctx);
SPU_SV void NC_LIFTED(000040A0)(spu_context* ctx);
#endif
/* the runtime (spu_coherency.c, spu_channels.c) */
extern uint8_t* vm_base;
extern uint8_t g_vm_page_bitmap[65536 / 8];
void spu_lockline_lock_line(uint32_t ea);
void spu_lockline_unlock_line(uint32_t ea);
void spu_coh_reserve(spu_context* ctx, uint32_t ea);
void spu_coh_hold_drop(spu_context* ctx);
void spu_coh_notify_write(uint32_t ea);
void spu_lockguard_check(spu_context* ctx, uint32_t ea, const uint8_t* p, uint32_t n, const char* what);
void spu_taskset_line_committed(uint32_t line);
extern void (*g_spu_line_commit_hook)(uint32_t line);
extern volatile unsigned g_spu_putllc_count;
uint32_t spu_ll_version(uint32_t ea);                 /* SPU_LL_LAZY: versioned lines (spu_coherency.c) */
extern unsigned long g_spu_lr_raise;
#ifndef SPU_EVENT_LR
#define SPU_EVENT_LR 0x400u                           /* spu_coherency.h: the lost-reservation event */
#endif
/* spu_channels.c's spu_ll_settle, as its GETLLAR and PUTLLC run it: a lazy reservation (the one this
 * GETLLAR replaces) whose line was written since is lost now, with its event */
static inline void na_ll_settle(spu_context* ctx)
{
    if (NC_UNLIKELY(ctx->resv_lazy != 0)) {
        if (ctx->resv_valid && spu_ll_version(ctx->resv_ea) != ctx->resv_ver) {
            ctx->resv_valid = 0;
            SPU_EVENT_SET(ctx, SPU_EVENT_LR);
            __atomic_fetch_add(&g_spu_lr_raise, 1, __ATOMIC_RELAXED);
        }
        if (!ctx->resv_valid) ctx->resv_lazy = 0;
    }
}

enum {
    NA_CALLS, NA_FAST, NA_SWITCH, NA_RELOC, NA_CURSOR, NA_RING, NA_SHARED, NA_FLUSH, NA_PUTS, NA_PUTBYTES, NA_NOPUT,
    NA_GETS, NA_POLLS, NA_SHFULL, NA_SHRETRY, NA_WRAPS, NA_L_JM, NA_L_GUARD, NA_L_TAG, NA_L_BUSY, NA_L_PAGE, NA_NESTED,
    NA_BAD, NA_T_ALLOC, NA_T_RELOC, NA_T_FLUSH, NA_T_SHARED, NA_T_LIFTED, NA_RINGMOVED, NA_RINGRESET, NA_N
};
static unsigned long long g_na[NA_N];
static SPU_THREAD_LOCAL unsigned long long t_na[NA_N];
static SPU_THREAD_LOCAL unsigned t_na_n;
static int g_na_mode = -1, g_na_stat, g_na_ab;
#ifdef NA_BREAK            /* harness only: deliberately broken variants (1 no lock, 2 alignment, 3 no notify, 4 relocation) */
int g_na_break;
unsigned long long na_stat_get(int k) { return __atomic_load_n(&g_na[k], __ATOMIC_RELAXED) + t_na[k]; }
#endif

static __attribute__((noinline)) int na_init(void)
{
    static volatile long said;
    const char* e = getenv("GT5_ALLOC");
    int m = 0;   /* off: the ring-space check's trips are explained (rings restarted at their base, see na_ring_check), but on
                  * the job captures (n_cad00, 22 Nov) the native leaves 32 dead registers unlike the lifted code and is no
                  * faster: direct branches already took the dispatcher out of the lifted functions' bid / bie */
    if (e && e[0] >= '0' && e[0] <= '3' && e[1] == 0) m = e[0] - '0';
    const char* ls = getenv("SPU_LOCKSTEP");
    if (m && ls && *ls && *ls != '0') m = 0;
    const char* s = getenv("GT5_ALLOC_STAT"); const char* p = getenv("GT5_CULL_PROF");
    g_na_stat = (s && s[0] == '1') || (p && p[0] == '1');
    g_na_ab = m != 0 && ps3_ab_on("alloc") >= 0;
    if ((m != 1 || g_na_stat || g_na_ab) && __atomic_exchange_n(&said, 1, __ATOMIC_SEQ_CST) == 0) {
        fprintf(stderr, "[cull-alloc] GT5_ALLOC=%d%s%s\n", m, m == 3 ? " (lifted, its ring space checked)" : m == 2 ? " (native, every result checked)" : m ? " (native)" : " (lifted)",
                g_na_ab ? ", alternated with 0 (PS3_AB_WHAT=alloc)" : "");
        fflush(stderr);
    }
    g_na_mode = m;
    return m;
}
/* PS3_AB_PERIOD=<s> PS3_AB_WHAT=alloc: GT5_ALLOC's mode in the "on" periods, 0 in the "off" ones ([ab] lines) */
static __attribute__((noinline)) int na_ab_mode(int m)
{
    static SPU_THREAD_LOCAL unsigned n;
    static SPU_THREAD_LOCAL int on;
    if ((n++ & 63u) == 0) on = ps3_ab_on("alloc") == 1;
    return on ? m : 0;
}
static inline int na_mode(void)       /* 0 = run the lifted function (GT5_ALLOC=3: lifted too, 0x4330 watched) */
{
    int m = g_na_mode;
    if (NC_UNLIKELY(m < 0)) m = na_init();
    if (NC_UNLIKELY(m == 3)) return 0;
    return NC_LIKELY(!g_na_ab) ? m : na_ab_mode(m);
}
#define NA_ADD(k, v) do { if (NC_UNLIKELY(g_na_stat)) t_na[k] += (v); } while (0)

static void na_report(void)
{
#ifdef _WIN32
    static volatile LONG64 next;
    static double tps;
    static LARGE_INTEGER q0; static unsigned long long c0;
    LARGE_INTEGER q; QueryPerformanceCounter(&q);
    const unsigned long long cn = NP_TSC();
    if (!c0) { q0 = q; c0 = cn; }
    const LONG64 now = (LONG64)GetTickCount64();
    LONG64 t = next;
    if (now < t || InterlockedCompareExchange64(&next, now + 5000, t) != t || !t) return;
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    if (q.QuadPart > q0.QuadPart) tps = (double)(cn - c0) / ((double)(q.QuadPart - q0.QuadPart) / (double)f.QuadPart);
    if (tps <= 0) return;
    unsigned long long v[NA_N];
    for (int k = 0; k < NA_N; k++) v[k] = __atomic_load_n(&g_na[k], __ATOMIC_RELAXED);
    const double ns = 1e9 / tps;
#define NA_PER(t, n) ((n) ? (double)v[t] * ns / (double)(n) : 0.0)
    fprintf(stderr, "[cull-alloc] 0x4650 %llu (fast %llu, switch %llu) %.0f ns | lifted: job manager %llu, guard %llu, tag %llu, ring busy %llu, page %llu, %.0f ns |"
                    " 0x4330 %llu (cursor %llu, ring %llu, shared %llu, wraps %llu) %.0f ns, label reads %llu, tag polls %llu, busy ring in 0x4650 %llu |"
                    " 0x40A0 %llu %.0f ns, PUTs %llu (%.0f bytes), none %llu | shared full %llu, retries %llu, %.0f ns | ring put moved between allocations %llu, ring restarted at its base %llu | checks failed %llu\n",
            v[NA_CALLS], v[NA_FAST], v[NA_SWITCH], NA_PER(NA_T_ALLOC, v[NA_FAST] + v[NA_SWITCH]),
            v[NA_L_JM], v[NA_L_GUARD], v[NA_L_TAG], v[NA_L_BUSY], v[NA_L_PAGE],
            NA_PER(NA_T_LIFTED, v[NA_L_JM] + v[NA_L_GUARD] + v[NA_L_TAG] + v[NA_L_BUSY] + v[NA_L_PAGE]),
            v[NA_RELOC], v[NA_CURSOR], v[NA_RING], v[NA_SHARED], v[NA_WRAPS], NA_PER(NA_T_RELOC, v[NA_RELOC]), v[NA_GETS], v[NA_POLLS], v[NA_NESTED],
            v[NA_FLUSH], NA_PER(NA_T_FLUSH, v[NA_FLUSH]), v[NA_PUTS], v[NA_PUTS] ? (double)v[NA_PUTBYTES] / (double)v[NA_PUTS] : 0.0, v[NA_NOPUT],
            v[NA_SHFULL], v[NA_SHRETRY], NA_PER(NA_T_SHARED, v[NA_SHARED]), v[NA_RINGMOVED], v[NA_RINGRESET], v[NA_BAD]);
#undef NA_PER
    fflush(stderr);
#endif
}
static __attribute__((noinline)) void na_flush_stats(void)
{
    for (int k = 0; k < NA_N; k++) if (t_na[k]) { __atomic_fetch_add(&g_na[k], t_na[k], __ATOMIC_RELAXED); t_na[k] = 0; }
    t_na_n = 0;
    na_report();
}
static inline void na_done(unsigned long long t0, int slot)
{
    if (NC_LIKELY(!g_na_stat)) return;
    t_na[slot] += NP_TSC() - t0;
    if (++t_na_n >= 64) na_flush_stats();
}
static __attribute__((noinline)) void na_bad(const char* what, uint32_t a, uint32_t b, uint32_t c)
{
    static volatile long n;
    NA_ADD(NA_BAD, 1);
    if (__atomic_add_fetch(&n, 1, __ATOMIC_RELAXED) <= 8) { fprintf(stderr, "[cull-alloc] CHECK %s: %08X %08X %08X\n", what, a, b, c); fflush(stderr); }
}

/* ---- local store as the SPU sees it ---- */
static inline uint32_t na_rd(const uint8_t* ls, uint32_t a)       /* lq + rotqby by a: the word starting at a, inside its quadword */
{
    const uint32_t q = a & NC_LSM & ~15u, o = a & 15u;
    if (NC_LIKELY(o <= 12u)) { uint32_t v; memcpy(&v, ls + q + o, 4); return __builtin_bswap32(v); }
    uint32_t v = 0;
    for (uint32_t i = 0; i < 4; i++) v = (v << 8) | ls[q + ((o + i) & 15u)];
    return v;
}
static inline void na_wr(uint8_t* ls, uint32_t a, uint32_t v)     /* cwd + shufb + stq: the word slot of a in its quadword */
{
    v = __builtin_bswap32(v);
    memcpy(ls + (a & NC_LSM & ~15u) + (a & 12u), &v, 4);
}
static inline u128 na_lq(const uint8_t* ls, uint32_t a)
{
    u128 r; const uint8_t* p = ls + (a & NC_LSM & ~15u);
    for (int i = 0; i < 4; i++) { uint32_t w; memcpy(&w, p + 4 * i, 4); r._u32[i] = __builtin_bswap32(w); }
    return r;
}
static inline void na_sq(uint8_t* ls, uint32_t a, u128 v)
{
    uint8_t* p = ls + (a & NC_LSM & ~15u);
    for (int i = 0; i < 4; i++) { const uint32_t w = __builtin_bswap32(v._u32[i]); memcpy(p + 4 * i, &w, 4); }
}
static inline u128 na_rot(u128 q, uint32_t s)                      /* rotqby */
{
    uint8_t b[32];
    for (int i = 0; i < 4; i++) { const uint32_t w = __builtin_bswap32(q._u32[i]); memcpy(b + 4 * i, &w, 4); }
    memcpy(b + 16, b, 16);
    s &= 15u;
    u128 r;
    for (int i = 0; i < 4; i++) { uint32_t w; memcpy(&w, b + s + 4 * i, 4); r._u32[i] = __builtin_bswap32(w); }
    return r;
}
static inline u128 na_ai(u128 v, uint32_t k) { for (int i = 0; i < 4; i++) v._u32[i] += k; return v; }
static inline u128 na_u(uint32_t w0) { u128 r; r._u32[0] = w0; r._u32[1] = r._u32[2] = r._u32[3] = 0; return r; }
static inline uint32_t na_shl1(uint32_t n) { n &= 63u; return n < 32u ? 1u << n : 0u; }   /* shl of 1 by n (SPU: counts 32..63 give 0) */

/* ---- the channels, through the runtime as the lifted code does ----
 * Every DMA and every tag poll of these functions sits between `bid` and `bie` in the SPU code (0x4124 /
 * 0x414C, 0x416C / 0x419C, 0x44B4 / 0x44CC, 0x454C / 0x456C, 0x4574 / 0x458C, 0x4784 / 0x479C): the channel
 * operations run with interrupts off and leave them on, here too (n_cad00, 22 Nov: the job captures hold the
 * interrupt state of every channel operation, and the native made them with interrupts on). A poll that finds
 * the tags not done polls again, as the SPU loops do; no channel operation the lifted code would not make. */
static inline void na_wrch(spu_context* ctx, uint32_t ch, uint32_t v) { spu_wrch(ctx, ch, na_u(v)); }
static inline int na_poll(spu_context* ctx, uint32_t mask)          /* bid; wrch TagMask, wrch TagUpdate 0, rdch TagStat == mask; bie */
{
    ctx->int_enable = 0;
    na_wrch(ctx, MFC_WrTagMask, mask);
    na_wrch(ctx, MFC_WrTagUpdate, 0);
    NA_ADD(NA_POLLS, 1);
    const int done = spu_rdch(ctx, MFC_RdTagStat)._u32[0] == mask;
    ctx->int_enable = 1;
    return done;
}
static inline void na_dma(spu_context* ctx, uint32_t lsa, uint32_t ea, uint32_t size, uint32_t tag, uint32_t cmd)
{                                                                   /* bid; LSA EAL Size TagID Cmd; bie */
    ctx->int_enable = 0;
    na_wrch(ctx, MFC_LSA, lsa); na_wrch(ctx, MFC_EAL, ea); na_wrch(ctx, MFC_Size, size);
    na_wrch(ctx, MFC_TagID, tag); na_wrch(ctx, MFC_Cmd, cmd);
    ctx->int_enable = 1;
}
static inline int na_committed(uint32_t ea, uint32_t n)
{
    const uint32_t a = ea >> 16, b = (ea + n - 1u) >> 16;
    return ((g_vm_page_bitmap[a >> 3] >> (a & 7)) & 1) && ((g_vm_page_bitmap[b >> 3] >> (b & 7)) & 1);
}

/* the guards every entry shares: 1 = the native code may run */
static inline int na_ok(const spu_context* ctx)
{
    const uint32_t c = ctx->gpr[3]._u32[0], sp = ctx->gpr[1]._u32[0];
    return !NATIVE_GEO_IRQ_PENDING(ctx) && (g_spu_ls_rdiag | g_spu_ls_wdiag) == 0 &&
           (c & 127u) == 0 && c < SPU_LS_SIZE - 0x480u && (sp & 15u) == 0 && sp >= 0x400u && sp < SPU_LS_SIZE - 0x20u &&
           ncc_ok(ctx, NCC_ALLOC);
}

/* ---- 0x40A0 ---- */
static int na_flush(spu_context* ctx, uint32_t c, uint32_t ea, uint32_t keep)        /* returns 1 when it PUT (a bie ran) */
{
    uint8_t* const ls = ctx->ls;
    const unsigned long long t0 = g_na_stat ? NP_TSC() : 0;
    NA_ADD(NA_FLUSH, 1);
    uint32_t start = na_rd(ls, c + 0xE0u);
    const uint32_t cur = na_rd(ls, c + 0xD0u);
    uint32_t n = cur - start;
    if (n == 0) { na_done(t0, NA_T_FLUSH); return 0; }
    if (keep == 0) {
        const uint32_t a = (cur + 127u) & ~127u;
        na_wr(ls, c + 0xD0u, a); na_wr(ls, c + 0xE0u, a);
    }
    if (na_rd(ls, c + 0x420u) != 0) { NA_ADD(NA_NOPUT, 1); na_done(t0, NA_T_FLUSH); return 0; }
    const uint32_t idx = na_rd(ls, c + 0xC0u);
    const uint32_t tag = na_rd(ls, c + (idx & ~3u) + 196u) >> 24;
    while (n > 16384u) {
        na_dma(ctx, start, ea, 16384u, tag, 0x20u);
        n -= 16384u; ea += 16384u; start += 16384u;
        NA_ADD(NA_PUTS, 1); NA_ADD(NA_PUTBYTES, 16384u);
    }
    na_dma(ctx, start, ea, n, tag, 0x20u);
    NA_ADD(NA_PUTS, 1); NA_ADD(NA_PUTBYTES, n);
    na_done(t0, NA_T_FLUSH);
    return 1;
}

/* ---- 0x41E8: the shared buffer, under the line's lock once ---- */
/* s1 = r1 at its entry. Writes its frame, returns r3 (whole quadword). *lift = 1: nothing done, run the lifted one. */
static u128 na_shared(spu_context* ctx, uint32_t c, uint32_t size, u128 s1, int* lift)
{
    uint8_t* const ls = ctx->ls;
    const uint32_t P = na_rd(ls, c + 0x1D0u);
    const uint32_t ea_raw = na_rd(ls, P + 0x10u), line = ea_raw & ~127u;
    if (!vm_base || !na_committed(line, 128u)) { *lift = 1; NA_ADD(NA_L_PAGE, 1); return s1; }
    const unsigned long long t0 = g_na_stat ? NP_TSC() : 0;
    NA_ADD(NA_SHARED, 1);
    const uint32_t sz = (size + 127u) & ~127u;
    na_sq(ls, s1._u32[0] - 0x40u, s1);                          /* stqd $1, -0x40($1) */
    const uint32_t s2 = s1._u32[0] - 64u;
    uint8_t* const mem = vm_base + line;
    uint8_t* const lsl = ls + (c & NC_LSM);
#ifdef NA_BREAK
    const int lock = g_na_break != 1;
#else
    const int lock = 1;
#endif
    na_ll_settle(ctx);                                           /* the reservation this GETLLAR replaces */
    ctx->resv_lazy = 0;                                          /* an ordinary one (the runtime's locked GETLLAR) */
    if (lock) spu_lockline_lock_line(line);
    spu_coh_reserve(ctx, line);                                  /* what the GETLLAR leaves: the line marked, ctx a holder */
    for (;;) {
        memcpy(lsl, mem, 128);                                    /* GETLLAR */
        memcpy(ctx->resv_line, lsl, 128);
        ctx->resv_ea = line; ctx->resv_valid = 1; ctx->atomic_stat = 4; ctx->dbg_getllar++;
        const uint32_t put = na_rd(ls, c), end = na_rd(ls, c + 16u);
        na_wr(ls, s2 + 0x20u, put);
        na_wr(ls, s2 + 0x30u, end);
        if (put + sz > end) {
            na_wr(ls, s2 + 0x20u, 0);
            na_wr(ls, c + 0x20u, na_rd(ls, c + 0x20u) + sz);
        } else {
            na_wr(ls, c, put + sz);
        }
        g_spu_putllc_count++;                                     /* PUTLLC */
#ifdef NA_BREAK
        if (!lock || (ctx->resv_valid && ctx->resv_ea == line && memcmp(mem, ctx->resv_line, 128) == 0)) {   /* 1: a plain read-modify-write */
#else
        if (ctx->resv_valid && ctx->resv_ea == line && memcmp(mem, ctx->resv_line, 128) == 0) {
#endif
            spu_lockguard_check(ctx, line, lsl, 128u, "PUTLLC");
            memcpy(mem, lsl, 128);
            ctx->resv_valid = 0;
            spu_coh_hold_drop(ctx);
#ifdef NA_BREAK
            if (g_na_break != 3)
#endif
            spu_coh_notify_write(line);
            ctx->atomic_stat = 0;
            break;
        }
        ctx->atomic_stat = 1;                                     /* a store landed in between (not under the lock): again */
        NA_ADD(NA_SHRETRY, 1);
    }
    ctx->resv_valid = 0;
    if (lock) spu_lockline_unlock_line(line);
    spu_taskset_line_committed(line);
    if (g_spu_line_commit_hook) g_spu_line_commit_hook(line);
    ctx->mfc_lsa = c; ctx->mfc_eal = ea_raw;                     /* the channel registers the two commands left */
    const u128 r3 = na_lq(ls, s2 + 0x20u);
    if (r3._u32[0] == 0) { na_wr(ls, c + 0x420u, 0xFFFFFFFFu); NA_ADD(NA_SHFULL, 1); }
    ctx->int_enable = 1;                                          /* bie */
    na_done(t0, NA_T_SHARED);
    *lift = 0;
    return r3;
}

/* ---- 0x4330 ---- */
/* GT5_ALLOC=2 (the native's ring space) and 3 (the lifted code's): inside the ring, clear of the RSX's label, and
 * clear of the space the ring's previous allocation took (kept per ring: each ring is one SPU's, its jobs take
 * space one after the other, but not always on the same worker thread, so a worker's own last space can be a lap
 * old). An allocation whose put is not where the ring's previous one ended is counted ("ring put moved"), not
 * failed: in the game these are the allocations the lifted code made instead (a busy ring, not recorded here;
 * D71: the two counts are equal). An allocation that starts a new lap (fresh: the job read the ring's record with
 * its put at the ring's base) is not compared with the last one: the game puts every ring back to its base
 * between frames (the puts the jobs read are 25 % in the first 128 KB of the 1 MB rings, 1000 real jobs), so the
 * first space of a frame lies on the previous frame's when that frame used little of the ring. Those were the
 * "overlaps the ring's last" trips of D69 / D71 (every one at the ring's base, the same with the lifted code
 * watched, GT5_ALLOC=3); "ring restarted at its base" counts them now. */
static struct { uint32_t rbase, p, e; } g_na_rings[32];
static volatile long g_na_rings_lock;
static __attribute__((noinline)) void na_ring_check(uint32_t put, uint32_t nend, uint32_t rbase, uint32_t rend, uint32_t get, const char* who, int fresh)
{
    char w[96];
    if (put < rbase || nend > rend || nend <= put) { snprintf(w, sizeof w, "ring space outside the ring%s", who); na_bad(w, put, nend, rend); }
    if (!(get <= put || get > nend)) { snprintf(w, sizeof w, "ring space not clear of the RSX%s", who); na_bad(w, get, put, nend); }
    while (__atomic_exchange_n(&g_na_rings_lock, 1, __ATOMIC_ACQUIRE)) _mm_pause();
    unsigned i = 0;
    while (i < 32u && g_na_rings[i].rbase && g_na_rings[i].rbase != rbase) i++;
    uint32_t lp = 0, le = 0;
    if (i < 32u) {
        if (g_na_rings[i].rbase == rbase) { lp = g_na_rings[i].p; le = g_na_rings[i].e; }
        g_na_rings[i].rbase = rbase; g_na_rings[i].p = put; g_na_rings[i].e = nend;
    }
    __atomic_store_n(&g_na_rings_lock, 0, __ATOMIC_RELEASE);
    if (fresh) NA_ADD(NA_RINGRESET, 1);       /* a new lap: the ring's put was its base when the job read the record */
    else if (le) {
        if (put != le && put != rbase) NA_ADD(NA_RINGMOVED, 1);
        if (put < le && nend > lp) { snprintf(w, sizeof w, "ring space overlaps the ring's last%s", who); na_bad(w, put, lp, le); }
    }
}
enum { NA_R_DONE, NA_R_LIFT };
/* r0v, r1v, r80v, r81v: those registers at 0x4330's entry. */
static int na_reloc(spu_context* ctx, uint32_t c, uint32_t cursor, u128 r0v, u128 r1v, u128 r80v, u128 r81v, int* bie)
{
    uint8_t* const ls = ctx->ls;
    const unsigned long long t0 = g_na_stat ? NP_TSC() : 0;
    const uint32_t s0 = r1v._u32[0];
    na_sq(ls, s0 - 0x10u, r80v); na_sq(ls, s0 + 0x10u, r0v); na_sq(ls, s0 - 0x20u, r81v); na_sq(ls, s0 - 0x40u, r1v);
    const uint32_t cur = na_rd(ls, c + 0xD0u), start = na_rd(ls, c + 0xE0u);
    const uint32_t n = cur - start;
    if (n == 0) { na_done(t0, NA_T_RELOC); return NA_R_DONE; }
    uint32_t off;
    const uint32_t P = na_rd(ls, c + 0x1D0u);
    if (cursor != 0) {
        off = na_rd(ls, cursor);
        na_wr(ls, cursor, off + n);
        NA_ADD(NA_CURSOR, 1);
    } else if (na_rd(ls, P + 40u) == 0) {
        int lift = 0;
        const u128 r = na_shared(ctx, c, n, na_ai(r1v, (uint32_t)-64), &lift);
        if (lift) return NA_R_LIFT;
        off = r._u32[0];
        *bie = 1;
    } else {
        const uint32_t tagw = na_rd(ls, c + 152u), mw = na_shl1(tagw);
        if (ctx->list_stall_mask & mw) { NA_ADD(NA_L_TAG, 1); return NA_R_LIFT; }
        while (!na_poll(ctx, mw)) NA_ADD(NA_L_TAG, 1);                          /* 0x44B0 */
        const uint32_t rbase = na_rd(ls, c + 0x80u), rend = na_rd(ls, c + 132u), lab = na_rd(ls, c + 140u);
        uint32_t put = na_rd(ls, c + 136u);
        const uint32_t sz = (n + 127u) & ~127u;
        const uint32_t wend = rbase + sz;
        uint32_t nend = put + sz;
        const int wrap = nend > rend;
        *bie = 1;
        uint32_t get;
        for (;;) {
            na_dma(ctx, c, lab, 4u, tagw, 0x40u);                                 /* 0x4540 */
            NA_ADD(NA_GETS, 1);
            while (!na_poll(ctx, mw)) NA_ADD(NA_L_TAG, 1);                      /* 0x4570 */
            get = na_rd(ls, c);
            if ((get <= put || get > nend) && (!wrap || get > wend)) break;
            NA_ADD(NA_L_BUSY, 1);                                                /* 0x45F8: 2400 decrementer reads, again */
            for (int i = 0; i < 2400; i++) (void)spu_rdch(ctx, SPU_RdDec);
        }
        if (wrap) { nend = wend; put = rbase; NA_ADD(NA_WRAPS, 1); }
        if (NC_UNLIKELY(g_na_mode == 2)) na_ring_check(put, nend, rbase, rend, get, "", !wrap && put == rbase);
        na_wr(ls, c + 136u, nend);
        off = put;
        NA_ADD(NA_RING, 1);
    }
    /* relocation */
    const uint32_t delta = off - na_rd(ls, P + 20u);
    for (uint32_t i = 0; i < 16u; i++) {
        const uint32_t sa = c + 0x440u + 4u * i, p = na_rd(ls, sa);
        if (p == 0) continue;
#ifdef NA_BREAK
        na_wr(ls, p, na_rd(ls, p) + delta + (g_na_break == 4 && i == 3));
#else
        na_wr(ls, p, na_rd(ls, p) + delta);
#endif
        na_wr(ls, sa, 0);
    }
    na_wr(ls, c + 0x430u, 0);
    NA_ADD(NA_RELOC, 1);
    na_done(t0, NA_T_RELOC);
    if (na_flush(ctx, c, off, 0)) *bie = 1;                      /* the tail call */
    return NA_R_DONE;
}

/* ---- 0x4650 ---- */
static int na_alloc(spu_context* ctx)                                /* 1 = done (r3 set), 0 = run the lifted one */
{
    uint8_t* const ls = ctx->ls;
    const u128 R3 = ctx->gpr[3], R4 = ctx->gpr[4], R5 = ctx->gpr[5], R6 = ctx->gpr[6], R7 = ctx->gpr[7];
    const u128 R0 = ctx->gpr[0], R1 = ctx->gpr[1];
    const uint32_t c = R3._u32[0];
    const u128 IDX = na_lq(ls, c + 0xC0u), D = na_lq(ls, c + 0xD0u);  /* c is 128-aligned: no rotation */
    const uint32_t idx = IDX._u32[0], cur = D._u32[0];
    const uint32_t size16 = (R4._u32[0] + 15u) & ~15u;
    u128 res;                                                         /* r11 */
    for (int i = 0; i < 4; i++) res._u32[i] = (R5._u32[i] + D._u32[i] - 1u) & (0u - R5._u32[i]);
#ifdef NA_BREAK
    if (g_na_break == 2) res._u32[0] += 16u;
#endif
    const uint32_t aligned = res._u32[0];
    const uint32_t q = idx & ~3u;
    const u128 DESC = na_rot(na_lq(ls, c + q + 196u), c + q + 196u);
    const uint32_t desc = DESC._u32[0], base = desc & 0x3FFFFu;
    if (base == 0) { NA_ADD(NA_L_JM, 1); return 0; }
    const uint32_t remaining = base - aligned + 30720u;
    const int full = size16 > remaining || na_rd(ls, c + 0x430u) > 15u;
    const uint32_t relptr = R6._u32[0], cursor = R7._u32[0];
    uint32_t idx2 = 0, q2 = 0, mask2 = 0;
    if (full) {
        idx2 = 4u - idx; q2 = idx2 & ~3u;
        const uint32_t desc2 = na_rd(ls, c + q2 + 196u);
        if ((desc2 & 0x3FFFFu) == 0) { NA_ADD(NA_L_JM, 1); return 0; }
        mask2 = na_shl1(desc2 >> 24);
        /* no parked list on the PUT's tag or the one waited on; no relocated word may land on the descriptors */
        if ((ctx->list_stall_mask & (mask2 | na_shl1(desc >> 24))) != 0) { NA_ADD(NA_L_TAG, 1); return 0; }
        if ((relptr | cursor) != 0) {
            if (cursor - (c + 0xC0u) < 16u) { NA_ADD(NA_L_GUARD, 1); return 0; }
            for (uint32_t i = 0; i < 16u; i++) if (na_rd(ls, c + 0x440u + 4u * i) - (c + 0xC0u) < 16u) { NA_ADD(NA_L_GUARD, 1); return 0; }
        }
    }
    const unsigned long long t0 = g_na_stat ? NP_TSC() : 0;
    /* the frame */
    const uint32_t t = R1._u32[0];
    na_sq(ls, t - 0x30u, ctx->gpr[82]); na_sq(ls, t - 0x40u, ctx->gpr[83]); na_sq(ls, t - 0x50u, ctx->gpr[84]);
    na_sq(ls, t - 0x80u, ctx->gpr[87]); na_sq(ls, t - 0x10u, ctx->gpr[80]); na_sq(ls, t - 0x20u, ctx->gpr[81]);
    na_sq(ls, t - 0x60u, ctx->gpr[85]); na_sq(ls, t - 0x70u, ctx->gpr[86]); na_sq(ls, t + 0x10u, R0);
    na_sq(ls, t - 0xC0u, R1);
    na_wr(ls, c + 0xD0u, aligned);
    uint32_t idxc = idx, qc = q, descc = desc;
    int bie = 0;
    if (full) {
        if ((relptr | cursor) != 0) {
            const u128 T1 = na_ai(R1, (uint32_t)-192);
            if (na_reloc(ctx, c, cursor, spu_link(0x4740), T1, R3, R6, &bie) == NA_R_LIFT) {
                /* the lifted 0x4330, called as 0x4650 calls it */
                NA_ADD(NA_NESTED, 1);
                ctx->gpr[3] = R3; ctx->gpr[4] = R7; ctx->gpr[0] = spu_link(0x4740); ctx->gpr[1] = T1;
                const u128 g80 = ctx->gpr[80], g81 = ctx->gpr[81];
                ctx->gpr[80] = R3; ctx->gpr[81] = R6;
                { int32_t _si = (int32_t)ctx->image_id; ctx->host_depth++;
                  NC_ORIG(00004330)(ctx); spu_drain_call(ctx, 0x4740); ctx->host_depth--; spu_img_restore(ctx, _si); }
                ctx->gpr[0] = R0; ctx->gpr[1] = R1; ctx->gpr[80] = g80; ctx->gpr[81] = g81;
                bie = 1;
            }
        }
        /* the other buffer (r82 = 4 - the index read at the entry), once its last PUT is done */
        const u128 DESC2 = na_rot(na_lq(ls, c + q2 + 196u), c + q2 + 196u);
        const uint32_t desc2 = DESC2._u32[0];
        mask2 = na_shl1(desc2 >> 24);
        while (!na_poll(ctx, mask2)) _mm_pause();
        bie = 1;
        for (int i = 0; i < 4; i++) res._u32[i] = DESC2._u32[i] & 0x3FFFFu;
        na_wr(ls, c + 0xE0u, res._u32[0]);
        idxc = idx2; qc = q2; descc = desc2;
        NA_ADD(NA_SWITCH, 1);
    } else {
        NA_ADD(NA_FAST, 1);
    }
    /* 0x47C0 */
    const uint32_t r11 = res._u32[0];
    na_wr(ls, c + 0xC0u, idxc);
    na_wr(ls, c + qc + 196u, descc);
    na_wr(ls, c + 0xD0u, r11 + size16);
    if (relptr != 0) {
        const uint32_t nrel = na_rd(ls, c + 0x430u);
        na_wr(ls, c + 0x430u, nrel + 1u);
        na_wr(ls, c + 0x440u + 4u * nrel, relptr);
        na_wr(ls, relptr, r11 - na_rd(ls, c + 0xE0u));
    }
    if (NC_UNLIKELY(g_na_mode == 2)) {
        const uint32_t b = descc & 0x3FFFFu, al = R5._u32[0];
        if (r11 < b || r11 + size16 > b + 30720u) na_bad("allocation outside its buffer", r11, size16, b);
        if (al && !(al & (al - 1u)) && (r11 & (al - 1u))) na_bad("allocation not aligned", r11, al, 0);
        if (!full && r11 < cur) na_bad("allocation before the last one", r11, cur, b);
    }
    if (bie) ctx->int_enable = 1;
    ctx->gpr[3] = res;
    NA_ADD(NA_CALLS, 1);
    na_done(t0, NA_T_ALLOC);
    return 1;
}

/* time in a lifted call made instead, for the report */
#define NA_LIFTED_CALL(A) do { \
        if (NC_UNLIKELY(g_na_stat)) { const unsigned long long _t = NP_TSC(); NC_ORIG(A)(ctx); t_na[NA_T_LIFTED] += NP_TSC() - _t; return; } \
        __attribute__((musttail)) return NC_ORIG(A)(ctx); } while (0)

static SPU_SV void na_4650(spu_context* ctx)
{
    gt5_dbi_ab_poll();
    if (NC_LIKELY(na_mode() != 0)) {
        if (NC_LIKELY(na_ok(ctx))) { if (NC_LIKELY(na_alloc(ctx))) SPU_RET(ctx); }
        else NA_ADD(NA_L_GUARD, 1);
    }
    NA_LIFTED_CALL(00004650);
}
/* GT5_ALLOC=3: the lifted 0x4330 as a call, then the space it took from the ring (ctx+136 before and after; the
 * label it read lands at ctx+0) through the checks above; the return as its own `bi $0` */
static __attribute__((noinline)) void na_watch_4330(spu_context* ctx)
{
    const uint8_t* const ls = ctx->ls;
    const uint32_t c = ctx->gpr[3]._u32[0], cursor = ctx->gpr[4]._u32[0];
    const uint32_t P = na_rd(ls, c + 0x1D0u), ring = cursor == 0 && na_rd(ls, P + 40u) != 0;
    const uint32_t n = na_rd(ls, c + 0xD0u) - na_rd(ls, c + 0xE0u), sz = (n + 127u) & ~127u;
    const uint32_t put0 = na_rd(ls, c + 136u), rbase = na_rd(ls, c + 0x80u), rend = na_rd(ls, c + 132u);
    const uint32_t link = ctx->gpr[0]._u32[0];
    { int32_t _si = (int32_t)ctx->image_id; ctx->host_depth++; NC_ORIG(00004330)(ctx); spu_drain_call(ctx, link); ctx->host_depth--; spu_img_restore(ctx, _si); }
    const uint32_t put1 = na_rd(ls, c + 136u), get = na_rd(ls, c);
    if (ring && n && put1 != put0) {
        if (put1 == put0 + sz) na_ring_check(put0, put1, rbase, rend, get, " (lifted)", put0 == rbase);
        else if (put1 == rbase + sz) na_ring_check(rbase, put1, rbase, rend, get, " (lifted)", 0);
    }
}
/* Before the lifted 0x4330: when it would find its ring full, wait here for the room (src/gt5_ringwait.cpp sleeps; the
 * lifted code reads its timer 2400 times between two looks). It looks again itself afterwards. */
extern void (*g_spu_ring_wait)(spu_context* ctx, uint32_t label, uint32_t put, uint32_t size, uint32_t base, uint32_t end);
static inline void na_ring_room(spu_context* ctx)
{
    if (NC_UNLIKELY(!g_spu_ring_wait) || ctx->gpr[4]._u32[0] != 0 || !na_ok(ctx)) return;
    const uint8_t* const ls = ctx->ls;
    const uint32_t c = ctx->gpr[3]._u32[0], n = na_rd(ls, c + 0xD0u) - na_rd(ls, c + 0xE0u);
    if (n == 0 || na_rd(ls, na_rd(ls, c + 0x1D0u) + 40u) == 0) return;
    const uint32_t label = na_rd(ls, c + 140u);
    if (!na_committed(label, 4u)) return;
    g_spu_ring_wait(ctx, label, na_rd(ls, c + 136u), (n + 127u) & ~127u, na_rd(ls, c + 0x80u), na_rd(ls, c + 132u));
}
static SPU_SV void na_4330(spu_context* ctx)
{
    if (NC_UNLIKELY(g_na_mode == 3) && na_ok(ctx)) { na_watch_4330(ctx); SPU_RET(ctx); }
    if (NC_LIKELY(na_mode() != 0)) {
        if (NC_LIKELY(na_ok(ctx))) {
            int bie = 0;
            const uint32_t c = ctx->gpr[3]._u32[0];
            if (NC_LIKELY(na_reloc(ctx, c, ctx->gpr[4]._u32[0], ctx->gpr[0], ctx->gpr[1], ctx->gpr[80], ctx->gpr[81], &bie) == NA_R_DONE)) {
                if (bie) ctx->int_enable = 1;
                SPU_RET(ctx);
            }
        } else NA_ADD(NA_L_GUARD, 1);
    }
    na_ring_room(ctx);
    NA_LIFTED_CALL(00004330);
}
static SPU_SV void na_41E8(spu_context* ctx)
{
    if (NC_LIKELY(na_mode() != 0)) {
        if (NC_LIKELY(na_ok(ctx))) {
            int lift = 0;
            const u128 r3 = na_shared(ctx, ctx->gpr[3]._u32[0], ctx->gpr[4]._u32[0], ctx->gpr[1], &lift);
            if (NC_LIKELY(!lift)) { ctx->gpr[3] = r3; SPU_RET(ctx); }
        } else NA_ADD(NA_L_GUARD, 1);
    }
    NA_LIFTED_CALL(000041E8);
}
static SPU_SV void na_40A0(spu_context* ctx)
{
    if (NC_LIKELY(na_mode() != 0)) {
        if (NC_LIKELY(na_ok(ctx))) {
            if (na_flush(ctx, ctx->gpr[3]._u32[0], ctx->gpr[4]._u32[0], ctx->gpr[5]._u32[0])) ctx->int_enable = 1;
            SPU_RET(ctx);
        }
        NA_ADD(NA_L_GUARD, 1);
    }
    NA_LIFTED_CALL(000040A0);
}
/* the hooked names, with the profiler's stamps */
SPU_SV void NC_NATIVE(00004650)(spu_context* ctx)
{
    if (NC_UNLIKELY(np_on())) { np_enter(ctx, NP_ALLOC); na_4650(ctx); np_leave(ctx); return; }
    __attribute__((musttail)) return na_4650(ctx);
}
SPU_SV void NC_NATIVE(00004330)(spu_context* ctx)
{
    if (NC_UNLIKELY(np_on())) { np_enter(ctx, NP_RELOC); na_4330(ctx); np_leave(ctx); return; }
    __attribute__((musttail)) return na_4330(ctx);
}
SPU_SV void NC_NATIVE(000041E8)(spu_context* ctx)
{
    if (NC_UNLIKELY(np_on())) { np_enter(ctx, NP_ATOM); na_41E8(ctx); np_leave(ctx); return; }
    __attribute__((musttail)) return na_41E8(ctx);
}
SPU_SV void NC_NATIVE(000040A0)(spu_context* ctx)
{
    if (NC_UNLIKELY(np_on())) { np_enter(ctx, NP_FLUSH); na_40A0(ctx); np_leave(ctx); return; }
    __attribute__((musttail)) return na_40A0(ctx);
}

/* ---- 0x8F40: the job's quadword copy (dst r3, src r4, bytes r5), as native code -------------------------
 * The SPU code copies 128 bytes a pass (eight lqd, eight stqd) and enters the first pass part way through
 * the stores with a computed `bi` (0x8FB8 + 4 * the quadwords to skip): an address the lift has no function
 * for, so the game interprets from there (an interpreter run and a dispatch each call), and the loop's
 * own `bi` goes through the dispatcher. Here: the same loads and stores in the same order, every register
 * it writes (r2-r13, all four words) left as it leaves them, the return as its `biz $r5, $r0`.
 * Lengths whose remainder never reaches 0 (not a multiple of 16: the SPU code loops forever), LS
 * diagnostics and other code at 0x8F40-0x9080 than this was written for (ncc_ok) run the lifted function. GT5_MEMCPY=0 runs the lifted function always; GT5_MEMCPY=2 runs both and
 * compares (the native on the side, the lifted one's result stays): "[cull-copy] compared N, MISMATCH M" every 16384,
 * the first mismatches named (copies up to 64 KB). */
#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_00008F40_orig_sv(spu_context* ctx);
#else
SPU_SV void NC_LIFTED(00008F40)(spu_context* ctx);
#endif
static int g_nm_on = -1;
static __attribute__((noinline)) int nm_init(void)
{
    const char* e = getenv("GT5_MEMCPY");
    g_nm_on = (e && e[0] == '0') ? 0 : (e && e[0] == '2') ? 2 : 1;
    if (g_nm_on == 2) { fprintf(stderr, "[cull-copy] GT5_MEMCPY=2 (both run, compared)\n"); fflush(stderr); }
    return g_nm_on;
}
static SPU_SV void nm_8F40_native(spu_context* ctx);
static volatile long long g_nm_cmp, g_nm_bad;
#ifdef NC_HARNESS
long long nc_nm_stat(int i) { return i ? g_nm_bad : g_nm_cmp; }
#endif
/* GT5_MEMCPY=2: the native copy on the side, then the lifted one from the same state; registers r2-r13 and the
 * destination quadwords compared; the lifted result stays */
static __attribute__((noinline)) void nm_compare(spu_context* ctx)
{
    const uint32_t len = ctx->gpr[5]._u32[0];
    const uint32_t lo = (ctx->gpr[3]._u32[0] - 128u) & NC_LSM & ~15u, n = (len + 256u + 15u) & ~15u;
    if (len > 65536u || lo + n > SPU_LS_SIZE) { NC_ORIG(00008F40)(ctx); return; }
    uint8_t* const ls = ctx->ls;
    uint8_t* const save = (uint8_t*)malloc(2u * n);
    if (!save) { NC_ORIG(00008F40)(ctx); return; }
    u128 g0[14], g1[14];
    memcpy(g0, ctx->gpr, sizeof g0); memcpy(save, ls + lo, n);
    const uint32_t pc0 = ctx->pc;
    nm_8F40_native(ctx);
    memcpy(g1, ctx->gpr, sizeof g1); memcpy(save + n, ls + lo, n);
    memcpy(ctx->gpr, g0, sizeof g0); memcpy(ls + lo, save, n); ctx->pc = pc0;
    const uint32_t link = ctx->gpr[0]._u32[0];
    { int32_t _si = (int32_t)ctx->image_id; ctx->host_depth++; NC_ORIG(00008F40)(ctx); spu_drain_call(ctx, link); ctx->host_depth--; spu_img_restore(ctx, _si); }
    const long long k = __atomic_add_fetch(&g_nm_cmp, 1, __ATOMIC_RELAXED);
    if (memcmp(g1 + 2, ctx->gpr + 2, 12 * sizeof(u128)) || memcmp(save + n, ls + lo, n)) {
        const long long b = __atomic_add_fetch(&g_nm_bad, 1, __ATOMIC_RELAXED);
        if (b <= 8) { fprintf(stderr, "[cull-copy] MISMATCH dst %05X src %05X len %u\n", g0[3]._u32[0], g0[4]._u32[0], len); fflush(stderr); }
    }
    if ((k & 0x3FFF) == 0) { fprintf(stderr, "[cull-copy] compared %lld, MISMATCH %lld\n", k, (long long)g_nm_bad); fflush(stderr); }
    free(save);
}
static inline u128 nm_v(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { u128 r; r._u32[0] = a; r._u32[1] = b; r._u32[2] = c; r._u32[3] = d; return r; }
static SPU_SV void nm_8F40(spu_context* ctx)
{
    int on = g_nm_on;
    if (NC_UNLIKELY(on < 0)) on = nm_init();
    if (NC_UNLIKELY(on == 2) && !NATIVE_GEO_IRQ_PENDING(ctx) && (g_spu_ls_rdiag | g_spu_ls_wdiag) == 0 && ncc_ok(ctx, NCC_COPY)) { nm_compare(ctx); SPU_RET(ctx); }
    __attribute__((musttail)) return nm_8F40_native(ctx);
}
static SPU_SV void nm_8F40_native(spu_context* ctx)
{
    const int on = g_nm_on;
    if (NC_UNLIKELY(!on || !ncc_ok(ctx, NCC_COPY))) { __attribute__((musttail)) return NC_ORIG(00008F40)(ctx); }
    u128 r2, r3 = ctx->gpr[3], r4 = ctx->gpr[4], r5 = ctx->gpr[5], r6, r7, r8, r9, r10, r11, r12, r13;
    for (int i = 0; i < 4; i++) r2._u32[i] = 128u - r5._u32[i];                    /* sfi r2, r5, 128 */
    if (r5._u32[0] == 0) { ctx->gpr[2] = r2; SPU_RET(ctx); }                         /* biz r5, r0 */
    if ((g_spu_ls_rdiag | g_spu_ls_wdiag) != 0 || ((r5._u32[0] - 128u + ((128u - r5._u32[0]) & 112u)) & 127u) != 0)
        { __attribute__((musttail)) return NC_ORIG(00008F40)(ctx); }
    uint8_t* const ls = ctx->ls;
    for (int i = 0; i < 4; i++) r2._u32[i] &= 112u;                                  /* andi */
    for (int i = 0; i < 4; i++) { r4._u32[i] -= r2._u32[i]; r3._u32[i] -= r2._u32[i]; }
    r6 = nm_v(0x8FB8u, 0x8FB8u, 0x8FB8u, 0x8FB8u);
    uint32_t a = r4._u32[0];
    r7 = na_lq(ls, a);
    for (int i = 0; i < 4; i++) r8._u32[i] = r2._u32[i] >> 2;                        /* rotmi -2 */
    r9 = na_lq(ls, a + 0x10);
    for (int i = 0; i < 4; i++) r5._u32[i] -= 128u;
    r10 = na_lq(ls, a + 0x20); r11 = na_lq(ls, a + 0x30); r12 = na_lq(ls, a + 0x40);
    for (int i = 0; i < 4; i++) r5._u32[i] += r2._u32[i];
    r2 = na_lq(ls, a + 0x50);
    for (int i = 0; i < 4; i++) r6._u32[i] += r8._u32[i];
    r8 = na_lq(ls, a + 0x60); r13 = na_lq(ls, a + 0x70);
    uint32_t skip = (r6._u32[0] - 0x8FB8u) >> 2;                                      /* bi r6: stores skipped */
    for (;;) {
        const uint32_t d = r3._u32[0];
        const u128* q[8] = { &r7, &r9, &r10, &r11, &r12, &r2, &r8, &r13 };
        for (uint32_t k = skip; k < 8; k++) na_sq(ls, d + 16u * k, *q[k]);
        skip = 0;
        for (int i = 0; i < 4; i++) r4._u32[i] += 128u;                              /* ai r4, r4, 128 */
        if (r5._u32[0] == 0) break;                                                    /* biz r5, r0 */
        for (int i = 0; i < 4; i++) { r3._u32[i] += 128u; r5._u32[i] -= 128u; }      /* ai r3; (loop head) ai r5 */
        a = r4._u32[0];
        r7 = na_lq(ls, a); r9 = na_lq(ls, a + 0x10); r10 = na_lq(ls, a + 0x20); r11 = na_lq(ls, a + 0x30);
        r12 = na_lq(ls, a + 0x40); r2 = na_lq(ls, a + 0x50); r8 = na_lq(ls, a + 0x60); r13 = na_lq(ls, a + 0x70);
    }
    ctx->gpr[2] = r2; ctx->gpr[3] = r3; ctx->gpr[4] = r4; ctx->gpr[5] = r5; ctx->gpr[6] = r6; ctx->gpr[7] = r7;
    ctx->gpr[8] = r8; ctx->gpr[9] = r9; ctx->gpr[10] = r10; ctx->gpr[11] = r11; ctx->gpr[12] = r12; ctx->gpr[13] = r13;
    SPU_RET(ctx);
}
SPU_SV void NC_NATIVE(00008F40)(spu_context* ctx)
{
    __attribute__((musttail)) return nm_8F40(ctx);
}

/* ---- 0xAF88: the cull's triangle loop as native code (exact) ---------------------------------------------
 * 0xAB00's vertex stage leaves, per vertex, screen x, y and near / far masks in its scratch (r8) and the batch's
 * constants in registers; from 0xAF88 a software-pipelined loop (0xAFC0..0xB204, 4 triangles a pass) decides
 * every triangle and packs the kept ones in place at the front of the list (r3), then 0xB4E0 restores the
 * caller's registers, writes the kept count and, with a vertex map, renumbers. Here, for the loop: the
 * decisions in AVX2, 8 triangles a step (exactly the SPU's: single precision round toward zero, denormals
 * flushed, the same compares and selects; checked against the lifted loop on every real batch), and the
 * loop's stores as it makes them: per pass p (two passes of pipeline fill, then one a quad of 4 triangles),
 * per lane, the quadword it carries gets the lane's triangle at the write position's half and keeps its own
 * first half in the other, and is stored at the list + the write position, which moves 8 bytes when the
 * triangle is kept. That is every byte the lifted loop leaves in the list, the ones past the kept triangles
 * too. Then r13 (the write position) and r40 (the read counter) as it leaves them, and on to 0xB4E0 as the
 * lift goes there. 0xB4E0 and the rest of 0xAB00 stay lifted.
 * The lifted loop runs when: GT5_CULLX=0, the job's code at 0xAB00-0xB5D8 is not the code this was written
 * for (ncc_ok), an interrupt is pending, an LS diagnostic is on, MXCSR is not the SPU's (RZ, FTZ, DAZ), the batch's sample pattern is 1 or 5 (not verified), a value is out of the range the
 * x86 operations reproduce (exponent 255, an overflow), an index is past the vertices, the loop's counters
 * are not what its triangle count says. GT5_CULLX=2: both run and compared (the native first on the side,
 * the lifted result stays): "[cull-x] compared N, MISMATCH M", the first mismatches named. */
#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_0000AF88_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0000B210_orig_sv(spu_context* ctx);
#else
SPU_SV void NC_LIFTED(0000AF88)(spu_context* ctx);
SPU_SV void NC_LIFTED(0000B210)(spu_context* ctx);
#endif
SPU_SV void gt5_w018CAD00_spu_func_0000B4E0_sv(spu_context* ctx);
void gt5_w018CAD00_spu_func_0000B4E0(spu_context* ctx);

typedef struct {
    float bias, k1, k2, xlim, ylim;
    uint32_t flip;          /* r36: 0, or the sign bit */
    int two_sided;          /* r10 == 16 */
    uint32_t cover_mask;    /* r58: ~0 for the 2x2 sample grid, ~1 for the centre (pattern 0) */
    uint32_t near_off;      /* r50: ~0 = no near-plane test (the near flags are masked out) */
} nx_consts;

/* SPU cflts(x, 172): x * 2 truncated toward zero, saturated to int32 */
static inline __m256i nx_cflts2(__m256 x)
{
    const __m256 t = _mm256_add_ps(x, x);
    __m256i r = _mm256_cvttps_epi32(t);
    const __m256 pos_over = _mm256_cmp_ps(t, _mm256_set1_ps(2147483648.0f), _CMP_GE_OQ);
    return _mm256_blendv_epi8(r, _mm256_set1_epi32(0x7FFFFFFF), _mm256_castps_si256(pos_over));
}
/* the 16-byte host-order lines (x y near far) of 8 vertices -> x[8], y[8], near[8], far[8] */
static inline __attribute__((always_inline)) void nx_role(const uint32_t* soa, const int32_t* idx, const int plain, __m256* x, __m256* y, __m256i* nn, __m256i* ff)
{
    const __m128i* L = (const __m128i*)soa;
    const __m256i r0 = _mm256_setr_m128i(_mm_load_si128(L + idx[0]), _mm_load_si128(L + idx[4]));
    const __m256i r1 = _mm256_setr_m128i(_mm_load_si128(L + idx[1]), _mm_load_si128(L + idx[5]));
    const __m256i r2 = _mm256_setr_m128i(_mm_load_si128(L + idx[2]), _mm_load_si128(L + idx[6]));
    const __m256i r3 = _mm256_setr_m128i(_mm_load_si128(L + idx[3]), _mm_load_si128(L + idx[7]));
    const __m256i t0 = _mm256_unpacklo_epi32(r0, r1), t2 = _mm256_unpacklo_epi32(r2, r3);
    *x = _mm256_castsi256_ps(_mm256_unpacklo_epi64(t0, t2)); *y = _mm256_castsi256_ps(_mm256_unpackhi_epi64(t0, t2));
    if (plain) return;
    const __m256i t1 = _mm256_unpackhi_epi32(r0, r1), t3 = _mm256_unpackhi_epi32(r2, r3);
    *nn = _mm256_unpacklo_epi64(t1, t3); *ff = _mm256_unpackhi_epi64(t1, t3);
}
/* The triangles, eight at a time. plain (a constant): no vertex of the batch is past the near or the far plane, and every
 * coordinate is below 2^60, so the tests of the planes are left out (they come out the same for every triangle) and those for a
 * value that leaves the range (nothing can: the largest product stays below 2^123). In the other loop an overflow shows as
 * FLT_MAX, as the mode is toward zero. */
static inline __attribute__((always_inline)) int nx_loop(const uint8_t* ls, uint32_t list, uint32_t ntri, uint32_t nv4, const nx_consts* k, const uint32_t* soa, const int plain, uint8_t* keep)
{
    const __m256 bias = _mm256_set1_ps(k->bias), k1 = _mm256_set1_ps(k->k1), k2 = _mm256_set1_ps(k->k2);
    const __m256 xlim = _mm256_set1_ps(k->xlim), ylim = _mm256_set1_ps(k->ylim);
    const __m256 absm = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));
    const __m256i flip = _mm256_set1_epi32((int)k->flip);
    const __m256i expmask = _mm256_set1_epi32(0x7F800000);
    __m256i bad = _mm256_setzero_si256();
    int kept = 0;
    for (uint32_t t0 = 0; t0 < ntri; t0 += 8) {
        int32_t i0v[8], i1v[8], i2v[8];
        const uint32_t n = ntri - t0 < 8 ? ntri - t0 : 8;
        {
            const __m256i hsw = _mm256_setr_epi8(1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 15, 14, 1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 15, 14);
            const uint8_t* e = ls + list + 8u * t0;
            const __m256i v0 = _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)e), hsw);
            const __m256i v1 = _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)(e + 32)), hsw);
            const __m256i ev = _mm256_setr_epi32(0, 2, 4, 6, 1, 3, 5, 7);
            const __m256i p0 = _mm256_permutevar8x32_epi32(v0, ev), p1 = _mm256_permutevar8x32_epi32(v1, ev);
            const __m256i E = _mm256_permute2x128_si256(p0, p1, 0x20), O = _mm256_permute2x128_si256(p0, p1, 0x31);
            const __m256i lo = _mm256_set1_epi32(0xFFFF);
            __m256i I0 = _mm256_and_si256(E, lo), I1 = _mm256_srli_epi32(E, 16), I2 = _mm256_and_si256(O, lo);
            if (n < 8) {
                const __m256i lane = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7), valid = _mm256_cmpgt_epi32(_mm256_set1_epi32((int)n), lane);
                I0 = _mm256_blendv_epi8(_mm256_permutevar8x32_epi32(I0, _mm256_setzero_si256()), I0, valid);
                I1 = _mm256_blendv_epi8(_mm256_permutevar8x32_epi32(I1, _mm256_setzero_si256()), I1, valid);
                I2 = _mm256_blendv_epi8(_mm256_permutevar8x32_epi32(I2, _mm256_setzero_si256()), I2, valid);
            }
            const __m256i lim = _mm256_set1_epi32((int)nv4 - 1);
            const __m256i over = _mm256_or_si256(_mm256_cmpgt_epi32(I0, lim), _mm256_or_si256(_mm256_cmpgt_epi32(I1, lim), _mm256_cmpgt_epi32(I2, lim)));
            if (!_mm256_testz_si256(over, over)) return -1;
            _mm256_storeu_si256((__m256i*)i0v, I0); _mm256_storeu_si256((__m256i*)i1v, I1); _mm256_storeu_si256((__m256i*)i2v, I2);
        }
        __m256 Ax, Ay, Bx, By, Cx, Cy; __m256i An = _mm256_setzero_si256(), Bn = An, Cn = An, Af = An, Bf = An, Cf = An;
        nx_role(soa, i0v, plain, &Ax, &Ay, &An, &Af);
        nx_role(soa, i1v, plain, &Bx, &By, &Bn, &Bf);
        nx_role(soa, i2v, plain, &Cx, &Cy, &Cn, &Cf);
        if (!plain) {
            bad = _mm256_or_si256(bad, _mm256_cmpeq_epi32(_mm256_and_si256(_mm256_castps_si256(Ax), expmask), expmask));
            bad = _mm256_or_si256(bad, _mm256_cmpeq_epi32(_mm256_and_si256(_mm256_castps_si256(Ay), expmask), expmask));
            bad = _mm256_or_si256(bad, _mm256_cmpeq_epi32(_mm256_and_si256(_mm256_castps_si256(Bx), expmask), expmask));
            bad = _mm256_or_si256(bad, _mm256_cmpeq_epi32(_mm256_and_si256(_mm256_castps_si256(By), expmask), expmask));
            bad = _mm256_or_si256(bad, _mm256_cmpeq_epi32(_mm256_and_si256(_mm256_castps_si256(Cx), expmask), expmask));
            bad = _mm256_or_si256(bad, _mm256_cmpeq_epi32(_mm256_and_si256(_mm256_castps_si256(Cy), expmask), expmask));
        }
        const __m256 dxb = _mm256_sub_ps(Bx, Ax), dxc = _mm256_sub_ps(Cx, Ax), dyb = _mm256_sub_ps(By, Ay), dyc = _mm256_sub_ps(Cy, Ay);
        const __m256 s = _mm256_add_ps(_mm256_add_ps(_mm256_and_ps(dxb, absm), _mm256_and_ps(dxc, absm)),
                                       _mm256_add_ps(_mm256_and_ps(dyb, absm), _mm256_and_ps(dyc, absm)));
        const __m256 eps = _mm256_fmadd_ps(s, k1, k2);
        const __m256 tt = _mm256_fnmadd_ps(dyc, dxb, eps);
        const __m256 uu = _mm256_fmadd_ps(dxc, dyb, tt);
        if (!plain) {
            const __m256i top = _mm256_set1_epi32(0x7F7FFFFE);
            bad = _mm256_or_si256(bad, _mm256_cmpgt_epi32(_mm256_castps_si256(s), top));
            bad = _mm256_or_si256(bad, _mm256_cmpgt_epi32(_mm256_castps_si256(_mm256_and_ps(tt, absm)), top));
            bad = _mm256_or_si256(bad, _mm256_cmpgt_epi32(_mm256_castps_si256(_mm256_and_ps(uu, absm)), top));
        }
        const __m256i degenerate = _mm256_cmpeq_epi32(_mm256_castps_si256(uu), _mm256_castps_si256(eps));
        const __m256 gx = _mm256_cmp_ps(Ax, Bx, _CMP_GT_OQ), gy = _mm256_cmp_ps(Ay, By, _CMP_GT_OQ);
        const __m256 mxAB = _mm256_blendv_ps(Bx, Ax, gx), mnAB = _mm256_blendv_ps(Ax, Bx, gx);
        const __m256 myAB = _mm256_blendv_ps(By, Ay, gy), nyAB = _mm256_blendv_ps(Ay, By, gy);
        const __m256 xmax = _mm256_blendv_ps(mxAB, Cx, _mm256_cmp_ps(Cx, mxAB, _CMP_GT_OQ));
        const __m256 xmin = _mm256_blendv_ps(Cx, mnAB, _mm256_cmp_ps(Cx, mnAB, _CMP_GT_OQ));
        const __m256 ymax = _mm256_blendv_ps(myAB, Cy, _mm256_cmp_ps(Cy, myAB, _CMP_GT_OQ));
        const __m256 ymin = _mm256_blendv_ps(Cy, nyAB, _mm256_cmp_ps(Cy, nyAB, _CMP_GT_OQ));
        const __m256 xmaxb = _mm256_add_ps(xmax, bias), ymaxb = _mm256_add_ps(ymax, bias);
        const __m256i cmask = _mm256_set1_epi32((int)k->cover_mask);
        const __m256i cover = _mm256_and_si256(_mm256_sub_epi32(nx_cflts2(xmin), _mm256_and_si256(nx_cflts2(xmaxb), cmask)),
                                               _mm256_sub_epi32(nx_cflts2(ymin), _mm256_and_si256(nx_cflts2(ymaxb), cmask)));
        __m256i allnear = _mm256_setzero_si256(), facing_on = _mm256_set1_epi32(-1), allfar = allnear;
        if (!plain) {
            const __m256i top = _mm256_set1_epi32((int)0xFF000000u);
            const __m256i nA = _mm256_cmpeq_epi32(_mm256_and_si256(An, top), top), nB = _mm256_cmpeq_epi32(_mm256_and_si256(Bn, top), top);
            const __m256i nC = _mm256_cmpeq_epi32(_mm256_and_si256(Cn, top), top);
            const __m256i zA = _mm256_cmpeq_epi32(_mm256_and_si256(An, top), _mm256_setzero_si256());
            const __m256i zB = _mm256_cmpeq_epi32(_mm256_and_si256(Bn, top), _mm256_setzero_si256());
            const __m256i zC = _mm256_cmpeq_epi32(_mm256_and_si256(Cn, top), _mm256_setzero_si256());
            const __m256i noff = _mm256_set1_epi32((int)k->near_off);
            allnear = _mm256_andnot_si256(noff, _mm256_and_si256(nA, _mm256_and_si256(nB, nC)));
            const __m256i nonenear = _mm256_or_si256(noff, _mm256_and_si256(zA, _mm256_and_si256(zB, zC)));
            facing_on = _mm256_or_si256(allnear, nonenear);
            allfar = _mm256_and_si256(Af, _mm256_and_si256(Bf, Cf));
        }
        /* a compare, not uu's sign bit: a result under 2^-126 is +0 on the SPU, here it keeps its sign */
        __m256i facing = _mm256_xor_si256(_mm256_castps_si256(_mm256_cmp_ps(uu, _mm256_setzero_ps(), _CMP_LT_OQ)), flip);
        if (k->two_sided) facing = _mm256_setzero_si256();
        facing = _mm256_and_si256(facing, facing_on);
        __m256i rej = _mm256_or_si256(degenerate, _mm256_andnot_si256(cover, _mm256_set1_epi32(-1)));
        rej = _mm256_or_si256(rej, facing);
        rej = _mm256_or_si256(rej, allnear);
        rej = _mm256_or_si256(rej, allfar);
        rej = _mm256_or_si256(rej, _mm256_castps_si256(xmaxb));
        rej = _mm256_or_si256(rej, _mm256_castps_si256(ymaxb));
        rej = _mm256_or_si256(rej, _mm256_castps_si256(_mm256_cmp_ps(xmin, xlim, _CMP_GT_OQ)));
        rej = _mm256_or_si256(rej, _mm256_castps_si256(_mm256_cmp_ps(ymin, ylim, _CMP_GT_OQ)));
        const uint32_t km = (~(uint32_t)_mm256_movemask_ps(_mm256_castsi256_ps(rej))) & ((1u << n) - 1u);
        keep[t0 >> 3] = (uint8_t)km;
        kept += __builtin_popcount(km);
    }
    if (_mm256_movemask_ps(_mm256_castsi256_ps(bad))) return -1;
    return kept;
}
/* keep: bit (t & 7) of byte t >> 3 = triangle t kept. Returns the number kept, or -1 when a value is outside
 * the range the x86 operations reproduce exactly (the caller then runs the lifted loop). */
static int nx_decide(const uint8_t* ls, uint32_t list, uint32_t scratch, uint32_t ntri, uint32_t nvert, const nx_consts* k, uint8_t* keep)
{
    static SPU_THREAD_LOCAL uint32_t* soa; static SPU_THREAD_LOCAL uint32_t cap;
    const uint32_t nv4 = (nvert + 3u) & ~3u;
    if (nv4 > 4096u || scratch + 16u * nv4 > 0x40000u || (scratch & 15u)) return -1;
    if ((list & 7u) || list + 8u * ((ntri + 7u) & ~7u) > 0x40000u) return -1;
    if (4u * nv4 > cap) { _mm_free(soa); cap = 4u * nv4 + 64u; soa = (uint32_t*)_mm_malloc(4u * cap, 32); if (!soa) { cap = 0; return -1; } }
    const __m256i bsw = _mm256_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12, 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
    __m256i any = _mm256_setzero_si256(), most = any;
    for (uint32_t v = 0; v < nv4; v += 2) {
        const __m256i q = _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)(ls + scratch + 16u * v)), bsw);
        _mm256_store_si256((__m256i*)(soa + 4u * v), q);
        any = _mm256_or_si256(any, q);
        most = _mm256_max_epu32(most, _mm256_and_si256(q, _mm256_set1_epi32(0x7FFFFFFF)));
    }
    /* the first two words x and y, the third the near mask (its upper byte is looked at), the fourth the far mask (its sign) */
    const __m256i planes = _mm256_and_si256(any, _mm256_broadcastsi128_si256(_mm_setr_epi32(0, 0, (int)0xFF000000u, (int)0x80000000u)));
    const __m256i large = _mm256_and_si256(_mm256_cmpgt_epi32(most, _mm256_set1_epi32(0x5D7FFFFF)), _mm256_broadcastsi128_si256(_mm_setr_epi32(-1, -1, 0, 0)));
    const __m256i cut = _mm256_or_si256(planes, large);
    return _mm256_testz_si256(cut, cut) ? nx_loop(ls, list, ntri, nv4, k, soa, 1, keep) : nx_loop(ls, list, ntri, nv4, k, soa, 0, keep);
}

/* the loop's stores (see above). Returns 0 when its counters are not the shape this model knows. */
static int nx_pack(spu_context* ctx, const uint8_t* keep, uint32_t ntri)
{
    uint8_t* const ls = ctx->ls;
    const uint32_t list = ctx->gpr[3]._u32[0];
    const u128 R13 = ctx->gpr[13], R40 = ctx->gpr[40];
    const int32_t r40e = (int32_t)R40._u32[0];
    if ((R13._u32[0] | R13._u32[1] | R13._u32[2] | R13._u32[3]) != 0) return 0;                          /* 0xAB00 starts it at 0 */
    if (r40e > 0 || (r40e & 31) || (uint32_t)(-r40e) / 32u != (ntri + 3u) / 4u) return 0;
    const uint32_t P = (uint32_t)(-r40e) / 32u + 2u;                      /* passes: (quads) + 2 of fill */
    for (uint32_t j = 0; j < 4; j++)                                       /* the last pass's lane mask is the count's */
        if ((ctx->gpr[43]._u32[j] != 0) != (4u * ((ntri + 3u) / 4u - 1u) + j >= ntri)) return 0;
    uint8_t Q[16], fill[2][4][8];
    for (int i = 0; i < 4; i++) { const uint32_t w = __builtin_bswap32(ctx->gpr[84]._u32[i]); memcpy(Q + 4 * i, &w, 4); }
    const int fr[4] = { 45, 32, 37, 57 };
    for (int f = 0; f < 4; f++) {
        uint8_t b[16];
        for (int i = 0; i < 4; i++) { const uint32_t w = __builtin_bswap32(ctx->gpr[fr[f]]._u32[i]); memcpy(b + 4 * i, &w, 4); }
        memcpy(fill[f >> 1][2 * (f & 1)], b, 8); memcpy(fill[f >> 1][2 * (f & 1) + 1], b + 8, 8);
    }
    uint32_t pos = R13._u32[0], kept = 0;
    uint64_t qlo, qhi, plo = 0, phi = 0;                                   /* the quadword carried; the last one stored */
    memcpy(&qlo, Q, 8); memcpy(&qhi, Q + 8, 8);
    uint32_t cur = 0xFFFFFFFFu;                                            /* where it was stored: only its last store there stays */
    uint8_t quad[3][32];                                                   /* pass p loads quad p, stores quad p - 2's lanes */
    uint32_t p0 = 0;
    /* All but the last four triangles without a branch each. What is left of their stores is the kept ones side by side: the
     * last pass writes over the rest (it stores four times, at least twice where it starts). When it starts in the middle of a
     * quadword, it finds the half before that in its register. (Read in place: the place written is never past the one read.) */
    if (P >= 4u && !(list & 15u) && list < SPU_LS_SIZE && list + 32u * (P - 2u) <= SPU_LS_SIZE) {
        uint8_t* const at = ls + list;
        const uint32_t n = 4u * (P - 3u);
        uint32_t w = 0;
        for (uint32_t t = 0; t < n; t += 4u) {
            const uint32_t m = keep[t >> 3] >> (t & 4u);
            uint64_t d0, d1, d2, d3;
            memcpy(&d0, at + 8u * t, 8); memcpy(&d1, at + 8u * t + 8, 8); memcpy(&d2, at + 8u * t + 16, 8); memcpy(&d3, at + 8u * t + 24, 8);
            memcpy(at + w, &d0, 8); w += m << 3 & 8u;
            memcpy(at + w, &d1, 8); w += m << 2 & 8u;
            memcpy(at + w, &d2, 8); w += m << 1 & 8u;
            memcpy(at + w, &d3, 8); w += m & 8u;
        }
        kept = w >> 3;
        if (w & 8u) memcpy(&qlo, at + w - 8u, 8);
        pos = w;
        p0 = P - 1u;
        memcpy(quad[(p0 - 2u) % 3u], at + 8u * n, 32);
    }
    for (uint32_t p = p0; p < P; p++) {
        if (p + 2u < P) {
            const uint32_t a = (list + 32u * p) & NC_LSM;
            if (a + 32u <= SPU_LS_SIZE) memcpy(quad[p % 3u], ls + a, 32);
            else for (uint32_t i = 0; i < 32u; i++) quad[p % 3u][i] = ls[(a + i) & NC_LSM];
        }
        for (uint32_t j = 0; j < 4; j++) {
            uint64_t d;
            uint32_t k = 0;
            if (p < 2) memcpy(&d, fill[p][j], 8);
            else {
                const uint32_t t = 4u * (p - 2u) + j;
                memcpy(&d, quad[(p - 2u) % 3u] + 8u * j, 8);
                k = t < ntri ? (keep[t >> 3] >> (t & 7)) & 1u : 0u;
            }
            if (pos & 8u) qhi = d;
            else { qhi = qlo; qlo = d; }
            const uint32_t addr = (list + pos) & NC_LSM & ~15u;            /* stqx: the quadword at the list + the position */
            if (addr != cur) {
                if (cur != 0xFFFFFFFFu) { memcpy(ls + cur, &plo, 8); memcpy(ls + cur + 8, &phi, 8); }
                cur = addr;
            }
            plo = qlo; phi = qhi;
            if (k) { pos += 8u; kept++; }
        }
    }
    if (cur != 0xFFFFFFFFu) { memcpy(ls + cur, &plo, 8); memcpy(ls + cur + 8, &phi, 8); }
    for (int i = 0; i < 4; i++) { ctx->gpr[13]._u32[i] = R13._u32[i] + 8u * kept; ctx->gpr[40]._u32[i] = R40._u32[i] + 32u * P; }
    return 1;
}

/* the sample pattern of the batch the cull at 0xAB00 started (patterns 1 and 5 are not verified) */
static SPU_THREAD_LOCAL const spu_context* t_nx_ctx;
static SPU_THREAD_LOCAL uint32_t t_nx_pat;

/* ---- triangles too small for the PS3 (GT5_CULL_SMALL) -----------------------------------------------------------
 * 0xAB00 throws a triangle away when the box round it holds none of the PS3's sample positions. Nothing is lost by
 * that on the PS3. Here the 3D picture has other samples: more of them at a higher render resolution, moved a little
 * every picture under AMD FSR and DLSS, and in 1080p mode (pattern 3) in other places at the PS3's resolution too (the
 * two samples of a pixel lie side by side at half its height; the job looks at a quarter and three quarters). So a
 * triangle that is thrown away can hold samples of this picture, and where no other triangle covers them, what is
 * behind shows: black dots and dashes along a car's gaps and rims, most of all on edges that run level or upright,
 * whose long thin triangles fit between two rows. (56 captured batches of a race's 3D view: 147 such samples at 1440
 * lines, 42 at the PS3's; keeping them all is a fifth more triangles in these; wip_v0102/deck1221/cs/small.py.)
 *   1  (default) they are kept in every picture that is drawn at other samples than the PS3's: more than one sample a
 *      pixel (patterns 1 to 7: the 3D views), or one and a width and height that are not both powers of two (a photo;
 *      ld_rs_pick, rsx_live_draw.c: the render resolution leaves shadow maps, mirrors and reflections as they are);
 *   2  in every picture;
 *   0  the PS3's test.
 * How: both triangle loops (0xAFC0 and, for patterns 1 and 5, 0xB240) add r5 = 1/32 to the box's far corner before they
 * count the steps of 1/2 (1/8) pixel between its corners. With 2 there, there are always enough. r5 is in two more
 * places, the test for "left of the picture" and "above it": those then keep what ends up to two pixels outside, which
 * draws nothing. The other tests (facing, depth, no area, off the picture) are the PS3's; so is all of GT5_CULL=2. */
#define NS_BIAS   0x3D000000u     /* 1/32: r5 as 0xAE18 sets it */
#define NS_KEEP   0x40000000u     /* 2 */
static int g_ns_on = -1;
static SPU_THREAD_LOCAL int t_ns_view;    /* of the batch t_nx_ctx's cull works on: ns_view */
static volatile long long g_ns_stat[3];   /* looked at: batches, triangles kept, of them small ones */
static __attribute__((noinline)) int ns_init(void)
{
    const char* e = getenv("GT5_CULL_SMALL");
    const int on = e && e[0] >= '0' && e[0] <= '2' && e[1] == 0 ? e[0] - '0' : 1;
    if (__atomic_exchange_n(&g_ns_on, on, __ATOMIC_RELAXED) < 0 && on != 1) {
        fprintf(stderr, "[cull-small] GT5_CULL_SMALL=%d (%s)\n", on, on ? "kept in every picture" : "the PS3's test"); fflush(stderr);
    }
    return on;
}
/* other samples than the PS3's? view: the batch's view block, its window at +8 (x0 x1 y0 y1) */
static inline int ns_view(const uint8_t* ls, uint32_t view)
{
    const uint32_t w = nc_be16(ls, view + 10u) - nc_be16(ls, view + 8u), h = nc_be16(ls, view + 14u) - nc_be16(ls, view + 12u);
    return ls[view] != 0 || (w & (w - 1u)) || (h & (h - 1u));
}
/* where a triangle loop starts: small triangles are kept in this batch */
static inline void ns_enter(spu_context* ctx)
{
    int on = g_ns_on;
    if (NC_UNLIKELY(on < 0)) on = ns_init();
    if (!on || t_nx_ctx != ctx || (on == 1 && !t_ns_view) || nc_mode() == 2) return;
    u128* const r5 = &ctx->gpr[5];
    if (r5->_u32[0] != NS_BIAS || r5->_u32[1] != NS_BIAS || r5->_u32[2] != NS_BIAS || r5->_u32[3] != NS_BIAS) return;     /* other code */
    for (int i = 0; i < 4; i++) r5->_u32[i] = NS_KEEP;
}
/* one batch in 256: how many the PS3 would have thrown away as small; a line now and then */
static __attribute__((noinline)) void ns_count(long long kept, long long extra)
{
    static volatile long long next = 256;
    const long long n = __atomic_add_fetch(&g_ns_stat[0], 1, __ATOMIC_RELAXED);
    const long long k = __atomic_add_fetch(&g_ns_stat[1], kept, __ATOMIC_RELAXED), m = __atomic_add_fetch(&g_ns_stat[2], extra, __ATOMIC_RELAXED);
    long long at = next;
    if (n < at || !__atomic_compare_exchange_n(&next, &at, at * 8, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) return;
    fprintf(stderr, "[cull-small] small triangles are kept: %lld of the %lld triangles of %lld batches looked at would be left out on the PS3 (%.1f %%)\n",
            m, k, n, k ? 100.0 * (double)m / (double)k : 0.0);
    fflush(stderr);
}
static int g_nx_on = -1;
static volatile long long g_nx_stat[4];   /* native, lifted, compared, mismatches */
#ifdef NC_HARNESS
long long g_nx_tsc[4];                    /* harness: decide ticks, pack ticks, calls, triangles */
#endif
static __attribute__((noinline)) int nx_init(void)
{
    const char* e = getenv("GT5_CULLX");
    g_nx_on = (e && e[0] == '0') ? 0 : (e && e[0] == '2') ? 2 : 1;
    if (g_nx_on != 1) { fprintf(stderr, "[cull-x] GT5_CULLX=%d%s\n", g_nx_on, g_nx_on == 2 ? " (both run, compared)" : " (lifted)"); fflush(stderr); }
    return g_nx_on;
}
/* 1 = done natively (r13 r40 set, list written), 0 = nothing changed: run the lifted loop */
static int nx_try(spu_context* ctx)
{
    static SPU_THREAD_LOCAL uint8_t keep[0x8000 / 8 + 8];
    const uint8_t* ls = ctx->ls;
    if (NATIVE_GEO_IRQ_PENDING(ctx) || (g_spu_ls_rdiag | g_spu_ls_wdiag) != 0 || (_mm_getcsr() & 0xE040u) != 0xE040u) return 0;
    if (t_nx_ctx != ctx || t_nx_pat == 1u || t_nx_pat == 5u || !ncc_ok(ctx, NCC_LOOP)) return 0;
    const uint32_t line = ctx->gpr[4]._u32[0] & NC_LSM & ~15u;
    const uint32_t ntri = nc_be32(ls, line), nvert = nc_be32(ls, line + 4);
    if (!ntri || ntri > 0x8000u) return 0;
    nx_consts k;
    uint32_t u;
    u = ctx->gpr[5]._u32[0]; memcpy(&k.bias, &u, 4); u = ctx->gpr[6]._u32[0]; memcpy(&k.k1, &u, 4);
    u = ctx->gpr[34]._u32[0]; memcpy(&k.k2, &u, 4); u = ctx->gpr[55]._u32[0]; memcpy(&k.xlim, &u, 4);
    u = ctx->gpr[14]._u32[0]; memcpy(&k.ylim, &u, 4);
    k.flip = ctx->gpr[36]._u32[0]; k.two_sided = ctx->gpr[10]._u32[0] == 16u; k.cover_mask = ctx->gpr[58]._u32[0]; k.near_off = ctx->gpr[50]._u32[0];
#ifdef NC_HARNESS
    const unsigned long long nxt0 = __rdtsc();
#endif
    const int kn = nx_decide(ls, ctx->gpr[3]._u32[0], ctx->gpr[8]._u32[0], ntri, nvert, &k, keep);
    if (kn < 0) return 0;
    static SPU_THREAD_LOCAL unsigned looked;
    if (NC_UNLIKELY(ctx->gpr[5]._u32[0] == NS_KEEP) && (looked++ & 255u) == 0) {
        static SPU_THREAD_LOCAL uint8_t ps3[sizeof keep];
        nx_consts q = k;
        q.bias = 1.0f / 32.0f;
        const int pk = nx_decide(ls, ctx->gpr[3]._u32[0], ctx->gpr[8]._u32[0], ntri, nvert, &q, ps3);
        if (pk >= 0) ns_count(kn, kn - pk);
    }
#ifdef NC_HARNESS
    const unsigned long long nxt1 = __rdtsc();
    const int pk = nx_pack(ctx, keep, ntri);
    g_nx_tsc[0] += (long long)(nxt1 - nxt0); g_nx_tsc[1] += (long long)(__rdtsc() - nxt1); g_nx_tsc[2]++; g_nx_tsc[3] += ntri;
    if (pk) return 1;
    if (getenv("NX_DEBUG")) fprintf(stderr, "[nx] list %05X ntri %u nvert %u kept %d keep0 %02X pat %u two %d flip %08X cover %08X noff %08X r13 %08X r40 %08X\n",
                                    ctx->gpr[3]._u32[0], ntri, nvert, kn, keep[0], t_nx_pat, k.two_sided, k.flip, k.cover_mask, k.near_off, ctx->gpr[13]._u32[0], ctx->gpr[40]._u32[0]);
#endif
    return nx_pack(ctx, keep, ntri);
}
/* GT5_CULLX=2: the native loop and the rest of 0xAB00 on the side, then the lifted one from the same state;
 * all local store and r0 r1 r80-r127 compared; the lifted result stays */
static __attribute__((noinline)) void nx_compare(spu_context* ctx)
{
    const uint32_t link = nc_be32(ctx->ls, ctx->gpr[1]._u32[0] + 0x150u);       /* lqd $0, 0x150($1) at 0xB4E4 */
    uint8_t* const save = (uint8_t*)malloc(2u * SPU_LS_SIZE);
    if (!save) { NC_ORIG(0000AF88)(ctx); return; }
    static SPU_THREAD_LOCAL u128 g0[128], g1[128];
    memcpy(g0, ctx->gpr, sizeof g0); memcpy(save, ctx->ls, SPU_LS_SIZE);
    const uint32_t pc0 = ctx->pc, ie0 = ctx->int_enable;
    int native = nx_try(ctx);
    if (native) {
        int32_t _si = (int32_t)ctx->image_id; ctx->host_depth++;
        gt5_w018CAD00_spu_func_0000B4E0_sv(ctx); spu_drain_call(ctx, link); ctx->host_depth--; spu_img_restore(ctx, _si);
        memcpy(g1, ctx->gpr, sizeof g1); memcpy(save + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE);
        memcpy(ctx->gpr, g0, sizeof g0); memcpy(ctx->ls, save, SPU_LS_SIZE); ctx->pc = pc0; ctx->int_enable = ie0;
    }
    { int32_t _si = (int32_t)ctx->image_id; ctx->host_depth++; NC_ORIG(0000AF88)(ctx); spu_drain_call(ctx, link); ctx->host_depth--; spu_img_restore(ctx, _si); }
    if (native) {
        const long long n = __atomic_add_fetch(&g_nx_stat[2], 1, __ATOMIC_RELAXED);
        int bad = memcmp(save + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE) != 0 || memcmp(&g1[0], &ctx->gpr[0], 2 * sizeof(u128)) != 0 ||
                  memcmp(&g1[80], &ctx->gpr[80], 48 * sizeof(u128)) != 0;
        if (bad) {
            const long long b = __atomic_add_fetch(&g_nx_stat[3], 1, __ATOMIC_RELAXED);
            if (b <= 8) {
                uint32_t off = 0xFFFFFFFFu;
                for (uint32_t i = 0; i < SPU_LS_SIZE && off == 0xFFFFFFFFu; i++) if (save[SPU_LS_SIZE + i] != ctx->ls[i]) off = i;
                fprintf(stderr, "[cull-x] MISMATCH list %05X: first LS byte %05X\n", g0[3]._u32[0], off); fflush(stderr);
            }
        }
        if ((n & 0x3FF) == 0) { fprintf(stderr, "[cull-x] compared %lld, MISMATCH %lld\n", n, (long long)g_nx_stat[3]); fflush(stderr); }
    }
    free(save);
}
/* ---- 0xAB00's vertex loop (0xAD30; GT5_XFORM) ------------------------------------------------------------------
 * Before the triangle loop, 0xAB00 projects the batch's vertices: from r10 (positions, a quadword each) to r8 a quadword
 * each of screen x and y and two masks (z < -|w|, z > |w|), four a pass, ceil(n / 4) passes, n the second word of the
 * line at r4. With V[k] = the view block's row k (r5 + 0x10 * k) times the batch matrix (r6):
 *     a = V4 * o.y + V1 * o.x,  b = V4 * o.w + V2 * o.z,  c = V3,  d = V4;   o from r5 + 0x50, the window and pattern
 *     w = d . p,  s = 1/|w| (frest, fi, one Newton step),
 *     x = (a . p) * s - 1/64 + (w < 0 ? width : 0),  y = (b . p) * s - 1/64 + (w < 0 ? height : 0)
 * As lifted code this is one loop of 60 registers and a sixth of the job's time. Here: the same operations in the
 * same order, eight vertices at a time, before the lifted 0xAB00 runs; that then finds no vertices to project (the
 * line's word is 0 while it sets itself up: it makes one pass, which leaves junk in the first four results) and
 * goes on to 0xAF88, where nt_end puts the word, its copy in r11 and those four results back. No interrupt is
 * pending when this starts, and the job manager's handler, should one come in between, does not look at the job's line.
 * The lifted loop does it all when GT5_XFORM=0, for patterns 1 and 5 (they go on elsewhere), without a batch matrix,
 * when results and positions overlap, and when a value leaves the range where the host's floats are the SPU's
 * (every operation's result is looked at): it writes the same quadwords again.
 * GT5_XFORM=2: both run, the results compared: "[cull-xf] compared N, MISMATCH M". */
static int g_nt_on = -1;
static volatile long long g_nt_cmp, g_nt_bad;
static SPU_THREAD_LOCAL struct { const spu_context* ctx; uint32_t line, count, out, size; uint8_t first[64]; uint8_t* side; } t_nt;
#ifdef NC_HARNESS
static long long g_nt_stat[1];             /* batches projected here */
long long nc_nt_stat(int i) { return i == 0 ? g_nt_stat[0] : i == 1 ? g_nt_cmp : g_nt_bad; }
void (*g_nc_nt_probe)(spu_context*);
void nc_nt_mode(int m) { g_nt_on = m; }
#endif
static __attribute__((noinline)) int nt_init(void)
{
    const char* e = getenv("GT5_XFORM");
    g_nt_on = (e && e[0] == '0') ? 0 : (e && e[0] == '2') ? 2 : 1;
    if (g_nt_on != 1) { fprintf(stderr, "[cull-xf] GT5_XFORM=%d%s\n", g_nt_on, g_nt_on == 2 ? " (both run, compared)" : " (lifted)"); fflush(stderr); }
    return g_nt_on;
}
/* spu_frest and spu_fi, eight lanes (the helpers' integer rules; native_cad00.c has the same two) */
static inline __m256i nt_frest8(__m256i x)
{
    const __m256i exp = _mm256_and_si256(_mm256_srli_epi32(x, 23), _mm256_set1_epi32(0xFF));
    const __m256i idx = _mm256_and_si256(_mm256_srli_epi32(x, 18), _mm256_set1_epi32(0x1F));
    const __m256i* const lut = (const __m256i*)spu_frest_fraction_lut;
    /* four rows of eight, picked by idx bits 3 and 4 */
    const __m256 b3 = _mm256_castsi256_ps(_mm256_slli_epi32(idx, 28)), b4 = _mm256_castsi256_ps(_mm256_slli_epi32(idx, 27));
    const __m256 r0 = _mm256_castsi256_ps(_mm256_permutevar8x32_epi32(_mm256_loadu_si256(lut), idx));
    const __m256 r1 = _mm256_castsi256_ps(_mm256_permutevar8x32_epi32(_mm256_loadu_si256(lut + 1), idx));
    const __m256 r2 = _mm256_castsi256_ps(_mm256_permutevar8x32_epi32(_mm256_loadu_si256(lut + 2), idx));
    const __m256 r3 = _mm256_castsi256_ps(_mm256_permutevar8x32_epi32(_mm256_loadu_si256(lut + 3), idx));
    const __m256i fr = _mm256_castps_si256(_mm256_blendv_ps(_mm256_blendv_ps(r0, r1, b3), _mm256_blendv_ps(r2, r3, b3), b4));
    __m256i rexp = _mm256_sub_epi32(_mm256_set1_epi32(253), exp);
    rexp = _mm256_andnot_si256(_mm256_cmpgt_epi32(exp, _mm256_set1_epi32(252)), rexp);
    rexp = _mm256_blendv_epi8(rexp, _mm256_set1_epi32(255), _mm256_cmpeq_epi32(exp, _mm256_setzero_si256()));
    return _mm256_or_si256(_mm256_or_si256(_mm256_and_si256(x, _mm256_set1_epi32((int)0x80000000u)), _mm256_slli_epi32(rexp, 23)),
                           _mm256_and_si256(fr, _mm256_set1_epi32(0x7FFFFF)));
}
static inline __m256i nt_fi8(__m256i w, __m256i est)
{
    const __m256i y = _mm256_and_si256(w, _mm256_set1_epi32(0x7FFFF)), exp = _mm256_and_si256(_mm256_srli_epi32(est, 23), _mm256_set1_epi32(0xFF));
    const __m256i b19 = _mm256_slli_epi32(_mm256_and_si256(_mm256_srli_epi32(est, 10), _mm256_set1_epi32(0x1FFF)), 19);
    const __m256i sy = _mm256_madd_epi16(_mm256_and_si256(est, _mm256_set1_epi32(0x3FF)), _mm256_and_si256(y, _mm256_set1_epi32(0x7FFF)));
    const __m256i sy2 = _mm256_add_epi32(sy, _mm256_slli_epi32(_mm256_madd_epi16(_mm256_and_si256(est, _mm256_set1_epi32(0x3FF)), _mm256_srli_epi32(y, 15)), 15));
    const __m256i big = _mm256_cmpeq_epi32(_mm256_max_epu32(b19, sy2), b19), d = _mm256_sub_epi32(b19, sy2);
    const __m256i frac = _mm256_and_si256(_mm256_blendv_epi8(_mm256_srli_epi32(d, 8), _mm256_srli_epi32(d, 9), big), _mm256_set1_epi32(0x7FFFFF));
    const __m256i e2 = _mm256_sub_epi32(exp, _mm256_andnot_si256(big, _mm256_set1_epi32(1)));
    const __m256i r = _mm256_or_si256(_mm256_or_si256(_mm256_and_si256(est, _mm256_set1_epi32((int)0x80000000u)), _mm256_slli_epi32(e2, 23)), frac);
    return _mm256_andnot_si256(_mm256_or_si256(_mm256_cmpeq_epi32(exp, _mm256_setzero_si256()), _mm256_cmpeq_epi32(e2, _mm256_setzero_si256())), r);
}
/* What the loop works with: the four rows, and what is added where w is negative */
typedef struct { float a[4], b[4], c[4], d[4], width, height; } nt_consts;
static __attribute__((noinline)) void nt_setup(const spu_context* ctx, uint32_t view, uint32_t mat, nt_consts* k)
{
    u128 M[4], V[4];
    for (uint32_t i = 0; i < 4; i++) M[i] = spu_ls_read128(ctx, mat + 16u * i);
    for (uint32_t i = 0; i < 4; i++) {
        const u128 L = spu_ls_read128(ctx, view + 16u + 16u * i);
#define NT_SPLAT(q, w) spu_shufb((q), (q), spu_splat_u32(0x00010203u + 0x04040404u * (w)))
        u128 v = spu_fm(M[0], NT_SPLAT(L, 0));
        v = spu_fma(M[1], NT_SPLAT(L, 1), v); v = spu_fma(M[2], NT_SPLAT(L, 2), v); v = spu_fma(M[3], NT_SPLAT(L, 3), v);
        V[i] = v;
    }
    const u128 q = spu_ls_read128(ctx, view);
    const u128 win = spu_csflt(spu_shufb(q, q, spu_ls_read128(ctx, 0x110F0)), 155);       /* x0 x1 y0 y1 of the window */
    const uint32_t pat = ctx->ls[view];
    const u128 odd = spu_fsmbi(0x0F0F);
    const u128 off = spu_fa(pat ? spu_ilh(0xBE80) : spu_il(0), spu_ilhu(0x3F00));         /* patterns 1 and 5 have another */
    const u128 o = spu_fa(spu_fs(spu_ls_read128(ctx, view + 0x50u), spu_and(odd, spu_rotqbyi(win, 12))), spu_and(odd, off));
    const u128 a = spu_fma(V[3], NT_SPLAT(o, 1), spu_fm(V[0], NT_SPLAT(o, 0)));
    const u128 b = spu_fma(V[3], NT_SPLAT(o, 3), spu_fm(V[1], NT_SPLAT(o, 2)));
#undef NT_SPLAT
    const u128 ext = spu_fs(spu_shlqbyi(win, 4), win);
    memcpy(k->a, &a, 16); memcpy(k->b, &b, 16); memcpy(k->c, &V[2], 16); memcpy(k->d, &V[3], 16);
    memcpy(&k->width, &ext._u32[0], 4); memcpy(&k->height, &ext._u32[2], 4);
}
/* the results of `groups` times four vertices; 0: a value out of range */
static __attribute__((noinline)) int nt_project(const uint8_t* pos, uint8_t* out, uint32_t groups, const nt_consts* k)
{
    const __m256i bsw = _mm256_broadcastsi128_si256(_mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12));
    const __m256i sign = _mm256_set1_epi32((int)0x80000000u), mag = _mm256_set1_epi32(0x7FFFFFFF);
    const __m256 one = _mm256_set1_ps(1.0f), eps = _mm256_set1_ps(0.015625f), zero = _mm256_setzero_ps();
    const __m256 W = _mm256_set1_ps(k->width), H = _mm256_set1_ps(k->height);
    __m256i acc = _mm256_setzero_si256();
#define NT_R(x) ({ const __m256 _x = (x); acc = _mm256_max_epu32(acc, _mm256_and_si256(_mm256_castps_si256(_x), mag)); _x; })
#define NT_ROW(r) NT_R(_mm256_fmadd_ps(Z, _mm256_broadcast_ss(&k->r[2]), NT_R(_mm256_fmadd_ps(Y, _mm256_broadcast_ss(&k->r[1]), \
                  NT_R(_mm256_fmadd_ps(X, _mm256_broadcast_ss(&k->r[0]), _mm256_broadcast_ss(&k->r[3])))))))
    for (uint32_t g = 0; g < groups; g += 2) {
        const uint32_t up = g + 1u < groups ? 64u : 0u;                          /* an odd last group: its four twice */
        const uint8_t* const s = pos + 64u * g;
#define NT_LD(i) _mm256_shuffle_epi8(_mm256_inserti128_si256(_mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)(s + 16 * (i)))), \
                                                             _mm_loadu_si128((const __m128i*)(s + up + 16 * (i))), 1), bsw)
        const __m256i p0 = NT_LD(0), p1 = NT_LD(1), p2 = NT_LD(2), p3 = NT_LD(3);
#undef NT_LD
        const __m256i l0 = _mm256_unpacklo_epi32(p0, p1), l1 = _mm256_unpacklo_epi32(p2, p3), h0 = _mm256_unpackhi_epi32(p0, p1), h1 = _mm256_unpackhi_epi32(p2, p3);
        const __m256 X = _mm256_castsi256_ps(_mm256_unpacklo_epi64(l0, l1)), Y = _mm256_castsi256_ps(_mm256_unpackhi_epi64(l0, l1));
        const __m256 Z = _mm256_castsi256_ps(_mm256_unpacklo_epi64(h0, h1));
        const __m256 a = NT_ROW(a), b = NT_ROW(b), c = NT_ROW(c);
        const __m256i d = _mm256_castps_si256(_mm256_add_ps(NT_ROW(d), zero));    /* -0 is 0 on the SPU: no sign */
        const __m256i w = _mm256_and_si256(d, mag), nw = _mm256_or_si256(d, sign);
        const __m256 wf = _mm256_castsi256_ps(w), f = _mm256_castsi256_ps(nt_fi8(w, nt_frest8(w)));
        const __m256 r = NT_R(_mm256_fmadd_ps(f, NT_R(_mm256_fnmadd_ps(wf, f, one)), f));
        const __m256 neg = _mm256_and_ps(_mm256_castsi256_ps(_mm256_srai_epi32(d, 31)), one);
        const __m256 x = NT_R(_mm256_fmadd_ps(neg, W, NT_R(_mm256_fmsub_ps(a, r, eps)))), y = NT_R(_mm256_fmadd_ps(neg, H, NT_R(_mm256_fmsub_ps(r, b, eps))));
        const __m256i xi = _mm256_shuffle_epi8(_mm256_castps_si256(_mm256_add_ps(x, zero)), bsw), yi = _mm256_shuffle_epi8(_mm256_castps_si256(_mm256_add_ps(y, zero)), bsw);
        const __m256i n = _mm256_castps_si256(_mm256_cmp_ps(_mm256_castsi256_ps(nw), c, _CMP_GT_OQ)), m = _mm256_castps_si256(_mm256_cmp_ps(c, wf, _CMP_GT_OQ));
        const __m256i t0 = _mm256_unpacklo_epi32(xi, yi), t1 = _mm256_unpackhi_epi32(xi, yi), t2 = _mm256_unpacklo_epi32(n, m), t3 = _mm256_unpackhi_epi32(n, m);
        const __m256i v0 = _mm256_unpacklo_epi64(t0, t2), v1 = _mm256_unpackhi_epi64(t0, t2), v2 = _mm256_unpacklo_epi64(t1, t3), v3 = _mm256_unpackhi_epi64(t1, t3);
        uint8_t* const o = out + 64u * g;
        _mm256_storeu_si256((__m256i*)o, _mm256_permute2x128_si256(v0, v1, 0x20)); _mm256_storeu_si256((__m256i*)(o + 32), _mm256_permute2x128_si256(v2, v3, 0x20));
        if (up) { _mm256_storeu_si256((__m256i*)(o + 64), _mm256_permute2x128_si256(v0, v1, 0x31)); _mm256_storeu_si256((__m256i*)(o + 96), _mm256_permute2x128_si256(v2, v3, 0x31)); }
    }
#undef NT_ROW
#undef NT_R
    return _mm256_movemask_epi8(_mm256_cmpgt_epi32(acc, _mm256_set1_epi32(0x7F7FFFFE))) == 0;   /* below FLT_MAX all */
}
/* at 0xAB00: the vertices, and the line's word taken away */
static __attribute__((noinline)) void nt_begin(spu_context* ctx, int on)
{
    uint8_t* const ls = ctx->ls;
    const uint32_t line = ctx->gpr[4]._u32[0] & NC_LSM & ~15u, view = ctx->gpr[5]._u32[0], mat = ctx->gpr[6]._u32[0];
    const uint32_t out = ctx->gpr[8]._u32[0], pos = ctx->gpr[10]._u32[0], count = nc_be32(ls, line + 4);
    if (!nc_be32(ls, line) || count - 1u >= 0x4000u || ((view | mat | out | pos) & 15u)) return;
    const uint32_t size = ((count + 3u) & ~3u) * 16u;
    if (out > SPU_LS_SIZE - size || pos > SPU_LS_SIZE - size || view > SPU_LS_SIZE - 0x60u || mat > SPU_LS_SIZE - 0x40u || !mat) return;
#define NT_APART(a, n) (out + size <= (a) || (a) + (n) <= out)
    if (!NT_APART(pos, size) || !NT_APART(line, 16u) || !NT_APART(view, 0x60u) || !NT_APART(mat, 0x40u)) return;
#undef NT_APART
    const uint32_t pat = ls[view];
    if (pat == 1u || pat == 5u) return;
    nt_consts k;
    nt_setup(ctx, view, mat, &k);
    if (on == 2) {
        if (!t_nt.side && !(t_nt.side = (uint8_t*)malloc(0x40000u))) return;
        if (!nt_project(ls + pos, t_nt.side, size / 64u, &k)) return;
        t_nt.ctx = ctx; t_nt.count = 0; t_nt.out = out; t_nt.size = size;
        return;
    }
    if (!nt_project(ls + pos, ls + out, size / 64u, &k)) return;
    t_nt.ctx = ctx; t_nt.line = line; t_nt.count = count; t_nt.out = out;
    memcpy(t_nt.first, ls + out, 64);
    memset(ls + line + 4u, 0, 4);
#ifdef NC_HARNESS
    g_nt_stat[0]++;
    if (g_nc_nt_probe) g_nc_nt_probe(ctx);
#endif
}
/* at 0xAF88: the word, its copy in r11, and the first four results back */
static __attribute__((noinline)) void nt_end(spu_context* ctx)
{
    uint8_t* const ls = ctx->ls;
    t_nt.ctx = NULL;
    if (!t_nt.count) {                                       /* GT5_XFORM=2: the lifted loop has run */
        const long long n = __atomic_add_fetch(&g_nt_cmp, 1, __ATOMIC_RELAXED);
        if (memcmp(ls + t_nt.out, t_nt.side, t_nt.size)) {
            const long long b = __atomic_add_fetch(&g_nt_bad, 1, __ATOMIC_RELAXED);
            uint32_t o = 0; while (ls[t_nt.out + o] == t_nt.side[o]) o++;
            if (b <= 8) fprintf(stderr, "[cull-xf] MISMATCH at byte %X of %X: native %08X, lifted %08X\n", o, t_nt.size, nc_be32(t_nt.side, o & ~3u), nc_be32(ls, t_nt.out + (o & ~3u)));
        }
        if ((n & 0x3FF) == 0) { fprintf(stderr, "[cull-xf] compared %lld, MISMATCH %lld\n", n, (long long)g_nt_bad); fflush(stderr); }
        return;
    }
    const uint32_t be = __builtin_bswap32(t_nt.count);
    memcpy(ls + t_nt.line + 4u, &be, 4);
    ctx->gpr[11]._u32[1] = t_nt.count;
    memcpy(ls + t_nt.out, t_nt.first, 64);
}
static inline __attribute__((always_inline)) void nt_enter(spu_context* ctx)
{
    t_nt.ctx = NULL;
    int on = g_nt_on;
    if (NC_UNLIKELY(on < 0)) on = nt_init();
    if (NC_LIKELY(on) && !NATIVE_GEO_IRQ_PENDING(ctx) && (g_spu_ls_rdiag | g_spu_ls_wdiag) == 0 && (_mm_getcsr() & SPU_MXCSR_RZFZ) == SPU_MXCSR_RZFZ && ncc_ok(ctx, NCC_IMAGE))
        nt_begin(ctx, on);
}

#ifdef NC_HARNESS
long long nc_nx_stat(int i) { return g_nx_stat[i]; }
#endif
#ifdef NC_HARNESS
void (*g_nc_af88_probe)(spu_context*);
#endif
static SPU_SV void nx_AF88(spu_context* ctx)
{
#ifdef NC_HARNESS
    if (g_nc_af88_probe) g_nc_af88_probe(ctx);
#endif
    if (NC_LIKELY(t_nt.ctx == ctx)) nt_end(ctx);                     /* GT5_XFORM: the vertices are projected */
    ns_enter(ctx);                                                   /* GT5_CULL_SMALL */
    int on = g_nx_on;
    if (NC_UNLIKELY(on < 0)) on = nx_init();
    if (NC_UNLIKELY(on == 2)) { nx_compare(ctx); SPU_RET(ctx); }
    if (NC_LIKELY(on == 1) && nx_try(ctx)) {
#ifdef NC_HARNESS
        g_nx_stat[0]++;
#endif
        SPU_DIRECT_SV(ctx, 0xB4E0, gt5_w018CAD00_spu_func_0000B4E0);
    }
#ifdef NC_HARNESS
    g_nx_stat[1]++;
#endif
    __attribute__((musttail)) return NC_ORIG(0000AF88)(ctx);
}
SPU_SV void NC_NATIVE(0000AF88)(spu_context* ctx)
{
    __attribute__((musttail)) return nx_AF88(ctx);
}
/* the triangle loop of patterns 1 and 5: lifted, with GT5_CULL_SMALL's constant */
SPU_SV void NC_NATIVE(0000B210)(spu_context* ctx)
{
    ns_enter(ctx);
    __attribute__((musttail)) return NC_ORIG(0000B210)(ctx);
}

/* ---- the batch's vertex data in and out: 0x9080, 0x9200, 0x9400, 0x9410, 0x95C0 and 0xB9C0, 0xBC40, 0xBEC0, 0xC1C0,
 * 0xC440 (GT5_VTX) ---------------------------------------------------------------------------------------------
 * What the job does with each vertex attribute: the first five unpack it from the batch's packed arrays into a
 * quadword of four floats a vertex, the other five pack such quadwords, picked by the vertex map, into the
 * interleaved block the graphics card reads. On the SPU each is a loop of four vertices a pass, entered again
 * through a branch to a register, 60-80 registers live across it: as lifted code every pass stored and reloaded all of
 * them, and these loops were a third of a job's time. Here: one loop over the vertices.
 *
 *  in:  (r3 source, r4 its stride, r5 destination, r6 components, r7 vertices, r8 scale, r9 bias)
 *    0x9080  the words as they are (components past r6 too)
 *    0x9200  half floats -> floats            0x9400  bytes, 0x9410  signed 16-bit: value * scale + bias
 *    0x95C0  one word, 10:11:11 bits (z y x), signed: (x y z 0) * scale' + bias'
 *    0x9900  a string of bits, any number a component; see nb_run
 *  out: (r3 source, r4 destination, r5 its stride, r6 components, r7 vertex map (u16: vertex * 16, or + 8), r8 vertices,
 *        r9 scale, r10 bias); f = value * scale + bias, one rounding
 *    0xB9C0  the words as they are            0xBC40  signed 16-bit: f * 65536 cut to an integer, its upper half
 *    0xBEC0  half floats from f, cut          0xC1C0  bytes: f cut, 0 to 255
 *    0xC440  one word, 10:11:11 bits (z y x), signed
 *
 * What comes out is every byte the lifted loops leave in local store, nothing else read or written. They take
 * the vertices in K = 1, 2, 4.. rounds (K from a table by the stride: K strides are whole quadwords) of four
 * streams; for the packed result that order does not show, as the vertices' bytes do not overlap (checked). In the
 * unpacking loops it shows in one place: components past r6 come from whatever follows the vertex in its quadword
 * pair, and when the r6 components end in the first quadword, the second is the one loaded for the first vertex of
 * the stream (nv_in's s2). Floats: the host's operation under the SPU mode is the lifted code's own as long as
 * every component that is kept stays below FLT_MAX (native_common.h has the rules); 65536, 2^31 are folded
 * into the scale, an exact change while nothing leaves the range. A result out of range: the lifted loop does
 * the whole call again, over the same bytes. Of the registers the lifted loops leave, r8 and r9 of the unpacking ones
 * are reproduced (0x8880's loop puts them on its stack for the next attribute); the callers read no other of r2-r79
 * after the call but what they set again, and r0, r1, r80-r127 are untouched, as the lifted code leaves them.
 * The lifted loops run when GT5_VTX=0, the image is not the one this was written for (NCC_IMAGE), an interrupt is
 * pending, an LS diagnostic is on, the mode is not the SPU's or an argument is not as described.
 * GT5_VTX=2: both run, every destination byte compared: "[cull-vtx] compared N, MISMATCH M". */
#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_00009080_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_00009200_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_00009400_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_00009410_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_000095C0_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_00009900_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0000B9C0_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0000BC40_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0000BEC0_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0000C1C0_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0000C440_orig_sv(spu_context* ctx);
#else
SPU_SV void NC_LIFTED(00009080)(spu_context* ctx);
SPU_SV void NC_LIFTED(00009200)(spu_context* ctx);
SPU_SV void NC_LIFTED(00009400)(spu_context* ctx);
SPU_SV void NC_LIFTED(00009410)(spu_context* ctx);
SPU_SV void NC_LIFTED(000095C0)(spu_context* ctx);
SPU_SV void NC_LIFTED(00009900)(spu_context* ctx);
SPU_SV void NC_LIFTED(0000B9C0)(spu_context* ctx);
SPU_SV void NC_LIFTED(0000BC40)(spu_context* ctx);
SPU_SV void NC_LIFTED(0000BEC0)(spu_context* ctx);
SPU_SV void NC_LIFTED(0000C1C0)(spu_context* ctx);
SPU_SV void NC_LIFTED(0000C440)(spu_context* ctx);
#endif
#define NV_INL static inline __attribute__((always_inline))
enum { NV_IN_HALF, NV_IN_U8, NV_IN_S16, NV_IN_PACK, NV_IN_F32, NV_OUT_F32, NV_OUT_S16, NV_OUT_HALF, NV_OUT_U8, NV_OUT_PACK };
static int g_nv_on = -1;
static volatile long long g_nv_cmp, g_nv_bad;
#ifdef NC_HARNESS
long long nc_nv_stat(int i) { return i ? g_nv_bad : g_nv_cmp; }
void nc_nv_mode(int m) { g_nv_on = m; }
#endif
static __attribute__((noinline)) int nv_init(void)
{
    const char* e = getenv("GT5_VTX");
    g_nv_on = (e && e[0] == '0') ? 0 : (e && e[0] == '2') ? 2 : 1;
    if (g_nv_on != 1) { fprintf(stderr, "[cull-vtx] GT5_VTX=%d%s\n", g_nv_on, g_nv_on == 2 ? " (both run, compared)" : " (lifted)"); fflush(stderr); }
    return g_nv_on;
}
NV_INL int nv_guard(const spu_context* ctx)
{
    return !NATIVE_GEO_IRQ_PENDING(ctx) && (g_spu_ls_rdiag | g_spu_ls_wdiag) == 0 &&
           (_mm_getcsr() & SPU_MXCSR_RZFZ) == SPU_MXCSR_RZFZ && ncc_ok(ctx, NCC_IMAGE);
}
NV_INL __m128i nv_reg(const spu_context* ctx, int r) { return _mm_loadu_si128((const __m128i*)&ctx->gpr[r]); }
NV_INL __m128i nv_bsw(__m128i x) { return _mm_shuffle_epi8(x, _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12)); }
NV_INL __m128 nv_mul(__m128 a, float k) { return _mm_mul_ps(a, _mm_set1_ps(k)); }
/* the same constant in both halves; a quadword each */
#define NV_TWO(...) _mm256_broadcastsi128_si256(_mm_setr_epi8(__VA_ARGS__))
NV_INL __m256i nv_ld2(const uint8_t* p, const uint8_t* q) { return _mm256_inserti128_si256(_mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)p)), _mm_loadu_si128((const __m128i*)q), 1); }
NV_INL __m256i nv_bsw2(__m256i x) { return _mm256_shuffle_epi8(x, NV_TWO(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12)); }
/* every lane a zero or a normal number below 2^65 */
NV_INL int nv_const_ok(__m128i x)
{
    const __m128i a = _mm_and_si128(x, _mm_set1_epi32(0x7FFFFFFF)), z = _mm_cmpeq_epi32(a, _mm_setzero_si128());
    const __m128i n = _mm_and_si128(_mm_cmpgt_epi32(a, _mm_set1_epi32(0x007FFFFF)), _mm_cmplt_epi32(a, _mm_set1_epi32(0x60000000)));
    return _mm_movemask_epi8(_mm_or_si128(z, n)) == 0xFFFF;
}
/* log2 of K for a stride: the job's table at 0x10B50 */
NV_INL uint32_t nv_rounds(const uint8_t* ls, uint32_t stride) { return ls[0x10B50u + ((stride + 3u) & 15u)] & 7u; }
static const int32_t k_nv_lanes[5][4] = { { 0, 0, 0, 0 }, { -1, 0, 0, 0 }, { -1, -1, 0, 0 }, { -1, -1, -1, 0 }, { -1, -1, -1, -1 } };

/* ---- packing: 1 = done, 0 = nothing written or a value out of range: the lifted loop */
NV_INL void nv_put(uint8_t* d, __m128i x, uint32_t size)
{
    switch (size) {
    case 1:  d[0] = (uint8_t)_mm_cvtsi128_si32(x); break;
    case 2:  _mm_storeu_si16(d, x); break;
    case 3:  _mm_storeu_si16(d, x); d[2] = (uint8_t)_mm_extract_epi8(x, 2); break;
    case 4:  _mm_storeu_si32(d, x); break;
    case 6:  _mm_storeu_si32(d, x); { const uint16_t w = (uint16_t)_mm_extract_epi16(x, 2); memcpy(d + 4, &w, 2); } break;
    case 8:  _mm_storel_epi64((__m128i*)d, x); break;
    case 12: _mm_storel_epi64((__m128i*)d, x); { const uint32_t w = (uint32_t)_mm_extract_epi32(x, 2); memcpy(d + 8, &w, 4); } break;
    default: _mm_storeu_si128((__m128i*)d, x); break;
    }
}
NV_INL __m128i nv_out_loop(const uint8_t* src, uint8_t* d, uint32_t stride, const uint8_t* map, uint32_t count, const int kind, const uint32_t n,
                           const uint32_t size, __m128 a, __m128 b, __m128i lanes)
{
    __m128i acc = _mm_setzero_si128();
    const __m128i absm = _mm_and_si128(lanes, _mm_set1_epi32(0x7FFFFFFF));
    const __m128 top = _mm_set1_ps(2147483520.0f);                        /* the last float below 2^31 */
    uint32_t i = 0;
    if (kind != NV_OUT_F32 && count >= 2u) {                              /* two vertices at a time: below, for one, what is done */
        const __m256 a2 = _mm256_set_m128(a, a), b2 = _mm256_set_m128(b, b), top2 = _mm256_set1_ps(2147483520.0f);
        const __m256i absm2 = _mm256_set_m128i(absm, absm);
        __m256i acc2 = _mm256_setzero_si256();
        for (; i + 2u <= count; i += 2u, d += 2u * stride) {
            uint32_t m; memcpy(&m, map + 2u * i, 4); m = __builtin_bswap32(m);
            const __m256i raw = nv_ld2(src + (m >> 16 & 0xFFF0u), src + (m & 0xFFF0u));
            const __m256 f = _mm256_fmadd_ps(_mm256_castsi256_ps(nv_bsw2(raw)), a2, b2);
            const __m256i fi = _mm256_castps_si256(f);
            __m256i x;
            acc2 = _mm256_max_epu32(acc2, _mm256_and_si256(fi, absm2));
            if (kind == NV_OUT_S16) {
                x = _mm256_shuffle_epi8(_mm256_cvttps_epi32(_mm256_min_ps(f, top2)), NV_TWO(3, 2, 7, 6, 11, 10, 15, 14, -1, -1, -1, -1, -1, -1, -1, -1));
            } else if (kind == NV_OUT_U8) {
                x = _mm256_cvttps_epi32(_mm256_min_ps(_mm256_max_ps(f, _mm256_setzero_ps()), _mm256_set1_ps(255.0f)));
                x = _mm256_shuffle_epi8(x, NV_TWO(0, 4, 8, 12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1));
            } else if (kind == NV_OUT_HALF) {
                const __m256i e = _mm256_and_si256(fi, _mm256_set1_epi32(0x78000000));
                __m256i h = _mm256_or_si256(_mm256_and_si256(_mm256_slli_epi32(fi, 3), _mm256_set1_epi32(0x3FFF0000)), _mm256_and_si256(fi, _mm256_set1_epi32((int)0xC0000000u)));
                h = _mm256_blendv_epi8(h, _mm256_set1_epi32(0x7BFF0000), _mm256_cmpgt_epi32(e, _mm256_set1_epi32(0x40000000)));
                h = _mm256_andnot_si256(_mm256_cmpgt_epi32(_mm256_set1_epi32(0x38000000), e), h);
                x = _mm256_shuffle_epi8(h, NV_TWO(3, 2, 7, 6, 11, 10, 15, 14, -1, -1, -1, -1, -1, -1, -1, -1));
            } else {                                                      /* NV_OUT_PACK */
                x = _mm256_and_si256(_mm256_cvttps_epi32(_mm256_min_ps(f, top2)), _mm256_broadcastsi128_si256(_mm_setr_epi32((int)0xFFE00000u, (int)0xFFE00000u, (int)0xFFC00000u, 0)));
                x = _mm256_srlv_epi32(x, _mm256_broadcastsi128_si256(_mm_setr_epi32(21, 10, 0, 0)));
                x = _mm256_or_si256(x, _mm256_unpackhi_epi64(x, x));
                x = nv_bsw2(_mm256_or_si256(x, _mm256_shuffle_epi32(x, 0x55)));
            }
            nv_put(d, _mm256_castsi256_si128(x), size);
            nv_put(d + stride, _mm256_extracti128_si256(x, 1), size);
        }
        acc = _mm_max_epu32(_mm256_castsi256_si128(acc2), _mm256_extracti128_si256(acc2, 1));
    }
    for (; i < count; i++, d += stride) {
        uint16_t m; memcpy(&m, map + 2u * i, 2);
        const __m128i raw = _mm_loadu_si128((const __m128i*)(src + (__builtin_bswap16(m) & 0xFFF0u)));
        if (kind == NV_OUT_F32) { nv_put(d, raw, size); continue; }
        const __m128 f = _mm_fmadd_ps(_mm_castsi128_ps(nv_bsw(raw)), a, b);
        const __m128i fi = _mm_castps_si128(f);
        acc = _mm_max_epu32(acc, _mm_and_si128(fi, absm));
        if (kind == NV_OUT_S16) {
            const __m128i v = _mm_cvttps_epi32(_mm_min_ps(f, top));
            nv_put(d, _mm_shuffle_epi8(v, _mm_setr_epi8(3, 2, 7, 6, 11, 10, 15, 14, -1, -1, -1, -1, -1, -1, -1, -1)), size);
        } else if (kind == NV_OUT_U8) {
            const __m128i v = _mm_cvttps_epi32(_mm_min_ps(_mm_max_ps(f, _mm_setzero_ps()), _mm_set1_ps(255.0f)));
            nv_put(d, _mm_shuffle_epi8(v, _mm_setr_epi8(0, 4, 8, 12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1)), size);
        } else if (kind == NV_OUT_HALF) {
            const __m128i e = _mm_and_si128(fi, _mm_set1_epi32(0x78000000));
            __m128i h = _mm_or_si128(_mm_and_si128(_mm_slli_epi32(fi, 3), _mm_set1_epi32(0x3FFF0000)), _mm_and_si128(fi, _mm_set1_epi32((int)0xC0000000u)));
            h = _mm_blendv_epi8(h, _mm_set1_epi32(0x7BFF0000), _mm_cmpgt_epi32(e, _mm_set1_epi32(0x40000000)));
            h = _mm_andnot_si128(_mm_cmpgt_epi32(_mm_set1_epi32(0x38000000), e), h);
            nv_put(d, _mm_shuffle_epi8(h, _mm_setr_epi8(3, 2, 7, 6, 11, 10, 15, 14, -1, -1, -1, -1, -1, -1, -1, -1)), size);
        } else {                                                          /* NV_OUT_PACK */
            __m128i v = _mm_cvttps_epi32(_mm_min_ps(f, top));
            v = _mm_srlv_epi32(_mm_and_si128(v, _mm_setr_epi32((int)0xFFE00000u, (int)0xFFE00000u, (int)0xFFC00000u, 0)), _mm_setr_epi32(21, 10, 0, 0));
            v = _mm_or_si128(v, _mm_unpackhi_epi64(v, v));
            v = _mm_or_si128(v, _mm_shuffle_epi32(v, 0x55));
            const uint32_t w = __builtin_bswap32((uint32_t)_mm_cvtsi128_si32(v)); memcpy(d, &w, 4);
        }
        (void)n;
    }
    return acc;
}
/* every format and size a loop of its own: a size looked up at every vertex cost more than the vertex */
static __attribute__((noinline)) __m128i nv_out_any(const uint8_t* src, uint8_t* d, uint32_t stride, const uint8_t* map, uint32_t count, int kind, uint32_t n, __m128 a, __m128 b, __m128i lanes)
{
#define NV_OUT_CASE(K, N, SIZE) case (K) * 4 + (N) - 1: return nv_out_loop(src, d, stride, map, count, K, N, SIZE, a, b, lanes);
    switch (kind * 4 + (int)n - 1) {
    NV_OUT_CASE(NV_OUT_F32, 1, 4)  NV_OUT_CASE(NV_OUT_F32, 2, 8)  NV_OUT_CASE(NV_OUT_F32, 4, 16)
    NV_OUT_CASE(NV_OUT_S16, 1, 2)  NV_OUT_CASE(NV_OUT_S16, 3, 6)  NV_OUT_CASE(NV_OUT_S16, 4, 8)
    NV_OUT_CASE(NV_OUT_HALF, 1, 2) NV_OUT_CASE(NV_OUT_HALF, 2, 4) NV_OUT_CASE(NV_OUT_HALF, 3, 6)
    NV_OUT_CASE(NV_OUT_U8, 1, 1)   NV_OUT_CASE(NV_OUT_U8, 2, 2)   NV_OUT_CASE(NV_OUT_U8, 3, 3)
    }
#undef NV_OUT_CASE
    return _mm_set1_epi32(-1);                                            /* not reached: nv_out has the others */
}
/* where a batch's attributes go while its vertex block is kept (native_carmorph.h) */
static SPU_THREAD_LOCAL struct { int on; uint32_t n; struct { uint32_t dst, kind, comps, known, src, map, count, size; float A[4], B[4]; } a[16]; } t_nv_note;
/* and with what sums, for native_carbend.h: the attribute noted last */
static __attribute__((noinline)) void nv_note_how(uint32_t src, uint32_t map, uint32_t count, uint32_t size, __m128 a, __m128 b)
{
    const uint32_t i = t_nv_note.n - 1u;
    if (i >= 16u) return;
    t_nv_note.a[i].src = src; t_nv_note.a[i].map = map; t_nv_note.a[i].count = count; t_nv_note.a[i].size = size;
    _mm_storeu_ps(t_nv_note.a[i].A, a); _mm_storeu_ps(t_nv_note.a[i].B, b);
    t_nv_note.a[i].known = 1;
}
static int nv_out(spu_context* ctx, const int kind)
{
    if (NC_UNLIKELY(t_nv_note.on) && t_nv_note.n < 16u) { t_nv_note.a[t_nv_note.n].dst = ctx->gpr[4]._u32[0]; t_nv_note.a[t_nv_note.n].kind = (uint32_t)kind; t_nv_note.a[t_nv_note.n].known = 0; t_nv_note.a[t_nv_note.n++].comps = ctx->gpr[6]._u32[0]; }
    if (NC_UNLIKELY(!nv_guard(ctx))) return 0;
    uint8_t* const ls = ctx->ls;
    const uint32_t src = ctx->gpr[3]._u32[0], dst = ctx->gpr[4]._u32[0], stride = ctx->gpr[5]._u32[0], map = ctx->gpr[7]._u32[0], count = ctx->gpr[8]._u32[0];
    const uint32_t n = kind == NV_OUT_PACK ? 3u : ctx->gpr[6]._u32[0];
    const uint32_t size = kind == NV_OUT_PACK ? 4u : kind == NV_OUT_F32 ? 4u * n : kind == NV_OUT_U8 ? n : 2u * n;
    if (count - 1u >= 8192u || n - 1u >= 4u || stride < 12u || stride > 256u || (stride & 3u) || size > stride) return 0;
    if ((src & 15u) || (map & 15u) || src >= SPU_LS_SIZE || dst >= SPU_LS_SIZE || map >= SPU_LS_SIZE) return 0;
    const uint32_t dend = dst + (count - 1u) * stride + size, mend = map + 2u * count;
    if (dend > SPU_LS_SIZE || mend > SPU_LS_SIZE) return 0;
    /* the vertices the map names, inside local store; the destination clear of them and of the map */
    __m128i hi = _mm_setzero_si128(), any = hi;
    const __m128i bs = _mm_setr_epi8(1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 15, 14);
    uint32_t i = 0;
    for (; i + 8u <= count; i += 8) {
        const __m128i v = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(ls + map + 2u * i)), bs);
        hi = _mm_max_epu16(hi, v); any = _mm_or_si128(any, v);
    }
    for (; i < count; i++) {
        const __m128i v = _mm_cvtsi32_si128((int)nc_be16(ls, map + 2u * i));
        hi = _mm_max_epu16(hi, v); any = _mm_or_si128(any, v);
    }
    if (!_mm_testz_si128(any, _mm_set1_epi16(3))) return 0;              /* the lifted loop adds two entries as one word: these bits would get into the address */
    const __m128i inv = _mm_minpos_epu16(_mm_xor_si128(hi, _mm_set1_epi16(-1)));
    const uint32_t send = src + ((0xFFFFu - ((uint32_t)_mm_cvtsi128_si32(inv) & 0xFFFFu)) & 0xFFF0u) + 16u;
    if (send > SPU_LS_SIZE || (dst < send && src < dend) || (dst < mend && map < dend)) return 0;
    if (kind == NV_OUT_F32) {
        if (size == 12u) nv_out_loop(ls + src, ls + dst, stride, ls + map, count, NV_OUT_F32, 3, 12, _mm_setzero_ps(), _mm_setzero_ps(), hi);
        else nv_out_any(ls + src, ls + dst, stride, ls + map, count, NV_OUT_F32, n, _mm_setzero_ps(), _mm_setzero_ps(), hi);
        if (NC_UNLIKELY(t_nv_note.on)) nv_note_how(src, map, count, size, _mm_setzero_ps(), _mm_setzero_ps());
        return 1;
    }
    __m128i A = nv_reg(ctx, 9), B = nv_reg(ctx, 10);
    if (kind == NV_OUT_PACK) {
        const u128 c = spu_ls_read128(ctx, 0x10BC0), d = spu_ls_read128(ctx, 0x10BD0);
        const u128 a2 = spu_fm(c, ctx->gpr[9]), b2 = spu_fma(ctx->gpr[10], c, d);
        memcpy(&A, &a2, 16); memcpy(&B, &b2, 16);
    }
    if (!nv_const_ok(A) || !nv_const_ok(B)) return 0;
    __m128 a = _mm_castsi128_ps(A), b = _mm_castsi128_ps(B);
    if (kind == NV_OUT_S16) { a = nv_mul(a, 65536.0f); b = nv_mul(b, 65536.0f); }
    if (kind == NV_OUT_PACK) { a = nv_mul(a, 2147483648.0f); b = nv_mul(b, 2147483648.0f); }
    if (NC_UNLIKELY(t_nv_note.on)) nv_note_how(src, map, count, size, a, b);
    const __m128i lanes = _mm_loadu_si128((const __m128i*)k_nv_lanes[n]);
    __m128i acc;
    if (kind == NV_OUT_PACK) acc = nv_out_loop(ls + src, ls + dst, stride, ls + map, count, NV_OUT_PACK, 3, 4, a, b, lanes);
    else if (kind == NV_OUT_S16 && size == 4u) acc = nv_out_loop(ls + src, ls + dst, stride, ls + map, count, NV_OUT_S16, 2, 4, a, b, lanes);
    else if (kind == NV_OUT_U8 && size == 4u) acc = nv_out_loop(ls + src, ls + dst, stride, ls + map, count, NV_OUT_U8, 4, 4, a, b, lanes);
    else if (kind == NV_OUT_HALF && size == 8u) acc = nv_out_loop(ls + src, ls + dst, stride, ls + map, count, NV_OUT_HALF, 4, 8, a, b, lanes);
    else acc = nv_out_any(ls + src, ls + dst, stride, ls + map, count, kind, n, a, b, lanes);
    /* below FLT_MAX (Inf and NaN are above it): lanes that count only */
    return _mm_movemask_epi8(_mm_cmpgt_epi32(acc, _mm_set1_epi32(0x7F7FFFFE))) == 0;
}

/* ---- unpacking */
NV_INL __m128i nv_in_one(__m128i x, const int kind, __m128 a, __m128 b)      /* x: the lanes' values, or half << 16 */
{
    if (kind == NV_IN_HALF) {
        const __m128i m = _mm_andnot_si128(_mm_set1_epi32(0x70000000), _mm_srai_epi32(x, 3));
        const __m128i z = _mm_cmpeq_epi32(_mm_and_si128(x, _mm_set1_epi32(0x7FFF0000)), _mm_setzero_si128());
        return _mm_add_epi32(m, _mm_andnot_si128(z, _mm_set1_epi32(0x38000000)));
    }
    return spu__x8_flush(_mm_castps_si128(_mm_fmadd_ps(_mm_cvtepi32_ps(x), a, b)));
}
NV_INL __m256i nv_in_two(__m256i x, const int kind, __m256 a, __m256 b)
{
    if (kind == NV_IN_HALF) {
        const __m256i m = _mm256_andnot_si256(_mm256_set1_epi32(0x70000000), _mm256_srai_epi32(x, 3));
        const __m256i z = _mm256_cmpeq_epi32(_mm256_and_si256(x, _mm256_set1_epi32(0x7FFF0000)), _mm256_setzero_si256());
        return _mm256_add_epi32(m, _mm256_andnot_si256(z, _mm256_set1_epi32(0x38000000)));
    }
    __m256 v = _mm256_fmadd_ps(_mm256_cvtepi32_ps(x), a, b);
    __asm__("vaddps %2, %1, %0" : "=x"(v) : "x"(v), "x"(_mm256_setzero_ps()));     /* spu__x8_flush */
    return _mm256_castps_si256(v);
}
NV_INL void nv_in_loop(const uint8_t* s, uint32_t step, uint8_t* d, uint32_t dstep, uint32_t count, const int kind, const int two, const uint8_t* s2,
                       __m128i c0, __m128i c1, __m128 a, __m128 b, __m128i pat)
{
    uint32_t i = 0;
    if (!two && kind != NV_IN_F32 && count >= 2u) {
        const __m256 a2 = _mm256_set_m128(a, a), b2 = _mm256_set_m128(b, b);
        const __m256i pat2 = _mm256_set_m128i(pat, pat);
        for (; i + 2u <= count; i += 2u, s += 2u * (size_t)step, d += 2u * (size_t)dstep) {
            __m256i x = _mm256_shuffle_epi8(nv_ld2(s, s + step), pat2);
            if (kind == NV_IN_S16) x = _mm256_srai_epi32(x, 16);
            x = nv_bsw2(nv_in_two(x, kind, a2, b2));
            _mm_storeu_si128((__m128i*)d, _mm256_castsi256_si128(x)); _mm_storeu_si128((__m128i*)(d + dstep), _mm256_extracti128_si256(x, 1));
        }
    }
    for (; i < count; i++, s += step, d += dstep) {
        __m128i x;
        if (!two) x = kind == NV_IN_F32 ? _mm_loadu_si128((const __m128i*)s) : _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)s), pat);
        else {
            const uintptr_t k = (uintptr_t)s & 15u;                              /* local store is 16-aligned (checked) */
            x = _mm_or_si128(_mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(s - k)), c0),
                             _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(s2 + (size_t)step * (i & 3u))), c1));
        }
        if (kind == NV_IN_F32) { _mm_storeu_si128((__m128i*)d, x); continue; }
        if (kind == NV_IN_S16) x = _mm_srai_epi32(x, 16);
        _mm_storeu_si128((__m128i*)d, nv_bsw(nv_in_one(x, kind, a, b)));
    }
}
static int nv_in(spu_context* ctx, const int kind)
{
    if (NC_UNLIKELY(!nv_guard(ctx))) return 0;
    uint8_t* const ls = ctx->ls;
    const uint32_t src = ctx->gpr[3]._u32[0], stride = ctx->gpr[4]._u32[0], dst = ctx->gpr[5]._u32[0], count = ctx->gpr[7]._u32[0];
    const uint32_t n = kind == NV_IN_PACK ? 3u : ctx->gpr[6]._u32[0], size = kind == NV_IN_PACK ? 4u : kind == NV_IN_U8 ? n : kind == NV_IN_F32 ? 4u * n : 2u * n;
    if (((uintptr_t)ls & 15u) || count - 1u >= 8192u || n - 1u >= 4u || stride < 4u || stride > 256u || (stride & 3u)) return 0;
    if ((dst & 15u) || src >= SPU_LS_SIZE || dst >= SPU_LS_SIZE) return 0;
    const uint32_t sbeg = src & ~15u, dend = dst + 16u * count;
    const uint32_t kl = nv_rounds(ls, stride), K = 1u << kl;
    const uint32_t send = src + (count - 1u) * stride + 32u;   /* the lifted loop also loads the first four vertices of each stream when there are fewer: used for none */
    if (send > SPU_LS_SIZE || dend > SPU_LS_SIZE || ((K * stride) & 15u)) return 0;
    /* four components: a vertex's own bytes are all that is used, so the results may begin right behind the last one */
    const uint32_t wide = kind == NV_IN_F32 ? 16u : kind == NV_IN_U8 || kind == NV_IN_PACK ? 4u : 8u;      /* the four components' bytes */
    if (size == wide ? dst < src + (count - 1u) * stride + size && src < dend : dst < send && sbeg < dend) return 0;
    const uint8_t* const s = ls + src;
    uint8_t* const d = ls + dst;
    const __m128i none = _mm_setzero_si128();
    if (kind == NV_IN_PACK) {
        const u128 c0 = spu_ls_read128(ctx, 0x10BA0), c1 = spu_ls_read128(ctx, 0x10B90);
        const u128 bb = spu_fma(c0, ctx->gpr[8], ctx->gpr[9]), aa = spu_fm(ctx->gpr[8], c1);
        __m128i A, B; memcpy(&A, &aa, 16); memcpy(&B, &bb, 16);
        if (!nv_const_ok(A) || !nv_const_ok(B)) return 0;
        /* scale' is at least 2^-126 or 0 (a normal number): times 2^-31 it may not be, so the integer takes the 2^-31 */
        const __m128 a = _mm_castsi128_ps(A), b = _mm_castsi128_ps(B), k = _mm_set1_ps(1.0f / 2147483648.0f);
        uint32_t i = 0;
        const __m256 a2 = _mm256_set_m128(a, a), b2 = _mm256_set_m128(b, b), k2 = _mm256_set_m128(k, k);
        for (; i + 2u <= count; i += 2u) {
            uint32_t w, v; memcpy(&w, s + (size_t)i * stride, 4); memcpy(&v, s + (size_t)(i + 1u) * stride, 4);
            __m256i x = _mm256_inserti128_si256(_mm256_castsi128_si256(_mm_set1_epi32((int)__builtin_bswap32(w))), _mm_set1_epi32((int)__builtin_bswap32(v)), 1);
            x = _mm256_and_si256(_mm256_sllv_epi32(x, _mm256_broadcastsi128_si256(_mm_setr_epi32(21, 10, 0, 32))),
                                 _mm256_broadcastsi128_si256(_mm_setr_epi32((int)0xFFE00000u, (int)0xFFE00000u, (int)0xFFC00000u, 0)));
            __m256 f = _mm256_fmadd_ps(_mm256_mul_ps(_mm256_cvtepi32_ps(x), k2), a2, b2);
            __asm__("vaddps %2, %1, %0" : "=x"(f) : "x"(f), "x"(_mm256_setzero_ps()));     /* spu__x8_flush */
            _mm256_storeu_si256((__m256i*)(d + 16u * i), nv_bsw2(_mm256_castps_si256(f)));
        }
        for (; i < count; i++) {
            uint32_t w; memcpy(&w, s + (size_t)i * stride, 4);
            const __m128i x = _mm_and_si128(_mm_sllv_epi32(_mm_set1_epi32((int)__builtin_bswap32(w)), _mm_setr_epi32(21, 10, 0, 32)),
                                            _mm_setr_epi32((int)0xFFE00000u, (int)0xFFE00000u, (int)0xFFC00000u, 0));
            const __m128 f = _mm_mul_ps(_mm_cvtepi32_ps(x), k);
            _mm_storeu_si128((__m128i*)(d + 16u * i), nv_bsw(spu__x8_flush(_mm_castps_si128(_mm_fmadd_ps(f, a, b)))));
        }
        ctx->gpr[8] = aa; ctx->gpr[9] = bb;
        return 1;
    }
    const __m128i A = nv_reg(ctx, 8), B = nv_reg(ctx, 9);
    if (kind != NV_IN_HALF && kind != NV_IN_F32 && (!nv_const_ok(A) || !nv_const_ok(B))) return 0;
    const __m128 a = _mm_castsi128_ps(A), b = _mm_castsi128_ps(B);
    /* where each lane's bytes are from the vertex's first byte (little-endian lanes; -1: zero) */
    const __m128i pat = kind == NV_IN_F32 ? _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)
                      : kind == NV_IN_U8 ? _mm_setr_epi8(0, -1, -1, -1, 1, -1, -1, -1, 2, -1, -1, -1, 3, -1, -1, -1)
                                         : _mm_setr_epi8(-1, -1, 1, 0, -1, -1, 3, 2, -1, -1, 5, 4, -1, -1, 7, 6);
    for (uint32_t j = 0; j < K; j++) {
        if (j >= count) break;
        const uint32_t nj = (count - j + K - 1u) >> kl;                          /* the vertices of this round */
        const uint8_t* const sj = s + j * stride;
        uint8_t* const dj = d + 16u * j;
        const uint32_t al = (src + j * stride) & 15u;
        if (al + wide <= 16u || al + size > 16u) {                             /* all in the first quadword, or both loaded a vertex */
            if (kind == NV_IN_F32) nv_in_loop(sj, stride << kl, dj, 16u << kl, nj, NV_IN_F32, 0, NULL, none, none, a, b, pat);
            else if (kind == NV_IN_S16) nv_in_loop(sj, stride << kl, dj, 16u << kl, nj, NV_IN_S16, 0, NULL, none, none, a, b, pat);
            else if (kind == NV_IN_U8) nv_in_loop(sj, stride << kl, dj, 16u << kl, nj, NV_IN_U8, 0, NULL, none, none, a, b, pat);
            else nv_in_loop(sj, stride << kl, dj, 16u << kl, nj, NV_IN_HALF, 0, NULL, none, none, a, b, pat);
        } else {
            /* the second quadword: the stream's first vertex's */
            const __m128i at = _mm_add_epi8(pat, _mm_set1_epi8((char)al)), zero = _mm_cmpgt_epi8(none, pat);
            const __m128i in0 = _mm_cmpgt_epi8(_mm_set1_epi8(16), at);
            const __m128i c0 = _mm_or_si128(_mm_or_si128(at, zero), _mm_xor_si128(in0, _mm_set1_epi8(-1)));
            const __m128i c1 = _mm_or_si128(_mm_or_si128(_mm_sub_epi8(at, _mm_set1_epi8(16)), zero), in0);
            const uint8_t* const s2 = sj - al + 16;
            if (kind == NV_IN_F32) nv_in_loop(sj, stride << kl, dj, 16u << kl, nj, NV_IN_F32, 1, s2, c0, c1, a, b, pat);
            else if (kind == NV_IN_S16) nv_in_loop(sj, stride << kl, dj, 16u << kl, nj, NV_IN_S16, 1, s2, c0, c1, a, b, pat);
            else if (kind == NV_IN_U8) nv_in_loop(sj, stride << kl, dj, 16u << kl, nj, NV_IN_U8, 1, s2, c0, c1, a, b, pat);
            else nv_in_loop(sj, stride << kl, dj, 16u << kl, nj, NV_IN_HALF, 1, s2, c0, c1, a, b, pat);
        }
    }
    if (kind == NV_IN_HALF || kind == NV_IN_F32) {
        ctx->gpr[8] = spu_sfi(spu_rotqby(spu_ls_read128(ctx, 0x10B50), ctx->gpr[4]), 0);
        ctx->gpr[9] = kind == NV_IN_HALF ? spu_ilhu(0x7000) : spu_ilh(0x303);
    }
    return 1;
}
/* 0x9900 (command 29): r3 a string of bits, r4 destination, r5 vertices (made up to eights), r6-r9 the four components' bits, r10 what is
 * added to a component as an integer, r11 scale, r12 bias. A component f of w bits becomes the float with the bits
 * 0x3F800000 + 4 f + r10 (between 1 and 2), times scale, plus bias, one rounding.
 * The lifted loop stores eight quadwords a pass, what the pass before worked out; its first pass stores what the registers held, at
 * a place that r5's second word tells (behind the results, as a rule). So the lifted loop does the first group here, with r5 made
 * such that this place stays, and the native one goes on from there. The lifted loop cuts four vertices out of 32 bytes: with more
 * than 64 bits a vertex the fourth runs over their end, and what it becomes is left to the lifted loop. Up to 40 vertices the lifted loop is as fast. 0: nothing done. */
static int nb_run(spu_context* ctx, int kind)
{
    (void)kind;
    if (NC_UNLIKELY(!nv_guard(ctx))) return 0;
    uint8_t* const ls = ctx->ls;
    const uint32_t src = ctx->gpr[3]._u32[0], dst = ctx->gpr[4]._u32[0], count = ctx->gpr[5]._u32[0];
    if (count - 41u >= 8192u || (dst & 15u) || src >= SPU_LS_SIZE || dst >= SPU_LS_SIZE) return 0;
    const uint32_t n = (count + 7u) & ~7u, other = (ctx->gpr[5]._u32[1] + 7u) & ~7u, first = other == n ? 16u : 8u;
    if (other == 8u) return 0;                                                 /* the lifted loop ends after its first pass */
    uint32_t w[4], sum = 0;
    int32_t lo[4];
    for (int k = 0; k < 4; k++) {
        w[k] = ctx->gpr[6 + k]._u32[0];
        if (w[k] > 21u) return 0;
        sum += w[k];
        lo[k] = (int32_t)(0x3F800000u + ctx->gpr[10]._u32[k]);
        const uint32_t hi = (uint32_t)lo[k] + (((1u << w[k]) - 1u) << 2);
        if (((hi ^ (uint32_t)lo[k]) >> 31) || ((hi >> 23 & 0xFFu) - 1u) >= 186u || (((uint32_t)lo[k] >> 23 & 0xFFu) - 1u) >= 186u) return 0;
    }
    const uint32_t send = src + sum * (n >> 3) + 64u, dend = dst + 16u * n;
    if (sum - 1u >= 64u || send > SPU_LS_SIZE || dend > SPU_LS_SIZE || (dst < send && (src & ~15u) < dend)) return 0;
    const __m128i A = nv_reg(ctx, 11), B = nv_reg(ctx, 12);
    if (!nv_const_ok(A) || !nv_const_ok(B)) return 0;
    /* a group's eight vertices: their first bytes, where each component's four bytes are from there, how far it is from their top */
    uint32_t at[8];
    __m256i pat[4], up[4];
    for (uint32_t v = 0; v < 8u; v++) {
        uint32_t q = v * sum & 7u;
        at[v] = v * sum >> 3;
        for (uint32_t k = 0; k < 4u; k++) {
            const uint32_t b = q >> 3;
            if (b > 12u) return 0;
            ((uint32_t*)&pat[v >> 1])[4u * (v & 1u) + k] = 0x00010203u + 0x01010101u * b;
            ((uint32_t*)&up[v >> 1])[4u * (v & 1u) + k] = q & 7u;
            q += w[k];
        }
    }
    {
        const uint32_t link = ctx->gpr[0]._u32[0];
        const int32_t si = (int32_t)ctx->image_id;
        ctx->gpr[5]._u32[0] = first; ctx->gpr[5]._u32[1] = other - n + first;
        ctx->host_depth++; NC_ORIG(00009900)(ctx); spu_drain_call(ctx, link); ctx->host_depth--; spu_img_restore(ctx, si);
    }
    const __m256i down = _mm256_broadcastsi128_si256(_mm_setr_epi32(32 - (int)w[0], 32 - (int)w[1], 32 - (int)w[2], 32 - (int)w[3]));
    const __m256i base = _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)lo));
    const __m256 a = _mm256_castsi256_ps(_mm256_broadcastsi128_si256(A)), b = _mm256_castsi256_ps(_mm256_broadcastsi128_si256(B));
    const uint8_t* s = ls + src + sum * (first >> 3);
    uint8_t* d = ls + dst + 16u * first;
    for (uint32_t g = first; g < n; g += 8u, s += sum, d += 128) {
        for (uint32_t v = 0; v < 8u; v += 2u) {
            __m256i x = _mm256_shuffle_epi8(nv_ld2(s + at[v], s + at[v + 1u]), pat[v >> 1]);
            x = _mm256_add_epi32(_mm256_slli_epi32(_mm256_srlv_epi32(_mm256_sllv_epi32(x, up[v >> 1]), down), 2), base);
            __m256 f = _mm256_fmadd_ps(_mm256_castsi256_ps(x), a, b);
            __asm__("vaddps %2, %1, %0" : "=x"(f) : "x"(f), "x"(_mm256_setzero_ps()));     /* spu__x8_flush */
            _mm256_storeu_si256((__m256i*)(d + 16u * v), nv_bsw2(_mm256_castps_si256(f)));
        }
    }
    return 1;
}
/* GT5_VTX=2: the native loop on the side, then the lifted one from the same state; all of local store compared; the
 * lifted result stays */
static __attribute__((noinline)) void nv_compare(spu_context* ctx, uint32_t at, SPU_SV void (*lifted)(spu_context*), int (*native)(spu_context*, int), int kind)
{
    static SPU_THREAD_LOCAL uint8_t* side;
    if (!side) side = (uint8_t*)malloc(2u * SPU_LS_SIZE);
    const uint32_t link = ctx->gpr[0]._u32[0];
    const u128 a[8] = { ctx->gpr[3], ctx->gpr[4], ctx->gpr[5], ctx->gpr[6], ctx->gpr[7], ctx->gpr[8], ctx->gpr[9], ctx->gpr[10] };
    static SPU_THREAD_LOCAL u128 before[128];
    u128 n8 = a[5], n9 = a[6];
    int done = 0;
    memcpy(before, ctx->gpr, sizeof before);
    if (side) {
        memcpy(side, ctx->ls, SPU_LS_SIZE);
        done = native(ctx, kind);
        memcpy(side + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE);
        memcpy(ctx->ls, side, SPU_LS_SIZE);
        n8 = ctx->gpr[8]; n9 = ctx->gpr[9]; memcpy(ctx->gpr, before, sizeof before);
    }
    { int32_t _si = (int32_t)ctx->image_id; ctx->host_depth++; lifted(ctx); spu_drain_call(ctx, link); ctx->host_depth--; spu_img_restore(ctx, _si); }
    if (!done) return;
    const long long k = __atomic_add_fetch(&g_nv_cmp, 1, __ATOMIC_RELAXED);
    const int regs = at < 0x9900u && (memcmp(&n8, &ctx->gpr[8], 16) || memcmp(&n9, &ctx->gpr[9], 16));
    if (regs || memcmp(side + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE)) {
        const long long m = __atomic_add_fetch(&g_nv_bad, 1, __ATOMIC_RELAXED);
        uint32_t o = 0; while (o < SPU_LS_SIZE - 1u && side[SPU_LS_SIZE + o] == ctx->ls[o]) o++;
        if (m <= 20) fprintf(stderr, "[cull-vtx] MISMATCH %05X at %05X: native %02X, lifted %02X | r3 %08X r4 %08X r5 %08X r6 %08X r7 %08X r8 %08X r9 %08X r10 %08X\n", at, o, side[SPU_LS_SIZE + o], ctx->ls[o],
                             a[0]._u32[0], a[1]._u32[0], a[2]._u32[0], a[3]._u32[0], a[4]._u32[0], a[5]._u32[0], a[6]._u32[0], a[7]._u32[0]);
    }
    if ((k & 0xFFF) == 0) { fprintf(stderr, "[cull-vtx] compared %lld, MISMATCH %lld\n", k, (long long)g_nv_bad); fflush(stderr); }
}
#define NV_HOOK(A, F, KIND)                                                                                      \
    SPU_SV void NC_NATIVE(A)(spu_context* ctx)                                                                   \
    {                                                                                                            \
        int on = g_nv_on;                                                                                        \
        if (NC_UNLIKELY(on < 0)) on = nv_init();                                                                 \
        if (NC_LIKELY(on == 1) && NC_LIKELY(F(ctx, KIND))) SPU_RET(ctx);                                         \
        if (NC_UNLIKELY(on == 2)) { nv_compare(ctx, 0x##A##u, NC_ORIG(A), F, KIND); SPU_RET(ctx); }              \
        __attribute__((musttail)) return NC_ORIG(A)(ctx);                                                        \
    }
NV_HOOK(00009080, nv_in, NV_IN_F32)
NV_HOOK(00009200, nv_in, NV_IN_HALF)
NV_HOOK(00009400, nv_in, NV_IN_U8)
NV_HOOK(00009410, nv_in, NV_IN_S16)
NV_HOOK(000095C0, nv_in, NV_IN_PACK)
NV_HOOK(00009900, nb_run, 0)
NV_HOOK(0000B9C0, nv_out, NV_OUT_F32)
NV_HOOK(0000BC40, nv_out, NV_OUT_S16)
NV_HOOK(0000BEC0, nv_out, NV_OUT_HALF)
NV_HOOK(0000C1C0, nv_out, NV_OUT_U8)
NV_HOOK(0000C440, nv_out, NV_OUT_PACK)

/* ---- the vertices of a bent batch, 0xC760 and 0xC778 (GT5_SKIN) ----------------------------------------------------
 * Op 33 moves a batch's vertices by its matrices before the batch goes on (matrix palette skinning). In place, four
 * vertices a group:
 *   r3 matrices, 48 bytes each: three rows of x y z and the shift          r7 the program, a byte a group
 *   r4 weights, a quadword an influence, a word a vertex                   r8 positions, r9 normals, r10 tangents
 *   r5 list of halfwords (one matrix for all four vertices)                r6 list of 4 halfwords (one each)
 * 0xC760 does positions and normals, 0xC778 tangents too (0xC740, positions alone, stays lifted: no recorded race runs it).
 * A program byte's low four bits: 0 the matrices of the group before; 4 one from r5; 2 one each from r6; 6 and 10 the same
 * two with weights: two influences, a further one while the last halfword read has the 4 in it (r6: its fourth); 8, 12, 14
 * the end. A halfword is a matrix's place, r6's in the order of vertex 1, 0, 3, 2.
 * Normals go by the matrix's cofactors, tangents by the matrix, both then to length 1 (frsqest and fi, no further step);
 * their fourth word stays. A position's fourth word becomes what the PS3's shuffle leaves in it: vertex 3's x and y,
 * vertex 0's y, 0.
 * Which product of a sum the PS3 rounds first is not the same everywhere: in the cofactors it depends on where the
 * matrices came from and on the routine, in a normal's sum in 0xC760 on that too. All of it was read off the routine run on
 * symbols (every word stored, 6000 random programs, every kind of group after every other).
 *
 * As lifted code each number is looked at on its way, and all the matrix work is done with one vertex in a register. Here
 * the cofactors are kept with the matrices, and what goes in is looked at instead: matrices below 2^16, weights below 2, at
 * most eight influences, vertices below 2^16. So no matrix gets to 2^20, no cofactor to 2^42, no length squared to 2^122:
 * the host's operations give the PS3's numbers. A group with a larger number, or a length of 0 (its estimate is no number
 * for the host), goes through the lifted code's own helpers one operation after the other (sk_exact).
 * Left behind: the vertices, the stack frame as the PS3 leaves it. NOT the working registers r2-r79: op 33's handler, the
 * only caller, reads none of them after the call.
 * The lifted routine runs when GT5_SKIN=0, for nv_guard's reasons, or when an address, a program byte, a matrix or a weight
 * is not as above or what is written meets what is read. 1 native (default), 2 both run and compared:
 * "[cull-skin] compared N, MISMATCH M". */
#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_0000C760_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_0000C778_orig_sv(spu_context* ctx);
#else
SPU_SV void NC_LIFTED(0000C760)(spu_context* ctx);
SPU_SV void NC_LIFTED(0000C778)(spu_context* ctx);
#endif
static int g_sk_on = -1;
static volatile long long g_sk_cmp, g_sk_bad;
#ifdef NC_HARNESS                            /* a test program: how often what ran (SK_S_*) */
enum { SK_S_CALL, SK_S_NATIVE, SK_S_COMPARED, SK_S_BAD, SK_S_EXACT, SK_S_KIND };      /* SK_S_KIND + 16 * (0xC778) + the group's byte */
long long g_sk_stat[SK_S_KIND + 32];
#  define SK_STAT(i) (g_sk_stat[i]++)
void nc_sk_mode(int m) { g_sk_on = m; }
#else
#  define SK_STAT(i) ((void)0)
#endif
static __attribute__((noinline)) int sk_init(void)
{
    const char* e = getenv("GT5_SKIN");
    g_sk_on = (e && e[0] == '0') ? 0 : (e && e[0] == '2') ? 2 : 1;
    if (g_sk_on != 1) { fprintf(stderr, "[cull-skin] GT5_SKIN=%d%s\n", g_sk_on, g_sk_on == 2 ? " (both run, compared)" : " (lifted)"); fflush(stderr); }
    return g_sk_on;
}
#define SK_LIM 0x47800000u                   /* 2^16 */
#define SK_IMG_LO 0x4000u                    /* the job's code and tables: nothing is written there */
#define SK_IMG_HI 0x11900u

/* The four vertices' matrices as the sums below take them, by row: a | b two 128-bit halves, a lane a vertex.
 * 0xC760: the position's (x, y, z, shift) | the normal's cofactors (for the group's x, y, z, nothing).
 * 0xC778: the normal's cofactors | the tangent's matrix, and the position's by itself. */
typedef struct { __m256 x[3], y[3], z[3], s[3]; __m128 px[3], py[3], pz[3], ps[3]; int swapped; __m128i big; } sk_set;

NV_INL __m256i sk_bsw(__m256i x) { return _mm256_shuffle_epi8(x, _mm256_broadcastsi128_si256(_mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12))); }
NV_INL __m256 sk_ps(__m256i x) { return _mm256_castsi256_ps(x); }
NV_INL __m256i sk_si(__m256 x) { return _mm256_castps_si256(x); }
NV_INL __m256 sk_two(__m128 a, __m128 b) { return _mm256_insertf128_ps(_mm256_castps128_ps256(a), b, 1); }
NV_INL __m256 sk_ld2(const uint8_t* a, const uint8_t* b)
{
    return sk_ps(sk_bsw(_mm256_inserti128_si256(_mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)a)), _mm_loadu_si128((const __m128i*)b), 1)));
}
NV_INL void sk_st2(uint8_t* a, uint8_t* b, __m256 v)
{
    const __m256i x = sk_bsw(sk_si(v));
    _mm_storeu_si128((__m128i*)a, _mm256_castsi256_si128(x)); _mm_storeu_si128((__m128i*)b, _mm256_extracti128_si256(x, 1));
}
/* four vectors a b c d to their first, second, third and fourth numbers, and back */
#define SK_TURN(V, P, a, b, c, d, X, Y, Z, W) do {                                                       \
        const V _l0 = P##_unpacklo_ps(a, b), _l1 = P##_unpacklo_ps(c, d);                                \
        const V _h0 = P##_unpackhi_ps(a, b), _h1 = P##_unpackhi_ps(c, d);                                \
        X = P##_shuffle_ps(_l0, _l1, 0x44); Y = P##_shuffle_ps(_l0, _l1, 0xEE);                          \
        Z = P##_shuffle_ps(_h0, _h1, 0x44); W = P##_shuffle_ps(_h0, _h1, 0xEE); } while (0)
#define SK_TURN4(...) SK_TURN(__m128, _mm, __VA_ARGS__)
#define SK_TURN8(...) SK_TURN(__m256, _mm256, __VA_ARGS__)

/* fi(x, frsqest(x)) for x > 0 with an exponent the host has: in every row of the estimate's table fi's sum stays at 1 or
 * more over the whole step (native_w01603480.c, nk_rsqrt), so it is never moved up by a bit */
NV_INL __m128i sk_rows(__m128i idx)
{
    const uint64_t a = (uint64_t)_mm_cvtsi128_si64(idx), b = (uint64_t)_mm_extract_epi64(idx, 1);
    const uint32_t* const t = spu_frsqest_fraction_lut;
    return _mm_unpacklo_epi64(_mm_insert_epi32(_mm_cvtsi32_si128((int)t[(uint32_t)a]), (int)t[a >> 32], 1),
                              _mm_insert_epi32(_mm_cvtsi32_si128((int)t[(uint32_t)b]), (int)t[b >> 32], 1));
}
NV_INL __m128 sk_rsqrt4(__m128 s)
{
    const __m128i x = _mm_castps_si128(s), f = sk_rows(_mm_and_si128(_mm_srli_epi32(x, 18), _mm_set1_epi32(0x3F)));
    const __m128i step = _mm_mullo_epi32(_mm_and_si128(f, _mm_set1_epi32(0x3FF)), _mm_and_si128(x, _mm_set1_epi32(0x7FFFF)));
    const __m128i frac = _mm_srli_epi32(_mm_sub_epi32(_mm_slli_epi32(_mm_srli_epi32(f, 10), 19), step), 9);
    const __m128i e = _mm_slli_epi32(_mm_srli_epi32(_mm_add_epi32(x, _mm_set1_epi32(1 << 23)), 24), 23);
    return _mm_castsi128_ps(_mm_add_epi32(_mm_sub_epi32(_mm_set1_epi32(190 << 23), e), frac));
}
NV_INL __m256 sk_rsqrt8(__m256 s)
{
    const __m256i x = sk_si(s), idx = _mm256_and_si256(_mm256_srli_epi32(x, 18), _mm256_set1_epi32(0x3F));
    const __m256i f = _mm256_inserti128_si256(_mm256_castsi128_si256(sk_rows(_mm256_castsi256_si128(idx))), sk_rows(_mm256_extracti128_si256(idx, 1)), 1);
    const __m256i step = _mm256_mullo_epi32(_mm256_and_si256(f, _mm256_set1_epi32(0x3FF)), _mm256_and_si256(x, _mm256_set1_epi32(0x7FFFF)));
    const __m256i frac = _mm256_srli_epi32(_mm256_sub_epi32(_mm256_slli_epi32(_mm256_srli_epi32(f, 10), 19), step), 9);
    const __m256i e = _mm256_slli_epi32(_mm256_srli_epi32(_mm256_add_epi32(x, _mm256_set1_epi32(1 << 23)), 24), 23);
    return sk_ps(_mm256_add_epi32(_mm256_sub_epi32(_mm256_set1_epi32(190 << 23), e), frac));
}

/* the set from the matrices m[row][x y z shift]; one: from r5 without weights */
NV_INL void sk_make(sk_set* S, const __m128 m[3][4], const int tan, const int one)
{
#define SK_F(a, b, c, d) _mm_fmsub_ps(m[(a) / 10][(a) % 10], m[(b) / 10][(b) % 10], _mm_mul_ps(m[(c) / 10][(c) % 10], m[(d) / 10][(d) % 10]))    /* a*b, not rounded, - c*d */
#define SK_G(a, b, c, d) _mm_fnmadd_ps(m[(a) / 10][(a) % 10], m[(b) / 10][(b) % 10], _mm_mul_ps(m[(c) / 10][(c) % 10], m[(d) / 10][(d) % 10]))   /* c*d - a*b, not rounded */
    __m128 cx[3], cy[3], cz[3];
    cx[0] = SK_G(12, 21, 11, 22);
    cy[2] = one ? SK_G(0, 12, 2, 10) : SK_F(2, 10, 0, 12);
    cz[1] = SK_G(0, 21, 1, 20);
    cz[2] = SK_G(1, 10, 0, 11);
    if (one) {
        cy[0] = tan ? SK_G(10, 22, 12, 20) : SK_F(12, 20, 10, 22);
        cx[1] = tan ? SK_G(1, 22, 2, 21) : SK_F(2, 21, 1, 22);
        cz[0] = SK_G(11, 20, 10, 21); cy[1] = SK_G(2, 20, 0, 22); cx[2] = SK_G(2, 11, 1, 12);
    } else {
        cy[0] = SK_G(10, 22, 12, 20); cx[1] = SK_F(2, 21, 1, 22);
        cz[0] = SK_F(10, 21, 11, 20); cy[1] = SK_F(0, 22, 2, 20); cx[2] = SK_F(1, 12, 2, 11);
    }
#undef SK_F
#undef SK_G
    for (int r = 0; r < 3; r++) {
        if (tan) {
            S->x[r] = sk_two(cx[r], m[r][0]); S->y[r] = sk_two(cy[r], m[r][1]); S->z[r] = sk_two(cz[r], m[r][2]);
            S->px[r] = m[r][0]; S->py[r] = m[r][1]; S->pz[r] = m[r][2]; S->ps[r] = m[r][3];
        } else {
            /* as the first and the second product of the sums: x and z for the position; for the normal z and x (one), or x and z */
            S->x[r] = sk_two(m[r][0], one ? cz[r] : cx[r]); S->z[r] = sk_two(m[r][2], one ? cx[r] : cz[r]);
            S->y[r] = sk_two(m[r][1], cy[r]); S->s[r] = sk_two(m[r][3], _mm_setzero_ps());
        }
    }
    S->swapped = one;
}

/* one group by the helpers, an operation after the other. swapped: 0xC760's order of a normal's sum */
static __attribute__((noinline)) void sk_exact(uint8_t* P, uint8_t* N, uint8_t* T, const sk_set* S, int tan, int swapped)
{
    SK_STAT(SK_S_EXACT);
    u128 v[3][4], o[3][4];
    uint8_t* const at[3] = { P, N, T };
    for (int k = 0; k < 2 + tan; k++) {
        __m128 a[4];
        for (int i = 0; i < 4; i++) a[i] = _mm_castsi128_ps(nv_bsw(_mm_loadu_si128((const __m128i*)(at[k] + 16 * i))));
        __m128 X, Y, Z, W;
        SK_TURN4(a[0], a[1], a[2], a[3], X, Y, Z, W);
        _mm_storeu_ps((float*)&v[k][0], X); _mm_storeu_ps((float*)&v[k][1], Y); _mm_storeu_ps((float*)&v[k][2], Z); _mm_storeu_ps((float*)&v[k][3], W);
        u128 c[3][4];                                              /* the group's matrices or cofactors: x, y, z, shift */
        for (int r = 0; r < 3; r++) {
#define SK_LO(q) _mm256_castps256_ps128(q)
#define SK_HI(q) _mm256_extractf128_ps(q, 1)
            __m128 t[4];
            if (k == 0) { t[0] = tan ? S->px[r] : SK_LO(S->x[r]); t[1] = tan ? S->py[r] : SK_LO(S->y[r]); t[2] = tan ? S->pz[r] : SK_LO(S->z[r]); t[3] = tan ? S->ps[r] : SK_LO(S->s[r]); }
            else if (!tan) { t[0] = swapped ? SK_HI(S->z[r]) : SK_HI(S->x[r]); t[1] = SK_HI(S->y[r]); t[2] = swapped ? SK_HI(S->x[r]) : SK_HI(S->z[r]); t[3] = _mm_setzero_ps(); }
            else if (k == 1) { t[0] = SK_LO(S->x[r]); t[1] = SK_LO(S->y[r]); t[2] = SK_LO(S->z[r]); t[3] = _mm_setzero_ps(); }
            else { t[0] = SK_HI(S->x[r]); t[1] = SK_HI(S->y[r]); t[2] = SK_HI(S->z[r]); t[3] = _mm_setzero_ps(); }
#undef SK_LO
#undef SK_HI
            for (int j = 0; j < 4; j++) _mm_storeu_ps((float*)&c[r][j], t[j]);
        }
        for (int r = 0; r < 3; r++) {
            if (k == 0) o[0][r] = spu_fma(v[0][1], c[r][1], spu_fma(v[0][2], c[r][2], spu_fma(v[0][0], c[r][0], c[r][3])));
            else if (tan || swapped) o[k][r] = spu_fma(v[k][1], c[r][1], spu_fma(v[k][0], c[r][0], spu_fm(v[k][2], c[r][2])));
            else o[k][r] = spu_fma(v[k][1], c[r][1], spu_fma(v[k][2], c[r][2], spu_fm(v[k][0], c[r][0])));
        }
        if (k == 0) {
            o[0][3]._u32[0] = o[0][0]._u32[3]; o[0][3]._u32[1] = o[0][1]._u32[3]; o[0][3]._u32[2] = o[0][1]._u32[0]; o[0][3]._u32[3] = 0;
        } else {
            const u128 s = spu_fma(o[k][2], o[k][2], spu_fma(o[k][1], o[k][1], spu_fm(o[k][0], o[k][0]))), i = spu_fi(s, spu_frsqest(s));
            for (int r = 0; r < 3; r++) o[k][r] = spu_fm(o[k][r], i);
            o[k][3] = v[k][3];
        }
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) nc_st32(at[k], 16u * (uint32_t)i + 4u * (uint32_t)j, o[k][j]._u32[i]);
    }
}

NV_INL __m128 sk_fourth(__m128 X, __m128 Y)                         /* a position's fourth words: X3, Y3, Y0, 0 */
{
    const __m128 t = _mm_unpackhi_ps(X, Y);
    return _mm_blend_ps(_mm_shuffle_ps(t, Y, _MM_SHUFFLE(0, 0, 3, 2)), _mm_setzero_ps(), 8);
}
/* a group of 0xC760: positions in the low halves, normals in the high ones */
NV_INL void sk_group2(uint8_t* P, uint8_t* N, const sk_set* S, const int swapped)
{
    const __m256 a = sk_ld2(P, N), b = sk_ld2(P + 16, N + 16), c = sk_ld2(P + 32, N + 32), d = sk_ld2(P + 48, N + 48);
    __m256 X, Y, Z, W, t[3];
    SK_TURN8(a, b, c, d, X, Y, Z, W);
    const __m256i ab = _mm256_set1_epi32(0x7FFFFFFF);
    const __m256i big = _mm256_max_epi32(_mm256_max_epi32(_mm256_and_si256(sk_si(X), ab), _mm256_and_si256(sk_si(Y), ab)), _mm256_and_si256(sk_si(Z), ab));
    const __m256 u = swapped ? _mm256_blend_ps(X, Z, 0xF0) : X, w = swapped ? _mm256_blend_ps(Z, X, 0xF0) : Z;
    for (int r = 0; r < 3; r++) t[r] = _mm256_fmadd_ps(Y, S->y[r], _mm256_fmadd_ps(w, S->z[r], _mm256_fmadd_ps(u, S->x[r], S->s[r])));
    const __m128 s = _mm256_extractf128_ps(_mm256_fmadd_ps(t[2], t[2], _mm256_fmadd_ps(t[1], t[1], _mm256_mul_ps(t[0], t[0]))), 1);
    const __m128i no = _mm_or_si128(_mm_cmpeq_epi32(_mm_castps_si128(s), _mm_setzero_si128()),
                                    _mm_cmpgt_epi32(_mm_max_epi32(_mm256_castsi256_si128(big), _mm256_extracti128_si256(big, 1)), _mm_set1_epi32((int)SK_LIM - 1)));
    if (NC_UNLIKELY(!_mm_testz_si128(no, no))) { sk_exact(P, N, NULL, S, 0, swapped); return; }
    const __m256 f = sk_two(_mm_set1_ps(1.0f), sk_rsqrt4(s)), zero = _mm256_setzero_ps();
    for (int r = 0; r < 3; r++) t[r] = _mm256_add_ps(_mm256_mul_ps(t[r], f), zero);              /* + 0: the PS3 has no -0 */
    const __m256 q = _mm256_blend_ps(_mm256_castps128_ps256(sk_fourth(_mm256_castps256_ps128(t[0]), _mm256_castps256_ps128(t[1]))), W, 0xF0);
    __m256 o0, o1, o2, o3;
    SK_TURN8(t[0], t[1], t[2], q, o0, o1, o2, o3);
    sk_st2(P, N, o0); sk_st2(P + 16, N + 16, o1); sk_st2(P + 32, N + 32, o2); sk_st2(P + 48, N + 48, o3);
}
/* a group of 0xC778: normals | tangents, and the positions by themselves */
NV_INL void sk_group3(uint8_t* P, uint8_t* N, uint8_t* T, const sk_set* S)
{
    const __m256 a = sk_ld2(N, T), b = sk_ld2(N + 16, T + 16), c = sk_ld2(N + 32, T + 32), d = sk_ld2(N + 48, T + 48);
    const __m256 e = sk_ps(sk_bsw(_mm256_loadu_si256((const __m256i*)P))), g = sk_ps(sk_bsw(_mm256_loadu_si256((const __m256i*)(P + 32))));
    __m256 X, Y, Z, W, t[3];
    __m128 x, y, z, w, p[3];
    SK_TURN8(a, b, c, d, X, Y, Z, W);
    SK_TURN4(_mm256_castps256_ps128(e), _mm256_extractf128_ps(e, 1), _mm256_castps256_ps128(g), _mm256_extractf128_ps(g, 1), x, y, z, w);
    const __m256i ab = _mm256_set1_epi32(0x7FFFFFFF);
    const __m256i big = _mm256_max_epi32(_mm256_and_si256(sk_si(X), ab), _mm256_max_epi32(_mm256_and_si256(sk_si(Y), ab), _mm256_and_si256(sk_si(Z), ab)));
    const __m256i bip = _mm256_max_epi32(_mm256_and_si256(sk_si(sk_two(x, y)), ab), _mm256_castsi128_si256(_mm_and_si128(_mm_castps_si128(z), _mm256_castsi256_si128(ab))));
    for (int r = 0; r < 3; r++) t[r] = _mm256_fmadd_ps(Y, S->y[r], _mm256_fmadd_ps(X, S->x[r], _mm256_mul_ps(Z, S->z[r])));
    for (int r = 0; r < 3; r++) p[r] = _mm_fmadd_ps(y, S->py[r], _mm_fmadd_ps(z, S->pz[r], _mm_fmadd_ps(x, S->px[r], S->ps[r])));
    const __m256 s = _mm256_fmadd_ps(t[2], t[2], _mm256_fmadd_ps(t[1], t[1], _mm256_mul_ps(t[0], t[0])));
    const __m256i no = _mm256_or_si256(_mm256_cmpeq_epi32(sk_si(s), _mm256_setzero_si256()), _mm256_cmpgt_epi32(_mm256_max_epi32(big, bip), _mm256_set1_epi32((int)SK_LIM - 1)));
    if (NC_UNLIKELY(!_mm256_testz_si256(no, no))) { sk_exact(P, N, T, S, 1, 1); return; }
    const __m256 f = sk_rsqrt8(s), zero = _mm256_setzero_ps();
    for (int r = 0; r < 3; r++) t[r] = _mm256_add_ps(_mm256_mul_ps(t[r], f), zero);
    for (int r = 0; r < 3; r++) p[r] = _mm_add_ps(p[r], _mm256_castps256_ps128(zero));
    __m256 o0, o1, o2, o3;
    SK_TURN8(t[0], t[1], t[2], W, o0, o1, o2, o3);
    sk_st2(N, T, o0); sk_st2(N + 16, T + 16, o1); sk_st2(N + 32, T + 32, o2); sk_st2(N + 48, T + 48, o3);
    __m128 p0, p1, p2, p3;
    SK_TURN4(p[0], p[1], p[2], sk_fourth(p[0], p[1]), p0, p1, p2, p3);
    _mm256_storeu_si256((__m256i*)P, sk_bsw(sk_si(sk_two(p0, p1)))); _mm256_storeu_si256((__m256i*)(P + 32), sk_bsw(sk_si(sk_two(p2, p3))));
}

/* the matrices of a group. A row is 16 bytes: rows 0 and 1 of a matrix in one register, row 2 in another */
NV_INL void sk_turn_rows(__m128 m[3][4], const __m256 a[4], const __m128 b[4])
{
    __m256 q[4];
    SK_TURN8(a[0], a[1], a[2], a[3], q[0], q[1], q[2], q[3]);
    for (int c = 0; c < 4; c++) { m[0][c] = _mm256_castps256_ps128(q[c]); m[1][c] = _mm256_extractf128_ps(q[c], 1); }
    SK_TURN4(b[0], b[1], b[2], b[3], m[2][0], m[2][1], m[2][2], m[2][3]);
}
NV_INL __m256 sk_rows01(const uint8_t* m) { return sk_ps(sk_bsw(_mm256_loadu_si256((const __m256i*)m))); }
NV_INL __m128 sk_row2(const uint8_t* m) { return _mm_castsi128_ps(nv_bsw(_mm_loadu_si128((const __m128i*)(m + 32)))); }
NV_INL void sk_splat(__m128 o[4], __m128 r)
{
    o[0] = _mm_shuffle_ps(r, r, 0x00); o[1] = _mm_shuffle_ps(r, r, 0x55); o[2] = _mm_shuffle_ps(r, r, 0xAA); o[3] = _mm_shuffle_ps(r, r, 0xFF);
}
static const uint8_t k_sk_order[4] = { 2, 0, 6, 4 };                /* r6's halfword of vertex 0, 1, 2, 3 */
NV_INL uint32_t sk_meet(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) { return bn && a < b + bn && b < a + an; }

/* a group's positions by themselves (0xC740's sums). big: the largest number that went in */
NV_INL void sk_group1(uint8_t* P, sk_set* S)
{
    const __m256 e = sk_ps(sk_bsw(_mm256_loadu_si256((const __m256i*)P))), g = sk_ps(sk_bsw(_mm256_loadu_si256((const __m256i*)(P + 32))));
    __m128 x, y, z, w, p[3], p0, p1, p2, p3;
    SK_TURN4(_mm256_castps256_ps128(e), _mm256_extractf128_ps(e, 1), _mm256_castps256_ps128(g), _mm256_extractf128_ps(g, 1), x, y, z, w);
    const __m128i ab = _mm_set1_epi32(0x7FFFFFFF);
    S->big = _mm_max_epi32(S->big, _mm_max_epi32(_mm_and_si128(_mm_castps_si128(x), ab), _mm_max_epi32(_mm_and_si128(_mm_castps_si128(y), ab), _mm_and_si128(_mm_castps_si128(z), ab))));
    for (int r = 0; r < 3; r++) p[r] = _mm_add_ps(_mm_fmadd_ps(y, S->py[r], _mm_fmadd_ps(z, S->pz[r], _mm_fmadd_ps(x, S->px[r], S->ps[r]))), _mm_setzero_ps());
    SK_TURN4(p[0], p[1], p[2], sk_fourth(p[0], p[1]), p0, p1, p2, p3);
    _mm256_storeu_si256((__m256i*)P, sk_bsw(sk_si(sk_two(p0, p1)))); _mm256_storeu_si256((__m256i*)(P + 32), sk_bsw(sk_si(sk_two(p2, p3))));
}
/* the groups one after the other. tan: 1 with tangents, 0 without, -1 the positions alone (then 0: a number no host sum may have). ls: where the program pr, the lists p5 and p6 and the weights w are places in; M the matrices; P N T the vertices */
NV_INL int sk_loop(const uint8_t* const ls, const uint8_t* const M, uint32_t w, uint32_t p5, uint32_t p6, const uint32_t pr, uint8_t* P, uint8_t* N, uint8_t* T, const uint32_t g, const int tan)
{
    sk_set S;
    if (tan < 0) S.big = _mm_setzero_si128();
    for (uint32_t i = 0; i < g; i++, P += 64, N += 64, T += 64) {
        const uint32_t b = ls[pr + i] & 15u;
        SK_STAT(SK_S_KIND + (tan ? 16u : 0u) + b);
        if (b == 0u) {
            if (!tan && NC_UNLIKELY(!S.swapped)) {                  /* the same matrices, the normal's sum in the other order */
                for (int r = 0; r < 3; r++) { const __m256 x = S.x[r], z = S.z[r]; S.x[r] = _mm256_blend_ps(x, z, 0xF0); S.z[r] = _mm256_blend_ps(z, x, 0xF0); }
                S.swapped = 1;
            }
        } else {
            __m128 m[3][4];
            if (b == 4u) {
                const uint8_t* const q = M + (nc_be16(ls, p5) & 0xFFF0u);
                p5 += 2u;
                sk_splat(m[0], _mm_castsi128_ps(nv_bsw(_mm_loadu_si128((const __m128i*)q)))); sk_splat(m[1], _mm_castsi128_ps(nv_bsw(_mm_loadu_si128((const __m128i*)(q + 16))))); sk_splat(m[2], sk_row2(q));
                if (tan >= 0) sk_make(&S, m, tan, 1);
            } else {
                __m256 a[4]; __m128 c[4];
                if (b == 2u) {
                    for (int v = 0; v < 4; v++) { const uint8_t* const q = M + (nc_be16(ls, p6 + k_sk_order[v]) & 0xFFF0u); a[v] = sk_rows01(q); c[v] = sk_row2(q); }
                    p6 += 8u;
                } else if (b == 6u) {
                    for (int k = 0;; k++) {
                        const uint32_t h = nc_be16(ls, p5);
                        const uint8_t* const q = M + (h & 0xFFF0u);
                        const __m256 r01 = sk_rows01(q); const __m128 r2 = sk_row2(q), wv = _mm_castsi128_ps(nv_bsw(_mm_loadu_si128((const __m128i*)(ls + w))));
                        __m128 e[4];
                        sk_splat(e, wv);
                        for (int v = 0; v < 4; v++) {
                            const __m256 e2 = sk_two(e[v], e[v]);
                            a[v] = k ? _mm256_fmadd_ps(r01, e2, a[v]) : _mm256_mul_ps(r01, e2);
                            c[v] = k ? _mm_fmadd_ps(r2, e[v], c[v]) : _mm_mul_ps(r2, e[v]);
                        }
                        p5 += 2u; w += 16u;
                        if (k && !(h & 4u)) break;
                    }
                } else {
                    for (int k = 0;; k++) {
                        const __m128 wv = _mm_castsi128_ps(nv_bsw(_mm_loadu_si128((const __m128i*)(ls + w))));
                        __m128 e[4];
                        sk_splat(e, wv);
                        for (int v = 0; v < 4; v++) {
                            const uint8_t* const q = M + (nc_be16(ls, p6 + k_sk_order[v]) & 0xFFF0u);
                            const __m256 e2 = sk_two(e[v], e[v]), r01 = sk_rows01(q); const __m128 r2 = sk_row2(q);
                            a[v] = k ? _mm256_fmadd_ps(r01, e2, a[v]) : _mm256_mul_ps(r01, e2);
                            c[v] = k ? _mm_fmadd_ps(r2, e[v], c[v]) : _mm_mul_ps(r2, e[v]);
                        }
                        const uint32_t h = nc_be16(ls, p6 + 6u);
                        p6 += 8u; w += 16u;
                        if (k && !(h & 4u)) break;
                    }
                }
                sk_turn_rows(m, a, c);
                if (tan >= 0) sk_make(&S, m, tan, 0);
                if (!tan) { sk_group2(P, N, &S, 0); continue; }
            }
            if (tan < 0) for (int r = 0; r < 3; r++) { S.px[r] = m[r][0]; S.py[r] = m[r][1]; S.pz[r] = m[r][2]; S.ps[r] = m[r][3]; }
        }
        if (tan < 0) sk_group1(P, &S); else if (tan) sk_group3(P, N, T, &S); else sk_group2(P, N, &S, 1);
    }
    if (tan >= 0) return 1;
    S.big = _mm_cmpgt_epi32(S.big, _mm_set1_epi32((int)SK_LIM - 1));
    return _mm_testz_si128(S.big, S.big);
}
#define SK_NOTE_ROOM 0x40000u
static __attribute__((noinline)) void sk_note(const uint8_t* ls, uint32_t sets, uint32_t g, uint32_t po, uint32_t no, uint32_t ta, uint32_t pr, uint32_t l5, uint32_t n5, uint32_t l6, uint32_t n6, uint32_t wt, uint32_t nw, uint32_t top)
{
    const uint32_t n = 64u * g;
    uint32_t at = sets * n;
    t_sk_note.on = 0;
    if (at + g + n5 + n6 + nw + 128u > SK_NOTE_ROOM) return;
    uint8_t* const m = t_sk_note.mem;
    memcpy(m, ls + po, n);
    if (sets > 1u) memcpy(m + n, ls + no, n);
    if (sets > 2u) memcpy(m + 2u * n, ls + ta, n);
#define SK_KEEP(X, FROM, LEN) do { t_sk_note.X = at; memcpy(m + at, ls + (FROM), (LEN)); at = (at + (LEN) + 15u) & ~15u; } while (0)
    SK_KEEP(pr, pr, g + 1u); SK_KEEP(l5, l5, n5); SK_KEEP(l6, l6, n6); SK_KEEP(wt, wt, nw);
#undef SK_KEEP
    t_sk_note.mats = (top & ~15u) + 48u;
    t_sk_note.g = g; t_sk_note.sets = sets; t_sk_note.po = po; t_sk_note.no = no; t_sk_note.ta = ta; t_sk_note.bytes = at;
    t_sk_note.on = 2;
}
/* what the program reads: its length *G in groups, the ends of the lists and the weights (in: where they begin), the furthest matrix. 0: not as described */
NV_INL int sk_ends(const uint8_t* const ls, const uint32_t pr, uint32_t* G, uint32_t* P5, uint32_t* P6, uint32_t* W, uint32_t* Top)
{
    uint32_t g = 0, p5 = *P5, p6 = *P6, w = *W, top = 0, odd = 0;
    for (;; g++) {
        if (NC_UNLIKELY(pr + g >= SPU_LS_SIZE || p5 > SPU_LS_SIZE - 32u || p6 > SPU_LS_SIZE - 80u || g >= 1024u)) return 0;
        const uint32_t b = ls[pr + g] & 15u;
        if (b == 0u) { if (!g) return 0; continue; }
        if (b == 8u || b == 12u || b == 14u) break;
        if (b == 4u || b == 6u) {
            for (uint32_t i = 1;; i++) {
                const uint32_t h = nc_be16(ls, p5);
                odd |= h | nc_be16(ls, (p5 & ~15u) | ((p5 - 2u) & 15u));                  /* its neighbour's low bits are address bits 16 and 17 */
                top = h > top ? h : top; p5 += 2u;
                if (b == 4u) break;
                w += 16u;
                if (i >= 2u && !(h & 4u)) break;
                if (i == 8u) return 0;
            }
        } else if (b == 2u || b == 10u) {
            for (uint32_t i = 1;; i++) {
                const uint32_t h0 = nc_be16(ls, p6), h1 = nc_be16(ls, p6 + 2u), h2 = nc_be16(ls, p6 + 4u), h3 = nc_be16(ls, p6 + 6u);
                const uint32_t a = h0 > h1 ? h0 : h1, c = h2 > h3 ? h2 : h3, d = a > c ? a : c;
                odd |= h0 | h1 | h2 | h3; top = d > top ? d : top; p6 += 8u;
                if (b == 2u) break;
                w += 16u;
                if (i >= 2u && !(h3 & 4u)) break;
                if (i == 8u) return 0;
            }
        } else return 0;
    }
    if ((odd & 3u) || !g) return 0;
    *G = g; *P5 = p5; *P6 = p6; *W = w; *Top = top;
    return 1;
}
/* command 33's handler is about to run: if it bends the positions alone (0xC740, which stays lifted), they are put aside here */
static __attribute__((noinline)) void sk_note_one(const spu_context* ctx)
{
    const uint8_t* const ls = ctx->ls;
    const uint32_t base = ctx->gpr[3]._u32[0];
    if ((ctx->gpr[4]._u32[0] >> 16 & 7u) != 1u || (base & 15u) || base > SPU_LS_SIZE - 0x400u) return;
    const uint32_t po = nc_be32(ls, base + 0x2B0u), pr = nc_be32(ls, base + 0x150u), l5 = nc_be32(ls, base + 0x154u), l6 = nc_be32(ls, base + 0x158u), wt = nc_be32(ls, base + 0x15Cu);
    uint32_t g, p5 = l5, p6 = l6, w = wt, top;
    if ((po | wt | l6) & 15u || (l5 & 1u) || (po | pr | l5 | l6 | wt) >= SPU_LS_SIZE || !sk_ends(ls, pr, &g, &p5, &p6, &w, &top) || po > SPU_LS_SIZE - 64u * g || w > SPU_LS_SIZE) return;
    __m128i v = _mm_setzero_si128();                                              /* the weights are what the host can take, as in sk_run */
    for (uint32_t a = wt; a < w; a += 16u) v = _mm_max_epi32(v, _mm_and_si128(nv_bsw(_mm_loadu_si128((const __m128i*)(ls + a))), _mm_set1_epi32(0x7FFFFFFF)));
    v = _mm_cmpgt_epi32(v, _mm_set1_epi32(0x3FFFFFFF));
    if (!_mm_testz_si128(v, v)) return;
    sk_note(ls, 1u, g, po, po, po, pr, l5, p5 - l5, l6, p6 - l6, wt, w - wt, top);
}
NV_INL int sk_run(spu_context* ctx, const int tan)
{
    SK_STAT(SK_S_CALL);
    if (NC_UNLIKELY(!nv_guard(ctx))) return 0;
    uint8_t* const ls = ctx->ls;
    const uint32_t mt = ctx->gpr[3]._u32[0], wt = ctx->gpr[4]._u32[0], l5 = ctx->gpr[5]._u32[0], l6 = ctx->gpr[6]._u32[0], pr = ctx->gpr[7]._u32[0];
    const uint32_t po = ctx->gpr[8]._u32[0], no = ctx->gpr[9]._u32[0], ta = tan ? ctx->gpr[10]._u32[0] : no, sp = ctx->gpr[1]._u32[0];
    if ((mt | wt | po | no | ta | sp) & 15u || l5 & 1u || l6 & 15u || (mt | wt | l5 | l6 | pr | po | no | ta | sp) >= SPU_LS_SIZE || sp < 0x4000u || sp > SPU_LS_SIZE - 0x20u) return 0;
    uint32_t g, p5 = l5, p6 = l6, w = wt, top;
    if (!sk_ends(ls, pr, &g, &p5, &p6, &w, &top)) return 0;
    const uint32_t n = 64u * g, mn = (top & ~15u) + 48u, fr = sp - 800u;
    if (po > SPU_LS_SIZE - n || no > SPU_LS_SIZE - n || ta > SPU_LS_SIZE - n || mt > SPU_LS_SIZE - mn || w > SPU_LS_SIZE) return 0;
    {   /* nothing written may be read, or written twice */
        const uint32_t wr[4][2] = { { po, n }, { no, n }, { ta, n }, { fr, 832u } }, l0 = l5 & ~15u;
        for (int i = 0; i < 4; i++) {
            if (i == 2 && !tan) continue;
            const uint32_t a = wr[i][0], an = wr[i][1];
            uint32_t m = sk_meet(a, an, mt, mn) | sk_meet(a, an, wt, w - wt) | sk_meet(a, an, l0, p5 > l5 ? p5 - l0 + 16u : 0u) | sk_meet(a, an, l6, p6 - l6) |
                         sk_meet(a, an, pr, g + 1u) | sk_meet(a, an, SK_IMG_LO, SK_IMG_HI - SK_IMG_LO);
            for (int j = i + 1; j < 4; j++) if (j != 2 || tan) m |= sk_meet(a, an, wr[j][0], wr[j][1]);
            if (m) return 0;
        }
    }
    {   /* the matrices and the weights are what the host can take */
        const __m128i ab = _mm_set1_epi32(0x7FFFFFFF);
        __m128i t = _mm_setzero_si128(), v = t;
        for (uint32_t a = 0; a < mn; a += 16u) t = _mm_max_epi32(t, _mm_and_si128(nv_bsw(_mm_loadu_si128((const __m128i*)(ls + mt + a))), ab));
        for (uint32_t a = wt; a < w; a += 16u) v = _mm_max_epi32(v, _mm_and_si128(nv_bsw(_mm_loadu_si128((const __m128i*)(ls + a))), ab));
        const __m128i bad = _mm_or_si128(_mm_cmpgt_epi32(t, _mm_set1_epi32((int)SK_LIM - 1)), _mm_cmpgt_epi32(v, _mm_set1_epi32(0x3FFFFFFF)));
        if (NC_UNLIKELY(!_mm_testz_si128(bad, bad))) return 0;
    }
    /* the frame */
    _mm_storeu_si128((__m128i*)(ls + fr), nv_bsw(nv_reg(ctx, 1)));
    for (int r = 80; r < 128; r += 2) _mm256_storeu_si256((__m256i*)(ls + fr + 0x20u + 16u * (uint32_t)(r - 80)), sk_bsw(_mm256_loadu_si256((const __m256i*)&ctx->gpr[r])));
    _mm_storeu_si128((__m128i*)(ls + sp + 16u), nv_bsw(nv_reg(ctx, 0)));

    if (NC_UNLIKELY(t_sk_note.on == 1)) sk_note(ls, 2u + (uint32_t)tan, g, po, no, ta, pr, l5, p5 - l5, l6, p6 - l6, wt, w - wt, top);
    sk_loop(ls, ls + mt, wt, l5, l6, pr, ls + po, ls + no, ls + ta, g, tan);
    SK_STAT(SK_S_NATIVE);
    return 1;
}
static __attribute__((noinline)) int sk_run2(spu_context* ctx) { return sk_run(ctx, 0); }
static __attribute__((noinline)) int sk_run3(spu_context* ctx) { return sk_run(ctx, 1); }
#ifdef NC_HARNESS
int nc_sk_try(spu_context* ctx, int tan) { return tan ? sk_run3(ctx) : sk_run2(ctx); }
#endif

/* GT5_SKIN=2: the native routine on the side, then the lifted one from the same state; all of local store compared, and
 * that the lifted one leaves the registers the native one does not touch (r0, r1, r80-r127); the lifted result stays */
static __attribute__((noinline)) void sk_compare(spu_context* ctx, uint32_t at, SPU_SV void (*lifted)(spu_context*), int (*native)(spu_context*))
{
    static SPU_THREAD_LOCAL uint8_t* side;
    if (!side) side = (uint8_t*)malloc(2u * SPU_LS_SIZE);
    const uint32_t link = ctx->gpr[0]._u32[0];
    u128 keep[50];
    memcpy(keep, &ctx->gpr[0], 32); memcpy(keep + 2, &ctx->gpr[80], 48 * 16);
    int done = 0;
    if (side) {
        memcpy(side, ctx->ls, SPU_LS_SIZE);
        done = native(ctx);
        memcpy(side + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE);
        memcpy(ctx->ls, side, SPU_LS_SIZE);
    }
    { int32_t _si = (int32_t)ctx->image_id; ctx->host_depth++; lifted(ctx); spu_drain_call(ctx, link); ctx->host_depth--; spu_img_restore(ctx, _si); }
    if (!done) return;
    const long long k = __atomic_add_fetch(&g_sk_cmp, 1, __ATOMIC_RELAXED);
    SK_STAT(SK_S_COMPARED);
    const int regs = memcmp(keep, &ctx->gpr[0], 32) || memcmp(keep + 2, &ctx->gpr[80], 48 * 16);
    if (regs || memcmp(side + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE)) {
        SK_STAT(SK_S_BAD);
        const long long m = __atomic_add_fetch(&g_sk_bad, 1, __ATOMIC_RELAXED);
        uint32_t o = 0; while (o < SPU_LS_SIZE - 1u && side[SPU_LS_SIZE + o] == ctx->ls[o]) o++;
        if (m <= 20) fprintf(stderr, "[cull-skin] MISMATCH %05X%s at %05X: native %02X, lifted %02X | r3 %08X r4 %08X r5 %08X r6 %08X r7 %08X r8 %08X r9 %08X r10 %08X\n", at, regs ? " (registers)" : "",
                             o, side[SPU_LS_SIZE + o], ctx->ls[o], ctx->gpr[3]._u32[0], ctx->gpr[4]._u32[0], ctx->gpr[5]._u32[0], ctx->gpr[6]._u32[0], ctx->gpr[7]._u32[0], ctx->gpr[8]._u32[0], ctx->gpr[9]._u32[0], ctx->gpr[10]._u32[0]);
    }
    if ((k & 0xFFF) == 0) { fprintf(stderr, "[cull-skin] compared %lld, MISMATCH %lld\n", k, (long long)g_sk_bad); fflush(stderr); }
}
#define SK_HOOK(A, F)                                                                                            \
    SPU_SV void NC_NATIVE(A)(spu_context* ctx)                                                                   \
    {                                                                                                            \
        int on = g_sk_on;                                                                                        \
        if (NC_UNLIKELY(on < 0)) on = sk_init();                                                                 \
        if (NC_LIKELY(on == 1) && NC_LIKELY(F(ctx))) SPU_RET(ctx);                                               \
        if (NC_UNLIKELY(on == 2)) { sk_compare(ctx, 0x##A##u, NC_ORIG(A), F); SPU_RET(ctx); }                    \
        __attribute__((musttail)) return NC_ORIG(A)(ctx);                                                        \
    }
SK_HOOK(0000C760, sk_run2)
SK_HOOK(0000C778, sk_run3)

/* ---- the command lists, 0x5340 (GT5_CMDS) --------------------------------------------------------------------------
 * What the job does with a batch is a list of commands: sixteen halfwords are read at the list's place (whatever the
 * command's length), the first byte is the command, its routine is called with them in r4 and r5 (r3: the job's block),
 * and the place moves on by the command's length, a byte a command at 0x10A00 (the routines' addresses at 0x10A30). Command
 * 0 ends the list. The place is a word at 0xF0 in the job's block, which a routine may change.
 * On the SPU sixteen loads, turns and shuffles collect the halfwords; as lifted code they are that too, and around every
 * call all of the loop's 90 registers go to the context and come back. Here: two loads, and the registers a routine may
 * read: its arguments, the link and r80-r94 as the PS3 has them (a routine saves them in its stack frame, which stays in
 * local store).
 * Not as the lifted loop has them: the working registers r2, r6, r7, r10-r79 at a routine's start. A call leaves them undefined,
 * and no routine lets a result depend on them (looked at in the code, and run with noise in them). r8 and r9 are set, to the
 * quadwords at the place + 2 and + 4: 0x8880 stores both in its frame before it gives them a value. The last command, 0, is left to the
 * lifted loop, whose pass sets its working registers all anew: they are at the job's end what they were.
 * An interrupt is taken where the lifted loop takes it, after a call and before the next command, and the lifted loop goes
 * on from there. It also takes over when a routine comes back with other registers than it was given (none does). It always
 * gets the state right after a call, which is the same either way.
 * The lifted loop runs when GT5_CMDS=0, for nv_guard's reasons, or when the stack or the job's block is not where they can
 * be. GT5_CMDS=2: each command is read both ways and compared: "[cull-cmds] compared N, MISMATCH M". */
#ifndef GT5_CULL_PROF_HOOKS                  /* the profiler has a hook of its own there */
#include "gt5_direct_bi.h"
#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_00005340_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018CAD00_spu_func_00005548_sv(spu_context* ctx);
void gt5_w018CAD00_spu_func_00005548(spu_context* ctx);
static int g_nl_on = -1;
static gt5_dbi_image* g_nl_im;
static volatile long long g_nl_cmp, g_nl_bad;
static __attribute__((noinline)) int nl_init(void)
{
    const char* e = getenv("GT5_CMDS");
    int on = (e && e[0] == '0') ? 0 : (e && e[0] == '2') ? 2 : 1;
    if (on != 1) { fprintf(stderr, "[cull-cmds] GT5_CMDS=%d%s\n", on, on == 2 ? " (each command read both ways, compared)" : " (lifted)"); fflush(stderr); }
    g_nl_im = gt5_dbi_find("w018CAD00");
    if (!g_nl_im) on = 0;
    g_nl_on = on;
    return on;
}
/* eight halfwords from p, each out of its own quadword, as the SPU loads and turns them: any p */
static __attribute__((noinline)) __m128i nl_halves(const uint8_t* ls, uint32_t p)
{
    uint8_t b[16];
    for (uint32_t k = 0; k < 16u; k += 2u) {
        const uint32_t q = (p + k) & NC_LSM & ~15u;
        b[k] = ls[q + ((p + k) & 15u)]; b[k + 1u] = ls[q + ((p + k + 1u) & 15u)];
    }
    return nv_bsw(_mm_loadu_si128((const __m128i*)b));
}
static __attribute__((noinline)) void nl_compare(const uint8_t* ls, uint32_t p, __m128i a, __m128i b)
{
    const __m128i x = nl_halves(ls, p), y = nl_halves(ls, p + 16u);
    const long long k = __atomic_add_fetch(&g_nl_cmp, 1, __ATOMIC_RELAXED);
    if (_mm_movemask_epi8(_mm_and_si128(_mm_cmpeq_epi8(a, x), _mm_cmpeq_epi8(b, y))) != 0xFFFF) {
        const long long m = __atomic_add_fetch(&g_nl_bad, 1, __ATOMIC_RELAXED);
        if (m <= 20) fprintf(stderr, "[cull-cmds] MISMATCH at %05X: %08X, lifted %08X\n", p, (unsigned)_mm_cvtsi128_si32(a), (unsigned)_mm_cvtsi128_si32(x));
    }
    if ((k & 0x3FFF) == 0) { fprintf(stderr, "[cull-cmds] compared %lld, MISMATCH %lld\n", k, (long long)g_nl_bad); fflush(stderr); }
}
NV_INL void nl_set(spu_context* ctx, int r, __m128i v) { _mm_storeu_si128((__m128i*)&ctx->gpr[r], v); }
NV_INL void nl_ls_put(uint8_t* ls, uint32_t a, __m128i v) { _mm_storeu_si128((__m128i*)(ls + a), nv_bsw(v)); }
NV_INL __m128i nl_ls_get(const uint8_t* ls, uint32_t a) { return nv_bsw(_mm_loadu_si128((const __m128i*)(ls + a))); }
#include "native_carkeep.h"                    /* GT5_CAR_KEEP: a job whose batch is kept writes only its draw */
#include "native_carrec.h"                     /* GT5_CAR_REC: whole pictures of car jobs into a file */
#define CK_HERE 1
SPU_SV void NC_NATIVE(00005340)(spu_context* ctx)
{
    int on = g_nl_on;
    if (NC_UNLIKELY(on < 0)) on = nl_init();
    uint8_t* const ls = ctx->ls;
    const uint32_t sp = ctx->gpr[1]._u32[0], base = ctx->gpr[3]._u32[0];
    if (NC_UNLIKELY(on == 0) || NC_UNLIKELY(!nv_guard(ctx)) || ((sp | base) & 15u) || sp - 0x200u > SPU_LS_SIZE - 0x240u || base > SPU_LS_SIZE - 0x200u ||
        NC_UNLIKELY(ls[(nc_be32(ls, base + 0x1C0u) + 2u) & NC_LSM] == 0))
        __attribute__((musttail)) return NC_ORIG(00005340)(ctx);
    const gt5_dbi_image* const im = g_nl_im;
    if (NC_UNLIKELY(g_cr_on != 0) && (g_cr_on > 0 || cr_init() > 0)) cr_note(ctx, base);
    if (NC_UNLIKELY(g_ck_on != 0) && (g_ck_on > 0 || ck_init() > 0) && ck_enter(ctx, base)) {
        /* the draw is out; what the job still owes is op 31: its input buffer is free, the next job's can come */
        const u128 r0 = ctx->gpr[0];
        const int32_t si = (int32_t)ctx->image_id;
        ctx->gpr[0] = spu_link(0x5548);
        ctx->pc = 0x74A0u;
        ctx->host_depth++;
        if (NC_LIKELY(im->mode == 1)) im->call_sv(ctx); else if (im->mode == 2) im->call_chk_sv(ctx); else spu_indirect_branch(ctx);
        spu_drain_call(ctx, 0x5548); ctx->host_depth--; spu_img_restore(ctx, si);
        ctx->gpr[0] = r0;
        SPU_RET(ctx);
    }
    uint32_t p = nc_be32(ls, base + 0x1C0u) + 2u;
    for (int r = 80; r < 95; r++) nl_ls_put(ls, sp - 16u * (uint32_t)(r - 79), nv_reg(ctx, r));
    nl_ls_put(ls, sp + 0x10u, nv_reg(ctx, 0));
    nl_ls_put(ls, sp - 0x110u, nv_reg(ctx, 1));
    /* r80, r81 the command, r84 the block, r85-r90, r92, r93 where a halfword goes in a quadword, r91, r94 the tables */
    u128 k[16];
    k[15] = spu_ai(ctx->gpr[1], -272);                                            /* r1 */
    k[4] = ctx->gpr[3];
    k[5] = spu_chd(k[15], 14); k[6] = spu_chd(k[15], 12); k[7] = spu_chd(k[15], 10); k[8] = spu_chd(k[15], 8); k[9] = spu_chd(k[15], 4);
    k[10] = spu_chd(k[15], 6); k[11] = spu_ila(0x10A00); k[12] = spu_chd(k[15], 2); k[13] = spu_chd(k[15], 0); k[14] = spu_ila(0x10A30);
    memcpy(&ctx->gpr[84], &k[4], 11u * 16u);
    ctx->gpr[1] = k[15];
    nc_st32(ls, base + 0xF0u, p);
    for (;;) {
        __m128i a, b;
        if (NC_LIKELY((p & 1u) == 0 && p <= SPU_LS_SIZE - 32u)) { a = nl_ls_get(ls, p); b = nl_ls_get(ls, p + 16u); }
        else { a = nl_halves(ls, p); b = nl_halves(ls, p + 16u); }
        if (NC_UNLIKELY(on == 2)) nl_compare(ls, p, a, b);
        const __m128i c = _mm_srli_epi32(a, 24);
        const uint32_t op = (uint32_t)_mm_cvtsi128_si32(c);
        ctx->gpr[0] = spu_link(0x5548);
        ctx->gpr[3] = k[4]; nl_set(ctx, 4, a); nl_set(ctx, 5, b);
        ctx->gpr[8] = spu_ls_read128(ctx, p + 2u); ctx->gpr[9] = spu_ls_read128(ctx, p + 4u);
        nl_set(ctx, 80, c); nl_set(ctx, 81, c); nl_set(ctx, 82, a); nl_set(ctx, 83, b);
        {
            const int32_t si = (int32_t)ctx->image_id;
            ctx->pc = nc_be32(ls, 0x10A30u + 4u * op);
            ctx->host_depth++;
            if (NC_LIKELY(im->mode == 1)) im->call_sv(ctx); else if (im->mode == 2) im->call_chk_sv(ctx); else spu_indirect_branch(ctx);
            spu_drain_call(ctx, 0x5548); ctx->host_depth--; spu_img_restore(ctx, si);
        }
        if (NC_UNLIKELY(NATIVE_GEO_IRQ_PENDING(ctx))) { ctx->pc = 0x5548; g_spu_trampoline_fn = gt5_w018CAD00_spu_func_00005548; return; }
        {
            __m128i d = _mm_or_si128(_mm_xor_si128(nv_reg(ctx, 80), c), _mm_xor_si128(nv_reg(ctx, 81), c));
            d = _mm_or_si128(d, _mm_xor_si128(nv_reg(ctx, 1), _mm_loadu_si128((const __m128i*)&k[15])));
            for (int r = 4; r < 15; r++) d = _mm_or_si128(d, _mm_xor_si128(nv_reg(ctx, 80 + r), _mm_loadu_si128((const __m128i*)&k[r])));
            p = nc_be32(ls, base + 0xF0u) + 2u * ls[0x10A00u + op];
            if (NC_UNLIKELY(!_mm_testz_si128(d, d)) || NC_UNLIKELY(ls[p & NC_LSM] == 0) || NC_UNLIKELY(NATIVE_GEO_IRQ_PENDING(ctx)))
                __attribute__((musttail)) return gt5_w018CAD00_spu_func_00005548_sv(ctx);
        }
        nc_st32(ls, base + 0xF0u, p);
    }
}
#endif
#endif

/* ---- the index expansion 0xA3C0 (GT5_INDEX) -----------------------------------------------------------------
 * (r3 the packed indices, r4 the control bytes, r5 the destination, r6 triangles.) A nibble of control makes one
 * quadword, two triangles of four halfwords, by the image's shuffle table at 0x10F40: its bytes come from the
 * quadword before it and from the 16 packed bytes at r3; then r3 moves on by the nibble's 4, 8 or 12 bytes. The
 * lifted loop is the SPU's pipelined one, a control byte a pass, a pass's two quadwords stored two passes later.
 * Here: every pass but the last two natively, then the registers as the lifted loop would hold them there (all of
 * them: r3's other three words move on by the other bytes of the control quadword) and its own entry at 0xA408 for
 * the last two, which leaves every register and byte as the whole loop does.
 * The lifted loop runs when GT5_INDEX=0, under six passes, the image is not the one this was written for (NCC_IMAGE:
 * the table and constants are in it), an interrupt is pending, an LS diagnostic is on, a pointer is out of range or
 * the destination touches the image, the control bytes or the packed indices.
 * GT5_INDEX=2: both run from the same state, all of local store and every register compared:
 * "[cull-index] compared N, MISMATCH M". */
#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_0000A3C0_orig_sv(spu_context* ctx);
#else
SPU_SV void NC_LIFTED(0000A3C0)(spu_context* ctx);
#endif
SPU_SV void gt5_w018CAD00_spu_func_0000A408_sv(spu_context* ctx);
static int g_ni_on = -1;
static volatile long long g_ni_cmp, g_ni_bad;
#ifdef NC_HARNESS
long long nc_ni_stat(int i) { return i ? g_ni_bad : g_ni_cmp; }
void nc_ni_mode(int m) { g_ni_on = m; }
#endif
static __attribute__((noinline)) int ni_init(void)
{
    const char* e = getenv("GT5_INDEX");
    g_ni_on = (e && e[0] == '0') ? 0 : (e && e[0] == '2') ? 2 : 1;
    if (g_ni_on != 1) { fprintf(stderr, "[cull-index] GT5_INDEX=%d%s\n", g_ni_on, g_ni_on == 2 ? " (both run, compared)" : " (lifted)"); fflush(stderr); }
    return g_ni_on;
}
/* 1 = all but the last passes done, the registers set for 0xA408; 0 = nothing changed */
static int ni_run(spu_context* ctx)
{
    uint8_t* const ls = ctx->ls;
    const uint32_t src = ctx->gpr[3]._u32[0], ctl = ctx->gpr[4]._u32[0], dst = ctx->gpr[5]._u32[0], tris = ctx->gpr[6]._u32[0];
    if (tris - 1u >= 65536u) return 0;
    const uint32_t N = ((tris + 3u) >> 2) + 2u, m = N - 2u;                       /* the loop's passes; those done here */
    if (m < 4u || (dst & 15u) || src >= SPU_LS_SIZE || ctl >= SPU_LS_SIZE || dst < 0x11800u) return 0;
    const uint32_t dend = dst + 32u * m, cend = ctl + N + 16u;                  /* pass i stores at dst + 32 (i - 2) */
    if (dend > SPU_LS_SIZE || cend > SPU_LS_SIZE || (dst < cend && (ctl & ~15u) < dend)) return 0;
    if (NATIVE_GEO_IRQ_PENDING(ctx) || (g_spu_ls_rdiag | g_spu_ls_wdiag) != 0 || !ncc_ok(ctx, NCC_IMAGE)) return 0;
    /* how far r3 moves in passes 1 .. m-1 (control bytes 0 .. m-2), its four words: word j takes byte (i + 4j) & 15 of
     * the control quadword where word 0 takes byte i, so over a whole quadword all four move by the same */
    static const uint8_t k_step[16] = { 4, 4, 8, 8, 4, 4, 8, 8, 8, 8, 12, 12, 8, 8, 12, 12 };
    const __m128i step = _mm_loadu_si128((const __m128i*)k_step), low = _mm_set1_epi8(15);
    uint32_t w[4] = { 0, 0, 0, 0 };
    for (uint32_t q = ctl & ~15u, last = ctl + m - 2u; q <= last; q += 16u) {
        const __m128i c = _mm_loadu_si128((const __m128i*)(ls + q));
        const __m128i a = _mm_add_epi8(_mm_shuffle_epi8(step, _mm_and_si128(_mm_srli_epi16(c, 4), low)), _mm_shuffle_epi8(step, _mm_and_si128(c, low)));
        if (q >= ctl && q + 15u <= last) {
            const __m128i s = _mm_sad_epu8(a, _mm_setzero_si128());
            const uint32_t n = (uint32_t)(_mm_cvtsi128_si32(s) + _mm_extract_epi16(s, 4));
            for (int j = 0; j < 4; j++) w[j] += n;
        } else {
            uint8_t b[16]; _mm_storeu_si128((__m128i*)b, a);
            for (uint32_t i = q < ctl ? ctl & 15u : 0u; i < 16u && q + i <= last; i++)
                for (uint32_t j = 0; j < 4u; j++) w[j] += b[(i + 4u * j) & 15u];
        }
    }
    const uint32_t send = src + w[0] + 24u * 2u + 48u;                            /* what the last passes load, at most */
    if (send > SPU_LS_SIZE || (dst < send && (src & ~15u) < dend)) return 0;
    /* pass 0 works on what the registers hold: r15 after it is the quadword before the first */
    const u128 r8 = spu_ls_read128(ctx, 0x11190), r11 = spu_ilh(0x303), r9 = spu_ila(0x10F40), r7 = spu_iohl(spu_ilhu(0xA5AA), 0xFAF5);
    const u128 g16 = spu_shufb(ctx->gpr[18], ctx->gpr[19], ctx->gpr[22]);
    u128 before = spu_shufb(spu_shufb(ctx->gpr[15], g16, ctx->gpr[17]), g16, spu_ls_read128(ctx, 0x10F40u + ctx->gpr[16]._u32[0]));
    const __m128i bsw = _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
    __m128i a, b = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)&before), bsw);  /* as local store has it */
    /* the table for pshufb: its entries are 8..15 (the quadword before) or 16..27 (the packed bytes) */
    __m128i ta[16], tb[16];
    for (int i = 0; i < 16; i++) {
        const __m128i k = _mm_loadu_si128((const __m128i*)(ls + 0x10F40 + 16 * i)), hi = _mm_cmpgt_epi8(k, low);
        ta[i] = _mm_or_si128(k, hi); tb[i] = _mm_or_si128(_mm_sub_epi8(k, _mm_set1_epi8(16)), _mm_andnot_si128(hi, _mm_set1_epi8(-1)));
    }
    const uint8_t* p = ls + src;
    const uint8_t* const c = ls + ctl;
    uint8_t* d = ls + dst;
    for (uint32_t i = 0;; i++, d += 32) {
        const uint32_t h = c[i] >> 4, l = c[i] & 15u;
        a = _mm_or_si128(_mm_shuffle_epi8(b, ta[h]), _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)p), tb[h]));
        p += k_step[h];
        b = _mm_or_si128(_mm_shuffle_epi8(a, ta[l]), _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)p), tb[l]));
        p += k_step[l];
        if (i == m - 2u) break;                                                   /* these two are r21 and r15: stored by the pass after next */
        _mm_storeu_si128((__m128i*)d, a); _mm_storeu_si128((__m128i*)(d + 16), b);
    }
    /* the registers after pass m - 1 */
    u128 r3 = ctx->gpr[3], r14 = spu_ai(spu_andi(ctx->gpr[4], 15), -3);
    const u128 r4 = spu_sf(r14, ctx->gpr[4]);
    for (int j = 0; j < 4; j++) {
        r3._u32[j] += w[j];
        r14._u32[j] += m;
        ctx->gpr[2]._u32[j] = 32u;
        ctx->gpr[5]._u32[j] += 16u + 32u * (m - 3u + (uint32_t)j);
        ctx->gpr[6]._u32[j] = ((ctx->gpr[6]._u32[j] + 3u) >> 2) + 2u - m;
    }
    const u128 ck = spu_rotqby(spu_ls_read128(ctx, ctl + m - 1u), spu_ai(r14, -1)), hi = spu_andi(ck, 240), lo = spu_andi(ck, 15);
    ctx->gpr[3] = r3; ctx->gpr[4] = r4; ctx->gpr[7] = r7; ctx->gpr[8] = r8; ctx->gpr[9] = r9; ctx->gpr[10] = spu_ls_read128(ctx, 0x11440); ctx->gpr[11] = r11;
    ctx->gpr[12] = spu_rot(r7, spu_rotmi(hi, -3)); ctx->gpr[13] = spu_rot(r7, spu_a(lo, lo)); ctx->gpr[14] = r14;
    _mm_storeu_si128((__m128i*)&ctx->gpr[15], _mm_shuffle_epi8(b, bsw)); _mm_storeu_si128((__m128i*)&ctx->gpr[21], _mm_shuffle_epi8(a, bsw));
    ctx->gpr[16] = spu_shli(lo, 4); ctx->gpr[17] = spu_ls_read128(ctx, 0x10F40u + hi._u32[0]);
    ctx->gpr[18] = spu_ls_read128(ctx, r3._u32[0]); ctx->gpr[19] = spu_ls_read128(ctx, r3._u32[0] + 16u); ctx->gpr[20] = spu_ls_read128(ctx, r3._u32[0] + 32u);
    { const u128 o = spu_andi(r3, 15); ctx->gpr[22] = spu_a(r8, spu_shufb(o, o, r11)); }
    return 1;
}
/* GT5_INDEX=2: the native passes and the last two on the side, then the lifted loop from the same state: it stays */
static __attribute__((noinline)) void ni_compare(spu_context* ctx, SPU_SV void (*lifted)(spu_context*))
{
    static SPU_THREAD_LOCAL uint8_t* side;
    static SPU_THREAD_LOCAL u128 g0[128], g1[128];
    if (!side) side = (uint8_t*)malloc(2u * SPU_LS_SIZE);
    const uint32_t link = ctx->gpr[0]._u32[0], pc = ctx->pc;
    int done = 0;
    if (side) {
        memcpy(side, ctx->ls, SPU_LS_SIZE); memcpy(g0, ctx->gpr, sizeof g0);
        if (ni_run(ctx)) {
            { int32_t _si = (int32_t)ctx->image_id; ctx->host_depth++; gt5_w018CAD00_spu_func_0000A408_sv(ctx); spu_drain_call(ctx, link); ctx->host_depth--; spu_img_restore(ctx, _si); }
            done = 1; memcpy(side + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE); memcpy(g1, ctx->gpr, sizeof g1);
        }
        memcpy(ctx->ls, side, SPU_LS_SIZE); memcpy(ctx->gpr, g0, sizeof g0); ctx->pc = pc;
    }
    { int32_t _si = (int32_t)ctx->image_id; ctx->host_depth++; lifted(ctx); spu_drain_call(ctx, link); ctx->host_depth--; spu_img_restore(ctx, _si); }
    if (!done) return;
    const long long k = __atomic_add_fetch(&g_ni_cmp, 1, __ATOMIC_RELAXED);
    if (memcmp(g1, ctx->gpr, sizeof g1) || memcmp(side + SPU_LS_SIZE, ctx->ls, SPU_LS_SIZE)) {
        const long long bad = __atomic_add_fetch(&g_ni_bad, 1, __ATOMIC_RELAXED);
        uint32_t o = 0; while (o < SPU_LS_SIZE - 1u && side[SPU_LS_SIZE + o] == ctx->ls[o]) o++;
        int r = 0; while (r < 127 && !memcmp(&g1[r], &ctx->gpr[r], 16)) r++;
        if (bad <= 20) fprintf(stderr, "[cull-index] MISMATCH: first byte %05X, first register r%d | r3 %08X r4 %08X r5 %08X r6 %08X\n", o, r, g0[3]._u32[0], g0[4]._u32[0], g0[5]._u32[0], g0[6]._u32[0]);
    }
    if ((k & 0xFFF) == 0) { fprintf(stderr, "[cull-index] compared %lld, MISMATCH %lld\n", k, (long long)g_ni_bad); fflush(stderr); }
}
SPU_SV void NC_NATIVE(0000A3C0)(spu_context* ctx)
{
    int on = g_ni_on;
    if (NC_UNLIKELY(on < 0)) on = ni_init();
    if (NC_LIKELY(on == 1) && NC_LIKELY(ni_run(ctx))) __attribute__((musttail)) return gt5_w018CAD00_spu_func_0000A408_sv(ctx);
    if (NC_UNLIKELY(on == 2)) { ni_compare(ctx, NC_ORIG(0000A3C0)); SPU_RET(ctx); }
    __attribute__((musttail)) return NC_ORIG(0000A3C0)(ctx);
}

/* ---- 0xAB00 ------------------------------------------------------------------------------------ */
static __attribute__((noinline)) void nc_f6_done(const spu_context* ctx)
{
    const uint8_t* ls = ctx->ls;
    const uint32_t n = nc_be32(ls, t_f6.base + 0x114) - nc_be32(ls, t_f6.base + 0x118);
    if (n % 3u == 0 && n / 3u <= 0x8000u) NC_ADD(NC_F6C0_KEPT, n / 3u);
    t_f6.ctx = NULL;
}

static SPU_SV void nc_0000AB00(spu_context* ctx)
{
    t_nx_ctx = ctx; t_nx_pat = ctx->ls[ctx->gpr[5]._u32[0] & NC_LSM & ~15u];   /* for 0xAF88: the batch's sample pattern */
    t_ns_view = ns_view(ctx->ls, ctx->gpr[5]._u32[0] & NC_LSM & ~15u);
    if (NC_UNLIKELY(t_f6.ctx == ctx)) nc_f6_done(ctx);
#ifdef CK_HERE
    if (NC_UNLIKELY(t_ck.ctx == ctx) && t_ck.state == CKJ_MAKE && ck_list(ctx, ctx->gpr[10]._u32[0], ctx->gpr[7]._u32[0], ctx->gpr[9]._u32[0])) SPU_RET(ctx);
    if (NC_UNLIKELY(t_ck.ctx == ctx) && t_ck.state == CKJ_LIST && t_ck.ahead && ck_list_again(ctx)) SPU_RET(ctx);
    if (NC_UNLIKELY(t_ck.ctx == ctx) && t_ck.state == CKJ_LIST && g_ck_soon && !t_ck.inside && nc_mode() == 0) {
        const uint32_t list = ctx->gpr[3]._u32[0], line = ctx->gpr[4]._u32[0] & NC_LSM & ~15u;
        t_ck.inside = 1; nc_0000AB00(ctx); t_ck.inside = 0;
        ck_list_none(ctx, list, line);
        return;
    }
#endif
    const int m = nc_mode();
    if (NC_LIKELY(m == 0)) {
        if (NC_UNLIKELY(g_nc_ab)) t_pend.ctx = NULL;     /* an "off" period of PS3_AB_WHAT=cull: no batch waits */
        nt_enter(ctx);
        __attribute__((musttail)) return NC_ORIG(0000AB00)(ctx);
    }
    uint8_t* const ls = ctx->ls;
    t_pend.ctx = NULL;
    NC_ADD(NC_CALLS, 1);
    if (NC_UNLIKELY(g_nc_dump_dir != NULL)) nc_dump(ctx, 0xAB00u);
    if (NATIVE_GEO_IRQ_PENDING(ctx) || (g_spu_ls_rdiag | g_spu_ls_wdiag) != 0 || !nc_image_ok(ls)) {
        NC_ADD(NC_WHY_GUARD, 1); NC_ADD(NC_LIFTED_CALLS, 1);
        __attribute__((musttail)) return NC_ORIG(0000AB00)(ctx);
    }
    nc_call c;
    if (!nc_parse(ctx, &c)) {
        NC_ADD(NC_WHY_SHAPE, 1); NC_ADD(NC_LIFTED_CALLS, 1);
        __attribute__((musttail)) return NC_ORIG(0000AB00)(ctx);
    }
    NC_ADD(NC_TRIS, c.ntri);
    if (m == 2) {
        uint32_t ua = 0;
        const uint32_t mk = nc_model(ls, &c, &ua);
        NC_ADD(NC_TWO_SIDED, c.two_sided); NC_ADD(NC_FLIPPED, c.flip);
        t_pend.ctx = ctx; t_pend.list = c.list; t_pend.ntri = c.ntri; t_pend.kept = 0xFFFFFFFFu; t_pend.rule = nc_rule(&c, 2);
        t_pend.model_kept = mk; t_pend.used_all = ua; t_pend.has_map = c.map != 0; t_pend.base = 0;
        NC_ADD(NC_LIFTED_CALLS, 1);
        __attribute__((musttail)) return NC_ORIG(0000AB00)(ctx);
    }
    /* mode 1 */
    const int box = nc_box(ls, &c);
    if (box == NC_BOX_OFFSCREEN) {
        nc_keep_none(ls, &c);
        NC_ADD(NC_OFF_CALLS, 1); NC_ADD(NC_OFF_TRIS, c.ntri);
        SPU_RET(ctx);
    }
    if (box != NC_BOX_INSIDE) {
        NC_ADD(NC_WHY_DEPTH, 1); NC_ADD(NC_LIFTED_CALLS, 1);
        __attribute__((musttail)) return NC_ORIG(0000AB00)(ctx);
    }
    uint32_t used = 0;
    if (!nc_keep_all(ls, &c, &used)) {
        NC_ADD(NC_WHY_INDEX, 1); NC_ADD(NC_LIFTED_CALLS, 1);
        __attribute__((musttail)) return NC_ORIG(0000AB00)(ctx);
    }
    NC_ADD(NC_GPU_CALLS, 1); NC_ADD(NC_GPU_TRIS, c.ntri); NC_ADD(NC_GPU_MAP, c.map != 0);
    NC_ADD(NC_TWO_SIDED, c.two_sided); NC_ADD(NC_FLIPPED, c.flip);
    t_pend.ctx = ctx; t_pend.list = c.list; t_pend.ntri = c.ntri; t_pend.kept = c.ntri; t_pend.rule = nc_rule(&c, 1);
    t_pend.model_kept = c.ntri; t_pend.used_all = used; t_pend.has_map = c.map != 0; t_pend.base = 0;
    SPU_RET(ctx);
}
#ifdef NC_HARNESS   /* the harness looks at a cull call's state (atest job) */
void (*g_nc_ab00_probe)(spu_context*);
void (*g_nc_f6c0_probe)(spu_context*);
#endif
SPU_SV void NC_NATIVE(0000AB00)(spu_context* ctx)
{
#ifdef NC_HARNESS
    if (g_nc_ab00_probe) g_nc_ab00_probe(ctx);
#endif
    if (NC_UNLIKELY(np_on())) { np_enter(ctx, NP_AB00); nc_0000AB00(ctx); np_leave(ctx); return; }
    __attribute__((musttail)) return nc_0000AB00(ctx);
}

/* ---- 0xF6C0: the job's other cull routine (another list layout); counted here, run by native_cad00.c -- */
/* Called instead of 0xAB00 (path 0x7B10) when the word at ctx+0x244 points at a list of n > 0 64-byte
 * records (r9 here); r3 list, r4 line {triangles, vertices = ctx+0x104, OUT kept}, r5 view block, r6
 * batch matrix, r7 scratch, r8 positions. Its draw goes through the same command writer. Not replaced
 * yet (the records' meaning comes from real inputs: GT5_CULL_DUMP); in modes 1 and 2 its draws are
 * tagged report-only (rule bit 4) so the renderer shows their cull state too. */
SPU_SV void cad_f6c0(spu_context* ctx);                 /* native_cad00.c */
static SPU_SV void nc_0000F6C0(spu_context* ctx)
{
#ifdef CK_HERE
    if (NC_UNLIKELY(t_ck.ctx == ctx) && t_ck.state == CKJ_MAKE && ck_list(ctx, ctx->gpr[8]._u32[0], 0u, 0u)) SPU_RET(ctx);
    if (NC_UNLIKELY(t_ck.ctx == ctx) && t_ck.state == CKJ_LIST && g_ck_soon && !t_ck.inside && nc_mode() == 0) {
        const uint32_t list = ctx->gpr[3]._u32[0], line = ctx->gpr[4]._u32[0] & NC_LSM & ~15u;
        t_ck.inside = 1; nc_0000F6C0(ctx); t_ck.inside = 0;
        ck_list_none(ctx, list, line);
        return;
    }
#endif
    if (NC_UNLIKELY(nc_mode() != 0)) {
        t_pend.ctx = NULL;
        NC_ADD(NC_F6C0_CALLS, 1);
        t_f6.ctx = ctx; t_f6.base = ctx->gpr[81]._u32[0] & NC_LSM & ~15u;     /* r81 = the job's context in its caller */
        if (NC_UNLIKELY(g_nc_dump_dir != NULL)) nc_dump(ctx, 0xF6C0u);
        const uint8_t* ls = ctx->ls;
        const uint32_t line = ctx->gpr[4]._u32[0] & NC_LSM & ~15u, view = ctx->gpr[5]._u32[0] & NC_LSM & ~15u;
        const uint32_t ntri = nc_be32(ls, line);
        NC_ADD(NC_F6C0_TRIS, ntri);
        if (ntri && ntri <= 0x8000u && !(ctx->gpr[3]._u32[0] & 15u)) {
            const float vx = nc_f(ls, view + 0x50), vy = nc_f(ls, view + 0x58);
            t_pend.ctx = ctx; t_pend.list = ctx->gpr[3]._u32[0]; t_pend.ntri = ntri; t_pend.kept = 0xFFFFFFFFu;
            t_pend.rule = ((uint32_t)((int8_t)ls[view + 1] > 0) << 1) | ((uint32_t)(vx < 0.0f) << 2) | ((uint32_t)(vy < 0.0f) << 3) |
                          (1u << 4) | (2u << 8);
            t_pend.model_kept = 0xFFFFFFFFu; t_pend.used_all = 0; t_pend.has_map = 0; t_pend.base = 0;
        }
    }
    __attribute__((musttail)) return cad_f6c0(ctx);      /* native_cad00.c: GT5_CAD00_NATIVE */
}
/* 0xF6C0's hook is native_cad00.c's (natives.txt): it comes here first, then to cad_f6c0 */
SPU_SV void nc_f6c0_entry(spu_context* ctx)
{
#ifdef NC_HARNESS
    if (g_nc_f6c0_probe) g_nc_f6c0_probe(ctx);
#endif
    if (NC_UNLIKELY(np_on())) { np_enter(ctx, NP_F6C0); nc_0000F6C0(ctx); np_leave(ctx); return; }
    __attribute__((musttail)) return nc_0000F6C0(ctx);
}

/* ---- 0x1036C, the command writer, and 0x1011C, its draw emitter ---------------------------------
 * At the writer's entry r3 is the job's context; ctx+0x110 = {list LS address, index end, index start,
 * index address}. The index address there is NOT final yet: the output-space allocator (0x4650) put
 * &ctx+0x11C on a relocation list (ctx+0x430 count, ctx+0x440 pointers) and the writer itself adds the
 * ring offset at 0x10408 (0x4330). So the writer's entry only checks the batch and keeps the context;
 * the tag goes out at 0x1011C (called once, from 0x1071C, after SET_INDEX_ARRAY_ADDRESS is written:
 * r4 = 0x1824 DRAW_INDEX_ARRAY, r5 = index count, r6 = 5 triangles), when ctx+0x11C is what the RSX
 * gets. */

/* ---- GT5_DRAWLESS: each draw's batch vertex count, for the walker -----------------------------------
 * GT5_DRAWLESS=1 to 4 (read once; 0, the default, puts nothing): at the emitter the batch's vertex count
 * (ctx+0x104, the cull line's "vertices") goes out with the draw's index address (ctx+0x11C, final there) and
 * index count. The job writes ALL of its batch's vertices whatever it culls (jcap captures: the process's first
 * jobs, wip_v0102\overhaul\drawless\DESIGN.md), so the walker can keep the whole block by its content and convert it
 * once instead of every frame and pass. Read-only here: nothing the job computes, writes or returns changes,
 * and a wrong count can only cost the walker a miss. GT5_CULL, GT5_ALLOC and the lifted code are untouched.
 * With the batch's identity when the diagnostics follow it (t_bid: dlb_job below). */
static int g_dl_on = -1;                 /* GT5_DRAWLESS 0..4 (-1: not read yet); 3 and 4 add the job's own half below */
static SPU_THREAD_LOCAL struct { const spu_context* ctx; uint32_t base, bid; } t_dl;   /* bid: GT5_DRAWLESS diagnostics below */
static SPU_THREAD_LOCAL uint32_t t_bid;  /* the batch op 42 just followed (dlb_job), for the tag; 0: not followed */
static void dls_setup(int m);
static __attribute__((noinline)) int dl_init(void)
{
    static volatile long once;                 /* several SPU threads can get here first: one sets up, the rest wait */
    const char* e = getenv("GT5_DRAWLESS");
    const int m = e && e[0] >= '1' && e[0] <= '4' && e[1] == 0 ? e[0] - '0' : 0;
    if (__atomic_exchange_n(&once, 1L, __ATOMIC_ACQ_REL) == 0) {
        if (m) dls_setup(m);
        __atomic_store_n(&g_dl_on, m, __ATOMIC_RELEASE);
    } else {
        while (__atomic_load_n(&g_dl_on, __ATOMIC_ACQUIRE) < 0) _mm_pause();
    }
    return m;
}
static inline int dl_on(void)
{
    int m = g_dl_on;
    if (NC_UNLIKELY(m < 0)) m = dl_init();
    return m;
}
/* at 0x1011C: r4 = 0x1824 DRAW_INDEX_ARRAY, r5 = index count, r6 = 5 triangles (see above) */
static __attribute__((noinline)) void dl_put(const spu_context* ctx)
{
    t_dl.ctx = NULL;
    const uint32_t count = ctx->gpr[5]._u32[0];
    if (ctx->gpr[4]._u32[0] != 0x1824u || ctx->gpr[6]._u32[0] != 5u || !count) return;
    const uint8_t* ls = ctx->ls;
    const uint32_t verts = nc_be32(ls, t_dl.base + 0x104u);
    if (!verts || verts > 0x10000u) return;                   /* 16-bit indices */
#ifdef NATIVE_HOOKED
    rsx_drawless_tag_put_batch(nc_be32(ls, t_dl.base + 0x11Cu), count, verts, 1u, t_dl.bid);
#else
    (void)ls;                                                  /* the harness build has no walker: nothing to tell */
#endif
}

/* ---- GT5_DRAWLESS=3 / 4, the job's own half: op 42's vertex conversion kept by the job's input ---------------
 * Op 42 (handler 0x5AE0) allocates the batch's output block (0x4650: the vertices rounded up to 4 times the
 * stride, in the staging buffer; its ring offset goes to ctx+0x300+4*slot) and calls 0x57D8 once per vertex
 * attribute, which converts the attribute from the decoded table (ctx+0x260) into the interleaved block
 * (registers: drawless_key.h). Nothing after reads what 0x57D8 computes but the block, and the command writer
 * (op 0, 0x1036C) PUTs the block to the ring as it is. The block depends only on the job's static input: in the
 * 24 captured jobs (wip_v0102\native_round\jcap_race2: the process's first w018CAD00 jobs, a car on show, NOT a
 * lap -- see the diagnostics below; the tools in wip_v0102\overhaul\drawless\tools)
 *   - spu_taint.py replays each job bit for bit (every PUT, the final local store) with every byte labelled by
 *     where it came from: the vertex stream comes only from the program and the static input (none of it from
 *     the camera block, the batch matrix, the flags or the mirror records op 43 copies), and the only branch in
 *     op 42 that per-frame data decides is the allocator's "buffer full: flush first" (0x4720);
 *   - key_check.py (one label per input quadword): every input byte the stream comes from is in the key below
 *     (the job with ops 20 and 35 also reads the flags block: not a known program);
 *   - perturb.py: random or nudged cameras, batch matrices and flags change the triangles kept, never the block;
 *     one changed vertex byte does;
 *   - skip_sim.py / perturb.py: 0x57D8 not run and the block copied in at its first call gives the same PUTs and
 *     the same final local store.
 * Key (drawless_key.h): the program, input [op 7's argument, op 12's argument + 16), the vertex map and the
 * attribute descriptors, XXH64 chained, + size, stride, attributes. Then:
 *   3: at the first attribute call (r82 = 1) a kept block with that key is copied into the block and every
 *      attribute call of this op 42 returns at once; with none the job converts as always and the block is kept
 *      at the command writer's entry (where it is still what op 42 left);
 *   4: the job always converts; a kept block with the key is compared at the writer's entry ("same", or
 *      "[drawless] DIFFERENT (job)" for the first 8 and the entry replaced by the fresh block); else it is kept.
 * The ordinary job runs (and nothing is kept) when: an interrupt is pending, an LS diagnostic is on, the caller is
 * not op 42's loop (r0 = 0x5C90), the image is not the one this was written for (NCC_IMAGE), the program is not
 * one of the two known (drawless_key.h), r13 != 0 (a converter of the program's own), a pointer or size is out of
 * range, the block is over 32 KB, PS3_AB_WHAT=drawless is in an "off" period; nothing is kept or compared unless
 * the key taken again at the writer's entry is the same (op 42 writes none of the keyed bytes). Kept blocks: 64 MB, 64 stripes of a
 * 1 MB ring with 256 slots each, a spin lock a stripe: a new block overwrites the oldest bytes of its stripe, an
 * entry whose bytes were overwritten is gone (a miss). Every mode 1-4 counts op 42's conversions and those of jobs
 * that keep no triangle (no draw in their hole, yet every vertex converted and written to the ring). The counters
 * print in the walker's "[drawless] w018CAD00 job:" line (rsx_live_draw.c, D3D12). */
#include "drawless_key.h"
#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018CAD00_spu_func_000057D8_orig_sv(spu_context* ctx);
#else
SPU_SV void NC_LIFTED(000057D8)(spu_context* ctx);
#endif
enum { DLS_CONV, DLS_CONV_BYTES, DLS_ZERO, DLS_ZERO_BYTES, DLS_KEYED, DLS_HIT, DLS_HIT_BYTES, DLS_STORED, DLS_NOROOM,
       DLS_NOT_PROG, DLS_NOT_GUARD, DLS_SAME, DLS_DIFF, DLS_HASH_T, DLS_HASH_BYTES, DLS_COPY_T,
       DLS_PROG_FULL, DLS_DIAG_T, DLS_N };   /* rsx_live_draw.c prints them in this order (32 words there) */
static unsigned long long g_dls_local[32];
static unsigned long long* g_dls_c = g_dls_local;
#define DLS_ADD(k, n) __atomic_fetch_add(&g_dls_c[k], (unsigned long long)(n), __ATOMIC_RELAXED)
#define DLS_STRIPES 64u                                   /* 64 x DLK_RING (1 MB) of kept blocks; the store: drawless_key.h */
static dlk_stripe* g_dls;
static int g_dls_mode, g_dls_ab;
enum { DLS_NONE, DLS_SKIP, DLS_RECORD, DLS_CHECK };
static SPU_THREAD_LOCAL struct { const spu_context* ctx; uint32_t base, out, size, n, state; uint64_t k0, k1; dlk_regs r; } t_dls;

/* ---- GT5_DRAWLESS=1-4 diagnostics: what a race's jobs run, and whether a batch's block repeats --------------
 * The first rig lap with GT5_DRAWLESS=4 (11 Dec 2026, Europe 1.00, Arcade): "check: same" 517803 and DIFFERENT 0,
 * but all of it on the car page and at the grid; once the race drove, every op 42 ran a program the skip does
 * not know (~900 a second) and the walker kept seeing new content for its draws. jcap_race2's w018CAD00 captures
 * are the process's first 2232 jobs (every 97th, in one second: a car on show), not a lap. One of them (ops 20
 * and 35) blends 300 of its 626 vertices with op 20's second vertex set by a float in op 19's per-frame block
 * (tools\frame_cols.py). These say what a lap runs, cheaply:
 *   - every op 42: its op sequence, in a table of 32 programs in the runtime (rsx_drawless_job_programs): jobs,
 *     block bytes, jobs that keep no triangle; the walker prints the busiest of the last 5 s;
 *   - a quarter of the batches, always the same ones (dlk_sample): the batch's identity (dlk_hash: the program,
 *     the static range, the vertex map, the descriptors -- no per-frame byte) and, at the command writer's entry,
 *     a hash of the block op 42 left. 64K batches remembered: per program, a batch not followed before, the same
 *     block as its last one, or another block -- and for both whether op 19's block, the camera block (op 14) or
 *     the batch matrix (op 15) changed since (the same block under another camera: the block does not depend on
 *     it); the first 8 other blocks print with op 19's 16 bytes;
 *   - the identity's low 32 bits (never 0) go with the walker's tag (rsx_drawless_tag_put_batch), so the walker
 *     can say what differed from that batch's last draw when a draw is a first sighting (rsx_live_draw.c).
 * Modes 3 and 4 work as before. Mode 0: none of it (the hook's first test). */
#define DLB_ROWS 32u
#define DLB_W 24u                                         /* words a row (rsx_cull_tags.c keeps 32 x 24) */
enum { DLB_SIG, DLB_OPS0, DLB_OPS1, DLB_OPS2, DLB_OPS3, DLB_NOPS, DLB_JOBS, DLB_BYTES, DLB_ZERO, DLB_SAMPLED, DLB_NOID,
       DLB_NEW, DLB_SAME, DLB_OTHER, DLB_O19, DLB_OVIEW, DLB_OBMAT, DLB_ONONE, DLB_KNOWN,
       DLB_S19, DLB_SVIEW, DLB_SBMAT };   /* the same block although op 19's block / the camera / the matrix changed;
                                             rsx_live_draw.c reads them */
#define DLB_MEMO (1u << 16)
typedef struct { uint64_t bid, content, h19, hview, hbmat; uint8_t op19[16]; uint64_t pad; } dlb_ent;
static unsigned long long g_dlb_local[DLB_ROWS * DLB_W];
static unsigned long long* g_dlb_rows = g_dlb_local;
static dlb_ent* g_dlb_memo;
static volatile long g_dlb_lock[256];
static SPU_THREAD_LOCAL struct {
    const spu_context* ctx; uint32_t base, out, size; unsigned long long* row;
    uint64_t bid, h19, hview, hbmat; uint8_t op19[16]; uint8_t ops[32]; uint32_t nops;
} t_dlb;

static void dls_setup(int m)
{
#ifdef NATIVE_HOOKED
    g_dls_c = rsx_drawless_job_counters();
    g_dlb_rows = rsx_drawless_job_programs();
#endif
    g_dlb_memo = (dlb_ent*)calloc(DLB_MEMO, sizeof(dlb_ent));   /* without it: the programs are counted, no batch followed */
    if (m >= 3) {
        dlk_stripe* s = (dlk_stripe*)calloc(DLS_STRIPES, sizeof(dlk_stripe));
        uint8_t* ring = s ? (uint8_t*)malloc((size_t)DLS_STRIPES * DLK_RING) : NULL;
        if (!ring) { free(s); s = NULL; }
        for (uint32_t i = 0; s && i < DLS_STRIPES; i++) s[i].ring = ring + (size_t)i * DLK_RING;
        g_dls = s;
        g_dls_ab = ps3_ab_on("drawless") >= 0;
    }
    g_dls_mode = g_dls ? m : 0;
    fprintf(stderr, "[drawless] GT5_DRAWLESS=%d, the job's half: %s; op 42's programs counted, %s\n", m,
            m < 3 ? "op 42's vertex conversions counted" :
            !g_dls ? "no memory for the kept blocks: counted only" :
            m == 3 ? "op 42 skips its vertex conversion when its input key was seen before (64 MB of kept blocks)" :
                     "op 42 converts and compares with the block a skip would have copied (64 MB of kept blocks)",
            g_dlb_memo ? "a quarter of the batches followed (4 MB)" : "no batch followed (no memory)");
    fflush(stderr);
}
static inline unsigned long long dls_ticks(void)
{
#ifdef _WIN32
    LARGE_INTEGER t; QueryPerformanceCounter(&t); return (unsigned long long)t.QuadPart;
#else
    return 0;
#endif
}
static inline dlk_stripe* dls_stripe_of(uint64_t k0) { return &g_dls[k0 >> 58]; }

/* the diagnostics' program row (claimed once per op sequence; NULL: the 32 rows are taken) */
static unsigned long long* dlb_row(const dlk_job* j)
{
    const uint64_t sig = dlk_xxh64(j->ops, j->nops, 0x4F5053u) | 1u;
    for (uint32_t i = 0; i < DLB_ROWS; i++) {
        unsigned long long* r = g_dlb_rows + (size_t)((sig + i) % DLB_ROWS) * DLB_W;
        unsigned long long s = __atomic_load_n(&r[DLB_SIG], __ATOMIC_ACQUIRE);
        if (s == 0) {
            if (__atomic_compare_exchange_n(&r[DLB_SIG], &s, sig, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
                memcpy(&r[DLB_OPS0], j->ops, 32);
                __atomic_store_n(&r[DLB_KNOWN], (unsigned long long)dlk_known(j), __ATOMIC_RELAXED);
                __atomic_store_n(&r[DLB_NOPS], (unsigned long long)j->nops | (1ull << 32), __ATOMIC_RELEASE);   /* ready */
                return r;
            }                                                    /* s: the signature that won the row */
        }
        if (s == sig) return r;
    }
    return NULL;
}
static inline uint64_t dlb_hblock(const uint8_t* ls, uint32_t in, uint32_t a, uint32_t len, uint32_t c)
{
    return a && in + a + len <= c ? dlk_xxh64(ls + in + a, len, 0x5046u) : 0;
}
#define DLB_ADD(row, k, n) __atomic_fetch_add(&(row)[k], (unsigned long long)(n), __ATOMIC_RELAXED)

/* op 42's first attribute call, modes 1-4 (after dlk_block): the program's row; for a followed batch its
 * identity and the per-frame blocks' hashes (t_dlb, t_bid) */
static __attribute__((noinline)) void dlb_job(spu_context* ctx, const dlk_regs* r, dlk_job* j)
{
    const unsigned long long t0 = dls_ticks();
    const uint8_t* ls = ctx->ls;
    const int pe = dlk_prog(ls, j);
    if (pe == DLK_PROGRAM && j->nops < 32u) j->ops[j->nops++] = 0xFFu;   /* "?": not read past here */
    unsigned long long* row = pe != DLK_GUARD ? dlb_row(j) : NULL;
    if (!row) { DLS_ADD(DLS_PROG_FULL, 1); DLS_ADD(DLS_DIAG_T, dls_ticks() - t0); return; }
    DLB_ADD(row, DLB_JOBS, 1); DLB_ADD(row, DLB_BYTES, j->size);
    if (j->icount == 0) DLB_ADD(row, DLB_ZERO, 1);
    if (pe == DLK_OK && g_dlb_memo && (dlk_sample(ls, r, j) & 3u) == 0) {
        DLB_ADD(row, DLB_SAMPLED, 1);
        dlk_job b = *j;
        if (dlk_hash(ls, r, &b) != DLK_OK) {
            DLB_ADD(row, DLB_NOID, 1);                          /* no op 7 / op 12 range: no identity */
        } else {
            const uint32_t c = j->ctx, in = dlk_be32(ls, c + 0x90u);
            t_dlb.ctx = ctx; t_dlb.base = c; t_dlb.out = j->out; t_dlb.size = j->size; t_dlb.row = row;
            t_dlb.bid = (b.k0 ^ (b.k1 * 0x9E3779B97F4A7C15ull)) | 1u;
            t_dlb.h19 = dlb_hblock(ls, in, j->a19, 16u, c);
            t_dlb.hview = dlb_hblock(ls, in, j->a14, 112u, c);
            t_dlb.hbmat = dlb_hblock(ls, in, j->a15, 64u, c);
            if (t_dlb.h19) memcpy(t_dlb.op19, ls + in + j->a19, 16); else memset(t_dlb.op19, 0, 16);
            memcpy(t_dlb.ops, j->ops, 32); t_dlb.nops = j->nops;
            t_bid = (uint32_t)t_dlb.bid | 1u;
        }
    }
    DLS_ADD(DLS_DIAG_T, dls_ticks() - t0);
}
static void dlb_ops_str(const uint8_t* ops, uint32_t n, char* out, size_t cap)
{
    size_t k = 0;
    out[0] = 0;
    for (uint32_t i = 0; i < n && k + 6 < cap; i++)
        k += (size_t)(ops[i] == 0xFFu ? snprintf(out + k, cap - k, i ? " ?" : "?")
                                       : snprintf(out + k, cap - k, i ? " %u" : "%u", ops[i]));
}
static void dlb_q_str(const uint8_t* q, char* out, size_t cap)
{
    float f[4];
    for (int i = 0; i < 4; i++) { const uint32_t u = ((uint32_t)q[4 * i] << 24) | ((uint32_t)q[4 * i + 1] << 16) | ((uint32_t)q[4 * i + 2] << 8) | q[4 * i + 3]; memcpy(&f[i], &u, 4); }
    snprintf(out, cap, "%02x%02x%02x%02x %02x%02x%02x%02x %02x%02x%02x%02x %02x%02x%02x%02x = %.7g %.7g %.7g %.7g",
             q[0], q[1], q[2], q[3], q[4], q[5], q[6], q[7], q[8], q[9], q[10], q[11], q[12], q[13], q[14], q[15],
             (double)f[0], (double)f[1], (double)f[2], (double)f[3]);
}
/* the command writer's entry for a followed batch: the block op 42 left, against the batch's last one */
static __attribute__((noinline)) void dlb_writer(spu_context* ctx)
{
    t_dlb.ctx = NULL;
    if ((ctx->gpr[3]._u32[0] & NC_LSM & ~15u) != t_dlb.base) return;
    const unsigned long long t0 = dls_ticks();
    const uint64_t content = dlk_xxh64(ctx->ls + t_dlb.out, t_dlb.size, 0x424C4Bu);
    const uint32_t slot = (uint32_t)(t_dlb.bid >> 7) & (DLB_MEMO - 1u);
    dlb_ent* e = &g_dlb_memo[slot];
    volatile long* lk = &g_dlb_lock[slot & 255u];
    while (__atomic_exchange_n(lk, 1L, __ATOMIC_ACQUIRE))
        while (__atomic_load_n(lk, __ATOMIC_RELAXED)) _mm_pause();
    int kind = 0;                                                /* 0 not followed before, 1 same block, 2 another */
    unsigned chg = 0;
    uint8_t before[16];
    if (e->bid == t_dlb.bid) {
        kind = e->content == content ? 1 : 2;
        chg = (e->h19 != t_dlb.h19 ? 1u : 0u) | (e->hview != t_dlb.hview ? 2u : 0u) | (e->hbmat != t_dlb.hbmat ? 4u : 0u);
        memcpy(before, e->op19, 16);
    }
    e->bid = t_dlb.bid; e->content = content; e->h19 = t_dlb.h19; e->hview = t_dlb.hview; e->hbmat = t_dlb.hbmat;
    memcpy(e->op19, t_dlb.op19, 16);
    __atomic_store_n(lk, 0L, __ATOMIC_RELEASE);
    unsigned long long* row = t_dlb.row;
    if (kind == 0) DLB_ADD(row, DLB_NEW, 1);
    else if (kind == 1) {
        DLB_ADD(row, DLB_SAME, 1);                               /* ... and what did not matter to it */
        if (chg & 1u) DLB_ADD(row, DLB_S19, 1);
        if (chg & 2u) DLB_ADD(row, DLB_SVIEW, 1);
        if (chg & 4u) DLB_ADD(row, DLB_SBMAT, 1);
    } else {
        DLB_ADD(row, DLB_OTHER, 1);
        if (chg & 1u) DLB_ADD(row, DLB_O19, 1);
        if (chg & 2u) DLB_ADD(row, DLB_OVIEW, 1);
        if (chg & 4u) DLB_ADD(row, DLB_OBMAT, 1);
        if (!chg) DLB_ADD(row, DLB_ONONE, 1);
        static volatile long said;
        if (__atomic_add_fetch(&said, 1L, __ATOMIC_RELAXED) <= 8) {
            char ops[160], q0[96], q1[96];
            dlb_ops_str(t_dlb.ops, t_dlb.nops, ops, sizeof ops);
            dlb_q_str(before, q0, sizeof q0);
            dlb_q_str(t_dlb.op19, q1, sizeof q1);
            fprintf(stderr, "[drawless] job: batch %08X (program %s) made another block (%u bytes) than the last time; "
                            "since then op 19's block %s (%s -> %s), the camera block %s, the batch matrix %s\n",
                    (unsigned)t_dlb.bid, ops, t_dlb.size, (chg & 1u) ? "changed" : "is the same", q0, q1,
                    (chg & 2u) ? "changed" : "is the same", (chg & 4u) ? "changed" : "is the same");
            fflush(stderr);
        }
    }
    DLS_ADD(DLS_DIAG_T, dls_ticks() - t0);
}

/* op 42's first attribute call: count, and with 3 / 4 the key and the kept block (sets t_dls) */
static __attribute__((noinline)) void dls_first(spu_context* ctx, int m)
{
    const uint8_t* ls = ctx->ls;
    dlk_regs r;
    r.r0 = ctx->gpr[0]._u32[0]; r.r3 = ctx->gpr[3]._u32[0]; r.r4 = ctx->gpr[4]._u32[0]; r.r8 = ctx->gpr[8]._u32[0];
    r.r9 = ctx->gpr[9]._u32[0]; r.r10 = ctx->gpr[10]._u32[0]; r.r11 = ctx->gpr[11]._u32[0]; r.r12 = ctx->gpr[12]._u32[0];
    r.r13 = ctx->gpr[13]._u32[0]; r.r82 = ctx->gpr[82]._u32[0]; r.r91 = ctx->gpr[91]._u32[0];
    dlk_job j;
    if (dlk_block(ls, &r, &j) != DLK_OK) { DLS_ADD(DLS_CONV, 1); DLS_ADD(DLS_NOT_GUARD, m >= 3); return; }
    DLS_ADD(DLS_CONV, 1); DLS_ADD(DLS_CONV_BYTES, j.size);
    if (j.icount == 0) { DLS_ADD(DLS_ZERO, 1); DLS_ADD(DLS_ZERO_BYTES, j.size); }
    dlb_job(ctx, &r, &j);                                        /* the diagnostics (1-4) */
    if (g_dls_mode < 3) return;
    if (NC_UNLIKELY(g_dls_ab)) {
        static SPU_THREAD_LOCAL unsigned n;
        static SPU_THREAD_LOCAL int on;
        if ((n++ & 63u) == 0) on = ps3_ab_on("drawless") == 1;
        if (!on) return;
    }
    if (NATIVE_GEO_IRQ_PENDING(ctx) || (g_spu_ls_rdiag | g_spu_ls_wdiag) != 0 || !ncc_ok(ctx, NCC_IMAGE)) { DLS_ADD(DLS_NOT_GUARD, 1); return; }
    const unsigned long long t0 = dls_ticks();
    const int e = dlk_key(ls, &r, &j);
    const unsigned long long t1 = dls_ticks();
    DLS_ADD(DLS_HASH_T, t1 - t0);
    if (e != DLK_OK) { DLS_ADD(e == DLK_PROGRAM ? DLS_NOT_PROG : DLS_NOT_GUARD, 1); return; }
    DLS_ADD(DLS_KEYED, 1); DLS_ADD(DLS_HASH_BYTES, j.prog_len + (j.in_hi - j.in_lo) + 2u * r.r12 + 4u + 4u * r.r91);
    t_dls.ctx = ctx; t_dls.base = j.ctx; t_dls.out = j.out; t_dls.size = j.size; t_dls.n = r.r91;
    t_dls.k0 = j.k0; t_dls.k1 = j.k1; t_dls.r = r; t_dls.state = DLS_RECORD;
    dlk_stripe* s = dls_stripe_of(j.k0);
    dlk_lock(s);
    const dlk_ent* hit = dlk_find(s, j.k0, j.k1);
    if (hit && m == 3) {
        memcpy(ctx->ls + j.out, dlk_bytes(s, hit), j.size);
        t_dls.state = DLS_SKIP;
    } else if (hit) {
        t_dls.state = DLS_CHECK;
    }
    dlk_unlock(s);
    if (t_dls.state == DLS_SKIP) { DLS_ADD(DLS_HIT, 1); DLS_ADD(DLS_HIT_BYTES, j.size); DLS_ADD(DLS_COPY_T, dls_ticks() - t1); }
}

/* the command writer's entry (0x1036C, r3 = the job's context): keep or check what op 42 left in the block.
 * The key is taken again from the local store as it is now (the same bytes: op 42 writes none of them, the unit
 * test checks it on the 24 jobs), so a state left over from a job that never got here keeps nothing wrong. */
static __attribute__((noinline)) void dls_writer(spu_context* ctx)
{
    const uint32_t state = t_dls.state;
    t_dls.ctx = NULL; t_dls.state = DLS_NONE;
    if ((ctx->gpr[3]._u32[0] & NC_LSM & ~15u) != t_dls.base || (state != DLS_RECORD && state != DLS_CHECK)) return;
    const uint8_t* blk = ctx->ls + t_dls.out;
    const uint32_t len = t_dls.size;
    if (len > DLK_MAX) { DLS_ADD(DLS_NOROOM, 1); return; }
    {
        dlk_job j;
        const unsigned long long t0 = dls_ticks();
        const int e = dlk_key(ctx->ls, &t_dls.r, &j);
        DLS_ADD(DLS_HASH_T, dls_ticks() - t0);
        if (e != DLK_OK || j.k0 != t_dls.k0 || j.k1 != t_dls.k1) { DLS_ADD(DLS_NOT_GUARD, 1); return; }
    }
    dlk_stripe* s = dls_stripe_of(t_dls.k0);
    int differs = -1;
    dlk_lock(s);
    if (state == DLS_CHECK) {
        const dlk_ent* e = dlk_find(s, t_dls.k0, t_dls.k1);
        if (e) {
            const uint8_t* kept = dlk_bytes(s, e);
            differs = 0;
            if (memcmp(kept, blk, len)) { uint32_t i = 0; while (kept[i] == blk[i]) i++; differs = (int)i + 1; }
        }
    }
    if (differs != 0) { dlk_store(s, t_dls.k0, t_dls.k1, blk, len); DLS_ADD(DLS_STORED, 1); }
    dlk_unlock(s);
    if (differs == 0) DLS_ADD(DLS_SAME, 1);
    else if (differs > 0) {
        const unsigned long long n = __atomic_add_fetch(&g_dls_c[DLS_DIFF], 1ull, __ATOMIC_RELAXED);
        if (n <= 8) {
            fprintf(stderr, "[drawless] DIFFERENT (job): op 42's block of %u bytes (stride %u, %u attributes) is not the one kept "
                    "under its key %016llX from byte %d on; the fresh one is kept\n", len, (unsigned)(t_dls.k1 >> 32) & 0xFFFFu,
                    (unsigned)(t_dls.k1 >> 48), (unsigned long long)t_dls.k0, differs - 1);
            fflush(stderr);
        }
    }
}

/* 0x57D8: one vertex attribute of op 42 into the interleaved block */
static SPU_SV void dls_57D8(spu_context* ctx)
{
    const int m = dl_on();
    if (m && ctx->gpr[0]._u32[0] == 0x5C90u) {
        const uint32_t k = ctx->gpr[82]._u32[0];
        if (k == 1u) {
            t_dls.ctx = NULL; t_dls.state = DLS_NONE;
            t_dlb.ctx = NULL; t_bid = 0;
            dls_first(ctx, m);
            if (t_dls.ctx == ctx && t_dls.state == DLS_SKIP) SPU_RET(ctx);
        } else if (t_dls.ctx == ctx && t_dls.state == DLS_SKIP && k <= t_dls.n && ctx->gpr[9]._u32[0] == t_dls.out) {
            SPU_RET(ctx);                                      /* the block is in place: no conversion */
        }
    }
    __attribute__((musttail)) return NC_ORIG(000057D8)(ctx);
}
SPU_SV void NC_NATIVE(000057D8)(spu_context* ctx)
{
#ifdef CK_HERE
    if (NC_UNLIKELY(t_ck.ctx == ctx) && (t_ck.state == CKJ_LIST || (t_ck.blind && t_ck.state == CKJ_MAKE)) && ctx->gpr[82]._u32[0] == 1u && ctx->gpr[0]._u32[0] == 0x5C90u) ck_block(ctx);
#endif
    if (NC_LIKELY(g_dl_on == 0)) { __attribute__((musttail)) return NC_ORIG(000057D8)(ctx); }
    __attribute__((musttail)) return dls_57D8(ctx);
}

static SPU_SV void nc_0001036C(spu_context* ctx)
{
#ifdef CK_HERE
    if (NC_UNLIKELY(t_ck.ctx == ctx)) ck_writer(ctx);
#endif
    if (NC_UNLIKELY(t_dls.ctx == ctx)) dls_writer(ctx);      /* GT5_DRAWLESS=3 / 4: keep or check op 42's block */
    if (NC_UNLIKELY(t_dlb.ctx == ctx)) dlb_writer(ctx);      /* GT5_DRAWLESS diagnostics: a followed batch's block */
    if (NC_UNLIKELY(dl_on())) { t_dl.ctx = ctx; t_dl.base = ctx->gpr[3]._u32[0] & NC_LSM & ~15u; t_dl.bid = t_bid; t_bid = 0; }
    if (NC_UNLIKELY(t_f6.ctx == ctx)) nc_f6_done(ctx);
    /* no mode test: a batch culled in an "on" period of PS3_AB_WHAT=cull still gets its tag in an "off" one */
    if (NC_LIKELY(t_pend.ctx != ctx)) {
        if (NC_UNLIKELY(g_nc_mode > 0)) nc_report();
        __attribute__((musttail)) return NC_ORIG(0001036C)(ctx);
    }
    {
        const uint8_t* ls = ctx->ls;
        const uint32_t base = ctx->gpr[3]._u32[0] & NC_LSM & ~15u;
        const uint32_t list = nc_be32(ls, base + 0x110), iend = nc_be32(ls, base + 0x114), ibeg = nc_be32(ls, base + 0x118);
        const uint32_t count = iend - ibeg;
        if ((list & NC_LSM) == (t_pend.list & NC_LSM) && count % 3u == 0 && count / 3u <= t_pend.ntri &&
            (t_pend.kept == 0xFFFFFFFFu || count == 3u * t_pend.kept)) {
            if ((t_pend.rule >> 8) == 2 && !(t_pend.rule & 0x10u)) {
                NC_ADD(NC_CMP_DRAWS, 1); NC_ADD(NC_CMP_ACT_KEPT, count / 3u);
                if (count / 3u == t_pend.model_kept) NC_ADD(NC_CMP_SAME, 1); else NC_ADD(NC_CMP_DIFF, 1);
                if (t_pend.has_map) { NC_ADD(NC_VERTS_ALL, t_pend.used_all); NC_ADD(NC_VERTS_USED_PS3, nc_be32(ls, base + 0x344)); }
            }
            t_pend.kept = count / 3u;
            t_pend.base = base;                       /* the tag goes out at 0x1011C */
            if (!count) t_pend.ctx = NULL;            /* nothing kept: no draw, no emitter call */
        } else {
            t_pend.ctx = NULL;
            NC_ADD(NC_TAG_NOMATCH, 1);
        }
    }
    nc_report();
    __attribute__((musttail)) return NC_ORIG(0001036C)(ctx);
}
SPU_SV void NC_NATIVE(0001036C)(spu_context* ctx)
{
    if (NC_UNLIKELY(np_on())) { np_enter(ctx, NP_WRITER); nc_0001036C(ctx); np_leave(ctx); return; }
    __attribute__((musttail)) return nc_0001036C(ctx);
}

static SPU_SV void nc_0001011C(spu_context* ctx)
{
#ifdef CK_HERE
    if (NC_UNLIKELY(t_ck.ctx == ctx) && t_ck.state == CKJ_PUT) ck_emit(ctx);
#endif
    if (NC_UNLIKELY(t_dl.ctx == ctx)) dl_put(ctx);            /* GT5_DRAWLESS */
    if (NC_LIKELY(t_pend.ctx != ctx) || NC_UNLIKELY(!t_pend.base)) { __attribute__((musttail)) return NC_ORIG(0001011C)(ctx); }
    {
        const uint8_t* ls = ctx->ls;
        const uint32_t base = t_pend.base;
        const uint32_t count = ctx->gpr[5]._u32[0];
        t_pend.ctx = NULL;
        if (ctx->gpr[4]._u32[0] == 0x1824u && ctx->gpr[6]._u32[0] == 5u && count && count == 3u * t_pend.kept &&
            (nc_be32(ls, base + 0x110) & NC_LSM) == (t_pend.list & NC_LSM)) {
            const uint32_t list = t_pend.list;
            const uint32_t first3 = (nc_be16(ls, list) << 20) ^ (nc_be16(ls, list + 2) << 10) ^ nc_be16(ls, list + 4);
            rsx_cull_tag_put(nc_be32(ls, base + 0x11C), count, first3, t_pend.rule);
            NC_ADD(NC_TAGS, 1);
        } else {
            NC_ADD(NC_TAG_NOMATCH, 1);
        }
    }
    __attribute__((musttail)) return NC_ORIG(0001011C)(ctx);
}
SPU_SV void NC_NATIVE(0001011C)(spu_context* ctx)
{
    if (NC_UNLIKELY(np_on())) { np_enter(ctx, NP_EMIT); nc_0001011C(ctx); np_leave(ctx); return; }
    __attribute__((musttail)) return nc_0001011C(ctx);
}
