/*
 * native_carpose.h -- car parts with matrices of their own, for GT5_CAR_KEEP (part of native_carkeep.h).
 *
 * Two thirds of a race's car jobs have some (op 25: n of 48 bytes, up to 227 in a near car's
 * largest parts; 23 Dec: 1,581 of 2,481). Two thirds of those parts say "nothing
 * has moved" in all of them, picture after picture, and were worked out vertex by vertex for it. The matrices are the picture's, in one table
 * for the whole car: its address stands in the model's head at +0x10. Which of them a part uses is the model's: runs {first, how many}, up
 * to 89 of them, the same for every car of the model and in every picture.
 *   So a kept part holds for one pose. Its matrices are looked at in every picture: the same as a pose there is a kept draw of, and it is
 * drawn from there, else its job runs. "The same" is every value to 0.0001: many tremble by less while a car drives, and a vertex a metre
 * from the joint is 0.1 mm off then. It is measured against the kept pose, not the last picture's, so it doesn't add up.
 */
#define CK_POSES 8192u                           /* parts, 2 a set */
#define CK_RUNS 120u
#define CK_RUNS_WAS 40u                          /* GT5_CAR_KEEP_BIG=0: no part with more pieces or more matrices than these */
#define CK_PAL_WAS 64u
#ifndef CK_POSE_N
#define CK_POSE_N 8u                              /* poses a part: several cars of one model at once, each with its own */
#endif
#define CK_HAIR 1e-4f
static float g_ck_hair = CK_HAIR;                 /* 0 with GT5_CAR_KEEP=2: there a kept part and its job have to come to the same bytes */
typedef struct { uint32_t id, seen, ready; uint8_t* m; } ck_pose;      /* id 0: none; m: its matrices as they lay in the table */
typedef struct {
    volatile long lock;
    uint32_t op7, n, runs, used;                 /* the part (the address of its op 7 data), its matrices, the runs they lie in */
    uint16_t at[CK_RUNS], many[CK_RUNS];
    ck_pose p[CK_POSE_N];
} ck_posed;
static ck_posed* g_ck_p;
static volatile long g_ck_pose_id = 1;           /* (1 is what a part without matrices answers) */
static int ck_pose_open(void) { g_ck_p = (ck_posed*)calloc(CK_POSES, sizeof(ck_posed)); return g_ck_p != NULL; }

/* bytes: a multiple of 16; big-endian floats. What is a hair off 0, 1 or -1 is that */
static inline void ck_snap(uint8_t* out, const uint8_t* m, uint32_t bytes)
{
    const __m128i sw = _mm_set_epi8(12, 13, 14, 15, 8, 9, 10, 11, 4, 5, 6, 7, 0, 1, 2, 3);
    const __m128 sign = _mm_set1_ps(-0.0f), one = _mm_set1_ps(1.0f), hair = _mm_set1_ps(g_ck_hair);
    for (uint32_t i = 0; i < bytes; i += 16u) {
        const __m128 x = _mm_castsi128_ps(_mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(m + i)), sw)), a = _mm_andnot_ps(sign, x);
        const __m128 none = _mm_cmplt_ps(a, hair), full = _mm_cmplt_ps(_mm_andnot_ps(sign, _mm_sub_ps(a, one)), hair);
        const __m128 y = _mm_andnot_ps(none, _mm_blendv_ps(x, _mm_or_ps(one, _mm_and_ps(sign, x)), full));
        _mm_storeu_si128((__m128i*)(out + i), _mm_shuffle_epi8(_mm_castps_si128(y), sw));
    }
}
/* 1: no value more than a hair apart (a value that is no number is never the same) */
static inline int ck_same_pose(const uint8_t* a, const uint8_t* b, uint32_t bytes)
{
    const __m128i sw = _mm_set_epi8(12, 13, 14, 15, 8, 9, 10, 11, 4, 5, 6, 7, 0, 1, 2, 3);
    const __m128 sign = _mm_set1_ps(-0.0f), hair = _mm_set1_ps(g_ck_hair);
    for (uint32_t i = 0; i < bytes; i += 16u) {
        const __m128i u = _mm_loadu_si128((const __m128i*)(a + i)), v = _mm_loadu_si128((const __m128i*)(b + i));
        if (_mm_movemask_epi8(_mm_cmpeq_epi32(u, v)) == 0xFFFF) continue;
        const __m128 d = _mm_andnot_ps(sign, _mm_sub_ps(_mm_castsi128_ps(_mm_shuffle_epi8(u, sw)), _mm_castsi128_ps(_mm_shuffle_epi8(v, sw))));
        if (_mm_movemask_ps(_mm_cmple_ps(d, hair)) != 15) return 0;
    }
    return 1;
}
static ck_posed* ck_posed_find(uint32_t op7, int make, uint32_t now)      /* locked when not NULL */
{
    if (!g_ck_p || !op7) return NULL;
    const uint32_t s = (op7 * 2654435761u) >> 20;                             /* 4096 sets */
    ck_posed* old = NULL;
    for (uint32_t i = 0; i < 2u; i++) {
        ck_posed* e = &g_ck_p[2u * s + i];
        if (!make && __atomic_load_n(&e->op7, __ATOMIC_ACQUIRE) != op7) continue;
        ck_lock(&e->lock);
        if (e->op7 == op7) { if (old) ck_unlock(&old->lock); e->used = now; return e; }
        if (!make) { ck_unlock(&e->lock); continue; }
        if (!old) { old = e; continue; }
        if (old->op7 && (!e->op7 || (int32_t)(e->used - old->used) < 0)) { ck_unlock(&old->lock); old = e; } else ck_unlock(&e->lock);
    }
    if (!old) return NULL;
    for (uint32_t i = 0; i < CK_POSE_N; i++) old->p[i].id = 0;                       /* (their memory is used again) */
    old->n = old->runs = 0; old->used = now;
    __atomic_store_n(&old->op7, op7, __ATOMIC_RELEASE);
    return old;
}
static inline int ck_table_ok(uint32_t table, uint32_t bytes) { return !(table & 15u) && table >= 0x10000u && table < 0xE0000000u && bytes < 0xE0000000u - table; }

/* The pose of this part in the table: its number, 0: none that is kept. known: 0 if the part has no matrices of its own, as far as is known.
 * ready: only a pose whose part was drawn whole from kept memory a moment ago (for the scene). */
static uint32_t ck_pose_at(uint32_t op7, uint32_t table, uint32_t now, int ready, int* known)
{
    ck_posed* const e = ck_posed_find(op7, 0, now);
    *known = e != NULL;
    if (!e) return 0;
    uint32_t id = 0;
    if (!g_ck_big && (e->n > CK_PAL_WAS || e->runs > CK_RUNS_WAS)) { ck_unlock(&e->lock); return 0; }
    for (uint32_t i = 0; i < CK_POSE_N && !id; i++) {
        ck_pose* const p = &e->p[i];
        if (!p->id || (ready && (int32_t)(now - p->ready) >= 8)) continue;
        uint32_t at = 0, same = 1;
        for (uint32_t r = 0; r < e->runs && same; r++) {
            const uint32_t from = 48u * e->at[r], len = 48u * e->many[r];
            same = ck_table_ok(table, from + len) && ck_same_pose(vm_base + table + from, p->m + at, len);
            at += len;
        }
        if (same) { id = p->id; if (!ready) p->seen = now; }
    }
    ck_unlock(&e->lock);
    return id;
}
/* m: a part's matrices, gathered for its job. The same as a pose that is known but for a hair: they become that pose's */
static void ck_pose_take(uint32_t op7, uint8_t* m, uint32_t n, uint32_t now)
{
    ck_posed* const e = ck_posed_find(op7, 0, now);
    if (!e) return;
    for (uint32_t i = 0; i < CK_POSE_N && e->n == n; i++) if (e->p[i].id && ck_same_pose(m, e->p[i].m, 48u * n)) { memcpy(m, e->p[i].m, 48u * n); e->p[i].seen = now; break; }
    ck_unlock(&e->lock);
}
/* There is a kept draw of this part in this pose: where its matrices lie in the table, and the pose. Its number, 0: not to be remembered */
static uint32_t ck_pose_teach(uint32_t op7, const uint16_t* at, const uint16_t* many, uint32_t runs, const uint8_t* m, uint32_t n, uint32_t now, int whole)
{
    if (!runs || runs > CK_RUNS || !n || n > 256u) return 0;
    { uint32_t all = 0; for (uint32_t r = 0; r < runs; r++) all += many[r]; if (all != n) return 0; }
    ck_posed* const e = ck_posed_find(op7, 1, now);
    if (!e) return 0;
    if (e->n != n || e->runs != runs || memcmp(e->at, at, 2u * runs) || memcmp(e->many, many, 2u * runs)) {     /* another model lies there now */
        for (uint32_t i = 0; i < CK_POSE_N; i++) { free(e->p[i].m); e->p[i].m = NULL; e->p[i].id = 0; }
        e->n = n; e->runs = runs; memcpy(e->at, at, 2u * runs); memcpy(e->many, many, 2u * runs);
    }
    ck_pose* p = NULL;
    for (uint32_t i = 0; i < CK_POSE_N && !p; i++) if (e->p[i].id && !memcmp(e->p[i].m, m, 48u * n)) p = &e->p[i];
    if (!p) {
        p = &e->p[0];
        for (uint32_t i = 1; i < CK_POSE_N; i++) if (p->id && (!e->p[i].id || (int32_t)(e->p[i].seen - p->seen) < 0)) p = &e->p[i];
        if (!p->m) p->m = (uint8_t*)malloc(48u * n);
        p->id = 0;
        if (p->m) { memcpy(p->m, m, 48u * n); p->id = (uint32_t)__atomic_add_fetch(&g_ck_pose_id, 1L, __ATOMIC_RELAXED); p->ready = now - 1000u; }
    }
    p->seen = now;
    if (whole) p->ready = now;
    const uint32_t id = p->id;
    ck_unlock(&e->lock);
    return id;
}
/* the part was drawn whole from kept memory in this pose */
static void ck_pose_ready(uint32_t op7, uint32_t id, uint32_t now)
{
    ck_posed* const e = ck_posed_find(op7, 0, now);
    if (!e) return;
    for (uint32_t i = 0; i < CK_POSE_N; i++) if (e->p[i].id == id) e->p[i].ready = now;
    ck_unlock(&e->lock);
}
/* ---- is the pose the scene goes by the one the car job gets? ---------------------------------------------------------------------
 * The model job asks for a part's pose (ck_scene_number) before the program that makes the car jobs has run, and nobody looks again at a part
 * the scene keeps. Were the matrices finished by then? Every 256th picture one car goes the ordinary way, part by part and each through its
 * real job; the job compares what it got itself with the pose that was answered. Which car: that of the n-th part asked for, n another one each time. */
#define CK_LOOK_EVERY 256u
typedef struct { uint32_t op7, table, pose, between, at, vat; } ck_look;       /* what was answered; at: the picture; vat: the block, of a part that is bent */
static SPU_THREAD_LOCAL struct { uint32_t op7, table, vat; } t_ck_told;        /* what ck_scene_moving answered last: the model job asks for a part and then whether it is looked at */
typedef struct { uint32_t prog; ck_look l; } ck_look_job;                      /* for the job with its program there */
static ck_look g_ck_look[256];
static ck_look_job g_ck_look_job[256];
static volatile long g_ck_look_lock;
static volatile uint32_t g_ck_look_from = 0x80000000u, g_ck_look_car;
CK_ST volatile uint32_t g_ck_look_due;
CK_ST volatile long g_ck_look_left = 1;
static inline int ck_looking(uint32_t now) { return now - __atomic_load_n(&g_ck_look_from, __ATOMIC_ACQUIRE) <= 3u; }
static inline uint32_t ck_look_at(uint32_t op7, uint32_t table) { return (op7 * 2654435761u ^ table * 0x9E3779B1u) >> 24; }
static int ck_scene_look(uint32_t record_ea, uint32_t table_ea, uint32_t shape, uint32_t number, uint32_t car)
{
    const uint32_t now = rsx_kept_pictures(), op7 = record_ea + 16u;
    if (!car) return 0;
    if (car != __atomic_load_n(&g_ck_look_car, __ATOMIC_ACQUIRE) || now - __atomic_load_n(&g_ck_look_from, __ATOMIC_ACQUIRE) > 1u) {
        uint32_t due = __atomic_load_n(&g_ck_look_due, __ATOMIC_ACQUIRE);
        if ((int32_t)(now - due) < 0 || __atomic_sub_fetch(&g_ck_look_left, 1L, __ATOMIC_ACQ_REL) > 0) return 0;
        if (!__atomic_compare_exchange_n(&g_ck_look_due, &due, now + CK_LOOK_EVERY, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 0;
        __atomic_store_n(&g_ck_look_left, 1L + (long)((now * 2654435761u) >> 26), __ATOMIC_RELEASE);
        __atomic_store_n(&g_ck_look_car, car, __ATOMIC_RELEASE); __atomic_store_n(&g_ck_look_from, now, __ATOMIC_RELEASE);
    }
    if (number > 1u && table_ea) {
        const ck_look l = { op7, table_ea, number, shape & 1u, now, t_ck_told.op7 == op7 && t_ck_told.table == table_ea ? t_ck_told.vat : 0u };
        ck_lock(&g_ck_look_lock); g_ck_look[ck_look_at(op7, table_ea)] = l; ck_unlock(&g_ck_look_lock);
    }
    return 1;
}
/* In front of the car job. 1: this part is looked at, *l what was answered for it in this picture */
static int ck_look_get(uint32_t op7, uint32_t table, uint32_t now, ck_look* l)
{
    if (__builtin_expect(!ck_looking(now), 1) || !op7 || !table) return 0;
    ck_lock(&g_ck_look_lock); *l = g_ck_look[ck_look_at(op7, table)]; ck_unlock(&g_ck_look_lock);
    return l->op7 == op7 && l->table == table && now - l->at <= 1u;
}
static void ck_look_send(uint32_t prog, const ck_look* l)
{
    ck_look_job* const s = &g_ck_look_job[prog >> 7 & 255u];
    ck_lock(&g_ck_look_lock); s->prog = prog; s->l = *l; ck_unlock(&g_ck_look_lock);
}
static int ck_look_take(uint32_t prog, uint32_t now, ck_look* l)
{
    ck_look_job* const s = &g_ck_look_job[prog >> 7 & 255u];
    if (__atomic_load_n(&s->prog, __ATOMIC_ACQUIRE) != prog) return 0;
    ck_lock(&g_ck_look_lock); const int is = s->prog == prog && now - s->l.at <= 3u; *l = s->l; if (is) s->prog = 0; ck_unlock(&g_ck_look_lock);
    return is;
}
/* m: the n matrices a job got. 1: they are that pose, as ck_pose_at compares; 0: they aren't, *which the first; -1: that pose isn't kept any more */
static int ck_pose_holds(uint32_t op7, uint32_t id, const uint8_t* m, uint32_t n, uint32_t now, uint32_t* which, float was[12])
{
    ck_posed* const e = ck_posed_find(op7, 0, now);
    if (!e) return -1;
    int is = -1;
    for (uint32_t i = 0; i < CK_POSE_N && is < 0; i++) {
        if (e->p[i].id != id || e->n != n) continue;
        is = 1;
        for (uint32_t k = 0; k < n && is; k++) if (!ck_same_pose(m + 48u * k, e->p[i].m + 48u * k, 48u)) { is = 0; *which = k; for (uint32_t q = 0; q < 12u; q++) was[q] = nc_f(e->p[i].m, 48u * k + 4u * q); }
    }
    ck_unlock(&e->lock);
    return is;
}
/* something without matrices of its own lies there now */
static void ck_pose_drop(uint32_t op7)
{
    ck_posed* const e = ck_posed_find(op7, 0, 0u);
    if (!e) return;
    for (uint32_t i = 0; i < CK_POSE_N; i++) e->p[i].id = 0;
    e->n = e->runs = 0;
    __atomic_store_n(&e->op7, 0u, __ATOMIC_RELEASE);
    ck_unlock(&e->lock);
}
