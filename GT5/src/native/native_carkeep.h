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
 * And always the job as it was: a two-sided batch, one of a shape this file doesn't read.
 *
 * Occluders (ops 43, 44): up to a handful of quads the title sends along, standing inside the car's body; the job drops
 * a triangle when its three corners lie behind the same quad (inside its outline on the screen, farther than its plane). For a
 * kept batch the box decides (ck_behind): wholly behind one quad: nothing is drawn, and the job would have dropped every
 * triangle, as what lies behind a quad is a convex piece of space; clear of all of them: they take nothing away; else some
 * triangles might go: GT5_CAR_KEEP_QUADS=1 (the default) draws the batch whole, the car's body has to hide them; 2 leaves it to the job; 0
 * leaves every batch with quads to the job. That the body does hide them was counted on a race's recording, whole cars from 39 cameras: in 38
 * no pixel of what the quads take away would show, in one 16 of the cars' 13,654, 13 of them where no other recorded part is.
 * What the walker converted for such a draw it can keep as well (LD_VCACHE, VK_VCACHE): same addresses, unwritten pages.
 *
 * Without the job at all (GT5_CAR_KEEP_EARLY, on unless 0): the job of a car part is made by the program w018C3A80, which writes
 * the place in the drawing commands (a jump to itself), the job's own block (the list of the pieces of its input, the program, the place)
 * and puts the job into the queue. Everything the draw of a kept batch needs is known there: ck_early fetches the few pieces that
 * belong to the picture (camera, matrix, occluders, blend) from main memory itself, knows the batch by the ADDRESSES of the others (that memory
 * stays while the car is loaded), and the finished draw goes into the place at once; the part's
 * slot in the queue gets an entry without a job (native_w018C3A80.c). That the memory behind the addresses is still the same is looked at anew every CK_CHECK pictures, and after
 * a pause: its content is hashed and has to give the batch's key. A car job teaches it which addresses belong to which batch.
 *   And one step further: that program's function for one part (0x41A0, about 3,000 instructions) needn't run for a part that ck_early drew before from the
 * same bytes of input: ck_part, in front of it.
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
 * on (the car's data and op 25's matrices, those to a hair: native_carpose.h), 128 bits. Not in it: op 4's addresses, the camera (op 14), the car's matrix
 * (op 15), the records (op 43), which lie before op 7's data: they change no byte of the vertices (checked with other
 * cameras on captured jobs, and in the game by GT5_CAR_KEEP=2).
 *
 * Programs without a camera (neither op 14 nor op 37: the cars' simple shapes for the shadow maps; GT5_CAR_KEEP_BLIND=0 leaves them to their job). They look at
 * nothing, so all triangles stay, in every pass, and such a batch is drawn whole wherever it is and without a facing rule, as its job does. No cull routine runs that
 * ck_list could take the triangles from: they are taken where the job has them ready for the graphics side (ck_writer).
 *
 * "Comes again" means in a later picture. Many batches are drawn in several passes of one picture (mirror, reflection)
 * and are new in the next: those would fill the memory for nothing. The count of pictures here is the graphics side's, and
 * it can go up once while the title builds one picture: so a sighting counts from two pictures on.
 *   With GT5_CAR_KEEP_SOON=1 (off unless asked for: once, on 25 Dec 2026, a job in the test bench with it on was never taken, the cause wasn't found, and it hasn't run in the game)
 * only a part with matrices of its own waits, and for one picture: the others are the same in the next picture unless the
 * title changes their data. In a race's first corner a part took six to eight pictures from its first job to the one the scene could draw it in, and one that nobody sees was never kept
 * at all (ck_list_none); every piece the scene doesn't know sends the whole part of the car it belongs to the ordinary way. Now it is the picture after its first or second job:
 * what the job is given is remembered with the batch when that is put down (ck_teach_later), not when it comes again. The ends of a blend: native_carmorph.h.
 *
 * The memory: native_carstore.h, part by part. For what lives a few pictures only (native_carmorph.h), and with GT5_CAR_STORE=0 for all of it, rings of
 * pieces filled one after the other: 16 of 2 MB, 6 of 16 MB. A piece is taken again when no draw named it for 8
 * pictures (the title has two in flight). A piece's number goes up before that is asked, and a job notes its use before
 * it looks at the number: so either the job sees the new number or the other side sees the use. The picture count is read
 * after the number went up, so it isn't behind any use noted before that; one noted later may be ahead of it (that
 * job then sees the new number), which counts as in use.
 *
 * GT5_CAR_KEEP (read once): 0 off (the default); 1 on; 2 the jobs run as always and what would have been drawn is compared
 * with what they made (there a pose has to be the same to the bit: native_carpose.h). PS3_AB_WHAT=carkeep alternates 1 with off. Every 5 s "[car-keep] ..." says what ran and what a
 * job costs both ways.
 */
#include "rsx_kept.h"
#include <time.h>
#include "drawless_key.h"   /* dlk_block: where op 42 puts the vertices */

enum { CK_OFF = 0, CK_ON = 1, CK_COMPARE = 2 };
#define CK_SLOTS  65536u                         /* 4 a set */
#define CK_SEEN   65536u
#ifndef CK_PIECE                                 /* (a test makes them small and few) */
#  define CK_PIECE 0x01000000u
#  define CK_PIECES 6u
#endif
#ifndef CK_MPIECE                                /* the ring for vertices that live a few pictures (native_carmorph.h, native_carbend.h) */
#  define CK_MPIECE 0x00200000u
#  define CK_MPIECES 24u                         /* a corner with 16 cars: some 220 blocks of 12 KB a picture, each stays for ten. A PC with little memory: */
#  define CK_MPIECES_LITTLE 16u
#endif
#ifndef CK_MPIECES_LITTLE
#  define CK_MPIECES_LITTLE CK_MPIECES
#endif
#define CK_WORDS  40u                            /* the hole up to its draw: 16 attributes, the index array, one more */
#define CK_SAMPLE_OF 4096u                       /* of so many kept batches a thread makes so many the old way, one after the other (alone */
#define CK_SAMPLE    64u                         /* they would find the job's code out of the caches): what a job costs both ways */
#define CK_AGE    8                              /* pictures without a use before a piece is written again */
#define CK_CHECK  8                              /* pictures an address stands for its content without being looked at */
#define CK_AGAIN  2                              /* pictures between two sightings before a batch counts as coming again */
typedef struct {
    uint64_t k0, k1;                             /* k1 0: empty */
    uint64_t rel;                                /* bit i: w[i] counts from the vertices */
    uint32_t piece, gen, vat, vlen, iat, ntri, nw, used;   /* vat, iat: places in the memory; used: the picture */
    uint32_t stride;                             /* bytes a vertex */
    float lo[3], hi[3];
    float face[10];                              /* the way its triangles look (ck_face_make): axis, how wide (2: every way), the two points */
    uint32_t blind;                              /* its program has no camera: drawn whole, always, without a facing rule */
    uint32_t w[CK_WORDS];
} ck_ent;

enum { CKS_JOBS, CKS_HIT, CKS_NONE, CKS_RECORDS, CKS_CROSS, CKS_FIRST, CKS_MADE, CKS_LOST, CKS_FULL, CKS_FULLMEM, CKS_OTHER,
       CKS_Q_BEHIND, CKS_Q_CLEAR, CKS_Q_PART, CKS_EARLY, CKS_EARLY_NONE, CKS_EARLY_T, CKS_EARLY_CHECK, CKS_EARLY_OTHER, CKS_MORPHED, CKS_MORPH_EARLY, CKS_MORPH_JOB, CKS_PART, CKS_W_LOOK, CKS_W_OTHER, CKS_BAD, CKS_T_HIT, CKS_T_JOB, CKS_N_JOB, CKS_SAME, CKS_DIFF, CKS_BYTES, CKS_TRIS, CKS_SAMPLE, CKS_SAMPLE_OLD, CKS_AWAY, CKS_LOOK, CKS_LOOK_OLD, CKS_LOOK_BLEND,
       CKS_GIVEN, CKS_GIVEN_PG, CKS_BLIND, CKS_BLIND_JOB, CKS_BENT, CKS_BENT_N, CKS_BENT_T, CKS_BENT_VERTS, CKS_BENT_MADE, CKS_BENT_STILL, CKS_BENT_BAD, CKS_BENT_JOB, CKS_MV_BENT, CKS_MV_BLEND, CKS_MV_T, CKS_MV_TURN, CKS_SKIPPED, CKS_FULL_SMALL, CKS_BENT_TWO, CKS_AHEAD, CKS_AHEAD_ODD, CKS_UNSEEN, CKS_N };
#ifdef CK_TEST                                   /* a test program outside the game looks in (wip_v0102/deck1221/max) */
#  define CK_ST
uint32_t g_ck_pal[2u * 128u + 1u];               /* where the pieces with op 25's matrices came from, and their lengths; first how many */
uint32_t g_ck_t[8];                              /* the hole, its size, where the view, the matrix and the records came from, the stride, where the blend came from */
#else
#  define CK_ST static
#endif
CK_ST volatile unsigned long long g_ck[CKS_N];
#define CK_ADD(k, n) __atomic_fetch_add(&g_ck[k], (unsigned long long)(n), __ATOMIC_RELAXED)
CK_ST volatile uint32_t g_ck_why;               /* a bit for each reason a batch was not kept (the log names them) */
/* why a part wasn't put into the commands at once and its job was asked; when the scene records it, that recording is for nothing (rsx_scene.c
 * says how many: "of car parts their job had to draw itself") */
enum { CKB_LOOK, CKB_POSE, CKB_NEW, CKB_MEMORY, CKB_MORPH, CKB_GONE, CKB_DRAW, CKB_BEND, CKB_N };
static volatile unsigned long long g_ck_back[CKB_N];
#define CK_BACK(k) (__atomic_fetch_add(&g_ck_back[k], 1ull, __ATOMIC_RELAXED), 0u)
/* and why ck_early left it to its job: every car job there is has gone past it */
enum { CKL_ODD, CKL_LONG, CKL_LOOK, CKL_NEW, CKL_NEW_MATS, CKL_NEW_BLEND, CKL_ENDS, CKL_OTHER, CKL_GONE, CKL_BEND, CKL_DRAW, CKL_SAMPLE, CKL_N };
CK_ST volatile unsigned long long g_ck_left[CKL_N];
#define CK_LEFT(k) (__atomic_fetch_add(&g_ck_left[k], 1ull, __ATOMIC_RELAXED), 0)
#define CK_NO(bit) do { CK_ADD(CKS_BAD, 1); __atomic_fetch_or(&g_ck_why, 1u << (bit), __ATOMIC_RELAXED); } while (0)

CK_ST int g_ck_on = -1;                        /* -1: not read yet */
static int g_ck_ab;
CK_ST int g_ck_quads = 1;
CK_ST float g_ck_steps = 32.0f;
static ck_ent* g_ck_e;
static uint64_t* g_ck_seen;                      /* a batch's tag, and the picture it was first seen in */
static volatile long g_ck_lock[64], g_ck_mem_lock;
typedef struct { uint64_t a0, a1, k0, k1; uint32_t seen, checked, mor, where, pad[4]; } ck_addr;   /* addresses -> the batch; a1 0: empty; mor: k is a part between two levels of detail (1), one bent anew in every picture (2; where: ck_bend_places) */
static ck_addr* g_ck_a;                          /* CK_SLOTS, 4 a set, g_ck_lock */
CK_ST int g_ck_early = 1, g_ck_morph = 1, g_ck_blind = 1, g_ck_big = 1, g_ck_bend = 1, g_ck_moving = 1, g_ck_soon = 0;      /* g_ck_moving: GT5_CAR_MOVING, ck_scene_moving */
static int g_ck_ring_skip = 1;                   /* tests: 0, as it was until 25 Dec 2026 */
static uint8_t g_ck_len[64], g_ck_arg[8];        /* the job's own table of op lengths and its two constants, from the first job */
static volatile int g_ck_len_ok;
CK_ST SPU_THREAD_LOCAL uint32_t g_ck_turn;
CK_ST volatile long g_ck_want;                  /* parts sent to their job although kept: what does it cost? */
static struct { volatile uint32_t gen, used; uint32_t from; } g_ck_piece[CK_PIECES + CK_MPIECES];      /* from: the picture it began to be filled in */
/* the two rings: what stays, what lives a few pictures. cur, at, open (pieces committed so far): under g_ck_mem_lock */
static struct { const uint32_t first; uint32_t count; const uint32_t size, base; uint32_t cur, at; int open; } g_ck_ring[2] = {
    { 0u, CK_PIECES, CK_PIECE, 0u, 0u, 0u, 0 }, { CK_PIECES, CK_MPIECES, CK_MPIECE, CK_PIECES * CK_PIECE, 0u, 0u, 0 } };

/* the job on this thread between its key and its draw */
enum { CKJ_NONE, CKJ_MAKE, CKJ_LIST, CKJ_BLOCK, CKJ_PUT, CKJ_COUNT };
static SPU_THREAD_LOCAL struct {
    const spu_context* ctx;
    unsigned long long t0;
    uint32_t base, state, ntri, nvert, out, stride, size, view, bmat, room;   /* room: the hole's words behind the attributes */
    int check;                                   /* GT5_CAR_KEEP=2: e is what the job is compared with */
    int sample;                                  /* a kept batch made the old way all the same, for the log's time */
    uint32_t quads, quads_at;                    /* occluders it came with, and where */
    int mor; float mt;                           /* an end of a part between two levels of detail, made at this t */
    int ahead; float t, lo[3], hi[3];            /* not the t it was asked for but this one is drawn; the box of an end on the other side of it */
    int inside;                                  /* in the job's own cull (ck_list_none) */
    int teach; uint32_t at; uint64_t a0, a1;     /* once it is kept: its addresses, and the picture its memory was read in; teach: 1 + ck_addr's mor */
    uint32_t blind;                              /* its program has no camera */
    uint32_t bend, n25; uint64_t key;            /* native_carbend.h: 1 what it has is put aside, 2 its vertices are compared with those worked out there */
    ck_ent e;
} t_ck;
static SPU_THREAD_LOCAL uint16_t* t_ck_list;     /* 3 x 0x4000, as the job has them (big-endian) */
#define CK_MAX_TRIS 0x4000u

#ifdef _WIN32
#  define ck_yield() ((void)SwitchToThread())
#else
#  define ck_yield() ((void)sched_yield())
#endif
/* (who holds one may have been put aside in the middle of it, by one of these on a PC with few cores: after a while its core is wanted more than a look) */
static inline void ck_lock(volatile long* l)
{
    for (uint32_t n = 0; __atomic_exchange_n(l, 1L, __ATOMIC_ACQUIRE); ) while (__atomic_load_n(l, __ATOMIC_RELAXED)) if (++n & 255u) _mm_pause(); else ck_yield();
}
static inline void ck_unlock(volatile long* l) { __atomic_store_n(l, 0L, __ATOMIC_RELEASE); }
#include "native_carpose.h"
#include "native_carstore.h"

static int ck_early(uint8_t* ls, uint32_t block, uint32_t block_ea, uint32_t place, uint32_t place_ea, uint32_t bytes, uint32_t head, uint32_t item, uint32_t frame);
static uint32_t ck_part(uint8_t* ls, uint32_t head, uint32_t item, uint32_t frame, uint32_t place);
static int ck_mor_open(void);                    /* native_carmorph.h */
static int ck_bend_open(void);                   /* native_carbend.h */
static int ck_scene_part(uint32_t record_ea);
static uint32_t ck_scene_pose(uint32_t record_ea, uint32_t table_ea);
static uint32_t ck_scene_number(uint32_t record_ea, uint32_t table_ea, uint32_t shape, float box[6], uint32_t* what);
static uint32_t ck_scene_moving(uint32_t record_ea, uint32_t table_ea, uint32_t shape, float t, float box[6], uint32_t* what, uint32_t row[2]);
static int ck_scene_touch(uint32_t main_offset);
#define CK_SPOTS 8
/* A part the scene draws with other vertices in every picture: what those are made from, and the spots of its mesh as ck_whole has them. pose: CK_BEND_POSE, or the
 * one it is in while it goes over into the next level (0: it has no matrices of its own) */
typedef struct { volatile long lock; uint32_t op7, pose, shape, seen, asked, looked, src[CK_SPOTS], spots, what, turns; uint64_t k[3]; } ck_move;      /* turns: how often another pass had another key for it */
#define CK_MOVES 8192u                           /* 4 a set */
static ck_move* g_ck_mv;
typedef struct { volatile long lock; uint32_t op7, pose, seen, asked, looked, at; float box[6]; uint32_t src[CK_SPOTS], spots, what; } ck_whole;
#define CK_WHOLES 16384u                         /* 4 a set */
static ck_whole* g_ck_w;
static uint32_t (*g_ck_ready)[2];
#define CK_READY 16384u
#if __has_include("../../libs/video/rsx_scene.h") && !defined(CK_TEST)
#include "../../libs/video/rsx_scene.h"
int rsx_scene_mode(void);
#define CK_WITH_SCENE() (rsx_scene_mode() > 0)
#else
#define CK_WITH_SCENE() 0
#endif
#ifdef RSX_SCENE_VERTS
#define CK_MOVING_NOW() (g_rsx_scene_moving != 0)     /* this renderer draws them from a note */
#else
#define CK_MOVING_NOW() 1
#endif
static __attribute__((noinline)) int ck_init(void)
{
    static volatile long once;
    if (__atomic_exchange_n(&once, 1L, __ATOMIC_ACQ_REL) != 0) {
        while (__atomic_load_n(&g_ck_on, __ATOMIC_ACQUIRE) < 0) _mm_pause();
        return g_ck_on;
    }
    const char* e = getenv("GT5_CAR_KEEP");
    int on = e && (e[0] == '1' || e[0] == '2') && !e[1] ? e[0] - '0' : 0;
    if (!e || !*e) on = CK_WITH_SCENE() ? CK_ON : 0;                           /* not said: with the kept scene ("Fast drawing"), which draws from it */
    if (on) {
        const char* why = "no memory";
        const char* st = getenv("GT5_CAR_KEEP_STEPS");
        if (st && *st) { const int v = atoi(st); g_ck_steps = v < 0 ? 0.0f : v > 4096 ? 4096.0f : (float)v; }
        const char* qu = getenv("GT5_CAR_KEEP_QUADS");
        if (qu && *qu >= '0' && *qu <= '2' && !qu[1]) g_ck_quads = *qu - '0';
        g_ck_ab = ps3_ab_on("carkeep") >= 0;
        g_ck_e = (ck_ent*)calloc(CK_SLOTS, sizeof(ck_ent));
        g_ck_seen = (uint64_t*)calloc(CK_SEEN, sizeof(uint64_t));
        const char* ea = getenv("GT5_CAR_KEEP_EARLY");
        g_ck_early = on == CK_ON && !(ea && *ea == '0');
        g_ck_a = g_ck_early ? (ck_addr*)calloc(CK_SLOTS, sizeof(ck_addr)) : NULL;
        if (!g_ck_a) g_ck_early = 0;
        const char* mo = getenv("GT5_CAR_KEEP_MORPH");
        g_ck_morph = g_ck_early && !(mo && *mo == '0') && ck_mor_open();
        if (g_ck_early) ck_pose_open();
        if (!ck_bend_open()) g_ck_bend = 0;
        if (g_ck_morph && !(st && *st)) g_ck_steps = 0.0f;                    /* any t will do then */
        if (!g_ck_e || !g_ck_seen || !rsx_kept_open(&why)) {
            fprintf(stderr, "[car-keep] off: %s; every car batch is made in every picture, as always\n", why);
            on = 0;
        } else {
            fprintf(stderr, "[car-keep] on%s: a car batch that comes again with the same input is drawn from where it was kept, "
                            "blend steps 1/%.0f\n", on == 2 ? " (compared only)" : "", (double)g_ck_steps);
            ck_store_set();
        }
        fflush(stderr);
    }
    if (on == CK_COMPARE) g_ck_hair = 0.0f;
    __atomic_store_n(&g_ck_on, on, __ATOMIC_RELEASE);
    if (on == CK_ON && g_ck_early) {
        g_ck_ready = (uint32_t(*)[2])calloc(CK_READY, sizeof *g_ck_ready);
        g_ck_w = (ck_whole*)calloc(CK_WHOLES, sizeof *g_ck_w);
        g_ck_mv = (ck_move*)calloc(CK_MOVES, sizeof *g_ck_mv);
#ifdef RSX_KEPT_MOVING
        if (g_ck_mv) __atomic_store_n(&g_rsx_kept_moving, ck_scene_moving, __ATOMIC_RELEASE);
#endif
        __atomic_store_n(&g_rsx_kept_ready, ck_scene_part, __ATOMIC_RELEASE); __atomic_store_n(&g_rsx_kept_pose, ck_scene_pose, __ATOMIC_RELEASE); __atomic_store_n(&g_rsx_kept_number, ck_scene_number, __ATOMIC_RELEASE); __atomic_store_n(&g_rsx_kept_look, ck_scene_look, __ATOMIC_RELEASE); __atomic_store_n(&g_rsx_kept_touch, ck_scene_touch, __ATOMIC_RELEASE);
        __atomic_store_n(&g_rsx_kept_part, ck_part, __ATOMIC_RELEASE); __atomic_store_n(&g_rsx_kept_early, ck_early, __ATOMIC_RELEASE);
    }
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
    uint32_t f20, a35, a33;                      /* op 20's flags; op 35 is there; op 33 (it bends the part by op 25's matrices) */
    uint32_t pal;                                /* where the piece with the first of op 25's matrices begins */
    uint32_t blind;                              /* no camera: neither op 14 nor op 37 */
} ck_job;
/* A part's own matrices (native_carpose.h): the list names them in as many pieces as they lie apart in the car's table. In front of
 * the first one there may be up to 80 bytes of other parts' matrices, which nobody reads. */
#define CK_PAL 256u                              /* (25 Dec: the nearest cars' largest parts have up to 227, in up to 89 pieces; with 64 and 40 as the limit they were never drawn without their job;
                                                  * GT5_CAR_KEEP_BIG=0: that limit again) */
#define CK_LIST 0x400u                           /* as far as ck_read looks for its beginning; the longest list seen has 0x340 bytes */
#define CK_LIST_WAS 0x130u                       /* GT5_CAR_KEEP_BIG=0: what native_w018C3A80.c let through before */
static inline int ck_is_pal(const ck_job* j, uint32_t cur, uint32_t s) { return j->a[25] && s && cur < j->a[25] + 48u * j->n25 && cur + s > j->a[25]; }
/* 1: a batch this file reads. The programs of the five releases are made of these ops; ops 18 and 28 (another block for
 * the blend, a condition), one the length table doesn't know or an op twice: not ours */
static int ck_read(const uint8_t* ls, uint32_t base, ck_job* j)
{
    const uint64_t known = 1ull | 1ull << 4 | 1ull << 7 | 1ull << 8 | 1ull << 9 | 1ull << 10 | 1ull << 12 | 1ull << 14 | 1ull << 15 | 1ull << 19 |
                           1ull << 20 | 1ull << 24 | 1ull << 25 | 1ull << 31 | 1ull << 33 | 1ull << 35 | 1ull << 37 | 1ull << 39 | 1ull << 42 |
                           1ull << 43 | 1ull << 44;
    const uint64_t need = 1ull | 1ull << 4 | 1ull << 7 | 1ull << 19 | 1ull << 31 | 1ull << 39 | 1ull << 42, view = 1ull << 14 | 1ull << 37;
    const uint64_t views = view | 1ull << 15 | 1ull << 43 | 1ull << 44;      /* and what is nothing without one */
    const uint32_t in = nc_be32(ls, base + 0x90u), p = nc_be32(ls, base + 0x1C0u);
    if ((in & 15u) || in + 0x8000u > base || in < 0x11900u || (p & 1u) || p + 0x140u > SPU_LS_SIZE) return 0;
    memset(j->a, 0, sizeof j->a);
    j->n20 = j->n25 = j->f20 = j->a35 = j->a33 = j->pal = 0;
    uint64_t have = 0;
    uint32_t at = p + 2u, n = 0;
    for (;; n++) {
        const uint32_t op = ls[at], hw = ls[0x10A00u + (op & 63u)];
        if (op > 47u || !(known >> op & 1u) || (have >> op & 1u) || !hw || hw > 16u || n > 24u || at > p + 0x100u) return 0;
        have |= 1ull << op;
        j->a[op] = nc_be16(ls, at + 2u);
        if (op == 20u) { j->n20 = nc_be16(ls, at + 4u); j->f20 = ls[at + 1u]; } else if (op == 35u) j->a35 = 1; else if (op == 33u) j->a33 = 1; else if (op == 25u) j->n25 = nc_be16(ls, at + 4u);
        at += 2u * hw;
        if (!op) break;
    }
    if ((have & need) != need || ((have >> 44 & 1u) && !j->a[43])) return 0;
    j->blind = (have & view) != view;
    if (j->blind && ((have & views) || !g_ck_blind)) return 0;
    j->in = in; j->prog = p + 2u; j->prog_len = at - (p + 2u);
    const uint32_t d = j->a[7];
    if ((d & 15u) || d < 0x100u || d >= 0x8000u) return 0;
    /* what belongs to the picture lies before the car's data, the car's data after it */
    static const uint8_t before[5] = { 4, 14, 15, 19, 43 }, len16[5] = { 9, 7, 4, 1, 1 };
    for (int i = 0; i < 5; i++) if (j->a[before[i]] && ((j->a[before[i]] & 15u) || j->a[before[i]] + 16u * (!i && j->blind ? 3u : len16[i]) > d)) return 0;      /* (without a camera op 4's block is its 48 bytes, else more follows) */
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
    for (; q < top; q += 8u) { const uint32_t s = nc_be32(ls, q) & 0x7FFFu; if (s & 15u) return 0; whole |= cur == d; if (!j->pal && ck_is_pal(j, cur, s)) j->pal = cur; cur += s; }
    /* (op 25 has n matrices of 48 bytes, op 20 n halfwords) */
    if (!whole || cur <= d || cur > 0x7C00u || j->a[25] + 48u * j->n25 > cur || j->a[20] + 2u * j->n20 > cur) return 0;
    if (j->a[25] && (j->pal < d || j->pal > j->a[25] || (j->a[25] & 15u))) return 0;
    j->end = in + cur;
    const uint32_t Q = in + j->a[4];
    if (nc_be32(ls, Q + 0x18u)) return 0;                                     /* drawn only if a report says so */
    j->hole = nc_be32(ls, Q + 0x20u); j->hsize = nc_be32(ls, Q + 0x24u); j->sema = nc_be32(ls, Q + 0x28u);
    if (!j->hole || (j->hole & 15u) || (j->hsize & 15u) || j->hsize < 0x40u || j->hsize > 0x1000u || d + j->hsize + 16u > cur ||
        (j->sema && j->sema != j->hole + j->hsize)) return 0;
    return 1;
}
/* bare: without its matrices (native_carbend.h) */
static inline void ck_key(const uint8_t* ls, uint32_t base, const ck_job* j, uint64_t* k0, uint64_t* k1, int bare)
{
    uint8_t head[0x180] __attribute__((aligned(32)));
    memset(head, 0, sizeof head);
    memcpy(head, ls + j->in + j->a[4], 16); memcpy(head + 16, ls + j->in + j->a[19], 16); memcpy(head + 32, ls + base + 0x94u, 8);
    const uint32_t n = 48u + ((j->prog_len + 15u) & ~15u);
    memcpy(head + 48, ls + j->prog, j->prog_len);
    ck_h h;
    ck_h_start(&h, (bare ? 0x42415245ull << 8 : 0x4341524Bull) + j->prog_len);
    ck_h_add(&h, head, n);
    uint32_t from = j->in + j->a[7];
    const uint32_t len = j->end - from;
    if (j->a[25] && j->n25 <= CK_PAL) {                                       /* without what other parts have there, and without a hair */
        uint8_t m[CK_PAL * 48u];
        ck_h_add(&h, ls + from, j->in + j->pal - from);
        if (!bare) { ck_snap(m, ls + j->in + j->a[25], 48u * j->n25); ck_h_add(&h, m, 48u * j->n25); }
        from = j->in + j->a[25] + 48u * j->n25;
    }
    ck_h_add(&h, ls + from, j->end - from);
    ck_h_end(&h, len, k0, k1);
}
/* What the short way reads it reads before the job would. Is it finished by then? A few parts go to their job although kept (ck_early); each leaves
 * what was seen of the picture's data here, by the address of its program, and its job looks at what it has got itself. */
typedef struct { uint32_t prog, now; uint64_t seen; } ck_sample;
CK_ST ck_sample g_ck_sample[64];
static uint64_t ck_seen_now(const uint8_t* ls, const ck_job* j)
{
    ck_h h; uint64_t a, b;
    ck_h_start(&h, 0x5345454Eull);
    ck_h_add(&h, ls + j->in + j->a[4], j->a[7] - j->a[4]);                    /* the place, the camera, the car's matrix, the way to the next level, the occluders */
    if (j->a[25] && j->n25 <= CK_PAL) ck_h_add(&h, ls + j->in + j->a[25], 48u * j->n25);
    ck_h_end(&h, j->a[7], &a, &b);
    return a ^ b;
}
/* a part native_carbend.h may take: bent by matrices of its own, and in no other way */
static inline int ck_bends(const ck_job* j) { return g_ck_bend && j->a[25] && j->a33 && !j->blind && !j->a[20] && !j->a35 && j->n25 && j->n25 <= CK_PAL; }
/* a part between two levels of detail: one shape (op 20's flags 0) and nothing but its number in op 19's block */
static inline int ck_morphs(const uint8_t* ls, const ck_job* j)
{
    if (!g_ck_morph || !j->a[20] || !j->a35) return 0;
    const uint32_t b = j->in + j->a[19];
    return !j->f20 && !(nc_be32(ls, b + 4u) | nc_be32(ls, b + 8u) | nc_be32(ls, b + 12u));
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
/* op 43's records: a count, then at +16 the quads, four corners (x y z -) of 16 bytes each, where the batch's matrix puts the car */
static inline uint32_t ck_records(const uint8_t* ls, const ck_job* j) { return j->a[43] ? nc_be32(ls, j->in + j->a[43]) : 0u; }
/* The box (wholly between the near and the far plane) against them, as the job looks at a vertex (0xFD60): on the screen on the
 * same side of all four edges, and beyond the quad's plane. The margins are far above what the job's floats lose, so BEHIND
 * and CLEAR are what the job finds for every vertex inside the box. */
enum { CK_Q_CLEAR, CK_Q_BEHIND, CK_Q_PART };
static __attribute__((noinline)) int ck_behind(const uint8_t* ls, uint32_t quads, const nc_call* c, const float* lo, const float* hi, uint32_t nq)
{
    double b[8][3];
    for (int k = 0; k < 8; k++) {
        const double p[3] = { (k & 1) ? hi[0] : lo[0], (k & 2) ? hi[1] : lo[1], (k & 4) ? hi[2] : lo[2] };
        double q[4];
        for (int i = 0; i < 4; i++) q[i] = c->M[i * 4] * p[0] + c->M[i * 4 + 1] * p[1] + c->M[i * 4 + 2] * p[2] + c->M[i * 4 + 3];
        if (!(q[3] > 1e-4)) return CK_Q_PART;
        for (int i = 0; i < 3; i++) b[k][i] = q[i] / q[3];
    }
    double V[16];
    for (int i = 0; i < 16; i++) V[i] = nc_f(ls, c->view + 0x10u + 4u * (uint32_t)i);
    int part = 0;
    for (uint32_t r = 0; r < nq; r++) {
        const uint32_t at = quads + 16u + 64u * r;
        double q[4][3]; int bad = 0;
        for (uint32_t k = 0; k < 4u && !bad; k++) {
            const double p[3] = { nc_f(ls, at + 16u * k), nc_f(ls, at + 16u * k + 4u), nc_f(ls, at + 16u * k + 8u) };
            const double w = V[12] * p[0] + V[13] * p[1] + V[14] * p[2] + V[15];
            if (!(w > 1e-3)) { bad = 1; break; }
            for (int i = 0; i < 3; i++) q[k][i] = (V[4 * i] * p[0] + V[4 * i + 1] * p[1] + V[4 * i + 2] * p[2] + V[4 * i + 3]) / w;
        }
        if (bad) { part = 1; continue; }                                      /* a quad that reaches behind the eye: the job's own sums decide */
        const double area = (q[2][0] - q[0][0]) * (q[3][1] - q[1][1]) - (q[3][0] - q[1][0]) * (q[2][1] - q[0][1]), side = area < 0.0 ? -1.0 : 1.0;
        /* its plane, from the first three corners as the job takes it: z = z0 + gx (x - x0) + gy (y - y0) */
        const double ax = q[1][0] - q[0][0], ay = q[1][1] - q[0][1], az = q[1][2] - q[0][2], cx = q[2][0] - q[1][0], cy = q[2][1] - q[1][1], cz = q[2][2] - q[1][2];
        const double nz = ax * cy - ay * cx;
        if (!(fabs(area) > 1e-9) || !(fabs(nz) > 1e-10)) { part = 1; continue; }     /* seen from its edge */
        const double gx = -(ay * cz - az * cy) / nz, gy = -(az * cx - ax * cz) / nz;
        int in = 1, out = 0, front = 1;
        for (int e = 0; e < 4; e++) {
            const double *A = q[e], *B = q[(e + 1) & 3], ex = B[0] - A[0], ey = B[1] - A[1], len = sqrt(ex * ex + ey * ey);
            int allout = 1;
            for (int k = 0; k < 8; k++) {
                const double d = side * (ex * (b[k][1] - A[1]) - ey * (b[k][0] - A[0]));
                if (!(d > 1e-5 * len)) in = 0;
                if (!(d < -1e-5 * len)) allout = 0;
            }
            out |= allout;
        }
        for (int k = 0; k < 8; k++) {
            const double z = b[k][2] - (q[0][2] + gx * (b[k][0] - q[0][0]) + gy * (b[k][1] - q[0][1]));
            if (!(z > 1e-6) || !(b[k][2] >= 0.0)) in = 0;
            if (!(z < -1e-6)) front = 0;
        }
        if (in) return CK_Q_BEHIND;
        if (!out && !front) part = 1;
    }
    return part ? CK_Q_PART : CK_Q_CLEAR;
}

/* ---- the table ------------------------------------------------------------------------------------------------ */
static inline uint32_t ck_set(uint64_t k0) { return (uint32_t)(k0 >> 20) & (CK_SLOTS / 4u - 1u); }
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
        const int there = ck_use(e->piece, now);                              /* 0: it is being given away, its gen may still be the old one */
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        if (!there || ck_gen_of(e->piece) != e->gen) { e->k1 = 0; CK_ADD(CKS_LOST, 1); break; }
        e->used = now;
        *out = *e; hit = 1;
        ck_count(k0, 0u, now);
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
/* size bytes of the memory, on pages of their own (the walker's write tracking counts pages). ring: 0 for what stays, 1 for a few pictures */
static int ck_alloc(int ring, uint32_t size, uint64_t k0, uint32_t* at, uint32_t* piece, uint32_t* gen)
{
    if (ring == 0 && g_ck_store > 0) {
        ck_lock(&g_ck_mem_lock);
        const int got = ck_store_new(size, k0, rsx_kept_pictures(), at, piece, gen);
        ck_unlock(&g_ck_mem_lock);
        return got;
    }
    uint32_t* const cur = &g_ck_ring[ring].cur; uint32_t* const fill = &g_ck_ring[ring].at; int* const open = &g_ck_ring[ring].open;
    const uint32_t first = g_ck_ring[ring].first, count = g_ck_ring[ring].count, psize = g_ck_ring[ring].size, base = g_ck_ring[ring].base;
    int ok = 0;
    size = (size + 4095u) & ~4095u;
    if (size > psize) return 0;
    ck_lock(&g_ck_mem_lock);
    if (*fill + size > psize || !*open || !(g_ck_piece[first + *cur].gen & 1u)) {        /* (one that has ended gives nothing more out, also nothing small) */
        uint32_t next = *open ? (*cur + 1u) % count : 0u;
        const uint32_t pic = rsx_kept_pictures(), n = (uint32_t)*open;
        /* One part that stands still draws from the same block for as long as it does, and the ring stood in front of its piece: 13,000 to 39,000 parts in 5 s had no
         * room in the slowest stretches of a race and went to their jobs (25 Dec 2026). Now such a piece ends, so that who still uses it has it worked out anew
         * elsewhere, and the next one is taken. One that is young is passed over as it is. Three at most at a time, or all who stand still are worked out anew in
         * one picture. More memory only when none of what there is can be had. */
        if (ring == 1 && g_ck_ring_skip && n) {
            uint32_t k = 0, ended = 0;
            for (next = (*cur + 1u) % n; k < n; k++, next = (next + 1u) % n) {
                const uint32_t q = first + next;
                if ((int32_t)(pic - __atomic_load_n(&g_ck_piece[q].used, __ATOMIC_SEQ_CST)) >= CK_AGE) break;
                if (!(g_ck_piece[q].gen & 1u)) { ended++; continue; }
                if (ended >= 3u || pic - g_ck_piece[q].from < 2u * CK_AGE) continue;
                ended++;
                __atomic_store_n(&g_ck_piece[q].gen, g_ck_piece[q].gen + 1u, __ATOMIC_SEQ_CST); CK_ADD(CKS_SKIPPED, 1);
            }
            if (k == n && (next = n) >= count) { CK_ADD(CKS_FULL, 1); CK_ADD(CKS_FULL_SMALL, 1); ck_unlock(&g_ck_mem_lock); return 0; }
        }
        const uint32_t p = first + next;
        if (next >= (uint32_t)*open) {                                       /* never used */
            if (!rsx_kept_commit(base + next * psize, psize)) { CK_ADD(CKS_FULLMEM, 1); ck_unlock(&g_ck_mem_lock); return 0; }
            __atomic_store_n(&g_ck_piece[p].gen, 1u, __ATOMIC_SEQ_CST);
            *open = (int)next + 1; *cur = next; *fill = 0;
        } else {
            /* its batches end here, whether it can be taken now or in a few pictures: gen is odd while they count */
            if (g_ck_piece[p].gen & 1u) __atomic_store_n(&g_ck_piece[p].gen, g_ck_piece[p].gen + 1u, __ATOMIC_SEQ_CST);
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            const uint32_t used = __atomic_load_n(&g_ck_piece[p].used, __ATOMIC_SEQ_CST), now = rsx_kept_pictures();
            if ((int32_t)(now - used) < CK_AGE) { CK_ADD(CKS_FULL, 1); CK_ADD(CKS_FULL_SMALL, ring == 1); ck_unlock(&g_ck_mem_lock); return 0; }
            void (*const gone)(uint32_t, uint32_t) = __atomic_load_n(&g_rsx_kept_gone, __ATOMIC_ACQUIRE);
            if (gone) gone(RSX_KEPT_IO + base + next * psize, psize);
            __atomic_store_n(&g_ck_piece[p].gen, g_ck_piece[p].gen + 1u, __ATOMIC_SEQ_CST);
            *cur = next; *fill = 0;
        }
        g_ck_piece[p].from = pic;
        /* Those whose turn comes soon end already now, two at least: who stands still in them moves on, and they are free when they are wanted. Ended only when it was
         * their turn, all of them ended in one call as soon as a part stood still in each, and for 8 pictures nobody had room. (Whose vertices are new in every
         * picture has left a piece after one or two.) */
        if (ring == 1 && g_ck_ring_skip && (uint32_t)*open >= count) {
            const uint32_t round = pic - g_ck_piece[first + (next + 1u) % count].from;       /* pictures it takes to come around */
            for (uint32_t i = 1; i < count && (i <= 2u || i * round <= (CK_AGE + 2u) * count); i++) {
                const uint32_t q = first + (next + i) % count;
                if (pic - g_ck_piece[q].from < CK_AGE / 2u || !(g_ck_piece[q].gen & 1u)) continue;
                __atomic_store_n(&g_ck_piece[q].gen, g_ck_piece[q].gen + 1u, __ATOMIC_SEQ_CST); CK_ADD(CKS_SKIPPED, pic - g_ck_piece[q].used <= 1u);
            }
        }
    }
    *at = base + *cur * psize + *fill; *piece = first + *cur; *gen = g_ck_piece[first + *cur].gen;
    ck_use(*piece, rsx_kept_pictures());
    *fill += size;
    ok = 1;
    ck_unlock(&g_ck_mem_lock);
    return ok;
}
#include "native_carmorph.h"
#include "native_carbend.h"
#ifdef CK_TEST
/* The small ring over many pictures: up to `still` parts draw from the same block for as long as they may (one more comes to rest every `every` pictures; when all
 * are, the first moves off and rests anew), `many` get a new one of kb0 to kb1 KB in each picture and draw from it for two more; in the first 200 pictures it is `busy`
 * of them. out, from picture 1000 on: blocks asked for, no room, blocks given away that somebody drew from in the last CK_AGE pictures and blocks out of a piece
 * that has ended (all the time; 0 is right), the most without room in one picture, the longest spell of pictures without room for all */
void ck_test_ring(int skip, int still, int every, int many, int busy, uint32_t kb0, uint32_t kb1, int pictures, long long out[6])
{
    enum { ALL = 1 << 14 };
    static struct { uint32_t at, end, used; } b[ALL];
    static struct { uint32_t at, piece, gen, kb; int ok; } s[128];
    uint32_t n = 0, at, piece, gen, rnd = 4711u;
    int rest = 0, spell = 0;
    g_ck_ring_skip = skip; memset(out, 0, 6u * sizeof *out); memset(b, 0, sizeof b); memset(s, 0, sizeof s); g_gcm_pictures += 100;
    for (int p = 0; p < pictures; p++) {
        const uint32_t now = ++g_gcm_pictures;
        const int lot = p < 200 && busy ? busy : many;
        long long no = 0;
        if (still && p % every == 0 && p >= (busy ? 200 : 0)) { const int z = rest++ % still; s[z].ok = 0; s[z].kb = 12u; }
        for (int i = 0; i < still + lot; i++) {
            const int st = i < still;
            if (st && !s[i].kb) continue;
            if (st && s[i].ok && ck_mor_there(s[i].piece, s[i].gen, now)) { for (uint32_t k = 0; k < ALL; k++) if (b[k].at == s[i].at && b[k].end) b[k].used = now; continue; }
            rnd = rnd * 1664525u + 1013904223u;
            const uint32_t size = 1024u * (st ? s[i].kb : kb0 + (rnd >> 16) % (kb1 - kb0 + 1u));
            const int ok = ck_alloc(1, size, 0u, &at, &piece, &gen);
            out[0] += p >= 1000;
            if (st) { s[i].ok = ok; s[i].at = at; s[i].piece = piece; s[i].gen = gen; }
            if (!ok) { no++; continue; }
            out[3] += !(gen & 1u);
            for (uint32_t k = 0; k < ALL; k++) if (b[k].end > at && b[k].at < at + size) { out[2] += (int32_t)(now - b[k].used) < CK_AGE; b[k].end = 0; }
            n = (n + 1u) % ALL; b[n].at = at; b[n].end = at + size; b[n].used = now + (st ? 0u : 2u);
        }
        for (uint32_t k = 0; k < ALL; k++) if (b[k].end && (int32_t)(b[k].used - now) >= 0) ck_use_at(b[k].at, now);
        if (p < 1000) continue;
        out[1] += no; spell = no ? spell + 1 : 0;
        if (no > out[4]) out[4] = no;
        if (spell > out[5]) out[5] = spell;
    }
    g_ck_ring_skip = 1;
}
#endif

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
                            "occluders in the way %.0f, new %.0f, across a plane %.0f, not read %.0f. A kept one takes %.1f us, "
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
            if (d[CKS_BLIND] + d[CKS_BLIND_JOB])
                fprintf(stderr, "[car-keep] parts without a camera a picture: %.0f drawn from kept ones without their job, %.0f with it\n", (double)d[CKS_BLIND] / np, (double)d[CKS_BLIND_JOB] / np);
            {   /* the memory */
                extern volatile unsigned g_gt5_settings_gen;
                static unsigned gen;
                if (g_ck_store > 0)
                    fprintf(stderr, "[car-store] %u MB taken of at most %u; %llu parts (%.1f MB) gave their place away, for %llu there was none\n", g_ck_pg_open >> 8, g_ck_pg_most >> 8, d[CKS_GIVEN], (double)d[CKS_GIVEN_PG] / 256.0, d[CKS_FULL] + d[CKS_FULLMEM]);
                if (d[CKS_SKIPPED] + d[CKS_FULL_SMALL])
                    fprintf(stderr, "[car-store] what lives a few pictures only, %d MB: %llu times no room; %llu pieces ended early because a part that stands still was drawn from there\n", g_ck_ring[1].open * (int)(CK_MPIECE >> 20), d[CKS_FULL_SMALL], d[CKS_SKIPPED]);
                ck_count_say(p);
                if (gen != g_gt5_settings_gen) { gen = g_gt5_settings_gen; ck_lock(&g_ck_mem_lock); ck_store_set(); ck_unlock(&g_ck_mem_lock); }
            }
            if (d[CKS_EARLY] + d[CKS_EARLY_NONE])
                fprintf(stderr, "[car-keep] besides those, without starting their job: %.0f a picture drawn, %.0f off the screen or hidden; %.2f us each (%.0f of them before their job was even written), their memory looked at %.0f times a picture\n",
                        (double)d[CKS_EARLY] / np, (double)d[CKS_EARLY_NONE] / np, (double)d[CKS_EARLY_T] / hz * 1000.0 / (double)(d[CKS_EARLY] + d[CKS_EARLY_NONE]), (double)d[CKS_PART] / np, (double)d[CKS_EARLY_CHECK] / np);
            if (d[CKS_MORPH_JOB] + d[CKS_MORPH_EARLY])
                fprintf(stderr, "[car-keep] parts between two levels of detail a picture: %.0f without their job (%.0f vertex blocks worked out for them), %.0f with it; %llu worked out ahead at the far end of their way, %llu of those drawn at the wrong place on it (0 is right). %.1f parts kept a picture of which nothing was to be seen\n",
                        (double)d[CKS_MORPH_EARLY] / np, (double)d[CKS_MORPHED] / np, (double)d[CKS_MORPH_JOB] / np, d[CKS_AHEAD], d[CKS_AHEAD_ODD], (double)d[CKS_UNSEEN] / np);
            if (d[CKS_BENT] + d[CKS_BENT_JOB])
                fprintf(stderr, "[car-keep] parts with other matrices in every picture, a picture: %.0f drawn without their job (%.0f of them bent here, %.1f us and %.0f vertices each), %.0f by their job (%.1f of them at rest now); %llu new ones, %llu that can't be, %llu that hang on other matrices somewhere else; %ld MB put aside\n",
                        (double)d[CKS_BENT] / np, (double)d[CKS_BENT_N] / np, d[CKS_BENT_N] ? (double)d[CKS_BENT_T] / hz * 1000.0 / (double)d[CKS_BENT_N] : 0.0, d[CKS_BENT_N] ? (double)d[CKS_BENT_VERTS] / (double)d[CKS_BENT_N] : 0.0,
                        (double)d[CKS_BENT_JOB] / np, (double)d[CKS_BENT_STILL] / np, d[CKS_BENT_MADE], d[CKS_BENT_BAD], d[CKS_BENT_TWO], g_ck_bend_kb >> 10);
            if (d[CKS_MV_BENT] + d[CKS_MV_BLEND])
                fprintf(stderr, "[car-keep] parts the scene keeps although their vertices are new in every picture, a picture: %.0f bent, %.0f between two levels (each asked for in every pass), %.2f us each; %llu times another pass had another batch of one\n",
                        (double)d[CKS_MV_BENT] / np, (double)d[CKS_MV_BLEND] / np, (double)d[CKS_MV_T] / hz * 1000.0 / (double)(d[CKS_MV_BENT] + d[CKS_MV_BLEND]), d[CKS_MV_TURN]);
            if (d[CKS_Q_BEHIND] + d[CKS_Q_CLEAR] + d[CKS_Q_PART])
                fprintf(stderr, "[car-keep] batches with occluders a picture: clear of them %.0f, wholly behind one %.0f (not drawn), partly %.0f (%s)\n", (double)d[CKS_Q_CLEAR] / np,
                        (double)d[CKS_Q_BEHIND] / np, (double)d[CKS_Q_PART] / np, g_ck_quads == 2 ? "left to the job" : "drawn whole");
            {   /* what the walker made of their facing rules, since the start */
                unsigned long long c[5];
                rsx_kept_cull_stats(c);
                if (c[0] + c[1] + c[2] + c[3] + c[4])
                    fprintf(stderr, "[car-keep] back faces of all kept draws so far: the game's cull state drops them %llu, set for the draw %llu, the game drops "
                                    "the front ones too %llu, no rule %llu, unknown (not drawn) %llu\n", c[0], c[1], c[2], c[3], c[4]);
            }
            { static unsigned long long other; other += d[CKS_W_OTHER];
              if (d[CKS_W_LOOK]) fprintf(stderr, "[car-keep] parts the scene draws itself: their memory looked at %.0f times a picture; another part's mesh found there %llu times (%llu so far; a load does that)\n",
                                         (double)d[CKS_W_LOOK] / np, d[CKS_W_OTHER], other); }
            {   /* why parts were left to their job */
                static unsigned long long b0[CKB_N]; unsigned long long b[CKB_N], all = 0;
                for (int i = 0; i < CKB_N; i++) { const unsigned long long v = __atomic_load_n(&g_ck_back[i], __ATOMIC_RELAXED); b[i] = v - b0[i]; b0[i] = v; all += b[i]; }
                if (all) fprintf(stderr, "[car-keep] parts left to their job a picture: %.1f; its car's turn to be compared %.1f, no pose for it yet %.1f, not kept yet %.1f, not drawn for some pictures or its memory's turn to be looked at %.1f, "
                                         "between two levels of detail and not worked out %.1f, its place given away %.1f, across a plane or an occluder in the way %.1f, bent anew and at rest or without room %.1f\n", (double)all / np,
                                 (double)b[CKB_LOOK] / np, (double)b[CKB_POSE] / np, (double)b[CKB_NEW] / np, (double)b[CKB_MEMORY] / np, (double)b[CKB_MORPH] / np, (double)b[CKB_GONE] / np, (double)b[CKB_DRAW] / np, (double)b[CKB_BEND] / np);
            }
            {   /* and their jobs, by why they ran */
                static unsigned long long b0[CKL_N]; unsigned long long b[CKL_N], all = 0;
                for (int i = 0; i < CKL_N; i++) { const unsigned long long v = __atomic_load_n(&g_ck_left[i], __ATOMIC_RELAXED); b[i] = v - b0[i]; b0[i] = v; all += b[i]; }
                if (all) fprintf(stderr, "[car-keep] why a car job ran, a picture: %.1f; never seen before %.1f, with these matrices %.1f, between these two levels %.1f, between two levels and an end wanted %.1f, bent and nothing to bend it by %.1f, "
                                         "across a plane %.1f, its place given away %.1f, other data there %.1f, more pieces or matrices than are kept %.1f, not read %.1f, to be compared %.1f, for its time %.1f\n", (double)all / np,
                                 (double)b[CKL_NEW] / np, (double)b[CKL_NEW_MATS] / np, (double)b[CKL_NEW_BLEND] / np, (double)b[CKL_ENDS] / np, (double)b[CKL_BEND] / np, (double)b[CKL_DRAW] / np, (double)b[CKL_GONE] / np, (double)b[CKL_OTHER] / np,
                                 (double)b[CKL_LONG] / np, (double)b[CKL_ODD] / np, (double)b[CKL_LOOK] / np, (double)b[CKL_SAMPLE] / np);
            }
            if (d[CKS_AWAY]) fprintf(stderr, "[car-keep] parts that face away from the camera a picture: %.0f (not drawn)\n", (double)d[CKS_AWAY] / np);
            if (d[CKS_LOOK])
                fprintf(stderr, "[car-keep] one car every %u pictures through its own jobs, so far: %llu parts' matrices compared with the pose the scene went by, %llu different; %llu blended that were at rest for it (0 and 0 are right)\n",
                        CK_LOOK_EVERY, (unsigned long long)g_ck[CKS_LOOK], (unsigned long long)g_ck[CKS_LOOK_OLD], (unsigned long long)g_ck[CKS_LOOK_BLEND]);
            if (d[CKS_SAMPLE])
                fprintf(stderr, "[car-keep] samples sent to their job although kept: %llu; %llu of them found other data there than was seen before it (0 is right)\n", d[CKS_SAMPLE], d[CKS_SAMPLE_OLD]);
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
static void ck_hole_make(uint8_t* ls, uint32_t b, uint32_t hsize, const ck_ent* e, uint32_t ntri, uint32_t rule, uint32_t skip)
{
    memset(ls + b, 0, hsize + 16u);
    uint32_t at = b;
    if (ntri) {
        const uint32_t vo = 0x80000000u | (RSX_KEPT_IO + e->vat), n = 3u * ntri, nw = (n + 255u) / 256u;
        for (uint32_t i = 0; i < e->nw; i++, at += 4u) nc_st32(ls, at, (e->rel >> i & 1u) ? vo + e->w[i] : e->w[i]);
        nc_st32(ls, at, 0x0004181Cu); nc_st32(ls, at + 4u, RSX_KEPT_IO + e->iat); nc_st32(ls, at + 8u, 0x00041820u);
        nc_st32(ls, at + 12u, 0x11u | RSX_KEPT_FACING(rule) | skip);
        nc_st32(ls, at + 16u, 0x00041808u); nc_st32(ls, at + 20u, 5u); nc_st32(ls, at + 24u, 0x40001824u | nw << 18);
        at += 28u;
        for (uint32_t i = 0; i < nw; i++, at += 4u) nc_st32(ls, at, ((i + 1u < nw ? 255u : (n - 1u) & 255u) << 24) | i << 8);
        nc_st32(ls, at, 0x00041808u);                                          /* and 0 */
    }
}
static void ck_hole(spu_context* ctx, uint32_t base, const ck_job* j, const ck_ent* e, uint32_t ntri, uint32_t rule)
{
    uint8_t* const ls = ctx->ls;
    const uint32_t b = j->in + j->a[7];
    ck_hole_make(ls, b, j->hsize, e, ntri, rule, 0u);
    const uint32_t tag = ls[(base + (nc_be32(ls, base + 0xC0u) & 0x3Cu) + 0xC4u) & NC_LSM] & 31u;
    if (j->sema) {
        na_dma(ctx, b + j->hsize, j->sema, 16u, tag, 0x20u);
        ctx->int_enable = 0; na_wrch(ctx, MFC_TagID, tag); na_wrch(ctx, MFC_Cmd, 0xC0u); ctx->int_enable = 1;
    }
    na_dma(ctx, b, j->hole, j->hsize, tag, 0x20u);
}
static inline uint32_t ck_hole_words(const ck_ent* e) { return e->nw + 7u + (3u * e->ntri + 255u) / 256u + 2u; }

/* ---- without the job ------------------------------------------------------------------------------------------ */
/* what the addresses of a batch are: the program, op 4's attribute names, op 19's block, where the pieces from op 7's data on lie and
 * how long they are; op 25's matrices are the picture's, so their content counts, not their place */
static void ck_akey(const uint8_t* ls, const ck_job* j, uint64_t* a0, uint64_t* a1, int bare)
{
    uint8_t h[0x180 + CK_LIST + CK_PAL * 48u + 64u] __attribute__((aligned(32)));
    memcpy(h, ls + j->in + j->a[4], 16); memcpy(h + 16, ls + j->in + j->a[19], 16);
    uint32_t n = 32u;
    memcpy(h + n, ls + j->prog, j->prog_len); n += j->prog_len;
    while (n & 15u) h[n++] = 0;
    uint32_t cur = 0, k = 0; const uint32_t top = j->in + 0x8000u;
    for (uint32_t q = j->list; q < top && k < CK_LIST / 8u; q += 8u) {
        const uint32_t s = nc_be32(ls, q) & 0x7FFFu;
        if (cur >= j->a[7] && s && !ck_is_pal(j, cur, s)) { memcpy(h + n, ls + q, 8); n += 8u; k++; }
        cur += s;
    }
    while (n & 15u) h[n++] = 0;
    if (j->a[25] && j->n25 <= CK_PAL && !bare) { ck_snap(h + n, ls + j->in + j->a[25], 48u * j->n25); n += 48u * j->n25; }
    ck_h x;
    ck_h_start(&x, (bare ? 0x42414444ull << 8 : 0x41444452ull) + k);
    ck_h_add(&x, h, n);
    ck_h_end(&x, n, a0, a1);
}
/* checked: the picture in which the memory was last compared */
static void ck_addr_put(uint64_t a0, uint64_t a1, const uint64_t k[3], int mor, uint32_t now, uint32_t checked)
{
    const uint32_t s = ck_set(a0);
    ck_lock(&g_ck_lock[s & 63u]);
    ck_addr* best = &g_ck_a[4u * s];
    for (uint32_t i = 0; i < 4u; i++) {
        ck_addr* e = &g_ck_a[4u * s + i];
        if (e->a0 == a0 && e->a1 == a1) { best = e; break; }
        if (best->a1 && (!e->a1 || (int32_t)(e->seen - best->seen) < 0)) best = e;
    }
    best->a0 = a0; best->a1 = a1; best->k0 = k[0]; best->k1 = k[1]; best->where = (uint32_t)k[2]; best->mor = (uint32_t)mor; best->seen = now; best->checked = checked;
    ck_unlock(&g_ck_lock[s & 63u]);
}
/* The picture in which somewhere other content was last found behind an address (a load). What was checked before or in it is checked again before it
 * is used: else a shape goes on being drawn from its old copy for up to CK_CHECK pictures, under the number of what lies there now, and the kept
 * scene records it as that (seen in 1.00 and 2.11 on the way to the grid: the old and the new level of a part's shadow under one key). */
static volatile uint32_t g_ck_other = 0xC0000000u;                             /* none yet: long before every picture there will be (0x80000000 is after them all) */
static void ck_found_other(void)                                                /* the picture of now, not of when the finder began, and never back */
{
    uint32_t was = __atomic_load_n(&g_ck_other, __ATOMIC_ACQUIRE);
    const uint32_t now = rsx_kept_pictures();
    while ((int32_t)(now - was) > 0 && !__atomic_compare_exchange_n(&g_ck_other, &was, now, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { }
}
static inline int ck_before_other(uint32_t checked) { return (int32_t)(__atomic_load_n(&g_ck_other, __ATOMIC_ACQUIRE) - checked) >= 0; }
/* 0 none; 1 *k is its batch (k[2]: and where its matrices lie, if it is bent and that is known); 2 the same, but the memory has to be looked at first. checked: when it was last */
static int ck_addr_find(uint64_t a0, uint64_t a1, uint64_t k[3], int* mor, uint32_t now, uint32_t* checked)
{
    const uint32_t s = ck_set(a0);
    int r = 0;
    ck_lock(&g_ck_lock[s & 63u]);
    for (uint32_t i = 0; i < 4u && !r; i++) {
        ck_addr* e = &g_ck_a[4u * s + i];
        if (e->a0 != a0 || e->a1 != a1) continue;
        const int old = ck_before_other(e->checked);                           /* everyone looks, until one has found it the same (ck_addr_same) */
        r = old || (int32_t)(now - e->checked) >= CK_CHECK || (int32_t)(now - e->seen) > 3 ? 2 : 1;
        k[0] = e->k0; k[1] = e->k1; k[2] = e->where; *mor = (int)e->mor; e->seen = now;
        if (r == 2 && !old) e->checked = now;                                  /* (one of them looks, the others go on: a picture's passes come together) */
        *checked = e->checked;
    }
    ck_unlock(&g_ck_lock[s & 63u]);
    return r;
}
static void ck_addr_same(uint64_t a0, uint64_t a1, uint32_t now)
{
    const uint32_t s = ck_set(a0);
    ck_lock(&g_ck_lock[s & 63u]);
    for (uint32_t i = 0; i < 4u; i++) if (g_ck_a[4u * s + i].a0 == a0 && g_ck_a[4u * s + i].a1 == a1) g_ck_a[4u * s + i].checked = now;
    ck_unlock(&g_ck_lock[s & 63u]);
}
static void ck_addr_drop(uint64_t a0, uint64_t a1)
{
    const uint32_t s = ck_set(a0);
    ck_lock(&g_ck_lock[s & 63u]);
    for (uint32_t i = 0; i < 4u; i++) if (g_ck_a[4u * s + i].a0 == a0 && g_ck_a[4u * s + i].a1 == a1) g_ck_a[4u * s + i].a1 = 0;
    ck_unlock(&g_ck_lock[s & 63u]);
}
static inline uint32_t ck_list_len(const ck_job* j) { return j->in + 0x8000u - j->list; }
/* the same for a job that will be kept only when it is through: its addresses while its input is still there */
static void ck_teach_later(const uint8_t* ls, uint32_t base, const ck_job* j, int mor, uint32_t now)
{
    if (!g_ck_early || !g_ck_soon || !g_ck_len_ok || memcmp(g_ck_arg, ls + base + 0x94u, 8) || j->n25 > CK_PAL || ck_list_len(j) > CK_LIST) return;
    ck_akey(ls, j, &t_ck.a0, &t_ck.a1, mor == 2);
    t_ck.teach = 1 + mor; t_ck.at = now;
}
static void ck_taught(uint64_t k0, uint64_t k1)
{
    const uint64_t k[3] = { k0, k1, 0u };
    if (t_ck.teach) ck_addr_put(t_ck.a0, t_ck.a1, k, t_ck.teach - 1, rsx_kept_pictures(), t_ck.at);
    t_ck.teach = 0;
}
/* a car job at work: from the next picture on its part is known by its addresses */
static void ck_teach(const uint8_t* ls, uint32_t base, const ck_job* j, uint64_t k0, uint64_t k1, int mor, uint32_t now)
{
    if (!g_ck_early) return;
    if (NC_UNLIKELY(!g_ck_len_ok)) { memcpy(g_ck_len, ls + 0x10A00, 64); memcpy(g_ck_arg, ls + base + 0x94u, 8); __atomic_store_n(&g_ck_len_ok, 1, __ATOMIC_RELEASE); }
    if (memcmp(g_ck_arg, ls + base + 0x94u, 8) || j->n25 > CK_PAL || ck_list_len(j) > CK_LIST) return;
    uint64_t a0, a1;
    ck_akey(ls, j, &a0, &a1, mor == 2);
    const uint64_t k[3] = { k0, k1, 0u };
    ck_addr_put(a0, a1, k, mor, now, now);
}
/* block: a car job's own block as w018C3A80 has it ready in local store (it goes to block_ea): the list of its pieces, its program, its header,
 * op 4's and op 19's blocks. place: the bytes that will stand in the drawing commands at place_ea. 1: the draw is in
 * the place now and the job isn't needed; 0: nothing changed. */
/* for the kept scene (rsx_scene.h), by the address of a part's op 7 data, which is 16 bytes into its record in the model */
static void ck_ready(uint32_t op7, uint32_t now)
{
    if (!g_ck_ready) return;
    uint32_t* const r = g_ck_ready[(op7 * 2654435761u) >> 18];
    __atomic_store_n(&r[1], now, __ATOMIC_RELAXED); __atomic_store_n(&r[0], op7, __ATOMIC_RELEASE);
}
/* 1: the part with this record was drawn whole from kept memory a moment ago, so its place will hold its whole draw. Never for a part with
 * matrices of its own (op 25): its vertices are those of one pose, and the record alone doesn't say which */
static int ck_scene_part(uint32_t record_ea)
{
    if (!g_ck_ready) return 0;
    const uint32_t op7 = record_ea + 16u, *const r = g_ck_ready[(op7 * 2654435761u) >> 18];
    return __atomic_load_n(&r[0], __ATOMIC_ACQUIRE) == op7 && (int32_t)(rsx_kept_pictures() - __atomic_load_n(&r[1], __ATOMIC_RELAXED)) < 8;
}
/* The same question with the matrix table of this picture (+0x10 of the model's head): 0 no; 1 a part without matrices of its own; else the
 * number of the pose the part is in now, and it was drawn whole from kept memory in that pose a moment ago. The number belongs into the key
 * of whatever is made from its draw: another pose is another draw. */
static uint32_t ck_scene_pose(uint32_t record_ea, uint32_t table_ea)
{
    int known;
    const uint32_t id = ck_pose_at(record_ea + 16u, table_ea, rsx_kept_pictures(), 1, &known);
    return known ? id : (uint32_t)ck_scene_part(record_ea);
}
/* The job draws nothing when it drops every triangle of a part, and most often because all of them face away: the far side of a car. Kept parts
 * are drawn whole, so that would be a draw for nothing, for the drawing thread and the card. All directions of a part's triangles lie in a cone around
 * an axis. Where the camera has to be for all of them to face away is then a cone too, from a point behind (or in front of) the part: tried in a
 * few nanoseconds. n: a triangle's direction as its corners go round, p a corner, a the axis, c the middle. */
static void ck_face_make(ck_ent* e, const uint8_t* ls, uint32_t pos, const uint16_t* list, uint32_t ntri, const float* lo, const float* hi)
{
    double a[3] = { 0, 0, 0 }, mid[3], least = 1.0, tp = -1e30, tn = -1e30;
    e->face[3] = 2.0f;
    for (int i = 0; i < 3; i++) mid[i] = 0.5 * ((double)lo[i] + hi[i]);
    for (int turn = 0; turn < 2; turn++) {
        for (uint32_t t = 0; t < ntri; t++) {
            double v[3][3], n[3];
            for (int k = 0; k < 3; k++) for (int i = 0; i < 3; i++) v[k][i] = nc_f(ls, pos + 16u * __builtin_bswap16(list[3u * t + (uint32_t)k]) + 4u * (uint32_t)i);
            for (int i = 0; i < 3; i++) { const int j = (i + 1) % 3, k = (i + 2) % 3; n[i] = (v[1][j] - v[0][j]) * (v[2][k] - v[0][k]) - (v[1][k] - v[0][k]) * (v[2][j] - v[0][j]); }
            const double len = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (!(len > 1e-10)) continue;                                     /* a line: nobody sees it */
            for (int i = 0; i < 3; i++) n[i] /= len;
            if (!turn) { for (int i = 0; i < 3; i++) a[i] += n[i]; continue; }
            const double w = n[0] * a[0] + n[1] * a[1] + n[2] * a[2], d = n[0] * (v[0][0] - mid[0]) + n[1] * (v[0][1] - mid[1]) + n[2] * (v[0][2] - mid[2]);
            if (w < least) least = w;
            if (!(w > 0.05)) return;                                          /* they look every way */
            if (d / w > tp) tp = d / w;
            if (-d / w > tn) tn = -d / w;
        }
        if (turn) break;
        const double len = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        if (!(len > 1e-3)) return;
        for (int i = 0; i < 3; i++) a[i] /= len;
    }
    if (tp < -1e29) return;
    for (int i = 0; i < 3; i++) { e->face[i] = (float)a[i]; e->face[4 + i] = (float)(mid[i] + a[i] * tp); e->face[7 + i] = (float)(mid[i] - a[i] * tn); }
    e->face[3] = (float)sqrt(least < 1.0 ? 1.0 - least * least : 0.0);
}
/* 1: the job would drop every triangle for facing away (its rule: twice the area on the screen above 0, below it with the flip) */
static int ck_faces_away(const nc_call* c, const ck_ent* e)
{
    if (!(e->face[3] <= 1.0f)) return 0;
    const float *x = c->M, *y = c->M + 4, *w = c->M + 12;
    double yw[3], wx[3], xy[3], d2 = 0, da = 0;
    for (int i = 0; i < 3; i++) { const int j = (i + 1) % 3, k = (i + 2) % 3;
        yw[i] = (double)y[j] * w[k] - (double)y[k] * w[j]; wx[i] = (double)w[j] * x[k] - (double)w[k] * x[j]; xy[i] = (double)x[j] * y[k] - (double)x[k] * y[j]; }
    const double det = x[0] * yw[0] + x[1] * yw[1] + x[2] * yw[2];
    if (!(fabs(det) > 1e-9)) return 0;                                        /* no camera point: a pass seen from far away */
    const int front = (det < 0) ^ (c->vp[0] < 0.0f) ^ (c->vp[2] < 0.0f) ^ (c->flip != 0);     /* 0: dropped are those whose direction leads away from the camera */
    for (int i = 0; i < 3; i++) {
        const double eye = -(x[3] * yw[i] + y[3] * wx[i] + w[3] * xy[i]) / det;
        const double d = front ? eye - e->face[4 + i] : e->face[7 + i] - eye;
        d2 += d * d; da += d * e->face[i];
    }
    return da > 0 && da >= (e->face[3] + 0.002) * sqrt(d2) + 1e-4;
}
/* What was drawn whole from kept memory: for a part that is kept somewhere else, too, and isn't drawn this way any more. By the
 * address of its op 7 data and its pose's number. at: [0] at rest, [1] while the head said that the level goes over into the next (a part with a second
 * shape slides then and never gets here); the box of its finished vertices.
 *
 * An address says nothing about what lies there: a race is loaded, and another car's mesh lies where one lay before, its record the same to the
 * last byte. While the scene draws the part itself nobody hashes its memory any more. So eight places of its mesh are remembered (src; from the first
 * job's list that had it, whatever the pass), and a number made of what stands in them (what). They are read again when nobody asked for a picture or
 * more (a load is never without that) and every eighth picture otherwise. Something else there: the part is unknown again and goes to its job. The
 * job's own key goes into the number too, and only one that has just looked at the memory gives one out (src). The number is in the key of whatever is recorded from the part, so a record of another mesh is never taken for this one's. */
static ck_whole* ck_whole_find(uint32_t op7, uint32_t pose, int make)       /* locked when not NULL */
{
    if (!g_ck_w) return NULL;
    ck_whole* const set = &g_ck_w[4u * ((op7 * 2654435761u ^ pose * 0x9E3779B1u) >> 20)], *old = NULL;
    for (uint32_t i = 0; i < 4u; i++) {
        ck_whole* const e = &set[i];
        if (e->op7 == op7 && e->pose == pose) { ck_lock(&e->lock); if (e->op7 == op7 && e->pose == pose) return e; ck_unlock(&e->lock); }
        if (!old || (old->op7 && (!e->op7 || (int32_t)(e->seen - old->seen) < 0))) old = e;
    }
    if (!make) return NULL;
    ck_lock(&old->lock);
    if (old->op7 == op7 && old->pose == pose) return old;                      /* another pass was quicker */
    old->op7 = op7; old->pose = pose; old->at = 0; old->src[0] = 0;
    return old;
}
static uint32_t ck_whole_what(const uint32_t src[CK_SPOTS])                  /* never 0 */
{
    uint64_t h = 0, w[2];
    for (int i = 0; i < CK_SPOTS; i++) { memcpy(w, vm_base + src[i], 16); h = (h ^ w[0]) * 0x9E3779B97F4A7C15ull; h ^= h >> 29; h = (h ^ w[1]) * 0xBF58476D1CE4E5B9ull; h ^= h >> 31; }
    h ^= h >> 32;
    return (uint32_t)h ? (uint32_t)h : 1u;
}
/* the memory of a part isn't what it was: unknown until a job that has looked says what it is */
static void ck_whole_drop(uint32_t op7, uint32_t pose)
{
    ck_whole* const w = ck_whole_find(op7, pose, 0);
    if (!w) return;
    w->at = 0; w->src[0] = 0;
    ck_unlock(&w->lock);
}
/* Which of its shapes a part is drawn in, as a bit of at: an entry of its list of levels holds up to five of them, each with fewer of the entry's vertices
 * and triangles, one a level (the model's byte +2 says which: the level less the entry's first, 1AC30 in 1.00). And whether it is on its way to the next. */
static inline uint32_t ck_whole_bit(uint32_t shape) { return shape < 32u ? 1u << shape : 0u; }
static inline uint32_t ck_whole_shape(const uint8_t* ls, uint32_t head) { return (uint32_t)ls[head + 2u] << 1 | (nc_f(ls, head + 4u) != 0.0f); }
/* 0: the scene doesn't know the part in this shape yet, so whoever draws it compares the memory now and says so (ck_whole_put with src) */
static int ck_whole_has(uint32_t op7, uint32_t pose, uint32_t shape)
{
    const uint32_t bit = ck_whole_bit(shape);
    if (!g_ck_w || !bit) return 1;
    ck_whole* const w = ck_whole_find(op7, pose, 0);
    if (!w) return 0;
    const int has = w->src[0] && (w->at & bit);
    ck_unlock(&w->lock);
    return has;
}
/* src: eight places of its mesh, k its batch, when the caller knows them and has compared the memory in this picture, else NULL: then no shape is new */
static void ck_whole_put(uint32_t op7, uint32_t pose, uint32_t shape, const ck_ent* e, uint32_t now, const uint32_t* src, const uint64_t* k)
{
    ck_whole* const w = ck_whole_find(op7, pose, src != NULL);
    if (!w) return;
    if (!src && !(w->src[0] && (w->at & ck_whole_bit(shape)))) { ck_unlock(&w->lock); return; }
    if (src && (!w->src[0] || ck_whole_what(w->src) != w->spots)) {
        if (w->src[0]) { CK_ADD(CKS_W_OTHER, 1); w->at = 0; ck_found_other(); }
        memcpy(w->src, src, sizeof w->src); w->spots = ck_whole_what(src); w->asked = now;
        w->what = w->spots ^ (uint32_t)(k[0] >> 32) ^ (uint32_t)k[1];
    }
    if (src) w->looked = now;
    for (int i = 0; i < 3; i++) {                                              /* around all of its shapes */
        if (!w->at || e->lo[i] < w->box[i]) w->box[i] = e->lo[i];
        if (!w->at || e->hi[i] > w->box[i + 3]) w->box[i + 3] = e->hi[i];
    }
    w->seen = now; w->at |= ck_whole_bit(shape);
    ck_unlock(&w->lock);
}
static uint32_t ck_scene_number(uint32_t record_ea, uint32_t table_ea, uint32_t shape, float box[6], uint32_t* what)
{
    int known;
    const uint32_t op7 = record_ea + 16u, now = rsx_kept_pictures(), pose = ck_pose_at(op7, table_ea, now, 0, &known);
    if (known && !pose) return 0;
    ck_whole* const w = ck_whole_find(op7, pose, 0);
    if (!w) return 0;
    if (w->src[0] && w->looked != now && (now - w->asked > 1u || now - w->looked >= 8u || ck_before_other(w->looked))) {
        w->looked = now; CK_ADD(CKS_W_LOOK, 1);
        if (ck_whole_what(w->src) != w->spots) { w->at = 0; w->src[0] = 0; CK_ADD(CKS_W_OTHER, 1); ck_found_other(); }
    }
    w->asked = now;
    const int ok = w->src[0] && (w->at & ck_whole_bit(shape));
    if (ok) { w->seen = now; memcpy(box, w->box, sizeof w->box); *what = w->what; }
    ck_unlock(&w->lock);
    return !ok ? 0u : pose ? pose : 1u;
}
/* The same for a part whose vertices are other ones in every picture (rsx_kept.h, moving). Taught by ck_early, when it has drawn such a part and compared its memory. */
static ck_move* ck_move_find(uint32_t op7, uint32_t pose, uint32_t shape, int make)       /* locked when not NULL */
{
    if (!g_ck_mv) return NULL;
    ck_move* const set = &g_ck_mv[4u * ((op7 * 2654435761u ^ pose * 0x9E3779B1u ^ shape * 0x85EBCA6Bu) >> 21)], *old = NULL;
    for (uint32_t i = 0; i < 4u; i++) {
        ck_move* const e = &set[i];
        if (e->op7 == op7 && e->pose == pose && e->shape == shape) { ck_lock(&e->lock); if (e->op7 == op7 && e->pose == pose && e->shape == shape) return e; ck_unlock(&e->lock); }
        if (!old || (old->op7 && (!e->op7 || (int32_t)(e->seen - old->seen) < 0))) old = e;
    }
    if (!make) return NULL;
    ck_lock(&old->lock);
    if (old->op7 == op7 && old->pose == pose && old->shape == shape) return old;
    old->op7 = op7; old->pose = pose; old->shape = shape; old->src[0] = 0; old->turns = 0;
    return old;
}
static int ck_move_has(uint32_t op7, uint32_t pose, uint32_t shape, const uint64_t* k)
{
    if (!g_ck_mv || !g_ck_moving) return 1;
    ck_move* const m = ck_move_find(op7, pose, shape, 0);
    if (!m) return 0;
    const int has = m->src[0] && ((m->k[0] == k[0] && m->k[1] == k[1] && m->k[2] == k[2]) || m->turns > 8u);      /* (a pass it isn't right for sees that in its recording: nothing is kept) */
    ck_unlock(&m->lock);
    return has;
}
static void ck_move_put(uint32_t op7, uint32_t pose, uint32_t shape, const uint32_t* src, const uint64_t* k, uint32_t now)
{
    if (!g_ck_moving) return;
    ck_move* const m = ck_move_find(op7, pose, shape, 1);
    if (!m) return;
    const uint32_t spots = ck_whole_what(src);
    if (m->src[0] && m->spots == spots && (m->k[0] != k[0] || m->k[1] != k[1])) { CK_ADD(CKS_MV_TURN, 1); m->turns += m->turns < 100u; }
    memcpy(m->src, src, sizeof m->src); m->spots = spots; memcpy(m->k, k, sizeof m->k);
    m->what = m->spots ^ (uint32_t)(k[0] >> 32) ^ (uint32_t)k[1];
    m->seen = m->asked = m->looked = now;
    ck_unlock(&m->lock);
}
static uint32_t ck_scene_moving(uint32_t record_ea, uint32_t table_ea, uint32_t shape, float t, float box[6], uint32_t* what, uint32_t row[2])
{
    if (!g_ck_moving || !CK_MOVING_NOW()) return 0;
    const unsigned long long t0 = __rdtsc();
    int known;
    const uint32_t op7 = record_ea + 16u, now = rsx_kept_pictures(), pose = ck_pose_at(op7, table_ea, now, 0, &known);
    const int bent = !(shape & 1u);                                            /* (one that has never been at rest has no pose and isn't known by one) */
    if (bent ? pose || !g_ck_bend : known && !pose) return 0;
    ck_move* const m = ck_move_find(op7, bent ? CK_BEND_POSE : pose, shape, 0);
    if (!m) return 0;
    if (m->src[0] && m->looked != now && (now - m->asked > 1u || now - m->looked >= 8u || ck_before_other(m->looked))) {
        m->looked = now; CK_ADD(CKS_W_LOOK, 1);
        if (ck_whole_what(m->src) != m->spots) { m->src[0] = 0; CK_ADD(CKS_W_OTHER, 1); ck_found_other(); }
    }
    m->asked = now;
    const uint64_t k0 = m->k[0], k1 = m->k[1];
    const uint32_t where = (uint32_t)m->k[2];
    const int ok = m->src[0] != 0;
    if (ok) { m->seen = now; *what = m->what; }
    ck_unlock(&m->lock);
    ck_ent e;
    if (!ok || !(bent ? ck_bend_take(k0, k1, NULL, table_ea, where, &e, now, 0) : ck_mor_take(k0, k1, t, &e, now)) || e.blind) return 0;
    memcpy(box, e.lo, 12); memcpy(box + 3, e.hi, 12);
    row[0] = RSX_KEPT_IO + e.vat; row[1] = e.vlen;
    t_ck_told.op7 = op7; t_ck_told.table = table_ea; t_ck_told.vat = bent ? e.vat : 0u;
    CK_ADD(bent ? CKS_MV_BENT : CKS_MV_BLEND, 1); CK_ADD(CKS_MV_T, __rdtsc() - t0);
    return CK_BEND_POSE + !bent;
}
/* somebody else draws from there: it stays for the next pictures. 0: too late */
static int ck_scene_touch(uint32_t main_offset) { return ck_use_at(main_offset - RSX_KEPT_IO, rsx_kept_pictures()); }
/* the end of both ways: the box against the pass, the occluders, and the finished draw (or nothing) at `place` in local store. v: what belongs to the
 * picture, at view, bmat, quads in it. 0: not drawable like this, nothing changed */
static int ck_draw(uint8_t* ls, uint32_t place, uint32_t hsize, const uint8_t* v, uint32_t view, uint32_t bmat, uint32_t quads, uint32_t nq, const ck_ent* e)
{
    nc_call c;
    int whole;
#ifdef CK_TEST
    g_ck_t[5] = e->stride;
#endif
    if (e->blind) {
        if (4u * ck_hole_words(e) > hsize) return 0;
        ck_hole_make(ls, place, hsize, e, e->ntri, 1u, 0u);
        CK_ADD(CKS_BLIND, 1); CK_ADD(CKS_TRIS, e->ntri); CK_ADD(CKS_EARLY, 1);
        return 1;
    }
    c.two_sided = 0; c.view = view; c.bmat = bmat;
    int box = nc_view_load(v, &c) ? ck_box(&c, e->lo, e->hi, &whole) : NC_BOX_MIXED;
    if (box == NC_BOX_MIXED || 4u * ck_hole_words(e) > hsize) return 0;
    if (box == NC_BOX_INSIDE && ck_faces_away(&c, e)) { CK_ADD(CKS_AWAY, 1); box = NC_BOX_OFFSCREEN; }
    if (nq && box == NC_BOX_INSIDE) {
        const int q = ck_behind(v, quads, &c, e->lo, e->hi, nq);
        if (q == CK_Q_PART && g_ck_quads == 2) return 0;
        CK_ADD(q == CK_Q_BEHIND ? CKS_Q_BEHIND : q == CK_Q_CLEAR ? CKS_Q_CLEAR : CKS_Q_PART, 1);
        if (q == CK_Q_BEHIND) box = NC_BOX_OFFSCREEN;
    }
    const int whole_place = box != NC_BOX_INSIDE && g_rsx_kept_whole;          /* a recording wants the draw also when it isn't to be seen now */
    ck_hole_make(ls, place, hsize, e, box == NC_BOX_INSIDE || whole_place ? e->ntri : 0u, nc_rule(&c, 0), whole_place ? RSX_KEPT_SKIP : 0u);
    if (box == NC_BOX_INSIDE) CK_ADD(CKS_TRIS, e->ntri);
    CK_ADD(box == NC_BOX_INSIDE ? CKS_EARLY : CKS_EARLY_NONE, 1);
    return 1;
}
/* A part as w018C3A80's own function for one part (0x41A0) gets it, before anything is done: head, 256 bytes of the model (+8 where its camera
 * lies, +12 its matrix, +4 how far the part is on its way to the next level of detail: op 19's number is 1 less that), item, 32 bytes of the picture (+8 the place, +20 its size, +24 the occluders, +28 its slot in the queue) and the part's
 * 80-byte record behind them, frame, 48 bytes the main function made. What is the picture's stays out of the key, all else is in it: a part
 * under this key is the one ck_early drew when it saw the same bytes. */
static void ck_pkey(const uint8_t* ls, uint32_t head, uint32_t item, uint32_t frame, uint64_t* p0, uint64_t* p1)
{
    uint8_t h[0x180] __attribute__((aligned(32)));
    memcpy(h, ls + head, 0x100); memset(h + 8, 0, 12);                      /* camera, matrix, the table of matrices */
    nc_st32(h, 4u, nc_f(ls, head + 4u) != 0.0f);                              /* how far to the next level of detail: 0 or not decides the program, the number comes extra */
    memcpy(h + 0x100, ls + item + 0x20, 0x50);
    memcpy(h + 0x150, ls + item, 8); memcpy(h + 0x158, ls + item + 0x10, 4); memset(h + 0x15C, 0, 4);
    memcpy(h + 0x160, ls + frame + 0x10, 16); memset(h + 0x170, 0, 16);
    ck_h x;
    ck_h_start(&x, 0x50415254ull);
    ck_h_add(&x, h, sizeof h);
    ck_h_end(&x, sizeof h, p0, p1);
}
static inline void ck_pkey_pose(uint64_t* p0, uint64_t* p1, uint32_t id) { *p0 ^= id * 0x9E3779B97F4A7C15ull; *p1 ^= (id * 0xC2B2AE3D27D4EB4Full) & ~1ull; }
/* the bytes to send from `place` to the part's place in the commands; 0: the function has to run */
static uint32_t ck_part(uint8_t* ls, uint32_t head, uint32_t item, uint32_t frame, uint32_t place)
{
    if (NC_UNLIKELY(g_ck_ab) && ps3_ab_on("carkeep") == 0) return 0;
    if ((head | item | frame | place) & 15u || head + 0x100u > SPU_LS_SIZE || item + 0x70u > SPU_LS_SIZE || frame + 0x30u > SPU_LS_SIZE || place + 0x1000u > SPU_LS_SIZE) return 0;
    const unsigned long long t0 = __rdtsc();
    const uint32_t cam = nc_be32(ls, head + 8u), mat = nc_be32(ls, head + 12u), bytes = nc_be32(ls, item + 20u), qa = nc_be32(ls, item + 24u);
    if (bytes < 0x50u || bytes > 0x1000u || bytes & 15u) return 0;
    const int sees = !((cam | mat | qa) & 15u) && cam >= 0x10000u && cam < 0xE0000000u && mat >= 0x10000u && mat < 0xE0000000u && qa < 0xE0000000u;
    uint64_t p0, p1, k[3];
    ck_pkey(ls, head, item, frame, &p0, &p1);
    int mor, posed;
    ck_look look;
    const uint32_t now = rsx_kept_pictures(), op7 = nc_be32(ls, item + 0x24u);
    if (ck_look_get(op7, nc_be32(ls, head + 16u), now, &look)) return CK_BACK(CKB_LOOK);      /* its job is to run */
    const uint32_t pose = ck_pose_at(op7, nc_be32(ls, head + 16u), now, 0, &posed);
    uint32_t since;
    int f = 0, bent = 0;
    if (!posed || pose) { uint64_t q0 = p0, q1 = p1; ck_pkey_pose(&q0, &q1, pose); f = ck_addr_find(q0, q1, k, &mor, now, &since); }
    if (!f && !pose && g_ck_bend) { uint64_t q0 = p0, q1 = p1; ck_pkey_pose(&q0, &q1, CK_BEND_POSE); f = ck_addr_find(q0, q1, k, &mor, now, &since); bent = 1; mor = 0; }
    if (f != 1) return CK_BACK(f ? CKB_MEMORY : posed && !pose ? CKB_POSE : CKB_NEW);
    ck_ent e;
    if (bent) { if (!ck_bend_take(k[0], k[1], NULL, nc_be32(ls, head + 16u), (uint32_t)k[2], &e, now, 0)) return CK_BACK(CKB_BEND); }
    else if (mor ? !ck_mor_take(k[0], k[1], 1.0f - nc_f(ls, head + 4u), &e, now) : !ck_find(k[0], k[1], &e)) return CK_BACK(mor ? CKB_MORPH : CKB_GONE);
    if (e.blind ? !g_ck_blind : !sees) return CK_BACK(CKB_DRAW);
    uint8_t v[0x100 + 64 * 16] __attribute__((aligned(16)));
    if (!e.blind) { memcpy(v, vm_base + cam, 0x70); memcpy(v + 0x80, vm_base + mat, 0x40); }
    uint32_t nq = 0;
    if (qa && !e.blind) {
        nq = __builtin_bswap32(*(const uint32_t*)(vm_base + qa));
        if (nq > 16u || (nq && !g_ck_quads)) return 0;
        memcpy(v + 0xC0, vm_base + qa, 16u + 64u * nq);
    }
    if (!ck_draw(ls, place, bytes - 16u, v, 0u, 0x80u, 0xC0u, nq, &e)) return CK_BACK(CKB_DRAW);
    CK_ADD(CKS_PART, 1); CK_ADD(CKS_MORPH_EARLY, mor); CK_ADD(CKS_BENT, bent);
    if (!mor && !bent && !e.blind) { if (pose) ck_pose_ready(op7, pose, now); else ck_ready(op7, now); ck_whole_put(op7, pose, ck_whole_shape(ls, head), &e, now, NULL, NULL); }
    CK_ADD(CKS_EARLY_T, __rdtsc() - t0);
    return bytes;
}
static int ck_early(uint8_t* ls, uint32_t block, uint32_t block_ea, uint32_t place, uint32_t place_ea, uint32_t bytes, uint32_t head, uint32_t item, uint32_t frame)
{
    uint64_t p0 = 0, p1 = 0;
    const uint32_t now = rsx_kept_pictures(), table = head ? nc_be32(ls, head + 16u) : 0;
    int posed = 0;
    uint32_t pose0 = 0;
    ck_look look;
    const int looked = head && ck_look_get(nc_be32(ls, item + 0x24u), table, now, &look);
    if (head && !looked) {                                                    /* it is here because ck_part didn't know it, or wants its memory looked at */
        ck_pkey(ls, head, item, frame, &p0, &p1);
        const uint32_t id = pose0 = ck_pose_at(nc_be32(ls, item + 0x24u), table, now, 0, &posed);
        if (!posed || id) { uint64_t q0 = p0, q1 = p1; ck_pkey_pose(&q0, &q1, id); ck_addr_drop(q0, q1); }
        if (!id && g_ck_bend) { uint64_t q0 = p0, q1 = p1; ck_pkey_pose(&q0, &q1, CK_BEND_POSE); ck_addr_drop(q0, q1); }
    }
    if (NC_UNLIKELY(g_ck_ab) && ps3_ab_on("carkeep") == 0) return 0;
    if (!__atomic_load_n(&g_ck_len_ok, __ATOMIC_ACQUIRE)) return CK_LEFT(CKL_ODD);
    const unsigned long long t0 = __rdtsc();
    enum { V_IN = 0x17000, V_BASE = 0x1F000, V_TOP = V_IN + 0x8000 };
    /* the job's local store, as far as ck_read and the tests look at it */
    static SPU_THREAD_LOCAL uint8_t* t_v;
    if (NC_UNLIKELY(!t_v)) {
        t_v = (uint8_t*)calloc(1, SPU_LS_SIZE);
        if (!t_v) return 0;
        memcpy(t_v + 0x10A00, g_ck_len, 64); memcpy(t_v + V_BASE + 0x94, g_ck_arg, 8);
        nc_st32(t_v, V_BASE + 0x90u, V_IN); nc_st32(t_v, V_BASE + 0x1C0u, V_BASE + 0x500u);
    }
    uint8_t* const v = t_v;
    if (block & 15u || block + 0x100u > SPU_LS_SIZE || (nc_be32(ls, block) & 0x7FFFu) != 0x100u) return CK_LEFT(CKL_ODD);
    const uint32_t lsz = nc_be32(ls, block + 4u) - block_ea;                    /* the list ends where the program, its first piece, begins */
    if (lsz < 0x30u || lsz > (g_ck_big ? CK_LIST : CK_LIST_WAS) || lsz & 15u || block + lsz + 0x100u > SPU_LS_SIZE) return CK_LEFT(CKL_LONG);
    const uint32_t list = V_TOP - lsz, bend = block_ea + lsz + 0x100u;
    if (looked) { ck_look_send(bend - 0x100u, &look); return CK_LEFT(CKL_LOOK); }
    memcpy(v + V_BASE + 0x500, ls + block + lsz, 0x100);
    const uint32_t d = nc_be16(v, V_BASE + 0x500u + 6u) == 0x0700u ? nc_be16(v, V_BASE + 0x500u + 8u) : 0;   /* op 4, op 7: what lies before op 7's data is the picture's */
    if (d < 0x100u || d > 0x1800u) { CK_ADD(CKS_EARLY_OTHER, 1); return CK_LEFT(CKL_ODD); }
    uint32_t cur = 0, stat = 0;                                               /* stat: first static piece */
    uint32_t off[CK_LIST / 8u], n = lsz / 8u;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t s = nc_be32(ls, block + 8u * i) & 0x7FFFu, ea = nc_be32(ls, block + 8u * i + 4u);
        off[i] = cur;
        if (cur >= d && !stat) stat = i;
        if (s & 15u || cur + s > 0x7C00u) return CK_LEFT(CKL_ODD);
        if (cur < d && s) {
            if (ea >= block_ea && ea + s <= bend) memcpy(v + V_IN + cur, ls + block + (ea - block_ea), s);
            else if (ea >= 0x10000u && ea < 0xE0000000u) memcpy(v + V_IN + cur, vm_base + ea, s);
            else return CK_LEFT(CKL_ODD);
        }
        cur += s;
    }
    if (!stat) return CK_LEFT(CKL_ODD);
    memcpy(v + list, ls + block, lsz);
    memset(v + list - 16, 0, 16);                          /* (no older list's end in front of it) */
    ck_job j;
    uint32_t pal = 0, runs = 0, op7 = 0;
    uint16_t at[CK_RUNS], many[CK_RUNS];
    {   /* ck_read looks at the occluders' count and the place only; op 25's piece is wanted too */
        if (!ck_read(v, V_BASE, &j)) { CK_ADD(CKS_EARLY_OTHER, 1); return CK_LEFT(CKL_ODD); }
        op7 = nc_be32(ls, block + 8u * stat + 4u);
        if (j.a[25]) {
            if (j.n25 > (g_ck_big ? CK_PAL : CK_PAL_WAS)) return CK_LEFT(CKL_LONG);
            int apart = !table;                                               /* the pieces aren't whole matrices of the table: nothing to remember them by */
            for (uint32_t i = stat; i < n; i++) {
                const uint32_t s = nc_be32(ls, block + 8u * i) & 0x7FFFu, ea = nc_be32(ls, block + 8u * i + 4u);
                if (!ck_is_pal(&j, off[i], s)) continue;
                if (ea < 0x10000u || ea >= 0xE0000000u) return CK_LEFT(CKL_ODD);
                memcpy(v + V_IN + off[i], vm_base + ea, s); pal = i;
                const uint32_t lead = off[i] < j.a[25] ? j.a[25] - off[i] : 0, to = j.a[25] + 48u * j.n25;
                const uint32_t len = (off[i] + s > to ? to - off[i] : s) - lead, d48 = ea + lead - table;
                if (apart || runs == (g_ck_big ? CK_RUNS : CK_RUNS_WAS) || ea + lead < table || d48 % 48u || len % 48u || d48 / 48u > 0xFFFFu) { apart = 1; continue; }
                at[runs] = (uint16_t)(d48 / 48u); many[runs++] = (uint16_t)(len / 48u);
            }
            if (!pal) return CK_LEFT(CKL_ODD);
            if (apart) runs = 0;
        } else if (posed) ck_pose_drop(op7);
    }
    if (j.hole != place_ea || j.hsize + (j.sema ? 16u : 0u) > bytes || place + j.hsize + 16u > SPU_LS_SIZE || (place & 3u)) { CK_ADD(CKS_EARLY_OTHER, 1); return CK_LEFT(CKL_ODD); }
    ck_round(v, &j);
    const int sample = (++g_ck_turn & 16383u) < 64u;                          /* some go to their job, for the log's times and to see that nothing was read too early */
    const uint64_t seen = sample ? ck_seen_now(v, &j) : 0;
    if (runs) ck_pose_take(op7, v + V_IN + j.a[25], j.n25, now);
    const uint32_t nq = ck_records(v, &j);
    if (nq && !g_ck_quads) return CK_LEFT(CKL_DRAW);
    uint64_t a0, a1, k[3];
    const int mor = ck_morphs(v, &j);
    float t = 0.0f;
    if (mor) { t = nc_f(v, j.in + j.a[19]); nc_st32(v, j.in + j.a[19], 0u); if (!(t >= 0.0f && t <= 1.0f)) return CK_LEFT(CKL_ODD); }
    ck_akey(v, &j, &a0, &a1, 0);
    int was, bent = 0;
    uint32_t since = now;
    int f = ck_addr_find(a0, a1, k, &was, now, &since);
    if (!f && runs && ck_bends(&j)) {                                         /* not kept in this pose, but one that is bent here */
        ck_akey(v, &j, &a0, &a1, 1);
        f = ck_addr_find(a0, a1, k, &was, now, &since);
        bent = 1; k[2] = ck_bend_places(at, many, runs);
    }
    if (!f || was != (bent ? 2 : mor)) return CK_LEFT(mor ? CKL_NEW_BLEND : j.a[25] ? CKL_NEW_MATS : CKL_NEW);
    if (f == 1 && !j.blind && head && (!pal || runs) && !(mor || bent ? ck_move_has(op7, bent ? CK_BEND_POSE : pose0, ck_whole_shape(ls, head), k) : ck_whole_has(op7, pose0, ck_whole_shape(ls, head)))) f = 2;
    if (f == 2) {
        uint64_t k0, k1;
        for (uint32_t i = stat; i < n; i++) { const uint32_t s = nc_be32(ls, block + 8u * i) & 0x7FFFu; if (s && !ck_is_pal(&j, off[i], s)) memcpy(v + V_IN + off[i], vm_base + nc_be32(ls, block + 8u * i + 4u), s); }
        ck_key(v, V_BASE, &j, &k0, &k1, bent);
        CK_ADD(CKS_EARLY_CHECK, 1);
        if (k0 != k[0] || k1 != k[1]) {
            ck_addr_drop(a0, a1);
            if (!mor) { CK_ADD(CKS_W_OTHER, 1); ck_found_other(); if (head) ck_whole_drop(op7, pose0); }
            return CK_LEFT(CKL_OTHER);
        }
        ck_addr_same(a0, a1, now); since = now;
    }
    if (sample) {
        ck_sample* const s = &g_ck_sample[(bend >> 7) & 63u];
        s->prog = 0; s->seen = seen; s->now = now;
        __atomic_store_n(&s->prog, bend - 0x100u, __ATOMIC_RELEASE);
        __atomic_fetch_add(&g_ck_want, 1L, __ATOMIC_RELAXED);
        return CK_LEFT(CKL_SAMPLE);
    }
    ck_ent e;
    if (bent) { ck_bend_learn(k[0], k[1], at, many, runs, (uint32_t)k[2], now); if (!ck_bend_take(k[0], k[1], NULL, table, (uint32_t)k[2], &e, now, 0)) return CK_LEFT(CKL_BEND); }
    else if (mor ? !ck_mor_take(k[0], k[1], t, &e, now) : !ck_find(k[0], k[1], &e)) return CK_LEFT(mor ? CKL_ENDS : CKL_GONE);
    if (!ck_draw(ls, place, j.hsize, v, V_IN + j.a[14], j.a[15] ? V_IN + j.a[15] : 0u, V_IN + j.a[43], nq, &e)) return CK_LEFT(CKL_DRAW);
    CK_ADD(CKS_MORPH_EARLY, mor); CK_ADD(CKS_BENT, bent);
    const uint32_t pose = bent ? CK_BEND_POSE : pal ? ck_pose_teach(op7, at, many, runs, v + V_IN + j.a[25], j.n25, now, !mor && !j.blind) : 0;
    ck_pkey_pose(&p0, &p1, pose);
    if (head && (!pal || pose) && (j.a[15] || j.blind) && bytes == j.hsize + 16u && j.sema && (!mor || t == 1.0f - nc_f(ls, head + 4u))) ck_addr_put(p0, p1, k, bent ? 2 : mor, now, since);   /* from now on before its function runs */
    if (!mor && !pal && !j.blind) ck_ready(op7, now);
    if (!j.blind && head && (!pal || pose) && (!(mor || bent) || f == 2)) {
        uint32_t src[CK_SPOTS], all = 0, n8 = 0, to = 0;                     /* spread over what is the part's own of its input */
        for (uint32_t i = stat; i < n; i++) if (!ck_is_pal(&j, off[i], nc_be32(ls, block + 8u * i) & 0x7FFFu)) all += nc_be32(ls, block + 8u * i) & 0x7FFFu;
        for (uint32_t i = stat; i < n; i++) {
            const uint32_t s = nc_be32(ls, block + 8u * i) & 0x7FFFu;
            if (ck_is_pal(&j, off[i], s)) continue;
            for (uint32_t x; n8 < CK_SPOTS && (x = (2u * n8 + 1u) * all / (2u * CK_SPOTS) & ~15u) < to + s; n8++) src[n8] = nc_be32(ls, block + 8u * i + 4u) + x - to;
            to += s;
        }
        if (!mor && !bent) ck_whole_put(op7, pose, ck_whole_shape(ls, head), &e, now, f == 2 && n8 == CK_SPOTS ? src : NULL, k);
        else if (n8 == CK_SPOTS) ck_move_put(op7, pose, ck_whole_shape(ls, head), src, k, now);
    }
    CK_ADD(CKS_EARLY_T, __rdtsc() - t0);
    return 1;
}

/* A job of the car that is looked at: are its matrices (as it got them, not rounded) those of the pose the scene was told in this picture? A part at
 * rest between two levels then has a blend of 1, or none. */
static __attribute__((noinline)) void ck_look_job_has(const uint8_t* ls, uint32_t base, const ck_job* j)
{
    static volatile long said;
    const uint32_t now = rsx_kept_pictures();
    ck_look l;
    uint32_t k = 0;
    float was[12];
    if (!ck_look_take(nc_be32(ls, j->list + 4u), now, &l) || !j->a[25]) return;
    const uint32_t m = j->in + j->a[25];
    int is = -1;
    if (l.pose != CK_BEND_POSE) is = ck_pose_holds(l.op7, l.pose, ls + m, j->n25, now, &k, was);
    else if (ck_bends(j)) {                                                    /* the scene had it bent: by the same matrices? */
        uint64_t k0, k1;
        ck_key(ls, base, j, &k0, &k1, 1);
        is = ck_bend_holds(k0, k1, ls + m, j->n25, l.at, l.vat, now, was);
    }
    if (is < 0) return;
    const float t = ck_morphs(ls, j) ? nc_f(ls, j->in + j->a[19]) : 1.0f;     /* (without a second shape it says nothing) */
    const int slid = !l.between && t != 1.0f;
    CK_ADD(CKS_LOOK, 1); CK_ADD(CKS_LOOK_OLD, !is); CK_ADD(CKS_LOOK_BLEND, slid);
    if ((is && !slid) || __atomic_add_fetch(&said, 1L, __ATOMIC_RELAXED) > 8L) return;
    if (slid) fprintf(stderr, "[car-keep] the part %08X was at rest for the scene, its job blends by %g\n", l.op7 - 16u, t);
    if (!is) {
        fprintf(stderr, "[car-keep] the part %08X, table %08X, picture %u: matrix %u of %u is another one in its job than for the scene (theirs, the job's):", l.op7 - 16u, l.table, now, k, j->n25);
        for (uint32_t q = 0; q < 12u; q++) fprintf(stderr, " %.5g,%.5g", was[q], nc_f(ls, m + 48u * k + 4u * q));
        fprintf(stderr, "\n");
    }
    fflush(stderr);
}

/* 0x5340, the job's program, before it runs. 1: the draw is out, nothing else to do; 0: the program has to run. */
static __attribute__((noinline)) int ck_enter(spu_context* ctx, uint32_t base)
{
    const int on = g_ck_on;
    t_ck.ctx = NULL; t_ck.state = CKJ_NONE; t_ck.check = 0; t_ck.sample = 0; t_ck.bend = 0; t_ck.ahead = 0; t_ck.inside = 0; t_ck.teach = 0; t_sk_note.on = 0;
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
      g_ck_pal[0] = 0;
      for (uint32_t i = 0; i < ln; i += 8u) { const uint32_t n = nc_be32(ls, q + i) & 0x7FFFu;
          if (ck_is_pal(&j, cur, n) && g_ck_pal[0] < 128u) { const uint32_t z = g_ck_pal[0]++; g_ck_pal[1 + 2 * z] = nc_be32(ls, q + i + 4u); g_ck_pal[2 + 2 * z] = n; }
          const uint32_t w[5] = { j.a[14], j.a[15], j.a[43], 0, j.a[19] };
          for (int k = 0; k < 5; k++) if (w[k] && w[k] >= cur && w[k] < cur + n) g_ck_t[2 + k] = nc_be32(ls, q + i + 4u) + w[k] - cur;
          cur += n; } }
#endif
    if (NC_UNLIKELY(ck_looking(rsx_kept_pictures()))) ck_look_job_has(ls, base, &j);
    ck_round(ls, &j);
    const uint32_t nq = ck_records(ls, &j);
    if (nq && !g_ck_quads) { CK_ADD(CKS_RECORDS, 1); return 0; }
    uint64_t k0, k1;
    const int mor = on == CK_ON && ck_morphs(ls, &j);
    const uint32_t tb = mor ? nc_be32(ls, j.in + j.a[19]) : 0u;
    {
        const uint32_t prog = nc_be32(ls, j.list + 4u);
        ck_sample* const s = &g_ck_sample[((prog + 0x100u) >> 7) & 63u];
        if (NC_UNLIKELY(__atomic_load_n(&s->prog, __ATOMIC_ACQUIRE) == prog)) {
            const uint64_t was = s->seen; const uint32_t then = s->now;
            s->prog = 0;
            if (rsx_kept_pictures() - then <= 2u) { CK_ADD(CKS_SAMPLE, 1); CK_ADD(CKS_SAMPLE_OLD, was != ck_seen_now(ls, &j)); }
        }
    }
    if (mor) nc_st32(ls, j.in + j.a[19], 0u);                                 /* the key of all its t */
    ck_key(ls, base, &j, &k0, &k1, 0);
    t_ck.mor = 0; t_ck.blind = j.blind;
    t_ck.t0 = t0; t_ck.base = base; t_ck.quads = nq; t_ck.quads_at = nq ? j.in + j.a[43] : 0u;
    nc_call c;
    c.two_sided = 0;                                                          /* ck_list keeps none */
    CK_ADD(CKS_BLIND_JOB, j.blind);
    c.view = t_ck.view = j.in + j.a[14]; c.bmat = t_ck.bmat = j.a[15] ? j.in + j.a[15] : 0;
    { uint32_t n = 1; for (int i = 0; i < 16; i++) n += ls[j.in + j.a[4] + i] != 0;       /* a word pair each, one before them */
      t_ck.room = j.hsize / 4u > 2u * n ? j.hsize / 4u - 2u * n : 0u; }
    if (mor) {                                                                 /* the job runs; its block may become one of the two ends */
        const uint32_t now = rsx_kept_pictures();
        ck_teach(ls, base, &j, k0, k1, 1, now);
        nc_st32(ls, j.in + j.a[19], tb);
        float t; memcpy(&t, &tb, 4);
        CK_ADD(CKS_MORPH_JOB, 1);
        t_ck.ctx = ctx; t_ck.state = CKJ_COUNT;
        if (!(t >= 0.0f && t <= 1.0f)) return 0;
        ck_mor* m = ck_mor_find(k0, k1, 1, now);
        if (m) {
#ifdef CK_TEST
            if (m->ends) g_ck_t[5] = m->e[0].stride;
#endif
            /* (one with matrices of its own: in the second picture, or a part that is in another pose every time would be kept every time) */
            if (ck_mor_want(m, t, now, !g_ck_soon ? CK_AGAIN : j.a[25] ? 1u : 0u)) {
                t_ck.mor = 1; t_ck.mt = t; t_ck.e.k0 = k0; t_ck.e.k1 = k1; t_ck.state = CKJ_MAKE;
                /* past both ends: at once as far as it can go. The job draws all its triangles then or it isn't tried, for it would drop them by where they are at `goal` */
                const float goal = m->ends == 2u && t > m->t[1] ? 1.0f : 0.0f;
                if (g_ck_soon && m->ends == 2u && fabsf(goal - t) > CK_MOR_LEAST && !j.blind && !(nq && g_ck_quads == 2) && nc_mode() == 0 && 9u + (3u * m->e[0].ntri + 255u) / 256u <= t_ck.room && nc_view_load(ls, &c)) {
                    const ck_ent* const e = &m->e[goal > t ? 0 : 1];
                    float lo[3], hi[3]; int all;
                    for (int i = 0; i < 3; i++) { t_ck.lo[i] = e->lo[i]; t_ck.hi[i] = e->hi[i]; const float w = e->hi[i] - e->lo[i]; lo[i] = e->lo[i] - w; hi[i] = e->hi[i] + w; }
                    ck_box(&c, lo, hi, &all);
                    if (all) { uint32_t u; memcpy(&u, &goal, 4); nc_st32(ls, j.in + j.a[19], u); t_ck.ahead = 1; t_ck.t = t; t_ck.mt = goal; }
                }
            }
            ck_unlock(&m->lock);
        }
        return 0;
    }
    if ((ck_bend_test() && ck_bends(&j)) || !ck_find(k0, k1, &t_ck.e)) {
        CK_ADD(CKS_FIRST, 1);
        t_ck.ctx = ctx; t_ck.state = CKJ_COUNT;
        uint64_t* const seen = &g_ck_seen[(uint32_t)(k0 >> 40) & (CK_SEEN - 1u)];
        const uint64_t was = __atomic_load_n(seen, __ATOMIC_RELAXED);
        const uint32_t tag = (uint32_t)k1, now = rsx_kept_pictures();
        const int again = (uint32_t)(was >> 32) == tag && !(ck_bend_test() && ck_bends(&j));
        if (!again) __atomic_store_n(seen, (uint64_t)tag << 32 | now, __ATOMIC_RELAXED);
        /* Nothing to wait for with a part that has no matrices of its own; with some, one more picture: many are in another pose every time */
        const int wait = !g_ck_soon ? CK_AGAIN : j.a[25] ? 1 : 0;
        if (again ? (int32_t)(now - (uint32_t)was) < (wait ? wait : 1) : wait != 0) {      /* new, or another pass of the same picture */
            if (ck_bends(&j)) {
                uint64_t b0, b1; int teach = 0;
                ck_key(ls, base, &j, &b0, &b1, 1);
                CK_ADD(CKS_BENT_JOB, 1);
                if (ck_bend_enter(b0, b1, k0, ls + j.in + j.a[25], j.n25, now, on == CK_COMPARE, &teach)) { t_ck.state = CKJ_MAKE; if (t_ck.bend == 2u && !teach) ck_teach_later(ls, base, &j, 2, now); }
                if (teach) ck_teach(ls, base, &j, b0, b1, 2, now);
            }
            return 0;
        }
        t_ck.e.k0 = k0; t_ck.e.k1 = k1;
        t_ck.state = CKJ_MAKE;
        ck_teach_later(ls, base, &j, 0, now);
        return 0;
    }
#ifdef CK_TEST
    g_ck_t[5] = t_ck.e.stride;
#endif
    ck_teach(ls, base, &j, k0, k1, 0, rsx_kept_pictures());
    int whole;
    int box = j.blind ? NC_BOX_INSIDE : nc_view_load(ls, &c) ? ck_box(&c, t_ck.e.lo, t_ck.e.hi, &whole) : NC_BOX_MIXED;
    if (!j.blind && on == CK_ON && box == NC_BOX_INSIDE && ck_faces_away(&c, &t_ck.e)) { CK_ADD(CKS_AWAY, 1); box = NC_BOX_OFFSCREEN; }
    if (nq && box == NC_BOX_INSIDE) {
        const int q = ck_behind(ls, t_ck.quads_at, &c, t_ck.e.lo, t_ck.e.hi, nq);
        CK_ADD(q == CK_Q_BEHIND ? CKS_Q_BEHIND : q == CK_Q_CLEAR ? CKS_Q_CLEAR : CKS_Q_PART, 1);
        if (q == CK_Q_BEHIND) box = NC_BOX_OFFSCREEN;
        else if (q == CK_Q_PART && g_ck_quads == 2) { CK_ADD(CKS_RECORDS, 1); return 0; }
    }
    if (box == NC_BOX_MIXED || 4u * ck_hole_words(&t_ck.e) > j.hsize) {
        CK_ADD(CKS_CROSS, 1);
        t_ck.ctx = ctx; t_ck.state = CKJ_COUNT;
        if (on == CK_COMPARE) { t_ck.state = CKJ_MAKE; t_ck.check = 1; }
        return 0;
    }
    static SPU_THREAD_LOCAL uint32_t turn;
    if (g_ck_early && g_ck_want > 0) {
        __atomic_fetch_sub(&g_ck_want, 1L, __ATOMIC_RELAXED);
        t_ck.ctx = ctx; t_ck.state = CKJ_COUNT; t_ck.sample = 1; t_ck.t0 = __rdtsc();
        return 0;
    }
    if (on == CK_ON && !g_ck_early && (++turn & (CK_SAMPLE_OF - 1u)) < CK_SAMPLE) {
        t_ck.ctx = ctx; t_ck.state = CKJ_COUNT; t_ck.sample = (turn & (CK_SAMPLE_OF - 1u)) >= 8u; t_ck.t0 = __rdtsc();
        return 0;
    }
    if (on == CK_COMPARE) { CK_ADD(CKS_HIT, 1); t_ck.ctx = ctx; t_ck.state = CKJ_MAKE; t_ck.check = 1; return 0; }
    if (box == NC_BOX_OFFSCREEN) CK_ADD(CKS_NONE, 1);
    else { CK_ADD(CKS_HIT, 1); CK_ADD(CKS_TRIS, t_ck.e.ntri); }
    ck_hole(ctx, base, &j, &t_ck.e, box == NC_BOX_INSIDE ? t_ck.e.ntri : 0u, j.blind ? 1u : nc_rule(&c, 0));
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
    if (t_ck.blind || ((list | pos) & 15u) || !ntri || ntri > CK_MAX_TRIS || !nv || nv > 0x4000u || list + 8u * ntri > SPU_LS_SIZE || pos + 16u * nv > SPU_LS_SIZE) { CK_NO(0); return 0; }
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
    } else {
        memcpy(t_ck.e.lo, a, 12); memcpy(t_ck.e.hi, b, 12);
        t_ck.e.face[3] = 2.0f;
        if (!t_ck.mor && !t_ck.bend) ck_face_make(&t_ck.e, ls, pos, t_ck_list, ntri, a, b);  /* (between two levels the triangles turn as well) */
    }
    t_ck.ntri = ntri; t_ck.nvert = nv;
    t_ck.state = CKJ_LIST;
    if (t_ck.check || nc_mode() != 0 || 9u + (3u * ntri + 255u) / 256u > t_ck.room) return 0;
    nc_call c;
    int whole = 0;
    c.view = t_ck.view; c.bmat = t_ck.bmat;
    if (t_ck.ahead) for (int i = 0; i < 3; i++) { a[i] = fminf(a[i], t_ck.lo[i]); b[i] = fmaxf(b[i], t_ck.hi[i]); }      /* where it is drawn lies between the two */
    if (nc_view_load(ls, &c)) ck_box(&c, a, b, &whole);
    if (!whole) { if (!t_ck.ahead) return 0; CK_ADD(CKS_AHEAD_ODD, 1); }
    if (t_ck.quads && g_ck_quads == 2 && ck_behind(ls, t_ck.quads_at, &c, a, b, t_ck.quads) != CK_Q_CLEAR) return 0;   /* this time as the job leaves it */
    nc_st32(ctx->ls, line + 8u, ntri);
    return 1;
}
/* A part with occluders in its way comes past two such routines, 0xF6C0 (ck_list) and then 0xAB00: one that is worked out at the end of its way must lose nothing at the second either,
 * which goes by where its triangles are there */
static int ck_list_again(spu_context* ctx)
{
    const uint32_t line = ctx->gpr[4]._u32[0] & NC_LSM & ~15u, seven = ctx->gpr[7]._u32[0];
    if ((int32_t)ctx->gpr[9]._u32[0] > 0 || ((int32_t)seven > 0 && (int8_t)ctx->ls[seven & NC_LSM & ~15u] > 0) || nc_be32(ctx->ls, line) != t_ck.ntri) { CK_ADD(CKS_AHEAD_ODD, 1); return 0; }
    nc_st32(ctx->ls, line + 8u, t_ck.ntri);
    return 1;
}
/* The job's own cull is through (list, line: its r3 and r4), and nothing of the part is left: it is behind something, or behind the camera, or turned away. The job would write no
 * draw then, so there would be nothing to keep: it ran in every picture and pass for a part nobody sees (a fifth of the parts in a race's first corner), and the scene didn't know a
 * piece of the part it belongs to and left all of that to the ordinary way. One triangle with no area, three times the same corner, has no pixel, and all goes on as for a part that is seen */
static void ck_list_none(spu_context* ctx, uint32_t list, uint32_t line)
{
    uint8_t* const ls = ctx->ls;
    if (t_ck.state != CKJ_LIST || t_ck.check || nc_be32(ls, line + 8u) || !t_ck.ntri || list + 8u > SPU_LS_SIZE) return;
    const uint16_t v = t_ck_list[0], tri[4] = { v, v, v, 0 };
    memcpy(ls + list, tri, 8);
    nc_st32(ls, line + 8u, 1u);
    CK_ADD(CKS_UNSEEN, 1);
}
/* 0x57D8's first call of op 42: where the vertices go (registers: drawless_key.h) */
static __attribute__((noinline)) void ck_block(spu_context* ctx)
{
    dlk_regs r;
    r.r4 = ctx->gpr[4]._u32[0]; r.r8 = ctx->gpr[8]._u32[0]; r.r9 = ctx->gpr[9]._u32[0]; r.r10 = ctx->gpr[10]._u32[0];
    r.r12 = ctx->gpr[12]._u32[0]; r.r91 = ctx->gpr[91]._u32[0];
    dlk_job j;
    t_ck.state = CKJ_COUNT;
    if (t_ck.blind) t_ck.nvert = nc_be32(ctx->ls, t_ck.base + 0x104u);
    if (ctx->gpr[13]._u32[0] || dlk_block(ctx->ls, &r, &j) != DLK_OK || j.ctx != t_ck.base || r.r12 < t_ck.nvert || !t_ck.nvert) { CK_NO(5); return; }
    t_ck.out = j.out; t_ck.stride = j.stride; t_ck.size = j.size;
    if (t_ck.mor || t_ck.bend == 1u) { t_nv_note.on = 1; t_nv_note.n = 0; }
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
    t_ck.state = CKJ_NONE; t_nv_note.on = 0;
    if ((ctx->gpr[3]._u32[0] & NC_LSM & ~15u) != t_ck.base) { t_ck.ctx = NULL; return; }
    if (t_ck.sample) { CK_ADD(CKS_T_JOB, __rdtsc() - t_ck.t0); CK_ADD(CKS_N_JOB, 1); }
    if (t_ck.ahead && state != CKJ_BLOCK) CK_ADD(CKS_AHEAD_ODD, 1);
    if (state != CKJ_BLOCK || nc_be32(ls, t_ck.base + 0x114u) == nc_be32(ls, t_ck.base + 0x118u) || nc_be32(ls, t_ck.base + 0x1A0u)) { t_ck.ctx = NULL; return; }
    ck_ent* const e = &t_ck.e;
    if (t_ck.blind) {
        /* the triangles as they go out, three numbers each: at ctx+0x11C in the buffer that is written next, which begins at ctx+0xE0. The job's own list at ctx+0x110,
         * {where, end, start}, four numbers a triangle, has to say the same */
        const uint32_t list = nc_be32(ls, t_ck.base + 0x110u) & NC_LSM, from = nc_be32(ls, t_ck.base + 0x118u), n = nc_be32(ls, t_ck.base + 0x114u);
        const uint32_t out = (nc_be32(ls, t_ck.base + 0xE0u) & NC_LSM) + nc_be32(ls, t_ck.base + 0x11Cu);
        if (from || !n || n % 3u || n / 3u > CK_MAX_TRIS || (list & 7u) || list + 8u * (n / 3u) > SPU_LS_SIZE || out > SPU_LS_SIZE || out + 2u * n > SPU_LS_SIZE ||
            (!t_ck_list && !(t_ck_list = (uint16_t*)malloc(6u * CK_MAX_TRIS)))) { CK_NO(0); t_ck.ctx = NULL; return; }
        memcpy(t_ck_list, ls + out, 2u * n);
        uint32_t mx = 0, other = 0;
        for (uint32_t i = 0; i < n; i++) { const uint32_t v = __builtin_bswap16(t_ck_list[i]); if (v > mx) mx = v; }
        for (uint32_t i = 0; i < n / 3u; i++) other |= memcmp(t_ck_list + 3u * i, ls + list + 8u * i, 6) != 0;
        if (other || mx >= t_ck.nvert) { CK_NO(3); t_ck.ctx = NULL; return; }
        t_ck.ntri = n / 3u;
        if (t_ck.check && (e->ntri != t_ck.ntri || memcmp(vm_base + RSX_KEPT_EA + e->iat, t_ck_list, 2u * n))) t_ck.check = 2;
        for (int i = 0; i < 3; i++) { e->lo[i] = -1e6f; e->hi[i] = 1e6f; }
        e->face[3] = 2.0f;
    }
    e->blind = t_ck.blind;
    if (t_ck.check) {
        const uint8_t* kept = vm_base + RSX_KEPT_EA + e->vat;
        const int same = t_ck.check == 1 && e->vlen == t_ck.size && !memcmp(kept, ls + t_ck.out, t_ck.size);
        if (t_ck.bend) { ck_bend_said(e->k0, e->k1, same, rsx_kept_pictures()); if (same) ck_taught(e->k0, e->k1); }
        if (same) CK_ADD(CKS_SAME, 1);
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
    e->vlen = t_ck.size; e->ntri = t_ck.ntri; e->stride = t_ck.stride;
    if (t_ck.bend && !ck_bend_make(ls, e)) { ck_bend_said(e->k0, e->k1, 0, rsx_kept_pictures()); t_ck.ctx = NULL; return; }
    const uint8_t* own = ls + t_ck.out;                                       /* what the job made */
    if (t_ck.ahead) {
        static SPU_THREAD_LOCAL uint8_t* t_own;
        if (t_ck.size > SPU_LS_SIZE - t_ck.out || (!t_own && !(t_own = (uint8_t*)malloc(SPU_LS_SIZE))) || !ck_mor_ahead(e->k0, e->k1, ctx->ls + t_ck.out, t_ck.size, t_ck.stride, t_ck.mt, t_ck.t, t_own, rsx_kept_pictures())) CK_ADD(CKS_AHEAD_ODD, 1);
        else { own = t_own; CK_ADD(CKS_AHEAD, 1); }
    }
    const uint32_t v = t_ck.bend ? 0u : (t_ck.size + 127u) & ~127u;            /* (of a part that is bent every time only the triangles) */
    if (!ck_alloc(0, v + 6u * t_ck.ntri, e->k0, &e->vat, &e->piece, &e->gen)) { t_ck.ctx = NULL; return; }
    e->iat = e->vat + v;
    if (v) memcpy(vm_base + RSX_KEPT_EA + e->vat, own, t_ck.size);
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
    if (t_ck.mor) {
        ck_attr at[16]; uint32_t n = 0;
        for (; n < t_nv_note.n && n < 16u; n++) { at[n].off = t_nv_note.a[n].dst - t_ck.out; at[n].kind = t_nv_note.a[n].kind; at[n].n = t_nv_note.a[n].comps; if (at[n].off >= t_ck.stride) { n = 0; break; } }
        ck_mor_put(e->k0, e->k1, e, t_ck.mt, at, n, e->used);
    } else if (t_ck.bend) ck_bend_put(e, e->used);
    else { ck_put(e); ck_taught(e->k0, e->k1); }
    CK_ADD(CKS_MADE, 1); CK_ADD(CKS_BYTES, e->vlen + 6u * e->ntri);
}
