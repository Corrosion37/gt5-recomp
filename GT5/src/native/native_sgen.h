/* native_sgen.h -- the run-time half of a WWS job that sgen_gen.py has written as ordinary C at build time from this
 * copy's own game files (sgen_<image>_gen.inc). Included by src/native/sgen_<image>.c, which defines SG_IMG_NAME and
 * SG_ENV and then SG_HOOK(...) for the job's entry.
 *
 * Switch, per image, read once: SG_ENV (else GT5_SGEN, else 1)
 *   0  the lifted job (as before)
 *   1  the generated job (default; one job in 4,096 still runs lifted, so that the log can say what the difference is)
 *   2  the generated job, always
 * Log: "[sgen] <image> runs as native code (...)" once, and every 10 s while it runs:
 *   "[sgen] <image>: N jobs as native code, N us each; N jobs as lifted code, N us each; longest N us"
 * GT5_SGEN_AB=1: every other second of the game with the lifted job, and both averages in that line (a measurement).
 *
 * Built with -DSG_CHECK from a file generated with --check, everything the generator takes for granted is tested where it
 * is used (deck1221/mdl/NOTES.md); never in a build for players: it costs more than the generated code saves. */
#ifndef NATIVE_SGEN_H
#define NATIVE_SGEN_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "spu_recomp.h"          /* the image's own lifted header (its folder is on the include path) */
#include "spu_helpers.h"

#define SG_RARE(c) __builtin_expect(!!(c), 0)
#define SG_FN static inline __attribute__((always_inline))
#define SG_COLD static __attribute__((noinline, cold))

/* ---- a quadword: its four words in the program's order, each in the host's byte order (as a u128 of the runtime) */
#if defined(__x86_64__) || defined(_M_X64)
typedef __m128i sgq;
SG_FN u128 SGU(sgq q) { u128 r; memcpy(&r, &q, 16); return r; }
SG_FN sgq SGO(u128 v) { sgq r; memcpy(&r, &v, 16); return r; }
#define SGW(q, i) ((uint32_t)_mm_extract_epi32((q), (i)))
#define SGP(w) _mm_cvtsi32_si128((int)(w))
#define SGK(a, b, c, d) _mm_setr_epi32((int)(a), (int)(b), (int)(c), (int)(d))
SG_FN sgq sg_lq(const uint8_t* p)
{ return _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)p), _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12)); }
SG_FN void sg_sq(uint8_t* p, sgq q)
{ _mm_storeu_si128((__m128i*)p, _mm_shuffle_epi8(q, _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12))); }
#else
typedef u128 sgq;
#define SGU(q) (q)
#define SGO(v) (v)
#define SGW(q, i) ((q)._u32[i])
SG_FN sgq SGK(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { u128 r; r._u32[0] = a; r._u32[1] = b; r._u32[2] = c; r._u32[3] = d; return r; }
#define SGP(w) SGK((w), 0, 0, 0)
SG_FN sgq sg_lq(const uint8_t* p) { u128 r; memcpy(&r, p, 16); for (int i = 0; i < 4; i++) r._u32[i] = __builtin_bswap32(r._u32[i]); return r; }
SG_FN void sg_sq(uint8_t* p, sgq r) { for (int i = 0; i < 4; i++) r._u32[i] = __builtin_bswap32(r._u32[i]); memcpy(p, &r, 16); }
#endif

/* ---- local store. An address is any 32-bit sum; SGA: a field k bytes behind it (k small), SGQ: in or behind its
 * quadword, SGR: k bytes behind it but inside its quadword, round the end; SGS: behind the stack pointer, which the entry
 * has looked at; SGC: a fixed place. */
#define SG_LS (ctx->ls_store)
/* (How far outside the local store a field can lie, with a wild address, is held against the pads around it: SGEN_REACH.) */
#define SGA(x, k) (SG_LS + (((uint32_t)(x)) & 0x3FFFFu) + (ptrdiff_t)(k))
#define SGQ(x, k) (SG_LS + (((uint32_t)(x)) & 0x3FFF0u) + (ptrdiff_t)(k))
#define SGR(x, k) (SG_LS + (((uint32_t)(x)) & 0x3FFF0u) + (((uint32_t)(x) + (uint32_t)(k)) & 15u))
#define SGS(x, k) (SG_LS + (uint32_t)(x) + (ptrdiff_t)(k))
#define SGC(x) (SG_LS + (x))
SG_FN uint32_t SGL4(const uint8_t* p) { uint32_t w; memcpy(&w, p, 4); return __builtin_bswap32(w); }
SG_FN uint32_t SGL2(const uint8_t* p) { uint16_t w; memcpy(&w, p, 2); return __builtin_bswap16(w); }
SG_FN uint32_t SGL1(const uint8_t* p) { return *p; }
#define SGLQ(p) sg_lq(p)
SG_FN void SGS4(uint8_t* p, uint32_t w) { w = __builtin_bswap32(w); memcpy(p, &w, 4); }
SG_FN void SGS2(uint8_t* p, uint32_t w) { const uint16_t h = __builtin_bswap16((uint16_t)w); memcpy(p, &h, 2); }
SG_FN void SGS1(uint8_t* p, uint32_t w) { *p = (uint8_t)w; }
#define SGSQ(p, q) sg_sq((p), (q))

/* ---- operations whose helper works on quadwords only */
SG_FN uint32_t sg_shl(uint32_t x, uint32_t n) { n &= 63; return n > 31 ? 0 : x << n; }
SG_FN uint32_t sg_rotm(uint32_t x, uint32_t n) { n = (0u - n) & 63; return n > 31 ? 0 : x >> n; }
SG_FN uint32_t sg_rotma(uint32_t x, uint32_t n) { n = (0u - n) & 63; return (uint32_t)((int32_t)x >> (n > 31 ? 31 : n)); }
SG_FN uint32_t sg_rot(uint32_t x, uint32_t n) { n &= 31; return n ? (x << n) | (x >> (32 - n)) : x; }
SG_FN uint32_t sg_clz(uint32_t x) { return x ? (uint32_t)__builtin_clz(x) : 32; }
SG_FN uint32_t sg_gb4(uint32_t w) { return (w >> 21 & 8) | (w >> 14 & 4) | (w >> 7 & 2) | (w & 1); }
SG_FN uint32_t sg_ins1(uint32_t w, uint32_t b, uint32_t a, uint32_t i)
{ if ((a >> 2 & 3) != i) return w; const uint32_t s = 24 - 8 * (a & 3); return (w & ~(0xFFu << s)) | (b & 0xFFu) << s; }
SG_FN uint32_t sg_ins2(uint32_t w, uint32_t h, uint32_t a, uint32_t i)
{ if ((a >> 2 & 3) != i) return w; const uint32_t s = a & 2 ? 0 : 16; return (w & ~(0xFFFFu << s)) | (h & 0xFFFFu) << s; }

/* ---- channels: the transfer registers are the context's */
#define SGWR_MFC_LSA(x) ((void)(ctx->mfc_lsa = (x)))
#define SGWR_MFC_EAH(x) ((void)(ctx->mfc_eah = (x)))
#define SGWR_MFC_EAL(x) ((void)(ctx->mfc_eal = (x)))
#define SGWR_MFC_Size(x) ((void)(ctx->mfc_size = (x)))
#define SGWR_MFC_TagID(x) ((void)(ctx->mfc_tag = (x) & 0x1Fu))
#define SGWR_MFC_WrTagMask(x) ((void)(ctx->mfc_tag_mask = (x)))
#define SGWR_MFC_WrTagUpdate(x) spu_mfc_tagupd(ctx, (x))
#define SGWR_MFC_Cmd(x) spu_mfc_cmd(ctx, (x))
#define SGRD_MFC_RdTagStat (ctx->mfc_tag_status)
#define SGRD_MFC_RdAtomicStat (ctx->atomic_stat)
#define SGRD_SPU_RdMachStat 1u           /* interrupts are on: the job never leaves them off (sg_poll) */
#define SGRD_SPU_RdDec ((spu_rdch)(ctx, SPU_RdDec)._u32[0])
#define SGRD(ch) SGRD_##ch

/* ---- the job's way out where the program stops itself, or goes where it never should */
extern int spu_job_give_up(spu_context* ctx, const char* why);
extern void spu_restart_dispatch(spu_context* ctx);
SG_COLD void sg_stop(spu_context* ctx, uint32_t pc, uint32_t code)
{
    ctx->pc = pc; ctx->stop_code = code; ctx->status = SPU_STATUS_STOPPED_BY_STOP;
    spu_stop(ctx);                                       /* stop 1: back to the job's manager, from there */
    if (spu_job_give_up(ctx, "a stop inside native code")) spu_restart_dispatch(ctx);
    ctx->status = SPU_STATUS_STOPPED_BY_STOP;
    spu_halt(ctx);
    abort();
}
#define sg_dead(ctx, pc) sg_stop((ctx), (pc), 0x3FFFu)
/* Where a procedure can come round to itself: the entry has looked at the stack pointer once, from there on nobody masks it. */
#define SG_DEEP(ctx, sp, pc) do { if (SG_RARE((sp) - 0x8000u >= 0x38000u)) sg_dead((ctx), (pc)); } while (0)

static uint32_t sg_bi_r0;
typedef SPU_SV void (*sg_fn)(spu_context*);

/* The program would switch its interrupts on again here, and one waits: the job manager's handler runs now, on the stack
 * below the job's, as from the lifted code: a call of a function that only returns takes it. */
SG_COLD void sg_poll(spu_context* ctx, uint32_t sp)
{
    const u128 r0 = ctx->gpr[0], r1 = ctx->gpr[1];
    const uint32_t back = (sg_bi_r0 + 0x10u) & SPU_LS_MASK;
    const int32_t si = (int32_t)ctx->image_id;
    ctx->gpr[1]._u32[0] = sp;
    ctx->gpr[0]._u32[0] = back;
    ctx->int_enable = 1;
    ctx->pc = sg_bi_r0;
    g_spu_trampoline_fn = spu_indirect_branch;
    ctx->host_depth++; spu_drain_call(ctx, back); ctx->host_depth--; spu_img_restore(ctx, si);
    ctx->gpr[0] = r0; ctx->gpr[1] = r1;
}
#define SGPOLL(sp) do { if (SG_RARE(ctx->event_status & ctx->event_mask)) sg_poll(ctx, (sp)); } while (0)

/* A call through a pointer to code outside the image: the job manager's functions, lifted. */
static long long sg_strange;
static __attribute__((noinline)) void sg_ocall(spu_context* ctx, uint32_t t, uint32_t sp, uint32_t ret)
{
    const u128 r0 = ctx->gpr[0], r1 = ctx->gpr[1];
    const int32_t si = (int32_t)ctx->image_id;
    ctx->gpr[1]._u32[0] = sp;
    memset(&ctx->gpr[0], 0, 16); ctx->gpr[0]._u32[0] = ret;
    ctx->pc = t & 0x3FFFCu;
    ctx->host_depth++; spu_indirect_branch(ctx); spu_drain_call(ctx, ret); ctx->host_depth--; spu_img_restore(ctx, si);
    ctx->gpr[0] = r0; ctx->gpr[1] = r1;
}
static void sg_icall(spu_context* ctx, uint32_t t, uint32_t sp, uint32_t ret);

#ifdef SG_TRACE               /* (from a file generated with --trace) every procedure entered and every transfer, one line each */
SG_COLD int sg_tron(void) { static int on = -1; if (on < 0) on = getenv("SG_TRACE") != NULL; return on; }
SG_COLD void sg_enter(spu_context* ctx, uint32_t pc)
{
    static long long n, dump = -2; const uint8_t* const p = ctx->ls_store;
    if (dump == -2) { const char* e = getenv("SG_DUMP"); dump = e ? atoll(e) : -1; }
    if (n++ == dump) { FILE* f = fopen(getenv("SG_DUMPFILE"), "wb"); fwrite(p, 1, SPU_LS_SIZE, f); fclose(f); }
    uint64_t h = 1; for (uint32_t a = 0x4000; a < 0x3D000; a += 8) { uint64_t w; memcpy(&w, p + a, 8); h = (h ^ w) * 0x9E3779B97F4A7C15ull; h ^= h >> 29; }
    fprintf(stderr, "E %05X %016llX\n", pc, (unsigned long long)h);
}
#  define SG_ENTER(pc) do { if (sg_tron()) sg_enter(ctx, (pc)); } while (0)
#  define SG_ARGS(pc, a, x, b, y, c, z, d, u, e, v, f, w, g, t) do { if (sg_tron()) fprintf(stderr, "A %05X %d%d%d%d%d%d%d %X %X %X %X %X %X %X\n", (pc), \
        x, y, z, u, v, w, t, a, b, c, d, e, f, g); } while (0)
#  undef SGWR_MFC_Cmd
#  define SGWR_MFC_Cmd(x) do { if (sg_tron()) fprintf(stderr, "D %X %X %X %X\n", (unsigned)(x), ctx->mfc_lsa, ctx->mfc_eal, ctx->mfc_size); spu_mfc_cmd(ctx, (x)); } while (0)
#endif

#if defined(SG_PROVE) && !defined(SG_TRACE)        /* (the proof: both sides are stopped at the same transfer) */
#  undef SGWR_MFC_Cmd
#  define SGWR_MFC_Cmd(x) do { if (++g_sg_dma == g_sg_dmax) spu_halt(ctx); spu_mfc_cmd(ctx, (x)); } while (0)
#endif

#ifdef SG_CHECK
static long long sg_chk_n, sg_chk_bad;
SG_COLD void sg_same_bad(uint32_t at, const uint8_t* p, sgq q)
{
    const u128 v = SGU(q), w = SGU(sg_lq(p));
    if (__atomic_add_fetch(&sg_chk_bad, 1, __ATOMIC_RELAXED) <= 20)
        fprintf(stderr, "[sgen] CHECK 0x%05X: memory %08X %08X %08X %08X, the program's %08X %08X %08X %08X\n", at,
                w._u32[0], w._u32[1], w._u32[2], w._u32[3], v._u32[0], v._u32[1], v._u32[2], v._u32[3]);
}
#  define SG_SAME(p, q, at) do { const u128 _a = SGU(sg_lq(p)), _b = SGU(q); sg_chk_n++; if (memcmp(&_a, &_b, 16)) sg_same_bad(at, (p), (q)); } while (0)
#endif

/* What native_skept.h has to do where a job begins and ends, and to say with the line below. */
#define SG_JOB_BEGIN() ((void)0)
#define SG_JOB_END() ((void)0)
static void (*sg_more)(void);

/* ---- the switch and the log line */
static int sg_mode = -1, sg_ab;
static __thread unsigned sg_nth;
static long long sg_jobs[2], sg_ns[2], sg_max;
static double sg_qpf;
#ifdef _WIN32
union _LARGE_INTEGER;   /* here, not first inside a parameter list: there each is a type of its own, which clang 21 refuses (#212) */
__declspec(dllimport) int __stdcall QueryPerformanceCounter(union _LARGE_INTEGER*);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(union _LARGE_INTEGER*);
SG_FN long long sg_clock(void) { long long t; QueryPerformanceCounter((union _LARGE_INTEGER*)&t); return t; }
SG_COLD double sg_clock_us(void) { long long f; QueryPerformanceFrequency((union _LARGE_INTEGER*)&f); return 1e6 / (double)f; }
#else
SG_FN long long sg_clock(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ll + t.tv_nsec; }
SG_COLD double sg_clock_us(void) { return 1e-3; }
#endif
SG_COLD void sg_read_mode(void)
{
    const char* e = getenv(SG_ENV);
    if (!e || !*e) e = getenv("GT5_SGEN");
    const char* a = getenv("GT5_SGEN_AB");
    sg_qpf = sg_clock_us();
    sg_ab = a && *a && *a != '0';
    __atomic_store_n(&sg_mode, !e || !*e ? 1 : *e == '0' ? 0 : *e == '2' ? 2 : 1, __ATOMIC_RELEASE);
}
/* does the job that begins at t0 run as native code? */
SG_FN int sg_pick(long long t0)
{
#ifdef SG_PROVE
    return 1;
#endif
    if (SG_RARE(sg_ab)) return sg_mode && ((long long)((double)t0 * sg_qpf * 1e-6) & 1);
    return sg_mode == 2 || (sg_mode && (++sg_nth & 4095));
}
SG_COLD void sg_print(void)
{
    static long long pj[2], pn[2];
    long long j[2], n[2];
    for (int k = 0; k < 2; k++) {
        const long long a = __atomic_load_n(&sg_jobs[k], __ATOMIC_RELAXED), b = __atomic_load_n(&sg_ns[k], __ATOMIC_RELAXED);
        j[k] = a - pj[k]; n[k] = b - pn[k]; pj[k] = a; pn[k] = b;
    }
    const long long m = __atomic_exchange_n(&sg_max, 0, __ATOMIC_RELAXED);
    if (!j[0] && !j[1]) return;
    fprintf(stderr, "[sgen] %s:", SG_IMG_NAME);
    if (j[1]) fprintf(stderr, " %lld jobs as native code, %.0f us each", j[1], (double)n[1] * sg_qpf / (double)j[1]);
    if (j[0]) fprintf(stderr, "%s %lld jobs as lifted code, %.0f us each", j[1] ? ";" : "", j[0], (double)n[0] * sg_qpf / (double)j[0]);
    fprintf(stderr, "; longest %.0f us", (double)m * sg_qpf);
    if (sg_strange) fprintf(stderr, "; calls the generator did not know %lld", sg_strange);
    fprintf(stderr, "\n"); fflush(stderr);
    if (sg_more) sg_more();
}
SG_FN void sg_done(int native, long long t0)
{
    static long long next; static volatile int lock;
    const long long t = sg_clock(), d = t - t0;
    __atomic_add_fetch(&sg_jobs[native], 1, __ATOMIC_RELAXED);
    __atomic_add_fetch(&sg_ns[native], d, __ATOMIC_RELAXED);
    if (SG_RARE(d > sg_max)) __atomic_store_n(&sg_max, d, __ATOMIC_RELAXED);
    if (SG_RARE(t >= next) && !__atomic_exchange_n(&lock, 1, __ATOMIC_ACQUIRE)) {
        if (t >= next) { if (next) sg_print(); next = t + (long long)(10e6 / sg_qpf); }
        __atomic_store_n(&lock, 0, __ATOMIC_RELEASE);
    }
}

#ifdef SG_TRACE
#  define SG_RUN(ctx, E) do { if (getenv("SG_INTERP")) sg_tr_interp(ctx, E); else SGEN_ENTRY(ctx); } while (0)
#elif defined(SG_PROVE)
#  define SG_RUN(ctx, E) do { if (g_sg_side) sg_tr_interp(ctx, E); else SGEN_ENTRY(ctx); } while (0)
#else
#  define SG_RUN(ctx, E) SGEN_ENTRY(ctx)
#endif
#define SG_CAT4(a, b, c, d) a##b##c##d
#define SG_HOOK_LIFTED(img, addr) \
    SPU_SV void SG_CAT4(gt5_, img, _spu_func_, addr##_orig_sv)(spu_context* ctx); \
    SPU_SV void SG_CAT4(gt5_, img, _spu_func_, addr##_sv)(spu_context* ctx) { \
        static int said; if (!said) { said = 1; fprintf(stderr, "[sgen] %s stays lifted code (not generated in this build)\n", SG_IMG_NAME); } \
        SG_CAT4(gt5_, img, _spu_func_, addr##_orig_sv)(ctx); }
#define SG_HOOK(img, addr) \
    _Static_assert(SGEN_REACH_LO <= SPU_LS_PAD && SGEN_REACH_HI + 16 <= SPU_LS_PAD && SGEN_FRAMES < 0x8000, "spu_context.h: SPU_LS_PAD"); \
    static void sg_icall(spu_context* ctx, uint32_t t, uint32_t sp, uint32_t ret) { \
        const uint32_t k = ((t & 0x3FFFCu) - SG_LO) >> 2; \
        SG_DEEP(ctx, sp, t & 0x3FFFCu); \
        if (__builtin_expect(k < sizeof sg_tab / sizeof sg_tab[0] && sg_tab[k], 1)) { \
            ctx->gpr[1]._u32[0] = sp; sg_tab[k](ctx); return; } \
        if (__atomic_add_fetch(&sg_strange, 1, __ATOMIC_RELAXED) <= 8) \
            fprintf(stderr, "[sgen] %s: a call to 0x%05X, which the generator did not know (return 0x%05X)\n", SG_IMG_NAME, t & 0x3FFFCu, ret); \
        sg_ocall(ctx, t, sp, ret); } \
    SPU_SV void SG_CAT4(gt5_, img, _spu_func_, addr##_orig_sv)(spu_context* ctx); \
    SPU_SV void SG_CAT4(gt5_, img, _spu_func_, addr##_sv)(spu_context* ctx) { \
        if (SG_RARE(sg_mode < 0)) { sg_read_mode(); sg_bi_r0 = SGEN_BI_R0; \
            fprintf(stderr, "[sgen] %s runs as %s (generated: %d procedures)\n", SG_IMG_NAME, \
                    sg_mode ? "native code" : "lifted code (switched off)", SGEN_PROCS); fflush(stderr); } \
        const uint32_t E = ctx->gpr[0]._u32[0] & SPU_LS_MASK & ~3u, sp = ctx->gpr[1]._u32[0]; \
        const long long t0 = sg_clock(); \
        const int native = sg_pick(t0) && ctx->ls == ctx->ls_store && \
                           !(sp & 15u) && sp - 0x8000u < 0x38000u - 32u && g_spu_ch_inline != 0; \
        if (!native) { SG_CAT4(gt5_, img, _spu_func_, addr##_orig_sv)(ctx); sg_done(0, t0); return; } \
        const u128 r1 = ctx->gpr[1]; \
        SG_JOB_BEGIN(); SG_RUN(ctx, E); SG_JOB_END(); \
        ctx->gpr[1] = r1; ctx->gpr[0]._u32[0] = E; \
        ctx->pc = E; \
        if (ctx->host_depth == 0) g_spu_trampoline_fn = spu_indirect_branch; \
        sg_done(1, t0); \
    }
#endif
