/*
 * native_carmorph.h -- car parts between two levels of detail, for GT5_CAR_KEEP (part of native_carkeep.h).
 *
 * As a car goes away from the camera, the vertices its next, coarser level doesn't have slide to where that level's are: a + t (b - a),
 * one number t for the whole part (ops 20 and 35; t in op 19's block), another one in nearly every picture. The PS3's job worked
 * the part out again from its packed data each time. Here two finished vertex blocks of the part, made by the ordinary job at two
 * different t, are enough for every t between them: what slides goes in straight lines, in every attribute. The blocks come by
 * themselves: the first one like any kept batch, the second when t has gone far enough, and an end moves out when t goes past it.
 *   In between, only what differs is worked out, once a picture for all passes that show the part at the same t (GT5_CAR_KEEP_MORPH,
 * on unless 0). Such blocks live for a few pictures in a ring of their own, or they would push the standing batches out.
 */
typedef struct { uint32_t off, kind, n; } ck_attr;             /* a vertex's piece: where in it, NV_OUT_*, how many numbers */
typedef struct {
    uint64_t k0, k1;                             /* the batch's key with t taken as 0; k1 0: empty */
    volatile long lock;
    uint32_t seen, making, ends;                 /* the first sighting; the picture an end is being made in; ends there: 0, 1, 2 */
    float t[2];                                  /* t[0] < t[1] */
    ck_ent e[2];
    uint32_t nattr, diff, nmoved, room;          /* diff: a bit for each attribute that isn't the same at both ends */
    ck_attr at[16];
    uint16_t* moved;                             /* the vertices that slide */
    float now_t; uint32_t now_vat, now_piece, now_gen, now_ok;   /* the block between them that was made last */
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
    old->k0 = k0; old->k1 = k1; old->moved = mv; old->room = room; old->seen = now;
    return old;
}
/* an end's memory: still the same? (then it stays for the next CK_AGE pictures) */
static int ck_mor_there(uint32_t piece, uint32_t gen, uint32_t now)
{
    ck_use(piece, now);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return __atomic_load_n(&g_ck_piece[piece].gen, __ATOMIC_SEQ_CST) == gen;
}
static void ck_mor_check(ck_mor* m, uint32_t now)
{
    if (m->ends == 2u && !ck_mor_there(m->e[1].piece, m->e[1].gen, now)) { m->ends = 1; m->now_ok = 0; }
    if (m->ends && !ck_mor_there(m->e[0].piece, m->e[0].gen, now)) { m->now_ok = 0; m->ends--; if (m->ends) { m->e[0] = m->e[1]; m->t[0] = m->t[1]; } }
}
/* the ordinary job is about to run with this t: is its block wanted as an end? */
static int ck_mor_want(ck_mor* m, float t, uint32_t now)
{
    if (m->making && (int32_t)(now - m->making) < 30) return 0;
    ck_mor_check(m, now);
    int want;
    if (m->ends == 0) want = (int32_t)(now - m->seen) >= CK_AGAIN;
    else if (m->ends == 1) want = fabsf(t - m->t[0]) >= 0.125f;
    else want = t < m->t[0] - 0.0625f || t > m->t[1] + 0.0625f || (t < m->t[0] && t <= 0.0f) || (t > m->t[1] && t >= 0.9999f);
    if (want) m->making = now | 1u;
    return want;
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
    if (!same || !nattr) { m->ends = 0; m->now_ok = 0; ck_unlock(&m->lock); return; }       /* not what this file takes it for */
    int s = 0;
    if (m->ends == 0) { m->nattr = nattr; memcpy(m->at, at, nattr * sizeof *at); }
    else if (m->ends == 1) { if (t < m->t[0]) { m->e[1] = m->e[0]; m->t[1] = m->t[0]; } else s = 1; }
    else if (t > m->t[0]) s = 1;
    m->e[s] = *e; m->t[s] = t; m->now_ok = 0;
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
        static const uint8_t size1[5] = { 4, 2, 2, 1, 4 };                    /* F32, S16, HALF, U8, PACK (one word) */
        if (m->room < n) { free(m->moved); m->moved = (uint16_t*)malloc(2u * n); m->room = m->moved ? n : 0u; }
        m->diff = 0; m->nmoved = 0;
        if (!m->room) m->ends = 1;
        for (uint32_t v = 0; v < n && m->ends == 2u; v++) {
            uint32_t d = 0;
            for (uint32_t i = 0; i < nattr; i++) d |= (uint32_t)(memcmp(a + v * st + at[i].off, b + v * st + at[i].off, at[i].kind == NV_OUT_PACK ? 4u : at[i].n * size1[at[i].kind - NV_OUT_F32]) != 0) << i;
            if (d) { m->diff |= d; m->moved[m->nmoved++] = (uint16_t)v; }
        }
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
                _mm_storeu_si128((__m128i*)r, _mm_shuffle_epi8(_mm_cvtps_ph(CK_LERP(x, y), _MM_FROUND_TO_NEAREST_INT), sw2)); memcpy(d, r, 2u * n); break; }
            case NV_OUT_U8: for (uint32_t c = 0; c < n; c++) d[c] = (uint8_t)((float)p[c] + ((float)q[c] - (float)p[c]) * f + 0.5f); break;
            default: {                                                         /* z y x in 10, 11, 11 bits, signed */
                uint32_t u, w; memcpy(&u, p, 4); memcpy(&w, q, 4); u = __builtin_bswap32(u); w = __builtin_bswap32(w);
                const __m128i x = _mm_setr_epi32((int32_t)(u << 21) >> 21, (int32_t)(u << 10) >> 21, (int32_t)u >> 22, 0), y = _mm_setr_epi32((int32_t)(w << 21) >> 21, (int32_t)(w << 10) >> 21, (int32_t)w >> 22, 0);
                const __m128 l = CK_LERP(_mm_cvtepi32_ps(x), _mm_cvtepi32_ps(y));
                const __m128i z = _mm_cvtps_epi32(_mm_round_ps(l, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC));
                const uint32_t v = ((uint32_t)_mm_extract_epi32(z, 0) & 0x7FFu) | ((uint32_t)_mm_extract_epi32(z, 1) & 0x7FFu) << 11 | (uint32_t)_mm_extract_epi32(z, 2) << 22, be = __builtin_bswap32(v);
                memcpy(d, &be, 4); break; }
            }
        }
    }
#undef CK_LERP
}
/* 1: *out is the part at this t */
static int ck_mor_take(uint64_t k0, uint64_t k1, float t, ck_ent* out, uint32_t now)
{
    ck_mor* m = ck_mor_find(k0, k1, 0, now);
    if (!m) return 0;
    int ok = 0;
    m->seen = now;
    ck_mor_check(m, now);
    for (uint32_t i = 0; i < m->ends && !ok; i++) if (fabsf(t - m->t[i]) <= CK_SAME_T) { *out = m->e[i]; ok = 1; }
    if (!ok && m->ends == 2u && t > m->t[0] && t < m->t[1]) {
        if (m->now_ok && !(fabsf(t - m->now_t) <= CK_SAME_T && ck_mor_there(m->now_piece, m->now_gen, now))) m->now_ok = 0;
        if (!m->now_ok) {
            uint32_t at, piece, gen;
            if (ck_alloc(1, m->e[0].vlen + 16u, &at, &piece, &gen)) {
                uint8_t* const mem = vm_base + RSX_KEPT_EA;
                ck_mor_blend(mem + at, mem + m->e[0].vat, mem + m->e[1].vat, m, (t - m->t[0]) / (m->t[1] - m->t[0]), m->e[0].stride, m->e[0].vlen);
                m->now_t = t; m->now_vat = at; m->now_piece = piece; m->now_gen = gen; m->now_ok = 1;
                CK_ADD(CKS_MORPHED, 1);
            }
        }
        if (m->now_ok) {
            *out = m->e[0]; out->vat = m->now_vat; ok = 1;
            for (int i = 0; i < 3; i++) { if (m->e[1].lo[i] < out->lo[i]) out->lo[i] = m->e[1].lo[i]; if (m->e[1].hi[i] > out->hi[i]) out->hi[i] = m->e[1].hi[i]; }
        }
    }
    ck_unlock(&m->lock);
    return ok;
}
