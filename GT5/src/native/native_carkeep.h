/*
 * native_carkeep.h -- GT5_CAR_KEEP: car batches kept finished across pictures (part of native_w018CAD00.c).
 *
 * The geometry job w018CAD00 turns one batch of a car into one draw, in every pass of every picture: it unpacks the
 * batch's vertices, blends and bends them, sorts out triangles, converts all vertices into the draw's format and
 * copies them with the triangles left into a ring for the graphics side. A race runs 800-1450 of them a picture (25-45 ms
 * of processor time over all workers), and most make the vertices they made the picture before: the vertices are in the
 * car's own space, the camera and the car's place only decide which triangles go. The PS3 had to: its graphics chip had
 * no room for back faces and triangles off the screen, and the ring no room for anything that stays.
 *
 * With GT5_CAR_KEEP=1 the second job that has the same input leaves its vertices and ALL its triangles in memory of the
 * port's own (rsx_kept.h, libs/video), and from then on such a job only writes its draw:
 *   - the batch's box lies off the screen, before the near or behind the far plane: a draw of nothing, as the job does;
 *   - the box lies wholly between those planes: a draw of the kept vertices and triangles. The graphics card drops back
 *     faces, what is off the screen and what covers no pixel;
 *   - else (the box crosses a plane, usually the near one): the job as it always was.
 * And always the job as it was: a batch with records (ops 43, 44: quads the title sends along; the job drops the
 * triangles that lie behind one), a two-sided one, one of a shape this file doesn't read.
 * What the walker converted for such a draw it can keep as well (LD_VCACHE, VK_VCACHE): same addresses, unwritten pages.
 *
 * Back faces. The job drops them by a rule of its own that depends on the pass (a mirror turns it over); the title's cull
 * state for the card need not say the same, or anything: it was written for a console where they were gone already. So
 * the draw carries the rule of its own pass in its index format word (RSX_KEPT_FACING), and the walker culls by it and
 * by the title's state together, which leaves just the triangles the job and the title leave together (rsx_cull_tags.c).
 * The job can't do that in the hole: it would have to put the title's state back behind the draw and doesn't know it.
 *
 * What differs in the picture: the blend factor between two shapes (op 19) is rounded to steps of 1/32
 * (GT5_CAR_KEEP_STEPS; 0: as it comes), in ordinary jobs too, so neighbours keep matching: a factor that creeps with the
 * distance made a new batch every picture.
 *
 * The key: the program, op 4's attribute names, the job's two arguments, op 19's block and the whole input from op 7's argument
 * on (the car's data and op 25's matrices), 128 bits. Not in it: op 4's addresses, the camera (op 14), the car's matrix
 * (op 15), the records (op 43), which lie before op 7's data: they change no byte of the vertices (checked with other
 * cameras on captured jobs, and in the game by GT5_CAR_KEEP=2).
 *
 * "Comes again" means in a later picture. Many batches are drawn in several passes of one picture (mirror, reflection)
 * and are new in the next: those would fill the memory for nothing. The count of pictures here is the graphics side's, and
 * it can go up once while the title builds one picture: so a sighting counts from two pictures on.
 *
 * The memory: 8 pieces of 16 MB, filled one after the other. A piece is taken again when no draw named it for 8
 * pictures (the title has two in flight). A piece's number goes up before that is asked, and a job notes its use before
 * it looks at the number: so either the job sees the new number or the other side sees the use. The picture count is read
 * after the number went up, so it isn't behind any use noted before that; one noted later may be ahead of it (that
 * job then sees the new number), which counts as in use.
 *
 * GT5_CAR_KEEP (read once): 0 off (the default); 1 on; 2 the jobs run as always and what would have been drawn is compared
 * with what they made. PS3_AB_WHAT=carkeep alternates 1 with off. Every 5 s "[car-keep] ..." says what ran and what a
 * job costs both ways.
 */
#include "rsx_kept.h"
#include <time.h>
#include "drawless_key.h"   /* dlk_block: where op 42 puts the vertices */

enum { CK_OFF = 0, CK_ON = 1, CK_COMPARE = 2 };
#define CK_SLOTS  16384u                         /* 4 a set */
#define CK_SEEN   65536u
#ifndef CK_PIECE                                 /* (a test makes them small and few) */
#  define CK_PIECE 0x01000000u
#  define CK_PIECES 8u
#endif
#define CK_WORDS  40u                            /* the hole up to its draw: 16 attributes, the index array, one more */
#define CK_SAMPLE_OF 4096u                       /* of so many kept batches a thread makes so many the old way, one after the other (alone */
#define CK_SAMPLE    64u                         /* they would find the job's code out of the caches): what a job costs both ways */
#define CK_AGE    8                              /* pictures without a use before a piece is written again */
#define CK_AGAIN  2                              /* pictures between two sightings before a batch counts as coming again */
typedef struct {
    uint64_t k0, k1;                             /* k1 0: empty */
    uint64_t rel;                                /* bit i: w[i] counts from the vertices */
    uint32_t piece, gen, vat, vlen, iat, ntri, nw, used;   /* vat, iat: places in the memory; used: the picture */
    float lo[3], hi[3];
    uint32_t w[CK_WORDS];
} ck_ent;

enum { CKS_JOBS, CKS_HIT, CKS_NONE, CKS_RECORDS, CKS_CROSS, CKS_FIRST, CKS_MADE, CKS_LOST, CKS_FULL, CKS_FULLMEM, CKS_OTHER,
       CKS_BAD, CKS_T_HIT, CKS_T_JOB, CKS_N_JOB, CKS_SAME, CKS_DIFF, CKS_BYTES, CKS_TRIS, CKS_N };
#ifdef CK_TEST                                   /* a test program outside the game looks in (wip_v0102/deck1221/max) */
#  define CK_ST
uint32_t g_ck_t[8];                              /* the hole, its size, where the view, the matrix and the records came from, the stride, where the blend came from */
#else
#  define CK_ST static
#endif
CK_ST volatile unsigned long long g_ck[CKS_N];
#define CK_ADD(k, n) __atomic_fetch_add(&g_ck[k], (unsigned long long)(n), __ATOMIC_RELAXED)
CK_ST volatile uint32_t g_ck_why;               /* a bit for each reason a batch was not kept (the log names them) */
#define CK_NO(bit) do { CK_ADD(CKS_BAD, 1); __atomic_fetch_or(&g_ck_why, 1u << (bit), __ATOMIC_RELAXED); } while (0)

CK_ST int g_ck_on = -1;                        /* -1: not read yet */
static int g_ck_ab;
CK_ST float g_ck_steps = 32.0f;
static ck_ent* g_ck_e;
static uint64_t* g_ck_seen;                      /* a batch's tag, and the picture it was first seen in */
static volatile long g_ck_lock[64], g_ck_mem_lock;
static struct { volatile uint32_t gen, used; } g_ck_piece[CK_PIECES];
static uint32_t g_ck_cur, g_ck_at;               /* under g_ck_mem_lock */
static int g_ck_open;                            /* pieces committed so far */

/* the job on this thread between its key and its draw */
enum { CKJ_NONE, CKJ_MAKE, CKJ_LIST, CKJ_BLOCK, CKJ_PUT, CKJ_COUNT };
static SPU_THREAD_LOCAL struct {
    const spu_context* ctx;
    unsigned long long t0;
    uint32_t base, state, ntri, nvert, out, stride, size, view, bmat, room;   /* room: the hole's words behind the attributes */
    int check;                                   /* GT5_CAR_KEEP=2: e is what the job is compared with */
    int sample;                                  /* a kept batch made the old way all the same, for the log's time */
    ck_ent e;
} t_ck;
static SPU_THREAD_LOCAL uint16_t* t_ck_list;     /* 3 x 0x4000, as the job has them (big-endian) */
#define CK_MAX_TRIS 0x4000u

static inline void ck_lock(volatile long* l) { while (__atomic_exchange_n(l, 1L, __ATOMIC_ACQUIRE)) while (__atomic_load_n(l, __ATOMIC_RELAXED)) _mm_pause(); }
static inline void ck_unlock(volatile long* l) { __atomic_store_n(l, 0L, __ATOMIC_RELEASE); }

static __attribute__((noinline)) int ck_init(void)
{
    static volatile long once;
    if (__atomic_exchange_n(&once, 1L, __ATOMIC_ACQ_REL) != 0) {
        while (__atomic_load_n(&g_ck_on, __ATOMIC_ACQUIRE) < 0) _mm_pause();
        return g_ck_on;
    }
    const char* e = getenv("GT5_CAR_KEEP");
    int on = e && (e[0] == '1' || e[0] == '2') && !e[1] ? e[0] - '0' : 0;
    if (on) {
        const char* why = "no memory";
        const char* st = getenv("GT5_CAR_KEEP_STEPS");
        if (st && *st) { const int v = atoi(st); g_ck_steps = v < 0 ? 0.0f : v > 4096 ? 4096.0f : (float)v; }
        g_ck_ab = ps3_ab_on("carkeep") >= 0;
        g_ck_e = (ck_ent*)calloc(CK_SLOTS, sizeof(ck_ent));
        g_ck_seen = (uint64_t*)calloc(CK_SEEN, sizeof(uint64_t));
        if (!g_ck_e || !g_ck_seen || !rsx_kept_open(&why)) {
            fprintf(stderr, "[car-keep] off: %s; every car batch is made in every picture, as always\n", why);
            on = 0;
        } else {
            fprintf(stderr, "[car-keep] on%s: a car batch that comes again with the same input is drawn from where it was kept (up to %u MB), "
                            "blend steps 1/%.0f\n", on == 2 ? " (compared only)" : "", RSX_KEPT_SIZE >> 20, (double)g_ck_steps);
        }
        fflush(stderr);
    }
    __atomic_store_n(&g_ck_on, on, __ATOMIC_RELEASE);
    return on;
}

/* ---- the key: 128 bits over whole 32-byte rows (the input's pieces are padded to 16 bytes; a tail of 16 is read as
 * a row with a zero half). XXH3's round: the data turned with a secret, the low half times the high half of each
 * 64-bit lane, plus the data in the other lane; every 512 bytes the sums are mixed. */
typedef struct { __m256i a, b, c, d; } ck_h;
static const uint64_t k_ck_secret[20] __attribute__((aligned(32))) = {
    0xBE4BA423396CFEB8ull, 0x1CAD21F72C81017Cull, 0xDB979083E96DD4DEull, 0x1F67B3B7A4A44072ull, 0x78E5C0CC4EE679CBull,
    0x2172FFCC7DD05A82ull, 0x8E2443F7744608B8ull, 0x4C263A81E69035E0ull, 0xCB00C391BB52283Cull, 0xA32E531B8B65D088ull,
    0x4EF90DA297486471ull, 0xD8ACDEA946EF1938ull, 0x3F349CE33F76FAA8ull, 0x1D4F0BC7C7BBDCF9ull, 0x3159B4CD4BE0518Aull,
    0x647378D9C97E9FC8ull, 0xC3EBD33483ACC5EAull, 0xEB6313FAFFA081C5ull, 0x49DAF0B751DD0D17ull, 0x9E68D429265516D3ull };
static inline void ck_h_start(ck_h* h, uint64_t seed)
{
    const __m256i s = _mm256_set1_epi64x((long long)seed);
    const __m256i* k = (const __m256i*)k_ck_secret;
    h->a = _mm256_xor_si256(s, k[0]); h->b = _mm256_add_epi64(s, k[1]); h->c = _mm256_xor_si256(s, k[2]); h->d = _mm256_add_epi64(s, k[3]);
}
static inline __m256i ck_h_row(__m256i acc, __m256i d, __m256i k)
{
    const __m256i x = _mm256_xor_si256(d, k);
    return _mm256_add_epi64(_mm256_add_epi64(acc, _mm256_shuffle_epi32(d, 0x4E)), _mm256_mul_epu32(x, _mm256_srli_epi64(x, 32)));
}
static inline __m256i ck_h_mix(__m256i acc, __m256i k)
{
    const __m256i p = _mm256_set1_epi64x(0x9E3779B1);
    const __m256i x = _mm256_xor_si256(_mm256_xor_si256(acc, _mm256_srli_epi64(acc, 47)), k);
    return _mm256_add_epi64(_mm256_mul_epu32(x, p), _mm256_slli_epi64(_mm256_mul_epu32(_mm256_srli_epi64(x, 32), p), 32));
}
static inline void ck_h_add(ck_h* h, const uint8_t* p, uint32_t len)   /* len: a multiple of 16 */
{
    const __m256i* k = (const __m256i*)k_ck_secret;
    __m256i a = h->a, b = h->b, c = h->c, d = h->d;
    uint32_t n = 0;
    for (; len >= 128u; len -= 128u, p += 128) {
        const __m256i r = _mm256_set1_epi64x((long long)(0x9E3779B97F4A7C15ull * (n + 1u)));     /* a row's place counts */
        a = ck_h_row(a, _mm256_loadu_si256((const __m256i*)p), _mm256_add_epi64(k[0], r));
        b = ck_h_row(b, _mm256_loadu_si256((const __m256i*)(p + 32)), _mm256_add_epi64(k[1], r));
        c = ck_h_row(c, _mm256_loadu_si256((const __m256i*)(p + 64)), _mm256_add_epi64(k[2], r));
        d = ck_h_row(d, _mm256_loadu_si256((const __m256i*)(p + 96)), _mm256_add_epi64(k[3], r));
        if ((++n & 3u) == 0) { a = ck_h_mix(a, k[1]); b = ck_h_mix(b, k[2]); c = ck_h_mix(c, k[3]); d = ck_h_mix(d, k[4]); }
    }
    for (; len; len -= len < 32u ? len : 32u, p += 32) {
        const __m256i x = len >= 32u ? _mm256_loadu_si256((const __m256i*)p) : _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)p));
        const __m256i t = ck_h_row(a, x, _mm256_add_epi64(k[4], _mm256_set1_epi64x((long long)len)));
        a = b; b = c; c = d; d = ck_h_mix(t, k[0]);
    }
    h->a = ck_h_mix(a, k[4]); h->b = ck_h_mix(b, k[3]); h->c = ck_h_mix(c, k[2]); h->d = ck_h_mix(d, k[1]);
}
static inline uint64_t ck_fin(uint64_t x) { x ^= x >> 37; x *= 0x165667919E3779F9ull; return x ^ (x >> 32); }
static inline void ck_h_end(const ck_h* h, uint64_t len, uint64_t* k0, uint64_t* k1)
{
    uint64_t v[16];
    _mm256_storeu_si256((__m256i*)v, h->a); _mm256_storeu_si256((__m256i*)(v + 4), h->b);
    _mm256_storeu_si256((__m256i*)(v + 8), h->c); _mm256_storeu_si256((__m256i*)(v + 12), h->d);
    uint64_t x = len * 0x9E3779B185EBCA87ull, y = ~len * 0xC2B2AE3D27D4EB4Full;
    for (int i = 0; i < 16; i += 2) {
        const unsigned __int128 m = (unsigned __int128)(v[i] ^ k_ck_secret[i]) * (v[i + 1] ^ k_ck_secret[i + 1]);
        const unsigned __int128 q = (unsigned __int128)(v[i] ^ k_ck_secret[i + 3]) * (v[(i + 5) & 15] ^ k_ck_secret[i + 4]);
        x += (uint64_t)m ^ (uint64_t)(m >> 64); y = ck_fin(y + ((uint64_t)q ^ (uint64_t)(q >> 64)));
    }
    *k0 = ck_fin(x); *k1 = ck_fin(y) | 1u;
}

/* ---- the job's input ---------------------------------------------------------------------------------------- */
typedef struct {
    uint32_t in, end, a[48];                     /* the input, its end, each op's first argument (0: not there) */
    uint32_t hole, hsize, sema;                  /* op 4: where the draw goes */
    uint32_t prog, prog_len, n20, n25, list;
} ck_job;
/* 1: a batch this file reads. The programs of the five releases are made of these ops; ops 18 and 28 (another block for
 * the blend, a condition), one the length table doesn't know or an op twice: not ours */
static int ck_read(const uint8_t* ls, uint32_t base, ck_job* j)
{
    const uint64_t known = 1ull | 1ull << 4 | 1ull << 7 | 1ull << 8 | 1ull << 9 | 1ull << 10 | 1ull << 12 | 1ull << 14 | 1ull << 15 | 1ull << 19 |
                           1ull << 20 | 1ull << 24 | 1ull << 25 | 1ull << 31 | 1ull << 33 | 1ull << 35 | 1ull << 37 | 1ull << 39 | 1ull << 42 |
                           1ull << 43 | 1ull << 44;
    const uint64_t need = 1ull | 1ull << 4 | 1ull << 7 | 1ull << 14 | 1ull << 19 | 1ull << 31 | 1ull << 37 | 1ull << 39 | 1ull << 42;
    const uint32_t in = nc_be32(ls, base + 0x90u), p = nc_be32(ls, base + 0x1C0u);
    if ((in & 15u) || in + 0x8000u > base || in < 0x11900u || (p & 1u) || p + 0x140u > SPU_LS_SIZE) return 0;
    memset(j->a, 0, sizeof j->a);
    j->n20 = j->n25 = 0;
    uint64_t have = 0;
    uint32_t at = p + 2u, n = 0;
    for (;; n++) {
        const uint32_t op = ls[at], hw = ls[0x10A00u + (op & 63u)];
        if (op > 47u || !(known >> op & 1u) || (have >> op & 1u) || !hw || hw > 16u || n > 24u || at > p + 0x100u) return 0;
        have |= 1ull << op;
        j->a[op] = nc_be16(ls, at + 2u);
        if (op == 20u) j->n20 = nc_be16(ls, at + 4u); else if (op == 25u) j->n25 = nc_be16(ls, at + 4u);
        at += 2u * hw;
        if (!op) break;
    }
    if ((have & need) != need || ((have >> 44 & 1u) && !j->a[43])) return 0;
    j->in = in; j->prog = p + 2u; j->prog_len = at - (p + 2u);
    const uint32_t d = j->a[7];
    if ((d & 15u) || d < 0x100u || d >= 0x8000u) return 0;
    /* what belongs to the picture lies before the car's data, the car's data after it */
    static const uint8_t before[5] = { 4, 14, 15, 19, 43 }, len16[5] = { 9, 7, 4, 1, 1 };
    for (int i = 0; i < 5; i++) if (j->a[before[i]] && ((j->a[before[i]] & 15u) || j->a[before[i]] + 16u * len16[i] > d)) return 0;
    if (j->a[43]) { const uint32_t r = nc_be32(ls, in + j->a[43]); if (r > 64u || j->a[43] + 16u + 64u * r > d) return 0; }
    static const uint8_t after[7] = { 8, 9, 10, 12, 20, 24, 25 };
    for (int i = 0; i < 7; i++) if (j->a[after[i]] && j->a[after[i]] < d) return 0;
    /* The input's end, from the list it was gathered by. The list ends with the 32 KB buffer; longer ones of earlier jobs
     * may still stand before it, so its start is the last entry that can be one: the 256 bytes of the program, which lie
     * right behind the list in main memory and whose next piece (op 4's block) is taken from inside of them. */
    const uint32_t top = in + 0x8000u;
    uint32_t q = top - 16u, cur = 0;
    for (;; q -= 8u) {
        if (q < top - 0x400u) return 0;
        if ((nc_be32(ls, q) & 0x7FFFu) != 0x100u || (nc_be32(ls, q + 8u) & 0x7FFFu) != 0x30u) continue;
        if (nc_be32(ls, q + 12u) - nc_be32(ls, q + 4u) < 0x100u) break;
    }
    if (j->a[4] != 0x100u) return 0;
    j->list = q;
    int whole = 0;
    for (; q < top; q += 8u) { const uint32_t s = nc_be32(ls, q) & 0x7FFFu; if (s & 15u) return 0; whole |= cur == d; cur += s; }
    /* (op 25 has n matrices of 48 bytes, op 20 n halfwords) */
    if (!whole || cur <= d || cur > 0x7C00u || j->a[25] + 48u * j->n25 > cur || j->a[20] + 2u * j->n20 > cur) return 0;
    j->end = in + cur;
    const uint32_t Q = in + j->a[4];
    if (nc_be32(ls, Q + 0x18u)) return 0;                                     /* drawn only if a report says so */
    j->hole = nc_be32(ls, Q + 0x20u); j->hsize = nc_be32(ls, Q + 0x24u); j->sema = nc_be32(ls, Q + 0x28u);
    if (!j->hole || (j->hole & 15u) || (j->hsize & 15u) || j->hsize < 0x40u || j->hsize > 0x1000u || d + j->hsize + 16u > cur ||
        (j->sema && j->sema != j->hole + j->hsize)) return 0;
    return 1;
}
static inline void ck_key(const uint8_t* ls, uint32_t base, const ck_job* j, uint64_t* k0, uint64_t* k1)
{
    uint8_t head[0x180] __attribute__((aligned(32)));
    memset(head, 0, sizeof head);
    memcpy(head, ls + j->in + j->a[4], 16); memcpy(head + 16, ls + j->in + j->a[19], 16); memcpy(head + 32, ls + base + 0x94u, 8);
    const uint32_t n = 48u + ((j->prog_len + 15u) & ~15u);
    memcpy(head + 48, ls + j->prog, j->prog_len);
    ck_h h;
    ck_h_start(&h, 0x4341524Bull + j->prog_len);
    ck_h_add(&h, head, n);
    const uint32_t from = j->in + j->a[7];
    ck_h_add(&h, ls + from, j->end - from);
    ck_h_end(&h, j->end - from, k0, k1);
}
/* the blend factor on a step */
static inline void ck_round(uint8_t* ls, const ck_job* j)
{
    const uint32_t at = j->in + j->a[19];
    const float t = nc_f(ls, at);
    if (g_ck_steps <= 0.0f || !(t > 0.0f) || !(t < 1.0f)) return;
    const float r = (float)(int)(t * g_ck_steps + 0.5f) / g_ck_steps;
    uint32_t u; memcpy(&u, &r, 4);
    nc_st32(ls, at, u);
}

/* The box against the view, in clip space (the tests are linear, so what holds for its corners holds for all of it, also
 * for a box that reaches behind the eye): NC_BOX_OFFSCREEN: no pixel of it; NC_BOX_INSIDE: wholly between the near and
 * the far plane; NC_BOX_MIXED: across one. */
static int ck_box(const nc_call* c, const float* lo, const float* hi, int* whole)
{
    int l = 1, r = 1, t = 1, b = 1, n = 1, f = 1, in = 1;
    for (int k = 0; k < 8; k++) {
        const double p[3] = { (k & 1) ? hi[0] : lo[0], (k & 2) ? hi[1] : lo[1], (k & 4) ? hi[2] : lo[2] };
        double q[4];
        for (int i = 0; i < 4; i++) q[i] = c->M[i * 4] * p[0] + c->M[i * 4 + 1] * p[1] + c->M[i * 4 + 2] * p[2] + c->M[i * 4 + 3];
        const double sx = c->vp[0] * q[0] + (c->vp[1] - c->sc[0]) * q[3], sy = c->vp[2] * q[1] + (c->vp[3] - c->sc[2]) * q[3];
        if (!(sx < -4.0 * q[3])) l = 0;
        if (!(sx > (c->sc[1] + 4.0) * q[3])) r = 0;
        if (!(sy < -4.0 * q[3])) t = 0;
        if (!(sy > (c->sc[3] + 4.0) * q[3])) b = 0;
        if (!(q[2] < -q[3] * 1.001 - 1e-4)) n = 0;
        if (!(q[2] > q[3] * 1.001 + 1e-4)) f = 0;
        /* (the far side's margin is small: this projection has z = w - 0.2, a car 500 m away is at 0.9996) */
        if (!(q[3] > 1e-4) || !(q[3] - q[2] > q[3] * 1e-5 + 1e-6) || !(q[2] >= -q[3] * 0.999)) in = 0;
    }
    *whole = in;                                                              /* between the planes, on the screen or not */
    if (n || f) return NC_BOX_OFFSCREEN;
    if (in && (l || r || t || b)) return NC_BOX_OFFSCREEN;
    return in ? NC_BOX_INSIDE : NC_BOX_MIXED;
}
/* op 43's records: the quads op 44 drops triangles behind. Not known well enough to do without the job. */
static inline int ck_records(const uint8_t* ls, const ck_job* j) { return j->a[43] && nc_be32(ls, j->in + j->a[43]) != 0; }

/* ---- the table ------------------------------------------------------------------------------------------------ */
static inline uint32_t ck_set(uint64_t k0) { return (uint32_t)(k0 >> 20) & (CK_SLOTS / 4u - 1u); }
/* a piece is used in picture `now` (never back to an earlier one, whoever comes late) */
static inline void ck_use(uint32_t piece, uint32_t now)
{
    uint32_t was = __atomic_load_n(&g_ck_piece[piece].used, __ATOMIC_SEQ_CST);
    while ((int32_t)(now - was) > 0 && !__atomic_compare_exchange_n(&g_ck_piece[piece].used, &was, now, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {}
}
/* 1: *out is the kept batch, and its piece stays as it is for the next CK_AGE pictures */
static int ck_find(uint64_t k0, uint64_t k1, ck_ent* out)
{
    const uint32_t s = ck_set(k0);
    int hit = 0;
    ck_lock(&g_ck_lock[s & 63u]);
    for (uint32_t i = 0; i < 4u && !hit; i++) {
        ck_ent* e = &g_ck_e[4u * s + i];
        if (e->k0 != k0 || e->k1 != k1) continue;
        const uint32_t now = rsx_kept_pictures();
        ck_use(e->piece, now);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        if (__atomic_load_n(&g_ck_piece[e->piece].gen, __ATOMIC_SEQ_CST) != e->gen) { e->k1 = 0; CK_ADD(CKS_LOST, 1); break; }
        e->used = now;
        *out = *e; hit = 1;
    }
    ck_unlock(&g_ck_lock[s & 63u]);
    return hit;
}
static void ck_put(const ck_ent* n)
{
    const uint32_t s = ck_set(n->k0);
    ck_lock(&g_ck_lock[s & 63u]);
    ck_ent* best = &g_ck_e[4u * s];
    for (uint32_t i = 0; i < 4u; i++) {
        ck_ent* e = &g_ck_e[4u * s + i];
        if (e->k0 == n->k0 && e->k1 == n->k1) { best = e; break; }
        if (best->k1 && (!e->k1 || (int32_t)(e->used - best->used) < 0)) best = e;
    }
    *best = *n;
    ck_unlock(&g_ck_lock[s & 63u]);
}
/* size bytes of the memory, on pages of their own (the walker's write tracking counts pages) */
static int ck_alloc(uint32_t size, uint32_t* at, uint32_t* piece, uint32_t* gen)
{
    int ok = 0;
    size = (size + 4095u) & ~4095u;
    if (size > CK_PIECE) return 0;
    ck_lock(&g_ck_mem_lock);
    if (g_ck_at + size > CK_PIECE || !g_ck_open) {
        const uint32_t next = g_ck_open ? (g_ck_cur + 1u) % CK_PIECES : 0u;
        if (next >= (uint32_t)g_ck_open) {                                   /* never used */
            if (!rsx_kept_commit(next * CK_PIECE, CK_PIECE)) { CK_ADD(CKS_FULLMEM, 1); ck_unlock(&g_ck_mem_lock); return 0; }
            __atomic_store_n(&g_ck_piece[next].gen, 1u, __ATOMIC_SEQ_CST);
            g_ck_open = (int)next + 1; g_ck_cur = next; g_ck_at = 0;
        } else {
            /* its batches end here, whether it can be taken now or in a few pictures: gen is odd while they count */
            if (g_ck_piece[next].gen & 1u) __atomic_store_n(&g_ck_piece[next].gen, g_ck_piece[next].gen + 1u, __ATOMIC_SEQ_CST);
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            const uint32_t used = __atomic_load_n(&g_ck_piece[next].used, __ATOMIC_SEQ_CST), now = rsx_kept_pictures();
            if ((int32_t)(now - used) < CK_AGE) { CK_ADD(CKS_FULL, 1); ck_unlock(&g_ck_mem_lock); return 0; }
            __atomic_store_n(&g_ck_piece[next].gen, g_ck_piece[next].gen + 1u, __ATOMIC_SEQ_CST);
            g_ck_cur = next; g_ck_at = 0;
        }
    }
    *at = g_ck_cur * CK_PIECE + g_ck_at; *piece = g_ck_cur; *gen = g_ck_piece[g_ck_cur].gen;
    ck_use(g_ck_cur, rsx_kept_pictures());
    g_ck_at += size;
    ok = 1;
    ck_unlock(&g_ck_mem_lock);
    return ok;
}

static __attribute__((noinline)) void ck_say(void)
{
    static volatile unsigned long long next;
    static unsigned long long was[CKS_N], was_t;
    static uint32_t was_p;
    static volatile long lock;
    const unsigned long long t = __rdtsc();
    static unsigned long long hz;                                              /* ticks in 5 s, from the first two looks */
    static unsigned long long t0, ms0;
#ifdef _WIN32
    const unsigned long long ms = GetTickCount64();
#else
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    const unsigned long long ms = (unsigned long long)ts.tv_sec * 1000u + (unsigned long long)ts.tv_nsec / 1000000u;
#endif
    if (ms < __atomic_load_n(&next, __ATOMIC_RELAXED) || __atomic_exchange_n(&lock, 1L, __ATOMIC_ACQUIRE)) return;
    if (!t0) { t0 = t; ms0 = ms; was_t = ms; was_p = rsx_kept_pictures(); next = ms + 5000u; __atomic_store_n(&lock, 0L, __ATOMIC_RELEASE); return; }
    if (ms >= next && ms > ms0) {
        hz = (t - t0) / (ms - ms0);                                           /* ticks a ms */
        unsigned long long d[CKS_N];
        for (int i = 0; i < CKS_N; i++) { const unsigned long long v = __atomic_load_n(&g_ck[i], __ATOMIC_RELAXED); d[i] = v - was[i]; was[i] = v; }
        const uint32_t p = rsx_kept_pictures(), np = p - was_p ? p - was_p : 1u;
        const double us_hit = d[CKS_HIT] + d[CKS_NONE] ? (double)d[CKS_T_HIT] / hz * 1000.0 / (double)(d[CKS_HIT] + d[CKS_NONE]) : 0.0;
        const double us_job = d[CKS_N_JOB] ? (double)d[CKS_T_JOB] / hz * 1000.0 / (double)d[CKS_N_JOB] : 0.0;
        if (d[CKS_JOBS]) {
            fprintf(stderr, "[car-keep] %.1f s, %u pictures: %.0f car batches a picture, %.0f drawn from kept ones and %.0f off the screen; made as always: "
                            "with records %.0f, new %.0f, across a plane %.0f, not read %.0f. A kept one takes %.1f us, "
                            "made the old way %.1f (%llu tried): %.1f ms of processor time less a picture. Kept %llu more (%.1f MB), lost %llu, no room %llu\n",
                    (double)(ms - was_t) / 1000.0, np, (double)d[CKS_JOBS] / np, (double)d[CKS_HIT] / np, (double)d[CKS_NONE] / np,
                    (double)d[CKS_RECORDS] / np, (double)d[CKS_FIRST] / np, (double)d[CKS_CROSS] / np, (double)d[CKS_OTHER] / np, us_hit, us_job, d[CKS_N_JOB],
                    us_job > 0.0 ? (us_job - us_hit) * (double)(d[CKS_HIT] + d[CKS_NONE]) / np / 1000.0 : 0.0,
                    d[CKS_MADE], (double)d[CKS_BYTES] / 1048576.0, d[CKS_LOST], d[CKS_FULL] + d[CKS_FULLMEM]);
            const uint32_t why = __atomic_exchange_n(&g_ck_why, 0u, __ATOMIC_RELAXED);
            if (why) {
                static const char* const k_why[7] = { "a list of another shape", "renumbered vertices", "two-sided", "an index past its vertices", "no box", "a converter of its own", "a draw of another shape" };
                char t2[256]; int at = 0;
                for (int i = 0; i < 7; i++) if (why >> i & 1u) at += snprintf(t2 + at, sizeof t2 - (size_t)at, "%s%s", at ? ", " : "", k_why[i]);
                fprintf(stderr, "[car-keep] %llu jobs of batches that can't be kept: %s\n", d[CKS_BAD], t2);
            }
            {   /* what the walker made of their facing rules, since the start */
                unsigned long long c[5];
                rsx_kept_cull_stats(c);
                if (c[0] + c[1] + c[2] + c[3] + c[4])
                    fprintf(stderr, "[car-keep] back faces of all kept draws so far: the game's cull state drops them %llu, set for the draw %llu, the game drops "
                                    "the front ones too %llu, no rule %llu, unknown (not drawn) %llu\n", c[0], c[1], c[2], c[3], c[4]);
            }
            if (d[CKS_SAME] + d[CKS_DIFF]) fprintf(stderr, "[car-keep] compared: the same %llu, DIFFERENT %llu\n", d[CKS_SAME], d[CKS_DIFF]);
            fflush(stderr);
        }
        was_t = ms; was_p = p;
        next = ms + 5000u;
    }
    __atomic_store_n(&lock, 0L, __ATOMIC_RELEASE);
}

/* ---- the job ---------------------------------------------------------------------------------------------------- */
/* The draw (or, ntri 0, nothing) into the hole: built where the car's data was, sent the way the job's writer does:
 * the 16 bytes behind it first (no ring was used, so no word of it for the graphics side), a barrier, then the hole.
 * rule: this pass's facing rule (nc_rule). */
static void ck_hole(spu_context* ctx, uint32_t base, const ck_job* j, const ck_ent* e, uint32_t ntri, uint32_t rule)
{
    uint8_t* const ls = ctx->ls;
    const uint32_t b = j->in + j->a[7];
    memset(ls + b, 0, j->hsize + 16u);
    uint32_t at = b;
    if (ntri) {
        const uint32_t vo = 0x80000000u | (RSX_KEPT_IO + e->vat), n = 3u * ntri, nw = (n + 255u) / 256u;
        for (uint32_t i = 0; i < e->nw; i++, at += 4u) nc_st32(ls, at, (e->rel >> i & 1u) ? vo + e->w[i] : e->w[i]);
        nc_st32(ls, at, 0x0004181Cu); nc_st32(ls, at + 4u, RSX_KEPT_IO + e->iat); nc_st32(ls, at + 8u, 0x00041820u);
        nc_st32(ls, at + 12u, 0x11u | RSX_KEPT_FACING(rule));
        nc_st32(ls, at + 16u, 0x00041808u); nc_st32(ls, at + 20u, 5u); nc_st32(ls, at + 24u, 0x40001824u | nw << 18);
        at += 28u;
        for (uint32_t i = 0; i < nw; i++, at += 4u) nc_st32(ls, at, ((i + 1u < nw ? 255u : (n - 1u) & 255u) << 24) | i << 8);
        nc_st32(ls, at, 0x00041808u);                                          /* and 0 */
    }
    const uint32_t tag = ls[(base + (nc_be32(ls, base + 0xC0u) & 0x3Cu) + 0xC4u) & NC_LSM] & 31u;
    if (j->sema) {
        na_dma(ctx, b + j->hsize, j->sema, 16u, tag, 0x20u);
        ctx->int_enable = 0; na_wrch(ctx, MFC_TagID, tag); na_wrch(ctx, MFC_Cmd, 0xC0u); ctx->int_enable = 1;
    }
    na_dma(ctx, b, j->hole, j->hsize, tag, 0x20u);
}
static inline uint32_t ck_hole_words(const ck_ent* e) { return e->nw + 7u + (3u * e->ntri + 255u) / 256u + 2u; }

/* 0x5340, the job's program, before it runs. 1: the draw is out, nothing else to do; 0: the program has to run. */
static __attribute__((noinline)) int ck_enter(spu_context* ctx, uint32_t base)
{
    const int on = g_ck_on;
    t_ck.ctx = NULL; t_ck.state = CKJ_NONE; t_ck.check = 0; t_ck.sample = 0;
    if (NC_UNLIKELY(g_ck_ab) && ps3_ab_on("carkeep") == 0) return 0;
    if (NATIVE_GEO_IRQ_PENDING(ctx) || (g_spu_ls_rdiag | g_spu_ls_wdiag) != 0 || !ncc_ok(ctx, NCC_IMAGE)) return 0;
    const unsigned long long t0 = __rdtsc();
    uint8_t* const ls = ctx->ls;
    ck_job j;
    CK_ADD(CKS_JOBS, 1);
    if (!(g_ck[CKS_JOBS] & 63u)) ck_say();
    if (!ck_read(ls, base, &j)) { CK_ADD(CKS_OTHER, 1); return 0; }
#ifdef CK_TEST
    g_ck_t[0] = j.hole; g_ck_t[1] = j.hsize;
    { uint32_t cur = 0; const uint32_t q = j.list, ln = j.in + 0x8000u - q;
      for (uint32_t i = 0; i < ln; i += 8u) { const uint32_t n = nc_be32(ls, q + i) & 0x7FFFu;
          const uint32_t w[5] = { j.a[14], j.a[15], j.a[43], 0, j.a[19] };
          for (int k = 0; k < 5; k++) if (w[k] && w[k] >= cur && w[k] < cur + n) g_ck_t[2 + k] = nc_be32(ls, q + i + 4u) + w[k] - cur;
          cur += n; } }
#endif
    ck_round(ls, &j);
    if (ck_records(ls, &j)) { CK_ADD(CKS_RECORDS, 1); return 0; }
    uint64_t k0, k1;
    ck_key(ls, base, &j, &k0, &k1);
    t_ck.t0 = t0; t_ck.base = base;
    nc_call c;
    c.two_sided = 0;                                                          /* ck_list keeps none */
    c.view = t_ck.view = j.in + j.a[14]; c.bmat = t_ck.bmat = j.a[15] ? j.in + j.a[15] : 0;
    { uint32_t n = 1; for (int i = 0; i < 16; i++) n += ls[j.in + j.a[4] + i] != 0;       /* a word pair each, one before them */
      t_ck.room = j.hsize / 4u > 2u * n ? j.hsize / 4u - 2u * n : 0u; }
    if (!ck_find(k0, k1, &t_ck.e)) {
        CK_ADD(CKS_FIRST, 1);
        t_ck.ctx = ctx; t_ck.state = CKJ_COUNT;
        uint64_t* const seen = &g_ck_seen[(uint32_t)(k0 >> 40) & (CK_SEEN - 1u)];
        const uint64_t was = __atomic_load_n(seen, __ATOMIC_RELAXED);
        const uint32_t tag = (uint32_t)k1, now = rsx_kept_pictures();
        if ((uint32_t)(was >> 32) != tag) { __atomic_store_n(seen, (uint64_t)tag << 32 | now, __ATOMIC_RELAXED); return 0; }
        if ((int32_t)(now - (uint32_t)was) < CK_AGAIN) return 0;                 /* another pass of the same picture */
        t_ck.e.k0 = k0; t_ck.e.k1 = k1;
        t_ck.state = CKJ_MAKE;
        return 0;
    }
    int whole;
    const int box = nc_view_load(ls, &c) ? ck_box(&c, t_ck.e.lo, t_ck.e.hi, &whole) : NC_BOX_MIXED;
    if (box == NC_BOX_MIXED || 4u * ck_hole_words(&t_ck.e) > j.hsize) {
        CK_ADD(CKS_CROSS, 1);
        t_ck.ctx = ctx; t_ck.state = CKJ_COUNT;
        if (on == CK_COMPARE) { t_ck.state = CKJ_MAKE; t_ck.check = 1; }
        return 0;
    }
    static SPU_THREAD_LOCAL uint32_t turn;
    if (on == CK_ON && (++turn & (CK_SAMPLE_OF - 1u)) < CK_SAMPLE) {
        t_ck.ctx = ctx; t_ck.state = CKJ_COUNT; t_ck.sample = (turn & (CK_SAMPLE_OF - 1u)) >= 8u; t_ck.t0 = __rdtsc();
        return 0;
    }
    if (on == CK_COMPARE) { CK_ADD(CKS_HIT, 1); t_ck.ctx = ctx; t_ck.state = CKJ_MAKE; t_ck.check = 1; return 0; }
    if (box == NC_BOX_OFFSCREEN) CK_ADD(CKS_NONE, 1);
    else { CK_ADD(CKS_HIT, 1); CK_ADD(CKS_TRIS, t_ck.e.ntri); }
    ck_hole(ctx, base, &j, &t_ck.e, box == NC_BOX_INSIDE ? t_ck.e.ntri : 0u, nc_rule(&c, 0));
    CK_ADD(CKS_T_HIT, __rdtsc() - t0);
    return 1;
}
/* The batch's triangles and positions, at the first of its two cull routines (list r3, count line r4). 1: the routine is
 * not to run, all triangles stay: this very job then draws what the kept batch will, also one that would have ended here
 * with no triangle left and could never be kept. */
static __attribute__((noinline)) int ck_list(spu_context* ctx, uint32_t pos, uint32_t two_sided_at, uint32_t map)
{
    const uint8_t* ls = ctx->ls;
    const uint32_t list = ctx->gpr[3]._u32[0], line = ctx->gpr[4]._u32[0] & NC_LSM & ~15u;
    const uint32_t ntri = nc_be32(ls, line), nv = nc_be32(ls, line + 4u);
    t_ck.state = CKJ_COUNT;
    if (((list | pos) & 15u) || !ntri || ntri > CK_MAX_TRIS || !nv || nv > 0x4000u || list + 8u * ntri > SPU_LS_SIZE || pos + 16u * nv > SPU_LS_SIZE) { CK_NO(0); return 0; }
    if ((int32_t)map > 0) { CK_NO(1); return 0; }
    if ((int32_t)two_sided_at > 0 && (int8_t)ls[two_sided_at & NC_LSM & ~15u] > 0) { CK_NO(2); return 0; }
    if (!t_ck_list && !(t_ck_list = (uint16_t*)malloc(6u * CK_MAX_TRIS))) return 0;
    uint32_t mx = 0;
    for (uint32_t t = 0; t < ntri; t++) {
        uint16_t* o = t_ck_list + 3u * t;
        memcpy(o, ls + list + 8u * t, 6);
        for (int i = 0; i < 3; i++) { const uint32_t v = __builtin_bswap16(o[i]); if (v > mx) mx = v; }
    }
    if (mx >= nv) { CK_NO(3); return 0; }
    const __m128i bswap = _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
    __m128 lo = _mm_set1_ps(INFINITY), hi = _mm_set1_ps(-INFINITY), bad = _mm_setzero_ps();
    const __m128 big = _mm_set1_ps(1e30f), absm = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
    for (uint32_t i = 0; i < nv; i++) {
        const __m128 v = _mm_castsi128_ps(_mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(ls + pos + 16u * i)), bswap));
        bad = _mm_or_ps(bad, _mm_cmpnle_ps(_mm_and_ps(v, absm), big));
        lo = _mm_min_ps(lo, v); hi = _mm_max_ps(hi, v);
    }
    if (_mm_movemask_ps(bad) & 7) { CK_NO(4); return 0; }
    float a[4], b[4]; _mm_storeu_ps(a, lo); _mm_storeu_ps(b, hi);
    if (t_ck.check) {
        const ck_ent* e = &t_ck.e;
        if (e->ntri != ntri || memcmp(e->lo, a, 12) || memcmp(e->hi, b, 12) || memcmp(vm_base + RSX_KEPT_EA + e->iat, t_ck_list, 6u * ntri)) { t_ck.check = 2; }
    } else { memcpy(t_ck.e.lo, a, 12); memcpy(t_ck.e.hi, b, 12); }
    t_ck.ntri = ntri; t_ck.nvert = nv;
    t_ck.state = CKJ_LIST;
    if (t_ck.check || nc_mode() != 0 || 9u + (3u * ntri + 255u) / 256u > t_ck.room) return 0;
    nc_call c;
    int whole;
    c.view = t_ck.view; c.bmat = t_ck.bmat;
    if (!nc_view_load(ls, &c) || (ck_box(&c, a, b, &whole), !whole)) return 0;
    nc_st32(ctx->ls, line + 8u, ntri);
    return 1;
}
/* 0x57D8's first call of op 42: where the vertices go (registers: drawless_key.h) */
static __attribute__((noinline)) void ck_block(spu_context* ctx)
{
    dlk_regs r;
    r.r4 = ctx->gpr[4]._u32[0]; r.r8 = ctx->gpr[8]._u32[0]; r.r9 = ctx->gpr[9]._u32[0]; r.r10 = ctx->gpr[10]._u32[0];
    r.r12 = ctx->gpr[12]._u32[0]; r.r91 = ctx->gpr[91]._u32[0];
    dlk_job j;
    t_ck.state = CKJ_COUNT;
    if (ctx->gpr[13]._u32[0] || dlk_block(ctx->ls, &r, &j) != DLK_OK || j.ctx != t_ck.base || r.r12 < t_ck.nvert) { CK_NO(5); return; }
    t_ck.out = j.out; t_ck.stride = j.stride; t_ck.size = j.size;
#ifdef CK_TEST
    g_ck_t[5] = j.stride;
#endif
    t_ck.state = CKJ_BLOCK;
}
/* the writer's entry: the vertices are done, nothing of them has left local store yet */
static __attribute__((noinline)) void ck_writer(spu_context* ctx)
{
    const uint8_t* ls = ctx->ls;
    const uint32_t state = t_ck.state;
    t_ck.state = CKJ_NONE;
    if ((ctx->gpr[3]._u32[0] & NC_LSM & ~15u) != t_ck.base) { t_ck.ctx = NULL; return; }
    if (t_ck.sample) { CK_ADD(CKS_T_JOB, __rdtsc() - t_ck.t0); CK_ADD(CKS_N_JOB, 1); }
    if (state != CKJ_BLOCK || nc_be32(ls, t_ck.base + 0x114u) == nc_be32(ls, t_ck.base + 0x118u) || nc_be32(ls, t_ck.base + 0x1A0u)) { t_ck.ctx = NULL; return; }
    ck_ent* const e = &t_ck.e;
    if (t_ck.check) {
        const uint8_t* kept = vm_base + RSX_KEPT_EA + e->vat;
        if (t_ck.check == 1 && e->vlen == t_ck.size && !memcmp(kept, ls + t_ck.out, t_ck.size)) CK_ADD(CKS_SAME, 1);
        else {
            CK_ADD(CKS_DIFF, 1);
            static volatile long said;
            if (__atomic_add_fetch(&said, 1L, __ATOMIC_RELAXED) <= 8) {
                uint32_t i = 0;
                while (i < t_ck.size && i < e->vlen && kept[i] == ls[t_ck.out + i]) i++;
                fprintf(stderr, "[car-keep] DIFFERENT: batch %016llX, %u bytes of vertices (stride %u), kept %u; %s, first other byte %u\n", (unsigned long long)e->k0, t_ck.size,
                        t_ck.stride, e->vlen, t_ck.check == 2 ? "other triangles or positions" : "the same triangles", i);
                fflush(stderr);
            }
        }
        t_ck.ctx = NULL;
        return;
    }
    e->vlen = t_ck.size; e->ntri = t_ck.ntri;
    const uint32_t v = (t_ck.size + 127u) & ~127u;
    if (!ck_alloc(v + 6u * t_ck.ntri, &e->vat, &e->piece, &e->gen)) { t_ck.ctx = NULL; return; }
    e->iat = e->vat + v;
    memcpy(vm_base + RSX_KEPT_EA + e->vat, ls + t_ck.out, t_ck.size);
    memcpy(vm_base + RSX_KEPT_EA + e->iat, t_ck_list, 6u * t_ck.ntri);
    t_ck.state = CKJ_PUT;
}
/* the emitter's entry: the hole up to here is as the graphics side gets it; the attributes' places in a vertex are in it */
static __attribute__((noinline)) void ck_emit(spu_context* ctx)
{
    const uint8_t* ls = ctx->ls;
    ck_ent* const e = &t_ck.e;
    const uint32_t from = nc_be32(ls, t_ck.base + 0xE0u) & NC_LSM, to = ctx->gpr[3]._u32[2] & NC_LSM;
    t_ck.ctx = NULL; t_ck.state = CKJ_NONE;
    int ok = ctx->gpr[4]._u32[0] == 0x1824u && ctx->gpr[6]._u32[0] == 5u && !((from | to) & 3u) && to > from && !((to - from) & 7u) &&
             (to - from) / 4u <= CK_WORDS;
    /* the vertices' place in the ring, as the graphics side counts it: the one of the eight streams' that all attributes lie in */
    uint32_t base = 0, lo = 0xFFFFFFFFu, hi = 0;
    for (uint32_t a = from; ok && a < to; a += 8u) {
        const uint32_t h = nc_be32(ls, a), v = nc_be32(ls, a + 4u);
        if (h >= 0x00041680u && h < 0x000416C0u) { if (v < lo) lo = v; if (v > hi) hi = v; }
    }
    for (uint32_t i = 0; i < 8u && !base; i++) { const uint32_t w = nc_be32(ls, t_ck.base + 0x300u + 4u * i); if ((w >> 31) && w <= lo && hi - w < t_ck.stride) base = w; }
    if (!base) ok = 0;
    e->rel = 0; e->nw = 0;
    int idx = 0;
    for (uint32_t a = from; ok && a < to; a += 8u) {
        const uint32_t h = nc_be32(ls, a), v = nc_be32(ls, a + 4u);
        if (h == 0x0004181Cu) { idx |= 1; continue; }
        if (h == 0x00041820u) { idx |= 2; ok = v == 0x11u; continue; }
        if (h >= 0x00041680u && h < 0x000416C0u) {
            if (v - base >= t_ck.stride) { ok = 0; break; }
            e->rel |= 1ull << (e->nw + 1u); e->w[e->nw] = h; e->w[e->nw + 1u] = v - base; e->nw += 2u;
        } else if (h == 0x00041710u) { e->w[e->nw] = h; e->w[e->nw + 1u] = v; e->nw += 2u; }
        else ok = 0;
    }
    if (!ok || idx != 3 || !e->rel) { CK_NO(6); return; }
    e->used = rsx_kept_pictures();
    ck_put(e);
    CK_ADD(CKS_MADE, 1); CK_ADD(CKS_BYTES, e->vlen + 6u * e->ntri);
}
