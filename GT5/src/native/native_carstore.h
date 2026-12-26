/*
 * native_carstore.h -- where the finished car parts lie (part of native_carkeep.h; the memory is rsx_kept.h's).
 *
 * It was a ring of six pieces of 16 MB, and a piece was given away whole. A race with 16 cars around the player's fills them within a minute; then the next piece
 * always held something that is drawn, so nothing could be kept any more, and every part that was new from then on was made again in every picture of the race
 * (25 Dec 2026, 2.11, High Speed Ring: 57,000 to 165,000 times in 5 s; up to nine tenths of all car jobs).
 *
 * Now each part has pages of its own, a hand goes round, and what nobody drew for a while makes room, part by part. The memory grows by 16 MB at a time, up to what
 * the PC has room for (GT5_CAR_STORE=<MB> says otherwise; 0: the ring as it was).
 *
 * Who draws from a part says so first (ck_use), once a picture at least, and the part then stays for the next CK_AGE pictures. Giving away and using meet in one word,
 * the picture of the last use: the giver puts CK_TAKEN there if it is still the old one it has seen, so a part is either in use or gone, never both.
 */
#define CK_BIG_AT  (CK_PIECES * CK_PIECE + CK_MPIECES * CK_MPIECE)    /* behind the two rings */
#define CK_GROW    0x01000000u
#define CK_GROW_PG (CK_GROW >> 12)
#define CK_PG0     0x1000u                       /* a ck_ent's piece from here on: a page of it, its first */
#define CK_TAKEN   0xFFFFFFFFu
typedef struct {
    volatile uint32_t gen, used;                 /* of a block's first page: which one it is (0: free); the picture it was last used in */
    uint16_t len, back;                          /* pages of the block; how many pages its first one is before this one */
    volatile uint32_t scene;                     /* 1: something the scene keeps may be drawn from it, it has to hear when it goes; the rest: its number in the count */
} ck_page;
static ck_page* g_ck_pg;
static uint32_t g_ck_pg_all, g_ck_pg_most, g_ck_pg_open, g_ck_pg_hand, g_ck_pg_gen;      /* pages there could be, may be, are; under g_ck_mem_lock */
static volatile int g_ck_store = -1;             /* 1: part by part, 0: the ring */
static uint32_t g_ck_short;                      /* no more memory before this picture: the PC is short of it */

/* GT5_CAR_STORE_COUNT=1 (development): how much would lie here if nothing were ever given away, by when it was last drawn */
#define CK_ALL (1u << 17)
static struct ck_all { volatile uint64_t k; volatile uint32_t pages, used; }* g_ck_all;
static uint32_t ck_count(uint64_t k0, uint32_t bytes, uint32_t now)
{
    if (__builtin_expect(!g_ck_all, 1)) return 0;
    for (uint32_t i = (uint32_t)(k0 >> 44) & (CK_ALL - 1u), n = 0; n < 64u; n++, i = (i + 1u) & (CK_ALL - 1u)) {
        uint64_t k = __atomic_load_n(&g_ck_all[i].k, __ATOMIC_RELAXED);
        if (!k && bytes && __atomic_compare_exchange_n(&g_ck_all[i].k, &k, k0, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) { g_ck_all[i].pages = (bytes + 4095u) >> 12; k = k0; }
        if (k == k0) { g_ck_all[i].used = now; return i + 1u; }
        if (!k) return 0;
    }
    return 0;
}
static void ck_count_say(uint32_t now)
{
    if (!g_ck_all) return;
    static const uint32_t age[7] = { 8, 60, 240, 600, 1800, 7200, 0x7FFFFFFF };
    uint32_t n[7] = { 0 }, pg[7] = { 0 };
    for (uint32_t i = 0; i < CK_ALL; i++) {
        if (!g_ck_all[i].k) continue;
        for (int a = 0; a < 7; a++) if (now - g_ck_all[i].used <= age[a]) { n[a]++; pg[a] += g_ck_all[i].pages; }
    }
    fprintf(stderr, "[car-store] different parts drawn so far: %u, %.0f MB; in the last", n[6], (double)pg[6] / 256.0);
    for (int a = 0; a < 6; a++) fprintf(stderr, "%s %u pictures %u, %.0f MB", a ? ";" : "", age[a], n[a], (double)pg[a] / 256.0);
    fprintf(stderr, "\n");
}

static inline volatile uint32_t* ck_used_of(uint32_t piece) { return piece >= CK_PG0 ? &g_ck_pg[piece - CK_PG0].used : &g_ck_piece[piece].used; }
static inline uint32_t ck_gen_of(uint32_t piece) { return __atomic_load_n(piece >= CK_PG0 ? &g_ck_pg[piece - CK_PG0].gen : &g_ck_piece[piece].gen, __ATOMIC_SEQ_CST); }
/* a piece is used in picture `now` (never back to an earlier one, whoever comes late). 0: it was given away */
static inline int ck_use(uint32_t piece, uint32_t now)
{
    volatile uint32_t* const u = ck_used_of(piece);
    uint32_t was = __atomic_load_n(u, __ATOMIC_SEQ_CST);
    while (was != CK_TAKEN && (int32_t)(now - was) > 0) if (__atomic_compare_exchange_n(u, &was, now, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return 1;
    return was != CK_TAKEN;
}
/* the scene draws from there (an address in the memory): the block stays for the next pictures. 0: it is gone */
static int ck_use_at(uint32_t at, uint32_t now)
{
    if (at >= RSX_KEPT_SIZE) return 1;
    if (at < CK_PIECES * CK_PIECE) return ck_use(at / CK_PIECE, now);
    if (at < CK_BIG_AT) return ck_use(CK_PIECES + (at - CK_PIECES * CK_PIECE) / CK_MPIECE, now);
    uint32_t p = (at - CK_BIG_AT) >> 12;
    if (!g_ck_pg || p >= g_ck_pg_all) return 1;
    p -= __atomic_load_n(&g_ck_pg[p].back, __ATOMIC_ACQUIRE);
    if (p >= g_ck_pg_all || !ck_use(CK_PG0 + p, now)) return 0;
    if (!(__atomic_load_n(&g_ck_pg[p].scene, __ATOMIC_RELAXED) & 1u)) __atomic_fetch_or(&g_ck_pg[p].scene, 1u, __ATOMIC_RELEASE);
    if (__builtin_expect(g_ck_all != NULL, 0)) { const uint32_t k = g_ck_pg[p].scene >> 1; if (k) g_ck_all[k - 1u].used = now; }
    return 1;
}

/* ---- all below: under g_ck_mem_lock */
static inline int ck_old(const ck_page* b, uint32_t used, uint32_t now, uint32_t age) { return used == CK_TAKEN || (int32_t)(now - used) >= (int32_t)(b->gen ? age : CK_AGE); }
static void ck_lay(uint32_t p, uint32_t len)
{
    g_ck_pg[p].len = (uint16_t)len;
    for (uint32_t i = 0; i < len; i++) __atomic_store_n(&g_ck_pg[p + i].back, (uint16_t)i, __ATOMIC_RELEASE);
}
static void ck_free_block(uint32_t p, uint32_t len)
{
    g_ck_pg[p].gen = 0; g_ck_pg[p].scene = 0;
    __atomic_store_n(&g_ck_pg[p].used, CK_TAKEN, __ATOMIC_SEQ_CST);
    ck_lay(p, len);
}
/* [from, to), whole blocks that nobody used lately, becomes free. 0: one of them has just been used; it goes on until that ends */
static int ck_clear(uint32_t from, uint32_t to, uint32_t now, uint32_t age)
{
    void (*const gone)(uint32_t, uint32_t) = __atomic_load_n(&g_rsx_kept_gone, __ATOMIC_ACQUIRE);
    for (uint32_t p = from; p < to; p += g_ck_pg[p].len) {
        ck_page* const b = &g_ck_pg[p];
        uint32_t was = __atomic_load_n(&b->used, __ATOMIC_SEQ_CST);
        if (was != CK_TAKEN && (!ck_old(b, was, now, age) || !__atomic_compare_exchange_n(&b->used, &was, CK_TAKEN, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))) return 0;
        if (b->gen) { CK_ADD(CKS_GIVEN, 1); CK_ADD(CKS_GIVEN_PG, b->len); __atomic_store_n(&b->gen, 0u, __ATOMIC_SEQ_CST); }
        if (gone && (b->scene & 1u)) gone(RSX_KEPT_IO + CK_BIG_AT + (p << 12), (uint32_t)b->len << 12);
        b->scene = 0;
    }
    return 1;
}
/* n pages in a row from the hand on that are free or that nobody used for `age` pictures; looks at `most` blocks */
static int ck_take(uint32_t n, uint32_t now, uint32_t age, uint32_t most, uint32_t* at)
{
    const uint32_t end = g_ck_pg_open, start = g_ck_pg_hand < end ? g_ck_pg_hand : 0u;
    uint32_t p = start, from = p;
    int round = 0;
    if (!end) return 0;
    while (most--) {
        const ck_page* const b = &g_ck_pg[p];
        const int old = ck_old(b, __atomic_load_n(&b->used, __ATOMIC_RELAXED), now, age);
        if (!(p & (CK_GROW_PG - 1u))) from = p;                                /* (a block lies within one step of the memory) */
        p += b->len;
        if (!old) from = p;
        else if (p - from >= n) {
            if (ck_clear(from, p, now, age)) {
                if (p - from > n) ck_free_block(from + n, p - from - n);
                ck_lay(from, n);
                g_ck_pg_hand = from + n;
                *at = from;
                return 1;
            }
            from = p;
        }
        if (p >= end) { if (round) break; p = from = 0; round = 1; }
        if (round && p >= start) break;
    }
    return 0;
}
static int ck_grow(uint32_t now)
{
    if (g_ck_pg_open + CK_GROW_PG > g_ck_pg_most || (int32_t)(now - g_ck_short) < 0) return 0;
    if (g_ck_pg_open >= CK_PIECES * CK_PIECE >> 12 && rsx_kept_short()) { g_ck_short = now + 600u; return 0; }      /* (as much as there always was comes without a question) */
    if (!rsx_kept_commit(CK_BIG_AT + (g_ck_pg_open << 12), CK_GROW)) { g_ck_short = now + 3600u; CK_ADD(CKS_FULLMEM, 1); return 0; }
    ck_free_block(g_ck_pg_open, CK_GROW_PG);
    g_ck_pg_hand = g_ck_pg_open;
    __atomic_store_n(&g_ck_pg_open, g_ck_pg_open + CK_GROW_PG, __ATOMIC_RELEASE);
    return 1;
}
/* size bytes for a part with this key; *piece, *gen: what it is known by */
static int ck_store_new(uint32_t size, uint64_t k0, uint32_t now, uint32_t* at, uint32_t* piece, uint32_t* gen)
{
    /* first what nobody has drawn for some 20 s, as far as a short look finds it; then more memory; then what is younger. A round that found nothing isn't made again
     * for a few pictures */
    static const uint32_t age[3] = { 480u, 90u, CK_AGE };
    static uint32_t none_n[3] = { ~0u, ~0u, ~0u }, none_at[3];
    const uint32_t n = (size + 4095u) >> 12, k = ck_count(k0, size, now);
    uint32_t p = 0;
    if (!n || n > CK_GROW_PG) return 0;
    int ok = ck_take(n, now, 2400u, 512u, &p) || (ck_grow(now) && ck_take(n, now, 2400u, 4u, &p));
    for (int i = 0; i < 3 && !ok; i++) {
        if (n >= none_n[i] && now - none_at[i] < 8u) continue;
        ok = ck_take(n, now, age[i], ~0u, &p);
        none_n[i] = ok ? ~0u : n; none_at[i] = now;
    }
    if (!ok) { CK_ADD(CKS_FULL, 1); return 0; }
    ck_page* const b = &g_ck_pg[p];
    if (!++g_ck_pg_gen) g_ck_pg_gen = 1u;
    b->scene = k << 1;
    __atomic_store_n(&b->used, now, __ATOMIC_SEQ_CST);
    __atomic_store_n(&b->gen, g_ck_pg_gen, __ATOMIC_SEQ_CST);
    *at = CK_BIG_AT + (p << 12); *piece = CK_PG0 + p; *gen = g_ck_pg_gen;
    return 1;
}
#ifdef CK_TEST
static int gt5_setting_int(const char* key, int unset) { const char* const e = getenv(key); return e && *e ? atoi(e) : unset; }
static int g_ck_blind, g_ck_big, g_ck_bend, g_ck_moving, g_ck_soon;
#else
extern int gt5_setting_int(const char* key, int if_unset);
#endif
/* the setting, or another one than before (tests turn it while a race runs): what lies in the other place ends */
static __attribute__((noinline)) void ck_store_set(void)
{
    const int e = gt5_setting_int("GT5_CAR_STORE", -1);
    g_ck_blind = gt5_setting_int("GT5_CAR_KEEP_BLIND", 1) != 0;
    g_ck_big = gt5_setting_int("GT5_CAR_KEEP_BIG", 1) != 0;
    g_ck_soon = gt5_setting_int("GT5_CAR_KEEP_SOON", 0) != 0;
    g_ck_bend = gt5_setting_int("GT5_CAR_KEEP_BEND", 1) != 0;
    g_ck_moving = gt5_setting_int("GT5_CAR_MOVING", 1) != 0;
    int on = e != 0;
    if (g_ck_ring[1].open <= (int)CK_MPIECES_LITTLE && rsx_kept_most() < 256u) g_ck_ring[1].count = CK_MPIECES_LITTLE;
    if (on && !g_ck_pg) {
        const uint32_t room = (RSX_KEPT_SIZE - CK_BIG_AT) >> 20;
        uint32_t mb = e > 0 ? (uint32_t)e : rsx_kept_most();
        mb = (mb < 16u ? 16u : mb > room ? room : mb) & ~15u;
        ck_page* const pg = (ck_page*)calloc((size_t)room << 8, sizeof(ck_page));
        const char* const c = getenv("GT5_CAR_STORE_COUNT");
        if (pg && c && *c == '1') g_ck_all = (struct ck_all*)calloc(CK_ALL, sizeof *g_ck_all);
        g_ck_pg_all = pg ? room << 8 : 0u; g_ck_pg_most = mb << 8;
        __atomic_store_n(&g_ck_pg, pg, __ATOMIC_RELEASE);
        if (pg) fprintf(stderr, "[car-store] finished car parts: up to %u MB, 16 MB at a time, given away part by part\n", mb);
    }
    if (!g_ck_pg) on = 0;
    const int was = g_ck_store;
    if (was >= 0 && was != on) {
        void (*const gone)(uint32_t, uint32_t) = __atomic_load_n(&g_rsx_kept_gone, __ATOMIC_ACQUIRE);
        /* (its last pictures may still be drawn: it is given out again when nobody has used it for CK_AGE pictures) */
        if (was) for (uint32_t p = 0; p < g_ck_pg_open; p += g_ck_pg[p].len) __atomic_store_n(&g_ck_pg[p].gen, 0u, __ATOMIC_SEQ_CST);
        else for (uint32_t i = 0; i < CK_PIECES; i++) if (g_ck_piece[i].gen & 1u) __atomic_store_n(&g_ck_piece[i].gen, g_ck_piece[i].gen + 1u, __ATOMIC_SEQ_CST);
        if (gone) gone(RSX_KEPT_IO + (was ? CK_BIG_AT : 0u), was ? g_ck_pg_open << 12 : CK_PIECES * CK_PIECE);
        fprintf(stderr, "[car-store] %s\n", on ? "part by part from now on" : "the ring of 96 MB from now on");
    }
    __atomic_store_n(&g_ck_store, on, __ATOMIC_RELEASE);
}
