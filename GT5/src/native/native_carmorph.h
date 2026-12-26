/*
 * native_carmorph.h -- car parts between two levels of detail, for GT5_CAR_KEEP (part of native_carkeep.h).
 *
 * As a car goes away from the camera, the vertices its next, coarser level doesn't have slide to where that level's are: a + t (b - a),
 * one number t for the whole part (ops 20 and 35; t in op 19's block), another one in nearly every picture. The PS3's job worked
 * the part out again from its packed data each time. Here two finished vertex blocks of the part, made by the ordinary job at two
 * different t, are enough for every t between them: what slides goes in straight lines, in every attribute. The blocks come by
 * themselves: the first one like any kept batch, the second when t has gone far enough, and an end moves out when t goes past it.
 *   The first end comes after two pictures in which nobody asked for the part, which in a race hardly comes about, the second a 32nd further on: 20 to 60 parts a picture go to their jobs
 * in a race's slowest seconds, and the scene keeps none of them. With GT5_CAR_KEEP_SOON=1 (off unless asked for, see native_carkeep.h) both come as soon as they can: the first where the part is
 * seen first, the second in the next picture (two ends close together are as good as two far apart, for as far as they reach: what is worked out from them is off by the same steps of
 * rounding), and when t has run past those, that job works the part out at the very end of the stretch it is heading for, 0 or 1, and draws it at its own t from that and an end that
 * was there (ck_mor_ahead). After that nothing of it needs a job.
 *   In between, only what differs is worked out, once a picture for all passes that show the part at the same t, up to 32 cars of one model (GT5_CAR_KEEP_MORPH,
 * on unless 0). And a little past the ends as well, up to half as far again as they lie apart: a car that drives away slides one way only, so its t is
 * always past the newer end, and until 25 Dec 2026 its jobs ran in every picture (62 to 129 parts a picture in a race's first corner, 3 drawn from here). Such blocks live for a few pictures in a ring of their own, or they would push the standing batches out.
 */
typedef struct { uint32_t off, kind, n; } ck_attr;             /* a vertex's piece: where in it, NV_OUT_*, how many numbers */
/* A race can have 16 cars of one model, each of them between two levels at a t of its own, and one picture's last passes come beside the next one's first */
#define CK_MOR_CARS 32u
typedef struct { float t; uint32_t vat, piece, gen, seen, born; } ck_mor_now;      /* a block between the ends; born: the how manieth it was */
typedef struct {
    uint64_t k0, k1;                             /* the batch's key with t taken as 0; k1 0: empty */
    volatile long lock;
    uint32_t seen, making, ends;                 /* when somebody asked last; the picture an end is being made in; ends there: 0, 1, 2 */
    uint32_t first;                              /* the first sighting */
    float t[2];                                  /* t[0] < t[1] */
    ck_ent e[2];
    uint32_t nattr, diff, nmoved, room;          /* diff: a bit for each attribute that isn't the same at both ends */
    ck_attr at[16];
    uint16_t* moved;                             /* the vertices that slide */
    uint32_t nnow, born;
    ck_mor_now now[CK_MOR_CARS];                 /* the blocks between them, the first nnow */
} ck_mor;
#define CK_MORPHS 4096u                          /* 2 a set */
#ifdef CK_TEST
float g_ck_same_t = 1.0f / 2048.0f;              /* the test program looks at the blend alone with 0 */
uint8_t g_ck_kind[256];                          /* what each byte of a vertex is: 0 nothing, else 1 + the kind (from NV_OUT_F32) */
const uint8_t* g_ck_end[2];                      /* the two ends made last */
#define CK_SAME_T g_ck_same_t
#else
/* As good as the same t: the block made last is drawn again, or an end. Measured: 0.21 mm off at most, over the 321 parts between two levels in one
 * picture of a race with the whole field, 48 cameras and values of t each (max/rig, 24 Dec); a vertex that slides 40 cm is 0.2 mm off. */
#define CK_SAME_T (1.0f / 2048.0f)
#endif
static ck_mor* g_ck_m;
static int ck_mor_open(void) { g_ck_m = (ck_mor*)calloc(CK_MORPHS, sizeof(ck_mor)); return g_ck_m != NULL; }

static ck_mor* ck_mor_find(uint64_t k0, uint64_t k1, int make, uint32_t now)      /* locked when not NULL */
{
    const uint32_t s = (uint32_t)(k0 >> 24) & (CK_MORPHS / 2u - 1u);
    ck_mor* old = NULL;
    for (uint32_t i = 0; i < 2u; i++) {
        ck_mor* m = &g_ck_m[2u * s + i];
        ck_lock(&m->lock);
        if (m->k0 == k0 && m->k1 == k1) { if (old) ck_unlock(&old->lock); return m; }
        if (!make) { ck_unlock(&m->lock); continue; }
        if (!old) { old = m; continue; }
        if (old->k1 && (!m->k1 || (int32_t)(m->seen - old->seen) < 0)) { ck_unlock(&old->lock); old = m; } else ck_unlock(&m->lock);
    }
    if (!old) return NULL;
    uint16_t* const mv = old->moved; const uint32_t room = old->room;
    memset((uint8_t*)old + offsetof(ck_mor, seen), 0, sizeof *old - offsetof(ck_mor, seen));
    old->k0 = k0; old->k1 = k1; old->moved = mv; old->room = room; old->seen = old->first = now;
    return old;
}
/* an end's memory: still the same? (then it stays for the next CK_AGE pictures) */
static int ck_mor_there(uint32_t piece, uint32_t gen, uint32_t now)
{
    const int there = ck_use(piece, now);                                     /* (0: it is being given away, its gen may still be the old one) */
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return there && ck_gen_of(piece) == gen;
}
static void ck_mor_check(ck_mor* m, uint32_t now)
{
    if (m->ends == 2u && !ck_mor_there(m->e[1].piece, m->e[1].gen, now)) { m->ends = 1; m->nnow = 0; }
    if (m->ends && !ck_mor_there(m->e[0].piece, m->e[0].gen, now)) { m->nnow = 0; m->ends--; if (m->ends) { m->e[0] = m->e[1]; m->t[0] = m->t[1]; } }
}
/* How far past its ends a part is still worked out from them. In a + f (b - a) an end's rounding counts |1 - f| and |f| times: twice at f = 1.5, the same as
 * between them at worst twice over: a 65,536th of the part's size. */
#define CK_MOR_LEAST (1.0f / 32.0f)              /* the ends lie so far apart at least */
#define CK_MOR_SOON (1.0f / 512.0f)              /* the first two; more than CK_SAME_T, less than a picture's way (0.005 in a race) */
static int g_ck_mor_past = 1;                    /* tests: 0, only between the ends */
static inline float ck_mor_over(const ck_mor* m) { return g_ck_mor_past ? 0.5f * (m->t[1] - m->t[0]) : 0.0f; }
/* the ordinary job is about to run with this t: is its block wanted as an end? wait: the first one so many pictures after the part was seen first */
static int ck_mor_want(ck_mor* m, float t, uint32_t now, uint32_t wait)
{
    if (m->making && (int32_t)(now - m->making) < 30) return 0;
    ck_mor_check(m, now);
    int want;
    if (m->ends == 0) want = (int32_t)(now - (g_ck_soon ? m->first : m->seen)) >= (int32_t)wait;
    else if (m->ends == 1) want = fabsf(t - m->t[0]) >= (g_ck_soon ? CK_MOR_SOON : CK_MOR_LEAST);
    else want = t < m->t[0] - ck_mor_over(m) || t > m->t[1] + ck_mor_over(m) || (t < m->t[0] && t <= 0.0f) || (t > m->t[1] && t >= 0.9999f);
    if (want) m->making = now | 1u;
    return want;
}
/* what of a vertex isn't the same in a and b (n vertices of st bytes), and which vertices: the list has room for them */
static void ck_mor_slides(ck_mor* m, const uint8_t* a, const uint8_t* b, uint32_t n, uint32_t st)
{
    static const uint8_t size1[5] = { 4, 2, 2, 1, 4 };                        /* F32, S16, HALF, U8, PACK (one word) */
    m->diff = 0; m->nmoved = 0;
    for (uint32_t v = 0; v < n; v++) {
        uint32_t d = 0;
        for (uint32_t i = 0; i < m->nattr; i++) d |= (uint32_t)(memcmp(a + v * st + m->at[i].off, b + v * st + m->at[i].off, m->at[i].kind == NV_OUT_PACK ? 4u : m->at[i].n * size1[m->at[i].kind - NV_OUT_F32]) != 0) << i;
        if (d) { m->diff |= d; m->moved[m->nmoved++] = (uint16_t)v; }
    }
}
static void ck_mor_put(uint64_t k0, uint64_t k1, const ck_ent* e, float t, const ck_attr* at, uint32_t nattr, uint32_t now)
{
    ck_mor* m = ck_mor_find(k0, k1, 0, now);
    if (!m) return;
    m->making = 0;
    ck_mor_check(m, now);
    const uint8_t* const mem = vm_base + RSX_KEPT_EA;
    const int same = !m->ends || (m->e[0].vlen == e->vlen && m->e[0].ntri == e->ntri && m->e[0].stride == e->stride && m->nattr == nattr && !memcmp(m->at, at, nattr * sizeof *at) &&
                                  m->e[0].nw == e->nw && m->e[0].rel == e->rel && !memcmp(m->e[0].w, e->w, 4u * e->nw) && !memcmp(mem + m->e[0].iat, mem + e->iat, 6u * e->ntri));
    if (!same || !nattr) { m->ends = 0; m->nnow = 0; ck_unlock(&m->lock); return; }       /* not what this file takes it for */
    int s = 0;
    if (m->ends == 0) { m->nattr = nattr; memcpy(m->at, at, nattr * sizeof *at); }
    else if (m->ends == 1) { if (t < m->t[0]) { m->e[1] = m->e[0]; m->t[1] = m->t[0]; } else s = 1; }
    else if (t > m->t[0]) s = 1;
    m->e[s] = *e; m->t[s] = t;
    if (!g_ck_soon) m->nnow = 0;                                              /* (else what was worked out stays right, and every pass of this picture has the same) */
#ifdef CK_TEST
    for (int i = 0; i < 2; i++) g_ck_end[i] = vm_base + RSX_KEPT_EA + m->e[i].vat;
    memset(g_ck_kind, 0, sizeof g_ck_kind);
    for (uint32_t i = 0; i < nattr; i++) {
        const uint32_t k = at[i].kind - NV_OUT_F32, size = k == 0 ? 4u * at[i].n : k == 3 ? at[i].n : k == 4 ? 4u : 2u * at[i].n;
        if (at[i].off + size <= sizeof g_ck_kind) memset(g_ck_kind + at[i].off, 1 + (int)k, size);
    }
#endif
    if (m->ends < 2u) m->ends++;
    if (m->ends == 2u) {
        const uint8_t *const a = mem + m->e[0].vat, *const b = mem + m->e[1].vat; const uint32_t st = e->stride, n = e->vlen / st;
        if (m->room < n) { free(m->moved); m->moved = (uint16_t*)malloc(2u * n); m->room = m->moved ? n : 0u; }
        m->diff = 0; m->nmoved = 0;
        if (!m->room) m->ends = 1; else ck_mor_slides(m, a, b, n, st);
    }
    ck_unlock(&m->lock);
}
/* a + f (b - a) for what slides, into a copy of a. (Every processor with AVX2 has the half floats, the build's flags don't name them.) */
__attribute__((target("avx2,fma,f16c"))) static inline __m128i ck_be4(const uint8_t* p) { return _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)p), _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12)); }
__attribute__((target("avx2,fma,f16c"))) static void ck_mor_blend(uint8_t* out, const uint8_t* a, const uint8_t* b, const ck_mor* m, float f, uint32_t st, uint32_t vlen)
{
    memcpy(out, a, vlen);
    const __m128 F = _mm_set1_ps(f);
    const __m128i sw2 = _mm_setr_epi8(1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 15, 14), sw4 = _mm_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
#define CK_LERP(A, B) _mm_add_ps((A), _mm_mul_ps(_mm_sub_ps((B), (A)), F))
    for (uint32_t i = 0; i < m->nattr; i++) {
        if (!(m->diff >> i & 1u)) continue;
        const uint32_t o = m->at[i].off, n = m->at[i].n;
        for (uint32_t k = 0; k < m->nmoved; k++) {
            const uint32_t at = m->moved[k] * st + o; const uint8_t *p = a + at, *q = b + at; uint8_t* d = out + at;
            uint8_t r[16];
            switch (m->at[i].kind) {
            case NV_OUT_F32: _mm_storeu_si128((__m128i*)r, _mm_shuffle_epi8(_mm_castps_si128(CK_LERP(_mm_castsi128_ps(ck_be4(p)), _mm_castsi128_ps(ck_be4(q)))), sw4)); memcpy(d, r, 4u * n); break;
            case NV_OUT_S16: {
                const __m128 x = _mm_cvtepi32_ps(_mm_cvtepi16_epi32(_mm_shuffle_epi8(_mm_loadl_epi64((const __m128i*)p), sw2))), y = _mm_cvtepi32_ps(_mm_cvtepi16_epi32(_mm_shuffle_epi8(_mm_loadl_epi64((const __m128i*)q), sw2)));
                const __m128i z = _mm_cvtps_epi32(CK_LERP(x, y)); _mm_storeu_si128((__m128i*)r, _mm_shuffle_epi8(_mm_packs_epi32(z, z), sw2)); memcpy(d, r, 2u * n); break; }
            case NV_OUT_HALF: {
                const __m128 x = _mm_cvtph_ps(_mm_shuffle_epi8(_mm_loadl_epi64((const __m128i*)p), sw2)), y = _mm_cvtph_ps(_mm_shuffle_epi8(_mm_loadl_epi64((const __m128i*)q), sw2));
                /* what is 0 or more at both ends isn't a hair below it past them: that is rounding, and a shader may take a root of it */
                const __m128 l = CK_LERP(x, y), z = _mm_setzero_ps(), hair = _mm_mul_ps(_mm_max_ps(x, y), _mm_set1_ps(-1.0f / 512.0f));
                const __m128 no = _mm_and_ps(_mm_and_ps(_mm_cmplt_ps(l, z), _mm_cmpge_ps(l, hair)), _mm_cmpge_ps(_mm_min_ps(x, y), z));
                _mm_storeu_si128((__m128i*)r, _mm_shuffle_epi8(_mm_cvtps_ph(_mm_andnot_ps(no, l), _MM_FROUND_TO_NEAREST_INT), sw2)); memcpy(d, r, 2u * n); break; }
            case NV_OUT_U8: for (uint32_t c = 0; c < n; c++) { const float u = (float)p[c] + ((float)q[c] - (float)p[c]) * f + 0.5f; d[c] = u <= 0.0f ? 0u : u >= 255.0f ? 255u : (uint8_t)u; } break;      /* (past an end it can leave the byte) */
            default: {                                                         /* z y x in 10, 11, 11 bits, signed */
                uint32_t u, w; memcpy(&u, p, 4); memcpy(&w, q, 4); u = __builtin_bswap32(u); w = __builtin_bswap32(w);
                const __m128i x = _mm_setr_epi32((int32_t)(u << 21) >> 21, (int32_t)(u << 10) >> 21, (int32_t)u >> 22, 0), y = _mm_setr_epi32((int32_t)(w << 21) >> 21, (int32_t)(w << 10) >> 21, (int32_t)w >> 22, 0);
                const __m128 l = _mm_max_ps(_mm_min_ps(CK_LERP(_mm_cvtepi32_ps(x), _mm_cvtepi32_ps(y)), _mm_setr_ps(1023.0f, 1023.0f, 511.0f, 0.0f)), _mm_setr_ps(-1024.0f, -1024.0f, -512.0f, 0.0f));
                const __m128i z = _mm_cvtps_epi32(_mm_round_ps(l, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC));
                const uint32_t v = ((uint32_t)_mm_extract_epi32(z, 0) & 0x7FFu) | ((uint32_t)_mm_extract_epi32(z, 1) & 0x7FFu) << 11 | (uint32_t)_mm_extract_epi32(z, 2) << 22, be = __builtin_bswap32(v);
                memcpy(d, &be, 4); break; }
            }
        }
    }
#undef CK_LERP
}
/* The job was given `goal` for its t: d are its finished vertices. In their place come those at t, between the end on t's other side and them, exactly as ck_mor_take will have them for
 * the other passes once this block is an end; the job's own go to keep. 0: not to be had, all stays as it is */
static __attribute__((noinline)) int ck_mor_ahead(uint64_t k0, uint64_t k1, uint8_t* d, uint32_t vlen, uint32_t stride, float goal, float t, uint8_t* keep, uint32_t now)
{
    static SPU_THREAD_LOCAL uint16_t* t_moved;
    ck_mor* const m = ck_mor_find(k0, k1, 0, now);
    if (!m) return 0;
    ck_mor_check(m, now);
    int ok = 0;
    if (m->ends == 2u && m->e[0].vlen == vlen && m->e[0].stride == stride && vlen / stride <= 0x4000u && (t_moved || (t_moved = (uint16_t*)malloc(2u * 0x4000u)))) {
        ck_mor q;
        q.nattr = m->nattr; memcpy(q.at, m->at, sizeof q.at); q.moved = t_moved;
        const int up = goal > t;
        const uint8_t* const e = vm_base + RSX_KEPT_EA + m->e[!up].vat;
        const float te = m->t[!up];
        memcpy(keep, d, vlen);
        const uint8_t *const a = up ? e : keep, *const b = up ? keep : e;
        const float ta = up ? te : goal, tb = up ? goal : te;
#ifdef CK_TEST
        g_ck_end[0] = a; g_ck_end[1] = b;
#endif
        ck_mor_slides(&q, a, b, vlen / stride, stride);
        ck_mor_blend(d, a, b, &q, (t - ta) / (tb - ta), stride, vlen);
        ok = 1;
    }
    ck_unlock(&m->lock);
    return ok;
}
/* 1: *out is the part at this t */
static int ck_mor_take(uint64_t k0, uint64_t k1, float t, ck_ent* out, uint32_t now)
{
    ck_mor* m = ck_mor_find(k0, k1, 0, now);
    if (!m) return 0;
    int ok = 0;
    m->seen = now;
    ck_mor_check(m, now);
    for (uint32_t i = 0; i < m->ends && !ok; i++) if (fabsf(t - m->t[i]) <= CK_SAME_T) { *out = m->e[i]; out->iat = m->e[0].iat; ok = 1; }      /* (the same triangles: always the one list, the scene has it in a recording) */
    if (!ok && m->ends == 2u && t >= m->t[0] - ck_mor_over(m) && t <= m->t[1] + ck_mor_over(m)) {
        ck_mor_now *s = NULL, *old = NULL;                                     /* the first made of those that are as good, so that every pass finds the same */
        for (uint32_t i = 0; i < m->nnow; i++) {
            ck_mor_now* const c = &m->now[i];
            if (fabsf(t - c->t) <= CK_SAME_T && (!s || (int32_t)(c->born - s->born) < 0)) s = c;
            if (!old || (int32_t)(c->seen - old->seen) < 0) old = c;
        }
        if (s && !ck_mor_there(s->piece, s->gen, now)) { old = s; s = NULL; }  /* its block has gone, a new one in its place */
        else if (!s && m->nnow < CK_MOR_CARS && (!old || (int32_t)(now - old->seen) < 3)) old = NULL;       /* (else in place of one that nobody asked for lately, or of the oldest) */
        if (!s) {
            uint32_t at, piece, gen;
            if (ck_alloc(1, m->e[0].vlen + 16u, 0u, &at, &piece, &gen)) {
                uint8_t* const mem = vm_base + RSX_KEPT_EA;
                ck_mor_blend(mem + at, mem + m->e[0].vat, mem + m->e[1].vat, m, (t - m->t[0]) / (m->t[1] - m->t[0]), m->e[0].stride, m->e[0].vlen);
                s = old ? old : &m->now[m->nnow++];
                s->t = t; s->vat = at; s->piece = piece; s->gen = gen; s->born = m->born++;
                CK_ADD(CKS_MORPHED, 1);
            }
        }
        if (s) {
            s->seen = now;
            *out = m->e[0]; out->vat = s->vat; ok = 1;
            const float f = (t - m->t[0]) / (m->t[1] - m->t[0]);
            for (int i = 0; i < 3; i++) {
                const float al = m->e[0].lo[i], ah = m->e[0].hi[i], bl = m->e[1].lo[i], bh = m->e[1].hi[i], past = f > 1.0f ? f - 1.0f : f < 0.0f ? -f : 0.0f;
                out->lo[i] = al < bl ? al : bl; out->hi[i] = ah > bh ? ah : bh;
                if (past > 0.0f) {                                                 /* past an end a vertex goes on by so much of its own way */
                    const float up = bh - al, down = bl - ah;                      /* the longest way any of them has */
                    out->lo[i] += past * (f > 1.0f ? (down < 0.0f ? down : 0.0f) : (up > 0.0f ? -up : 0.0f));
                    out->hi[i] += past * (f > 1.0f ? (up > 0.0f ? up : 0.0f) : (down < 0.0f ? -down : 0.0f));
                }
            }
        }
    }
    ck_unlock(&m->lock);
    return ok;
}
