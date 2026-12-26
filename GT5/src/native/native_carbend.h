/*
 * native_carbend.h -- car parts whose matrices are other ones in every picture, for GT5_CAR_KEEP (part of native_carkeep.h).
 *
 * A part that is bent by its matrices (native_carpose.h) is kept for the poses it stays in. A driver's arms, a head, a part that shakes are in another
 * one in every picture: they were worked out by their job each time, 41 us each, and in the first corner of a race with 16 cars that was more than half of
 * what was left of the car jobs (25 Dec 2026: 250 of 395 a picture). But all that is new in them is the matrices. The job unpacks the same mesh every time,
 * looks for the same triangles and packs the same colours and texture places.
 *   So what the job has in its local store in front of its command 33 (the vertices at rest, which matrices each of them follows and by how much) is put aside
 * once, with the finished vertices and the places of the bent numbers in them. From then on a picture costs the sums alone, by the very routines the job
 * uses (sk_loop, nv_out_loop): the finished vertices are the job's, byte for byte. Once for all passes of a picture that show the car in it, for up to 32 cars of
 * one model.
 *   Whether that holds for a part is tried on the part itself: after it was put aside the next job of it in another pose runs as always, and only if what is
 * worked out here is the same in every byte is it drawn this way from then on. If not, never.
 *   A part that has come to rest is left to its job again, for the pose to be kept (that costs nothing a picture, and the scene can record it).
 * GT5_CAR_KEEP_BEND=0: every one by its job. With GT5_CAR_KEEP=2 every job of such a part is compared.
 */
#define CK_BENDS 2048u                           /* parts, 4 a set */
#define CK_BEND_CARS 32u                         /* cars of one model at once: a race can have 16 of them, and one picture's last passes come beside the next one's first */
#define CK_BEND_PLACES 4u
#define CK_BEND_POSE 0x42454E44u                 /* in place of a pose's number, in the key by which ck_part knows a part */
#define CK_BEND_ROOM 0x40000u
enum { CKN_NONE, CKN_TRIAL, CKN_READY, CKN_NEVER };
typedef struct { uint32_t from, off, kind, n, size; float a[4], b[4]; } ck_bend_out;      /* from: 0 the positions, 1 the normals, 2 the tangents */
/* m NULL: none, nor behind it. ok: 1 worked out, 2 it can't be. still: so many pictures in a row its matrices were the same to its job's key (as: ck_bend_as) */
typedef struct { uint8_t* m; uint64_t as; uint32_t seen, still, ok, vat, piece, gen; float lo[3], hi[3]; } ck_bend_now;
/* Where a part's matrices lie in its car's table: whole matrices, {first, how many}. The batch's key doesn't say it, and the same mesh may hang on other matrices elsewhere
 * (two of a kind on one car, a driver in another one), so whoever asks says which of these he means, by h, and gets no other's */
typedef struct { uint32_t h, runs; uint16_t at[CK_RUNS], many[CK_RUNS]; } ck_bend_where;      /* h 0: empty */
typedef struct {
    uint64_t k0, k1;                             /* the batch's key without its matrices; k1 0: empty */
    volatile long lock;
    uint32_t seen, state, making;
    uint64_t last; uint32_t last_at;             /* the whole key of its last job, and when */
    uint32_t n25, nwhere;                        /* its matrices; how often where they lie was learned */
    uint8_t* mem; uint32_t bytes;                /* what was put aside; the places in it: */
    uint32_t g, sets, pr, l5, l6, wt, map, rest; /* groups of four vertices (sets 1: the positions, at 0; 2: normals behind them; 3: tangents too), the program, two lists, the weights, op 42's list, the finished vertices */
    uint32_t count, nvert, nout;
    ck_bend_out out[4];
    ck_ent e;
    ck_bend_now now[CK_BEND_CARS];
    ck_bend_where where[CK_BEND_PLACES];
} ck_bent;
static ck_bent* g_ck_n;
static volatile long g_ck_bend_kb;               /* memory put aside */
static uint32_t g_ck_bend_most = 48u << 10;
static SPU_THREAD_LOCAL ck_bent* t_ck_new;       /* made by the job on this thread, until its draw has been seen */
#ifdef CK_TEST
static int g_ck_bend_test = -1;                  /* GT5_CAR_BEND_TEST=1 in the test program: these parts are never kept in a pose, every job of theirs is compared; a round has the jobs of several pictures */
static int ck_bend_test(void) { if (g_ck_bend_test < 0) { const char* e = getenv("GT5_CAR_BEND_TEST"); g_ck_bend_test = e && *e == '1'; } return g_ck_bend_test; }
#else
#define ck_bend_test() 0
#endif
static int ck_bend_open(void) { g_ck_n = (ck_bent*)calloc(CK_BENDS, sizeof(ck_bent)); return g_ck_n != NULL; }

/* (locked) */
static void ck_bend_free(ck_bent* b)
{
    if (b->mem) { __atomic_fetch_sub(&g_ck_bend_kb, (long)(b->bytes >> 10), __ATOMIC_RELAXED); free(b->mem); b->mem = NULL; }
    for (uint32_t i = 0; i < CK_BEND_CARS && b->now[i].m; i++) { free(b->now[i].m); b->now[i].m = NULL; b->now[i].ok = 0; b->now[i].seen = 0; }
    for (uint32_t i = 0; i < CK_BEND_PLACES; i++) b->where[i].h = 0;
    b->bytes = 0; b->state = CKN_NONE; b->nwhere = 0;
}
static ck_bent* ck_bend_find(uint64_t k0, uint64_t k1, int make, uint32_t now)      /* locked when not NULL */
{
    if (!g_ck_n) return NULL;
    const uint32_t s = (uint32_t)(k0 >> 24) & (CK_BENDS / 4u - 1u);
    ck_bent* old = NULL;
    for (uint32_t i = 0; i < 4u; i++) {
        ck_bent* b = &g_ck_n[4u * s + i];
        ck_lock(&b->lock);
        if (b->k0 == k0 && b->k1 == k1) { if (old) ck_unlock(&old->lock); b->seen = now; return b; }
        if (!make) { ck_unlock(&b->lock); continue; }
        if (!old) { old = b; continue; }
        if (old->k1 && (!b->k1 || (int32_t)(b->seen - old->seen) < 0)) { ck_unlock(&old->lock); old = b; } else ck_unlock(&b->lock);
    }
    if (!old) return NULL;
    ck_bend_free(old);
    old->k0 = k0; old->k1 = k1; old->seen = now; old->making = 0; old->last = 0; old->last_at = 0;
    return old;
}
/* room for one more: 1, if need be instead of one nobody has asked for lately. Under no lock. A look that found none old enough isn't made again for a few pictures (ck_store_new) */
static int ck_bend_room(uint32_t now)
{
    static volatile uint32_t none_at = 0x80000000u;
    if (__atomic_load_n(&g_ck_bend_kb, __ATOMIC_RELAXED) < (long)g_ck_bend_most) return 1;
    if (now - __atomic_load_n(&none_at, __ATOMIC_RELAXED) < 8u) return 0;
    ck_bent* old = NULL; uint32_t age = 600u;
    for (uint32_t i = 0; i < CK_BENDS; i++) { ck_bent* const b = &g_ck_n[i]; if (b->mem && now - b->seen > age && now - b->seen < 0x80000000u) { old = b; age = now - b->seen; } }
    if (!old) { __atomic_store_n(&none_at, now, __ATOMIC_RELAXED); return 0; }
    ck_lock(&old->lock);
    if (now - old->seen >= 600u) ck_bend_free(old);
    ck_unlock(&old->lock);
    return __atomic_load_n(&g_ck_bend_kb, __ATOMIC_RELAXED) < (long)g_ck_bend_most;
}
static __attribute__((noinline)) __m128i ck_bend_put_out(const uint8_t* src, uint8_t* d, uint32_t stride, const uint8_t* map, uint32_t count, const ck_bend_out* o)
{
    const __m128 a = _mm_loadu_ps(o->a), b = _mm_loadu_ps(o->b); const __m128i lanes = _mm_loadu_si128((const __m128i*)k_nv_lanes[o->n]);
    if (o->kind == NV_OUT_F32 && o->size == 12u) { nv_out_loop(src, d, stride, map, count, NV_OUT_F32, 3, 12, a, b, lanes); return _mm_setzero_si128(); }
    if (o->kind == NV_OUT_PACK) return nv_out_loop(src, d, stride, map, count, NV_OUT_PACK, 3, 4, a, b, lanes);
    if (o->kind == NV_OUT_S16 && o->size == 4u) return nv_out_loop(src, d, stride, map, count, NV_OUT_S16, 2, 4, a, b, lanes);
    if (o->kind == NV_OUT_U8 && o->size == 4u) return nv_out_loop(src, d, stride, map, count, NV_OUT_U8, 4, 4, a, b, lanes);
    if (o->kind == NV_OUT_HALF && o->size == 8u) return nv_out_loop(src, d, stride, map, count, NV_OUT_HALF, 4, 8, a, b, lanes);
    const __m128i r = nv_out_any(src, d, stride, map, count, (int)o->kind, o->n, a, b, lanes);
    return o->kind == NV_OUT_F32 ? _mm_setzero_si128() : r;
}
/* 0: a number no host sum may have, among these matrices (as they lie in memory) */
static int ck_bend_sane(const uint8_t* m, uint32_t bytes)
{
    const __m128i ab = _mm_set1_epi32(0x7FFFFFFF);
    __m128i top = _mm_setzero_si128();
    for (uint32_t i = 0; i < bytes; i += 16u) top = _mm_max_epi32(top, _mm_and_si128(nv_bsw(_mm_loadu_si128((const __m128i*)(m + i))), ab));
    top = _mm_cmpgt_epi32(top, _mm_set1_epi32((int)SK_LIM - 1));
    return _mm_testz_si128(top, top);
}
/* the finished vertices of b with these matrices to d. 0: such a number among them */
static __attribute__((noinline)) int ck_bend_work(const ck_bent* b, const uint8_t* m, uint8_t* d, float lo[3], float hi[3])
{
    static SPU_THREAD_LOCAL uint8_t* t_at;                                     /* the vertices on their way */
    if (NC_UNLIKELY(!t_at) && !(t_at = (uint8_t*)malloc(CK_BEND_ROOM + 32u))) return 0;
    uint8_t* const at = (uint8_t*)(((uintptr_t)t_at + 31u) & ~(uintptr_t)31u);
    const uint32_t n = 64u * b->g, mode = _mm_getcsr();
    _mm_setcsr(mode | SPU_MXCSR_RZFZ);
    memcpy(at, b->mem, b->sets * n);
    int ok = 1;
    if (b->sets == 3u) sk_loop(b->mem, m, b->wt, b->l5, b->l6, b->pr, at, at + n, at + 2u * n, b->g, 1);
    else if (b->sets == 2u) sk_loop(b->mem, m, b->wt, b->l5, b->l6, b->pr, at, at + n, at + n, b->g, 0);
    else ok = sk_loop(b->mem, m, b->wt, b->l5, b->l6, b->pr, at, at, at, b->g, -1);
    __m128 l = _mm_set1_ps(INFINITY), h = _mm_set1_ps(-INFINITY);
    for (uint32_t i = 0; i < b->nvert; i++) { const __m128 v = _mm_castsi128_ps(nv_bsw(_mm_loadu_si128((const __m128i*)(at + 16u * i)))); l = _mm_min_ps(l, v); h = _mm_max_ps(h, v); }
    float t[4]; _mm_storeu_ps(t, l); memcpy(lo, t, 12); _mm_storeu_ps(t, h); memcpy(hi, t, 12);
    memcpy(d, b->mem + b->rest, b->e.vlen);
    __m128i acc = _mm_setzero_si128();
    for (uint32_t i = 0; i < b->nout; i++) acc = _mm_max_epu32(acc, ck_bend_put_out(at + b->out[i].from * n, d + b->out[i].off, b->e.stride, b->mem + b->map, b->count, &b->out[i]));
    _mm_setcsr(mode);
    return ok && _mm_movemask_epi8(_mm_cmpgt_epi32(acc, _mm_set1_epi32(0x7F7FFFFE))) == 0;
}
/* These matrices as a job's key has them (ck_key): only a part for which this is the same in every picture can be kept by its job in the pose it is in. One that trembles by less than a
 * hair is in the same slot here all the time, but has another key each time */
static uint64_t ck_bend_as(const uint8_t* m, uint32_t bytes)
{
    uint8_t as[CK_PAL * 48u];
    ck_h h; uint64_t a, b;
    ck_snap(as, m, bytes);
    ck_h_start(&h, bytes); ck_h_add(&h, as, bytes); ck_h_end(&h, bytes, &a, &b);
    return a;
}
/* 1: *out is the part with these matrices: m0, or those it has in the car's table at the places h. exact: for a comparison, also while it is on trial */
static int ck_bend_take(uint64_t k0, uint64_t k1, const uint8_t* m0, uint32_t table, uint32_t h, ck_ent* out, uint32_t now, int exact)
{
    ck_bent* const b = ck_bend_find(k0, k1, 0, now);
    if (!b) return 0;
    int ok = 0;
    uint8_t mem[CK_PAL * 48u] __attribute__((aligned(16)));
    if (!(b->state == CKN_READY || (exact && b->state == CKN_TRIAL))) goto done;
    if (!ck_mor_there(b->e.piece, b->e.gen, now)) { ck_bend_free(b); goto done; }      /* its triangles are gone */
    const uint32_t bytes = 48u * b->n25;
    if (!m0) {
        uint32_t to = 0, i = 0;
        while (i < CK_BEND_PLACES && b->where[i].h != h) i++;
        if (!h || i == CK_BEND_PLACES || !table) goto done;
        const ck_bend_where* const w = &b->where[i];
        for (uint32_t r = 0; r < w->runs; r++) {
            const uint32_t from = 48u * w->at[r], len = 48u * w->many[r];
            if (!ck_table_ok(table, from + len) || to + len > bytes) goto done;
            memcpy(mem + to, vm_base + table + from, len); to += len;
        }
        if (to != bytes) goto done;
        m0 = mem;
    }
    ck_bend_now *s = NULL, *old = NULL;
    uint32_t n = 0;
    for (; n < CK_BEND_CARS && !s && b->now[n].m; n++) {
        ck_bend_now* const c = &b->now[n];
        if (exact ? !memcmp(c->m, m0, bytes) : ck_same_pose(c->m, m0, bytes)) s = c;
        else if (!old || (int32_t)(c->seen - old->seen) < 0) old = c;
    }
    if (s) {
        if (s->seen != now) { const uint64_t as = ck_bend_as(m0, bytes); s->still = as == s->as ? s->still + 1u : 0u; s->as = as; s->seen = now; }
        /* at rest: its job may keep it as it is, which takes it three pictures. Should that not come about in eight, it goes on this way */
        if (!exact && s->still >= 8u && s->still < 16u) { CK_ADD(CKS_BENT_STILL, 1); goto done; }
    } else {
        if (NC_UNLIKELY(!ck_bend_sane(m0, bytes))) goto done;
        s = n < CK_BEND_CARS && (!old || (int32_t)(now - old->seen) < 3) ? &b->now[n] : old;      /* in place of one that nobody asked for lately, else one more, else the oldest */
        if (!s->m && !(s->m = (uint8_t*)malloc(bytes))) goto done;
        memcpy(s->m, m0, bytes);
        s->as = ck_bend_as(m0, bytes); s->seen = now; s->still = 0; s->ok = 0;
    }
    if (s->ok == 2u) goto done;
    if (s->ok && !ck_mor_there(s->piece, s->gen, now)) s->ok = 0;
    if (!s->ok) {
        const unsigned long long t0 = __rdtsc();
        uint32_t at, piece, gen;
        if (!ck_alloc(1, b->e.vlen + 16u, 0u, &at, &piece, &gen)) goto done;
        if (!ck_bend_work(b, s->m, vm_base + RSX_KEPT_EA + at, s->lo, s->hi)) { s->ok = 2; goto done; }
        s->vat = at; s->piece = piece; s->gen = gen; s->ok = 1;
        CK_ADD(CKS_BENT_N, 1); CK_ADD(CKS_BENT_T, __rdtsc() - t0); CK_ADD(CKS_BENT_VERTS, b->nvert);
    }
    *out = b->e; out->vat = s->vat; memcpy(out->lo, s->lo, 12); memcpy(out->hi, s->hi, 12);
    ok = 1;
done:
    ck_unlock(&b->lock);
    return ok;
}
/* A job got these matrices: 1: the ones the block at vat was bent by, 0: others, -1: that block has been given away since. was: the block's first matrix. (vat 0, not known: any car's of this
 * part in one of the pictures from `at` on) */
static int ck_bend_holds(uint64_t k0, uint64_t k1, const uint8_t* m, uint32_t n25, uint32_t at, uint32_t vat, uint32_t now, float was[12])
{
    ck_bent* const b = ck_bend_find(k0, k1, 0, now);
    if (!b) return -1;
    int is = -1;
    for (uint32_t i = 0; i < CK_BEND_CARS && b->now[i].m && is < 1 && b->n25 == n25; i++) {
        const ck_bend_now* const c = &b->now[i];
        if (vat ? c->ok != 1u || c->vat != vat : c->seen - at > 3u) continue;
        is = ck_same_pose(m, c->m, 48u * n25);
        for (uint32_t q = 0; q < 12u; q++) was[q] = nc_f(c->m, 4u * q);
    }
    ck_unlock(&b->lock);
    return is;
}
/* a number for these places; 0: none */
static uint32_t ck_bend_places(const uint16_t* at, const uint16_t* many, uint32_t runs)
{
    if (!runs || runs > CK_RUNS) return 0;
    uint64_t h = runs;
    for (uint32_t r = 0; r < runs; r++) { h = (h ^ ((uint32_t)at[r] << 16 | many[r])) * 0x9E3779B97F4A7C15ull; h ^= h >> 29; }
    h ^= h >> 32;
    return (uint32_t)h ? (uint32_t)h : 1u;
}
/* the matrices of this part lie there in its car's table (h: ck_bend_places) */
static void ck_bend_learn(uint64_t k0, uint64_t k1, const uint16_t* at, const uint16_t* many, uint32_t runs, uint32_t h, uint32_t now)
{
    ck_bent* const b = ck_bend_find(k0, k1, 0, now);
    if (!b) return;
    uint32_t i = 0;
    while (i < CK_BEND_PLACES && b->where[i].h != h) i++;
    if (h && i == CK_BEND_PLACES) {
        ck_bend_where* const w = &b->where[b->nwhere++ % CK_BEND_PLACES];
        w->h = h; w->runs = runs; memcpy(w->at, at, 2u * runs); memcpy(w->many, many, 2u * runs);
        if (b->nwhere == 2u) CK_ADD(CKS_BENT_TWO, 1);
    }
    ck_unlock(&b->lock);
}

/* ---- with the job ------------------------------------------------------------------------------------------------
 * A job of a part that isn't kept in this pose is about to run (key: its whole key). 1: it runs whole, its block is looked at. *teach: from now on the part
 * is known by its addresses */
static int ck_bend_enter(uint64_t k0, uint64_t k1, uint64_t key, const uint8_t* m, uint32_t n25, uint32_t now, int compare, int* teach)
{
    ck_bent* const b = ck_bend_find(k0, k1, 1, now);
    int want = 0;
    if (!b) return 0;
    *teach = b->state == CKN_READY;
    if (b->state == CKN_NONE) {
        const int moved = b->last_at && b->last != key && (b->last_at != now || ck_bend_test());
        if (b->last_at != now) { b->last = key; b->last_at = now; }
        if (moved && (!b->making || now - b->making >= 3u)) { b->making = now | 1u; want = 1; }
    } else if (b->state != CKN_NEVER && (compare || (b->state == CKN_TRIAL && b->last != key))) want = 2;
    ck_unlock(&b->lock);
    if (want == 1 && !ck_bend_room(now)) want = 0;
    if (want == 1) {
        t_ck.e.k0 = k0; t_ck.e.k1 = k1;
        t_sk_note.on = 1;
        if (!t_sk_note.mem && !(t_sk_note.mem = (uint8_t*)malloc(CK_BEND_ROOM))) { t_sk_note.on = 0; return 0; }
        t_ck.bend = 1; t_ck.n25 = n25; t_ck.key = key;
        return 1;
    }
    if (want == 2) {
        if (!ck_bend_take(k0, k1, m, 0u, 0u, &t_ck.e, now, 1)) return 0;
        t_ck.e.k0 = k0; t_ck.e.k1 = k1;
        t_ck.bend = 2; t_ck.check = 1;
        return 1;
    }
    return 0;
}
/* the job has its vertices ready: put aside what it had at its command 33, and them. 0: not a part this file understands */
static int ck_bend_make(const uint8_t* ls, const ck_ent* e)
{
    const uint32_t g = t_sk_note.g, sets = t_sk_note.sets, n = 64u * g;
    if (t_ck_new) { ck_bend_free(t_ck_new); free(t_ck_new); t_ck_new = NULL; }
    if (t_sk_note.on != 2 || !g || t_ck.nvert > 4u * g || t_sk_note.mats > 48u * t_ck.n25) return 0;      /* its matrices are all it reads */
    ck_bent* const b = (ck_bent*)calloc(1, sizeof *b);
    if (!b) return 0;
    uint32_t map = 0, count = 0, ok = 1, pos = 0;
    for (uint32_t i = 0; i < t_nv_note.n; i++) {
        const uint32_t src = t_nv_note.a[i].src, dst = t_nv_note.a[i].dst - t_ck.out;
        uint32_t from = 3;
        if (!t_nv_note.a[i].known) { ok = 0; break; }
        if (src == t_sk_note.po) from = 0; else if (sets > 1u && src == t_sk_note.no) from = 1; else if (sets > 2u && src == t_sk_note.ta) from = 2;
        if (from == 3u) {                                                     /* something else; it may not lie inside of what is bent */
            const uint32_t end = src + n;
            if ((src < t_sk_note.po + n && t_sk_note.po < end) || (sets > 1u && src < t_sk_note.no + n && t_sk_note.no < end) || (sets > 2u && src < t_sk_note.ta + n && t_sk_note.ta < end)) ok = 0;
            continue;
        }
        if (b->nout == 4u || (count && (map != t_nv_note.a[i].map || count != t_nv_note.a[i].count)) || dst + t_nv_note.a[i].size > t_ck.stride) { ok = 0; break; }
        map = t_nv_note.a[i].map; count = t_nv_note.a[i].count; pos |= from == 0;
        ck_bend_out* const o = &b->out[b->nout++];
        o->from = from; o->off = dst; o->kind = t_nv_note.a[i].kind; o->n = t_nv_note.a[i].comps; o->size = t_nv_note.a[i].size;
        memcpy(o->a, t_nv_note.a[i].A, 16); memcpy(o->b, t_nv_note.a[i].B, 16);
    }
    if (!ok || !pos || t_nv_note.n >= 16u || count * t_ck.stride > e->vlen || map + 2u * count > SPU_LS_SIZE) { free(b); return 0; }
    for (uint32_t i = 0; i < count; i++) if ((nc_be16(ls, map + 2u * i) & 0xFFF0u) + 16u > n) { free(b); return 0; }
    const uint32_t head = t_sk_note.bytes, mb = (2u * count + 31u) & ~15u, all = head + mb + e->vlen + 32u;
    if (all > 2u * CK_BEND_ROOM || !(b->mem = (uint8_t*)malloc(all))) { free(b); return 0; }
    memcpy(b->mem, t_sk_note.mem, head);
    memset(b->mem + head, 0, mb); memcpy(b->mem + head, ls + map, 2u * count);
    memcpy(b->mem + head + mb, ls + t_ck.out, e->vlen);
    b->bytes = all; b->g = g; b->sets = sets; b->pr = t_sk_note.pr; b->l5 = t_sk_note.l5; b->l6 = t_sk_note.l6; b->wt = t_sk_note.wt;
    b->map = head; b->rest = head + mb; b->count = count; b->nvert = t_ck.nvert; b->n25 = t_ck.n25;
    __atomic_fetch_add(&g_ck_bend_kb, (long)(all >> 10), __ATOMIC_RELAXED);
    t_ck_new = b;
    return 1;
}
/* the job's draw is known as well (e) */
static void ck_bend_put(const ck_ent* e, uint32_t now)
{
    ck_bent* const n = t_ck_new;
    t_ck_new = NULL;
    if (!n) return;
    ck_bent* const b = ck_bend_find(e->k0, e->k1, 0, now);
    if (!b || b->state != CKN_NONE) { ck_bend_free(n); free(n); if (b) ck_unlock(&b->lock); return; }
    b->mem = n->mem; b->bytes = n->bytes;
    b->g = n->g; b->sets = n->sets; b->pr = n->pr; b->l5 = n->l5; b->l6 = n->l6; b->wt = n->wt; b->map = n->map; b->rest = n->rest;
    b->count = n->count; b->nvert = n->nvert; b->nout = n->nout; b->n25 = n->n25;
    memcpy(b->out, n->out, sizeof b->out);
    b->e = *e; b->last = t_ck.key;
    b->state = CKN_TRIAL;
    ck_unlock(&b->lock);
    free(n);
    CK_ADD(CKS_BENT_MADE, 1);
}
/* the comparison with a job came out so */
static void ck_bend_said(uint64_t k0, uint64_t k1, int same, uint32_t now)
{
    ck_bent* const b = ck_bend_find(k0, k1, 0, now);
    if (!b) return;
    if (!same) { ck_bend_free(b); b->state = CKN_NEVER; CK_ADD(CKS_BENT_BAD, 1); }
    else if (b->state == CKN_TRIAL) b->state = CKN_READY;
    ck_unlock(&b->lock);
}
#ifdef CK_TEST
/* For the test with a field of equal cars: the parts that are bent or blended here now, by the way ck_part and the scene ask for them */
typedef struct { uint64_t k0, k1; uint32_t blend, h, most, bytes; float t0, t1; uint32_t runs; uint16_t at[CK_RUNS], many[CK_RUNS]; } ck_test_part;       /* most: how many matrices its table has to have */
int ck_test_parts(ck_test_part* to, int max)
{
    const uint32_t now = rsx_kept_pictures();
    int n = 0;
    for (uint32_t i = 0; i < CK_BENDS && n < max; i++) {
        const ck_bent* const b = &g_ck_n[i];
        if (b->state != CKN_READY || !b->where[0].h || !ck_mor_there(b->e.piece, b->e.gen, now)) continue;
        ck_test_part q = { b->k0, b->k1, 0u, b->where[0].h, 0u, b->e.vlen, 0.0f, 0.0f };
        q.runs = b->where[0].runs; memcpy(q.at, b->where[0].at, sizeof q.at); memcpy(q.many, b->where[0].many, sizeof q.many);
        for (uint32_t r = 0; r < q.runs; r++) if ((uint32_t)q.at[r] + q.many[r] > q.most) q.most = (uint32_t)q.at[r] + q.many[r];
        to[n++] = q;
    }
    for (uint32_t i = 0; i < CK_MORPHS && n < max; i++) {
        ck_mor* const m = &g_ck_m[i];
        ck_mor_check(m, now);
        if (m->ends != 2u) continue;
        const ck_test_part q = { m->k0, m->k1, 1u, 0u, 0u, m->e[0].vlen, m->t[0], m->t[1] };
        to[n++] = q;
    }
    return n;
}
int ck_test_ask(const ck_test_part* q, uint32_t table, uint32_t h, float t, uint32_t* vat)
{
    ck_ent e;
    if (!(q->blend ? ck_mor_take(q->k0, q->k1, t, &e, rsx_kept_pictures()) : ck_bend_take(q->k0, q->k1, NULL, table, h, &e, rsx_kept_pictures(), 0))) return 0;
    *vat = e.vat;
    return 1;
}
/* the block at vat against one worked out for it alone; shift: with the matrices that lie so many further on */
int ck_test_right(const ck_test_part* q, uint32_t table, uint32_t shift, float t, uint32_t vat)
{
    uint8_t* const d = (uint8_t*)malloc(q->bytes + 64u);
    int ok = 0;
    if (q->blend) {
        ck_mor* const m = ck_mor_find(q->k0, q->k1, 0, 0u);
        if (m) {
            if (m->ends == 2u) { ck_mor_blend(d, vm_base + RSX_KEPT_EA + m->e[0].vat, vm_base + RSX_KEPT_EA + m->e[1].vat, m, (t - m->t[0]) / (m->t[1] - m->t[0]), m->e[0].stride, m->e[0].vlen); ok = 1; }
            ck_unlock(&m->lock);
        }
    } else {
        ck_bent* const b = ck_bend_find(q->k0, q->k1, 0, 0u);
        if (b) {
            uint8_t mem[CK_PAL * 48u]; uint32_t to = 0; float lo[3], hi[3];
            for (uint32_t r = 0; r < q->runs; r++) { memcpy(mem + to, vm_base + table + 48u * (q->at[r] + shift), 48u * q->many[r]); to += 48u * q->many[r]; }
            ok = ck_bend_work(b, mem, d, lo, hi);
            ck_unlock(&b->lock);
        }
    }
    ok = ok && !memcmp(d, vm_base + RSX_KEPT_EA + vat, q->bytes);
    free(d);
    return ok;
}
/* the same part hangs on other matrices, too: `shift` further on. The number of those places */
uint32_t ck_test_elsewhere(const ck_test_part* q, uint32_t shift)
{
    uint16_t at[CK_RUNS];
    for (uint32_t r = 0; r < q->runs; r++) at[r] = (uint16_t)(q->at[r] + shift);
    const uint32_t h = ck_bend_places(at, q->many, q->runs);
    ck_bend_learn(q->k0, q->k1, at, q->many, q->runs, h, rsx_kept_pictures());
    return h;
}
/* how far the small ring has gone: another number after every block */
uint32_t ck_test_ring_at(void) { return g_ck_ring[1].cur * CK_MPIECE + g_ck_ring[1].at; }
#endif
