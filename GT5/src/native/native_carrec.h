/*
 * native_carrec.h -- GT5_CAR_REC=<file>: whole pictures' car jobs written to a file (part of native_w018CAD00.c). For
 * development: what a race's car parts are made of, and the same jobs again outside the game (wip_v0102/deck1221/max/rig).
 *
 * Once a race's worth of car jobs comes (GT5_CAR_REC_MIN a picture, default 150) every GT5_CAR_REC_S seconds (default 10)
 * all jobs of three pictures' time are noted, GT5_CAR_REC_N times (default 10): the job's input as it lies in local store (the
 * gathered pieces and the list that says where each came from) and the job's own block. Pictures are counted by the graphics
 * side, so three of them hold two built ones whole. About 18 KB a job, 10-40 MB a time, kept in memory and written between
 * the times by a thread of its own. The jobs themselves run as always. Off (the default): one test a job.
 *
 * The file: records one after the other, little-endian: cr_rec, then `ctx` bytes from the job's block (big-endian words, as
 * in local store), `data` bytes of input, `list` bytes of its list (size, address: 8 bytes a piece).
 */
#ifndef _WIN32
#  include <time.h>
#endif
typedef struct {
    uint32_t magic, bytes, seq, window;          /* 'GCR1'; the whole record; which job of the run; which time */
    uint32_t picture, thread, ctx, data, list;   /* rsx_kept_pictures() then; the sizes of what follows */
    uint32_t base, in, spu;                      /* the block's and the input's place in local store; the SPU's number */
    uint64_t us;                                 /* since the first record */
} cr_rec;
#define CR_CTX   0x200u
#define CR_MOST  (192u << 20)
static int g_cr_on = -1;
static uint8_t* g_cr_buf;
static volatile long long g_cr_at;               /* bytes taken in this window; >= CR_MOST: no more */
static volatile long g_cr_busy, g_cr_state;      /* 0 waiting, 1 noting, 2 the writer has it */
static volatile uint32_t g_cr_from, g_cr_seq, g_cr_window, g_cr_jobs, g_cr_pic;
static uint32_t g_cr_min = 150, g_cr_n = 10;
static unsigned long long g_cr_every = 10000000ull, g_cr_next, g_cr_t0;
static const char* g_cr_file;

static unsigned long long cr_us(void)
{
#ifdef _WIN32
    return GetTickCount64() * 1000ull;
#else
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long long)t.tv_sec * 1000000ull + (unsigned long long)t.tv_nsec / 1000ull;
#endif
}
static __attribute__((noinline)) int cr_init(void)
{
    static volatile long once;
    if (__atomic_exchange_n(&once, 1L, __ATOMIC_ACQ_REL)) { while (__atomic_load_n(&g_cr_on, __ATOMIC_ACQUIRE) < 0) _mm_pause(); return g_cr_on; }
    int on = 0;
    g_cr_file = getenv("GT5_CAR_REC");
    if (g_cr_file && *g_cr_file) {
        const char* e;
        if ((e = getenv("GT5_CAR_REC_MIN")) && *e) g_cr_min = (uint32_t)atoi(e);
        if ((e = getenv("GT5_CAR_REC_N")) && *e) g_cr_n = (uint32_t)atoi(e);
        if ((e = getenv("GT5_CAR_REC_S")) && *e) g_cr_every = (unsigned long long)atoi(e) * 1000000ull;
        g_cr_buf = (uint8_t*)malloc(CR_MOST);
        FILE* const f = g_cr_buf ? fopen(g_cr_file, "wb") : NULL;
        if (f) { fclose(f); on = 1; }
        fprintf(stderr, on ? "[car-rec] on: %u times three pictures' car jobs into %s\n" : "[car-rec] off: %u, %s can't be written\n", g_cr_n, g_cr_file);
        fflush(stderr);
    }
    __atomic_store_n(&g_cr_on, on, __ATOMIC_RELEASE);
    return on;
}
static void cr_write(void)
{
    while (__atomic_load_n(&g_cr_busy, __ATOMIC_ACQUIRE)) _mm_pause();
    const long long n = g_cr_at < (long long)CR_MOST ? g_cr_at : (long long)CR_MOST;
    uint32_t jobs = 0;
    FILE* const f = fopen(g_cr_file, "ab");
    if (f) {
        for (long long at = 0; at + (long long)sizeof(cr_rec) <= n;) { const cr_rec* r = (const cr_rec*)(g_cr_buf + at); if (r->magic != 0x31524347u) break; fwrite(r, 1, r->bytes, f); at += r->bytes; jobs++; }
        fclose(f);
    }
    fprintf(stderr, "[car-rec] %u: %u jobs from picture %u on, %.1f MB\n", g_cr_window, jobs, g_cr_from, (double)n / 1048576.0); fflush(stderr);
    memset(g_cr_buf, 0, (size_t)n);
    g_cr_at = 0;
    g_cr_next = cr_us() + g_cr_every;
    if (++g_cr_window >= g_cr_n) { fprintf(stderr, "[car-rec] done\n"); fflush(stderr); __atomic_store_n(&g_cr_on, 0, __ATOMIC_RELEASE); }
    __atomic_store_n(&g_cr_state, 0L, __ATOMIC_RELEASE);
}
#ifdef _WIN32
static DWORD WINAPI cr_writer(LPVOID p) { (void)p; cr_write(); return 0; }
#endif
/* before the job's program runs */
static __attribute__((noinline)) void cr_note(spu_context* ctx, uint32_t base)
{
    const uint32_t pic = rsx_kept_pictures(), seq = __atomic_fetch_add(&g_cr_seq, 1u, __ATOMIC_RELAXED);
    long st = __atomic_load_n(&g_cr_state, __ATOMIC_ACQUIRE);
    if (st == 0) {
        /* enough jobs a picture, and time for the next? */
        const uint32_t was = __atomic_load_n(&g_cr_pic, __ATOMIC_RELAXED);
        if (pic - was < 8u) { __atomic_fetch_add(&g_cr_jobs, 1u, __ATOMIC_RELAXED); return; }
        uint32_t w = was;
        if (!__atomic_compare_exchange_n(&g_cr_pic, &w, pic, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return;
        const uint32_t jobs = __atomic_exchange_n(&g_cr_jobs, 0u, __ATOMIC_ACQ_REL);
        const unsigned long long now = cr_us();
        if (!was || jobs / (pic - was) < g_cr_min) return;
        if (!g_cr_next) { g_cr_next = now + g_cr_every; g_cr_t0 = now; }
        if (now < g_cr_next) return;
        g_cr_from = pic;
        __atomic_store_n(&g_cr_state, 1L, __ATOMIC_RELEASE);
        return;                                                                 /* from the next job on */
    }
    if (st != 1) return;
    if (pic - g_cr_from > 3u) {                                                 /* the time is over: the writer's turn */
        if (__atomic_compare_exchange_n(&g_cr_state, &st, 2L, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
#ifdef _WIN32
            HANDLE h = CreateThread(NULL, 0, cr_writer, NULL, 0, NULL);
            if (h) CloseHandle(h); else cr_write();
#else
            cr_write();
#endif
        }
        return;
    }
    __atomic_fetch_add(&g_cr_busy, 1L, __ATOMIC_ACQ_REL);
    if (__atomic_load_n(&g_cr_state, __ATOMIC_ACQUIRE) == 1) {
        const uint8_t* const ls = ctx->ls;
        const uint32_t in = nc_be32(ls, base + 0x90u) & NC_LSM & ~15u;
        ck_job j;
        uint32_t data = 0x8000u, list = 0;                                      /* a job that isn't read: the whole buffer, its list in it */
        if (in + 0x8000u <= SPU_LS_SIZE && base + CR_CTX <= SPU_LS_SIZE) {
            if (ck_read(ls, base, &j)) { data = j.end - j.in; list = j.in + 0x8000u - j.list; }
            const uint32_t n = (uint32_t)sizeof(cr_rec) + CR_CTX + data + list;
            const long long at = __atomic_fetch_add(&g_cr_at, (long long)n, __ATOMIC_ACQ_REL);
            if (at + n <= (long long)CR_MOST) {
                cr_rec r = { 0, n, seq, g_cr_window, pic, 0, CR_CTX, data, list, base, in, nc_be32(ls, 0x1C8u), cr_us() - g_cr_t0 };
#ifdef _WIN32
                r.thread = (uint32_t)GetCurrentThreadId();
#endif
                uint8_t* const d = g_cr_buf + at;
                memcpy(d + sizeof r, ls + base, CR_CTX);
                memcpy(d + sizeof r + CR_CTX, ls + in, data);
                if (list) memcpy(d + sizeof r + CR_CTX + data, ls + j.list, list);
                r.magic = 0x31524347u;
                memcpy(d, &r, sizeof r);
            }
        }
    }
    __atomic_fetch_sub(&g_cr_busy, 1L, __ATOMIC_ACQ_REL);
}
