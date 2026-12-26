/* native_skept.h -- kept draws from inside the model program (libs/video/rsx_scene.h of the runtime): included by the code
 * sgen_gen.py writes, which hands it the program's own procedures (SKC_...) and the places of its tables (SKEPT_...).
 *
 * The program goes through a model part by part. For each it finds out whether it is seen, at which level of detail and with
 * which shaders, and then writes state, textures, arrays, constants and index batches: every picture the same but for the
 * constants. Here, once a part has passed every test and nothing of it is written yet (SKEPT_part), all that decides its commands
 * is made into a key, and the renderer is asked:
 *   KEPT    it has them: one short command with the values of this picture, and the program goes on behind the part;
 *   RECORD  the part's ordinary commands between RECORD and END, whole: the program forgets first what it has set already;
 *   NO      as ever.
 * The values are the constants of the part's shader pair, made by the program's own code (skept_rows). They depend on the shader
 * pair, the pass and the model's matrix, never on the part: made once, they serve every part of the job that has them
 * (skept_values), and a DRAW with those of the DRAW before it says so instead of sending them. Those that stand in the material and
 * never change are no values: they are in the commands that were recorded, and their contents in the key.
 *
 * Whole models (skept_model). Which parts a model has in a kind of pass is written in its script, and for nearly all of the track
 * it is always the same list. The list is learned by watching the program go through the model; once the key of every part that is
 * in the picture is known, the program does not look at the model any more: here the parts' boxes are tested, as the program tests
 * them, and the DRAWs written. What the keys were made from (records of parts, materials and textures) is compared every time: the
 * game exchanges textures while it runs. The test of the whole model and its mark "was in the picture" (the scenery loader reads it) stand in
 * front of this and stay. Every 128th time the program goes through the model all the same and the list is compared with what it does.
 * A script can ask its instance for a value and choose by it (a car: which light, which wing); the answers are in the list's name, so there is a list for
 * each combination that occurs. Models whose script moves something never get a list.
 *
 * One command for a whole model (rsx_scene_model.h; skept_whole). Once every part of a list has a key, also those that are not in
 * the picture (the program is led past their box and records them hidden), the renderer gets the list, and from then on MODEL
 * with the values that are the object's own. What belongs to the pass stands in front once a job (PASS): room for all rows is
 * taken with the first model, and each is filled in when a model needs it. For a model that stands where the track stands even
 * its matrices are the pass's.
 *
 * Cars. A part of a car has no vertices of its own in the commands: the program leaves a place for each of its pieces, which the car job
 * fills, or native_carkeep.h with a finished draw from kept memory (rsx_kept.h). The latter can be kept like any other: skept_car asks for the
 * number of the pose each piece is in now, and those are in the key. What is recorded has to come from there (RSX_SCENE_KEPT_ONLY). A part that
 * touches the near or far plane goes the ordinary way (the port clamps depth: a whole draw would show what lies before the near plane).
 *   Between two levels of detail a part's vertices slide from one shape to the next, all the way from one level's distance to the other's: a new
 * draw in every picture. Here they do so in the last stretch only (skept_slide, GT5_CAR_SLIDE percent, 15): before that the finer shape stands
 * still. The mesh is the same either way. All kinds of pass get the same.
 *
 * Parts of other kinds go the ordinary way, and the line says how many: those mixed from two materials, those that only write depth.
 *
 * Switches: GT5_SCENE_JOB (default 1): 0 off; 2 whole models as a row of parts; 3 part by part. GT5_CAR_SLIDE (15): 100 as the game.
 * Log, every 10 s with the program's own line: "[scene-job] <image>: N parts: N kept, N recorded, N as before (...)". */
#ifndef NATIVE_SKEPT_H
#define NATIVE_SKEPT_H
#if __has_include("../../libs/video/rsx_scene.h") && !defined(SKEPT_OFF)
#include "../../libs/video/rsx_scene.h"
#if __has_include("../../libs/video/rsx_scene_model.h")
#include "../../libs/video/rsx_scene_model.h"
#define SKEPT_WHOLE 1
#else
#define SKEPT_WHOLE 0
#endif
#if defined(RSX_SCENE_KEPT_ONLY) && __has_include("../../libs/video/rsx_kept.h")
#include "../../libs/video/rsx_kept.h"
#define SKEPT_CAR 1
#define SKEPT_CAR_ONLY RSX_SCENE_KEPT_ONLY
#ifdef RSX_SCENE_LOOK
#define SKEPT_LOOK RSX_SCENE_LOOK
#else
#define SKEPT_LOOK 0u
#endif
#define SKEPT_CAR_ON() (__atomic_load_n(&g_rsx_kept_number, __ATOMIC_RELAXED) != NULL)
#ifdef RSX_SCENE_PIECES
#define SKEPT_PIECES(n) ((n) << RSX_SCENE_PIECES << 8)
#else
#define SKEPT_PIECES(n) ((void)(n), 0u)
#endif
#else
#define SKEPT_PIECES(n) ((void)(n), 0u)
#define SKEPT_CAR 0
#define SKEPT_CAR_ONLY 0u
#define SKEPT_LOOK 0u
#define SKEPT_CAR_ON() 0
#endif
extern uint8_t* vm_base;
extern uint32_t rsx_kept_pictures(void);

/* STATE: what the program believes is set */
#define SK_ST_PASS   0x18u            /* two words that go with a pass (0x18, 0x20), and */
#define SK_ST_FLAGS  0x30u            /* a third */
#define SK_ST_BITS   0x40u            /* two bytes of bits; from 2.01 on all but the first two lie one place lower. Of the first byte 7, 6: where patches of pixel programs go; */
#if SKEPT_FLAGS == 0xFF010000u
#define SK_B_TWO     5u               /* 0x142C */
#define SK_B_ASIDE   0x18u            /* a matrix is put aside; variables made from it are out of date */
#define SK_B_FOLLOW  0x0200u          /* (of both bytes) the matrices are followed */
#define SK_B_DEPTH   0x0100u          /* the program for depth alone is set (a part with a shader pair clears it, behind SKEPT_part), */
#define SK_B_CULL    0x0080u          /* and which side it leaves out: 0x183C as that program had it written last */
#else
#define SK_B_TWO     4u
#define SK_B_ASIDE   0x0Cu
#define SK_B_FOLLOW  0x0100u
#define SK_B_DEPTH   0x0080u
#define SK_B_CULL    0x0040u
#endif
#define SK_ST_SHADER 0x48u            /* the shader pair whose constants are set */
#define SK_ST_MAT    0x4Cu
#define SK_ST_ARRAYS 0x50u
#define SK_ST_FP     0x54u
#define SK_ST_VP     0x58u
#define SK_ST_FORMAT 0x5Cu
#define SK_ST_PATCH  0x60u
#define SK_ST_ASIDE  0x70u            /* the matrix a script has put aside (46) */
#define SK_ST_TEX    0xF0u            /* 16 entries of 12 bytes */
/* CMD: the command writer {begin, end, current, what to call when it is full, what is still to be written} */
#define SK_CM_DIRTY  0x10u           /* bit 0: matrices (every load sets it) */
#define SK_CM_PROGS  0x85Cu           /* vertex program, pixel program, the one patched last, patched since */
#define SK_CM_MODE   0x1A40u          /* which matrix is worked on; behind it four entries of 16 bytes: {the matrix, the next free place, ..} */
#define SK_CM_MOVED  0x1A88u          /* per matrix: loaded since it was last written; those made from others: out of date */
#define SK_CM_TRACK  0x1B00u          /* the matrices a vertex program follows: {to write (8), in use (4), which (32), last written (32)} */
#define SK_CM_VIEW   0x1480u          /* the view alone: matrix 0 of what stands where the track stands */
#define SK_CM_CULL   0x564u           /* which side is left out, which one is the front: set by a pass or a model's script, never by a part */
#define SK_CM_EA     0x1BF4u          /* where in main memory the buffer that is being filled goes */
#define SK_CM_BUF    0x2E00u          /* its two buffers of 2 KB: one is filled, the other has been sent */
#define SK_MARK      1u               /* in SK_ST_SHADER: no shader pair, and nothing has been forgotten since */
#define SK_DEPTH     2u               /* in place of a shader pair: the program for depth alone (a shadow map's solid parts). Its first four constants are matrix 4, it has no others */

enum { SKN_ASKED, SKN_KEPT, SKN_SAME, SKN_RECORD, SKN_NO, SKN_NEW, SKN_PIECES, SKN_DEPTH, SKN_MIXED, SKN_COPY, SKN_BARE, SKN_ROWS, SKN_FULL,
       SKN_MODELS, SKN_WHOLE, SKN_EMPTY, SKN_LISTED, SKN_LEARNED, SKN_ODD, SKN_ONE, SKN_PASS, SKN_HIDDEN, SKN_PUT, SKN_CAR, SKN_PLANE, SKN_TAUGHT, SKN_INONE, SKN_UNSEEN, SKN_REST, SKN_LEFT, SKN_OLD,
       SKN_LOOSE, SKN_N };
static long long skept_n[SKN_N];
static int skept_mode = -1;
typedef struct { uint8_t b[20]; } skept_row;      /* as it stands in the command: where to, four words */
/* The constants of one shader pair under one matrix in one pass. */
enum { SKV_OK, SKV_UNSEEN, SKV_BARE, SKV_FULL };  /* UNSEEN: this pass has no shader for it, nothing is drawn */
typedef struct {
    uint64_t env, vhash;                          /* env: everything they were made from beside the next five (skept_env) */
    uint32_t shader, pose, e1, z1, w120, serial;
    uint32_t bit, vp;                             /* the 0x142C word its vertex program wants (skept_vp_bit); where that program lies */
    uint32_t inpass;                              /* all of it stands in this PASS (sk.pass_no) */
    int what, n;
    skept_row row[RSX_SCENE_MAX_ROWS];
    uint32_t lab[RSX_SCENE_MAX_ROWS];             /* what each is (skept_label) */
} skept_vals;
#define SK_VALS 64u
/* A part of a model's list. */
enum { SKP_NEW, SKP_KNOWN, SKP_NEVER, SKP_PLAIN };/* NEW: no key yet; NEVER: not drawn in this kind of pass; PLAIN: not one of those that are kept */
typedef struct {
    uint64_t key, vhash, data;                    /* data: skm_data, what the key was made from beside the values and the pass */
    uint32_t mat, d1, n1, tex[16];                /* where that stands: material, state, .., textures (0 none) */
    uint32_t ea, shader, e1, corners, cone;       /* corners: its box, 0 none; cone: not drawn when looked at from within it */
    uint8_t state, moved;                         /* moved: how often it came with another key */
    uint8_t car, taught; uint64_t cars;           /* car: made by the car job; cars: skept_car's; taught: how often it was written unseen, for the car job to
                                                   * make it once */
    float box[6];                                 /* of a car's part: its pieces' */
    uint32_t loose;                               /* it came with another key again (a pose, a stage): not in a model before this picture. 0: it may be */
    uint8_t ctx;                                  /* under which matrix it is drawn (skm_plan) */
    uint8_t seen;                                 /* it was in the picture while no model had it: none goes across its place in the order */
    uint8_t due;                                  /* the renderer refuses a model it is in: maybe because this part has to be recorded again, which happens
                                                   * by itself only to one that is in the picture */
} skm_part;
#define SKM_PARTS 256u
/* A script that moves matrices (a whole car: body, wing, four wheels), as it runs with these answers of its instance: its steps in order, done again
 * with the program's own procedures in every picture. Each part stands under one of a few pairs {matrix, rest}: matrix 0 is the one the model came
 * with, two steps that make the same out of the same make the same one; rest counts what else a wheel sets (another matrix, a variable). */
enum { SKO_PART, SKO_PUSH, SKO_POP, SKO_SAVE, SKO_BACK, SKO_BONE, SKO_VAR, SKO_VARS };      /* VARS: one that writes variables, too */
#define SKM_CTX 32u
#define SKM_STEPS 512u
typedef struct { uint8_t op, ctx; int16_t arg; uint16_t e1; } skm_step;
typedef struct { uint32_t n, parts, n_ctx, n_mat; struct { uint8_t mat, rest; } ctx[SKM_CTX]; skm_step s[]; } skm_plan;
/* A list in the renderer's form: one model, or several where parts stand between that can't be in one, or where the rows are too many; its shader
 * pairs under each matrix, and for each of their values which row of the pass or the object it is. */
#define SKM_SEGS 16u
#define SKG_OWN 120u                               /* rows of the object's in one command: it has to go into one of the program's buffers */
typedef struct { uint64_t key; uint32_t first, end, n, n_own, last, refused; } skm_seg;      /* first, end: its first and its last part in the list; last: that one's
                                                                                      * pair; refused: since which picture the renderer has refused it, 0: it hasn't */
typedef struct {
    uint32_t ver, vver, gen, until, n, n_pass, n_seg, n_clip;      /* until: from this picture on a part may be in it that is left out */
    uint64_t data; uint32_t n_at; struct { uint32_t ea, n; }* at;  /* all that its parts' keys were made from, each stretch once */
    skm_seg seg[SKM_SEGS];
    struct { uint8_t seg, ctx; uint16_t row; } clip[SKM_SEGS + SKM_CTX];                 /* the first row of the matrix its boxes are tested with */
    uint8_t of[SKM_PARTS];                        /* which of them a part is in; 0xFF: none */
    uint8_t in[SKM_PARTS], pair[SKM_PARTS];       /* ... at which place there, and its pair in c */
    struct { uint64_t vhash; uint32_t shader, e1, n; uint8_t seg, ctx; uint16_t from[RSX_SCENE_MAX_ROWS]; } c[];
} skm_one;
typedef struct {
    uint64_t id; uint32_t n, used, turn, off, z1, w120;
    uint32_t vain;                                /* how often in a row it couldn't be used, for a part that is never kept */
    uint32_t gen, wait, lacks;                    /* gen: goes up when a part's key changes; wait: no list for the renderer before this picture;
                                                   * lacks: there are parts without a key */
    uint32_t cost, rest, old;                     /* is it worth it (skm_dear)? old: it is off because it isn't; rest: for how many pictures */
    skm_one* one[2];                              /* [1]: standing where the track stands. Both change under skm_lock only */
    uint32_t gone;                                /* taken out of the table: another job may still be at it, but one[] stays empty (skm_lock) */
    skm_plan* plan;                               /* its script moves matrices */
    skm_part p[];
} skm_list;
#define SKG_ROWS 120u                              /* of a pass: PASS has to go into one of the program's buffers */
/* What a list's models are sent with, found before the first of them is written. */
typedef struct {
    uint8_t own[SKM_SEGS][SKG_OWN][16], have[SKM_SEGS][SKG_OWN];
    uint32_t number[SKM_SEGS], bit[2u * SK_VALS];                  /* bit: of each pair (skept_vals) */
    uint32_t hide[SKM_SEGS][SKM_PARTS / 32u], shown[SKM_SEGS], end[SKM_SEGS];      /* a bit for each part that isn't to be seen; how many are; the last of them in the list */
    struct { uint32_t to; uint8_t v[16]; } fill[SKG_ROWS];         /* rows the pass lacks */
    uint8_t at[SKG_ROWS];                                          /* where in fill a row is, + 1 */
    uint32_t nf; int again, other, passed;                         /* again: PASS has to be written (once more); other: with other values */
    uint64_t envp;
} skm_stage;
static __thread struct {
    uint32_t off;                                 /* where the commands end behind the last kept draw (skept_off) */
    int on, rec, mute, still;                     /* still: no matrix loaded since the kept part before, if DIRTY's bit 0 says so too */
    uint64_t key;                                 /* of the recording that is open */
    uint64_t env, thash;                     /* thash: textures that come with the values */
    uint32_t envpose, serial, last;               /* last: whose values the DRAW before had */
    skept_vals *vt, *v;                           /* v: being made */
    skm_list* cur;                                /* the model's list, which is compared with what the program does; NULL: none */
    skm_part *lt, *learn, *pp;                         /* a list being made; pp: the part the program is at */
    uint32_t msp, ci, ln, z1, w120;
    uint64_t id;
    int view, box, odd, given;                    /* view: mvp and eye are made; box: what the list's test says of this part; odd: the list and
                                                   * the program disagree; given: answers already here (RECORD) */
    uint64_t gk[8];
    float mvp[4][4], eye[4];
    uint32_t vm[16], level, head;                 /* vm: the matrix they are from; level: the model's level of detail, a float; head: its record in local store */
    uint32_t mat[32][16], mats;                   /* the matrices of its plan as the program had them; mats: which were there. 0: the one it came with */
    skm_plan *plan, *pl; uint32_t ps;             /* plan: room for one being made; pl: the one of this model, NULL: its script moves nothing; ps: where in it the program is */
    skm_stage* stage; skm_one* run; uint32_t runs, bad; int skip;  /* run: the program walks between the models of this one; runs: which are sent; bad: which can't be used now,
                                                   * their parts go one by one; skip: the part is in one */
    uint32_t moved[2];                            /* SK_CM_MOVED's bits of all steps of a plan */
    uint32_t c[SKN_N];
    uint8_t at[512];
    struct { uint32_t at, lab; } lb[80];          /* while constants are made: from where on in the buffer they are which */
    uint32_t nlb, buf; int pixel;                 /* pixel: the pixel program's kinds have begun */
    int old;                                      /* this model is the program's own for now (skm_dear) */
    uint64_t envs, envp;                          /* envs: env without any matrix; envp: without the model's */
    int force;                                    /* this part isn't in the picture, but the list lacks its key */
    uint32_t pass_no, clip_no;                    /* which PASS it is (counts up), and in which one the track's box matrix stands */
    uint64_t clip_env;                            /* ... and for which view: the sky has another one than the track, in the same job */
    uint32_t pass_n, pass_ls, pass_buf, pass_ea;  /* PASS as it stands in the commands: rows, where; 0: none in this job */
    uint32_t pass[SKG_ROWS][4]; uint64_t passe[SKG_ROWS];          /* its rows as they stand there; the env they are from, 0: not filled in */
    uint8_t which[32];                            /* the matrices the vertex program follows, as it was read last */
} sk;
#ifndef SKEPT_AT_ONCE
#define SKEPT_AT_ONCE 0              /* (a test: what is seen the first time is recorded at once) */
#endif
#ifndef SKEPT_ODD
#define SKEPT_ODD(w) ((void)0)       /* (the test says which command it was) */
#endif
#ifndef SKEPT_WHY_TOO
#define SKEPT_WHY_TOO(n) ((void)0)
#endif
#ifndef SKEPT_PATCHED
#define SKEPT_PATCHED(ea, v, n) ((void)0)    /* (the test notes what is written behind the program's back) */
#endif
#ifndef SKEPT_SAME
#define SKEPT_SAME(v) ((void)0)      /* (the test: are these values what would be made now?) */
#endif
#ifndef SKEPT_NAMED
#define SKEPT_NAMED(l, kind) ((void)0)       /* (the test: this label is that kind) */
#endif
#ifndef SKEPT_LACKS
#define SKEPT_LACKS(shader) 0      /* (the test: a recording holds only what the game read; is something of this part missing there?) */
#endif
#ifndef SKEPT_MADE
#define SKEPT_MADE(v) ((void)0)      /* (the test: are its matrix rows what their numbers say?) */
#endif
#ifndef SKEPT_SCRIPT
#define SKEPT_SCRIPT(rec, pose, kind) ((void)0)       /* (the test's look at a script that gets no list) */
#endif
#ifndef SKEPT_CARS
#define SKEPT_CARS() ((void)0)       /* (the test's look at a car's part) */
#endif
#ifndef SKEPT_THIN
#define SKEPT_THIN(kind, q0, car) ((void)0)       /* (the test's look at a part that only writes depth) */
#endif
#ifndef SKEPT_PATIENCE
#define SKEPT_PATIENCE 60u           /* so often a car waits for parts nobody has seen yet; then it goes without them, and is made anew later */
#endif
#ifndef SKEPT_FORGOT
#define SKEPT_FORGOT() ((void)0)     /* (the test: no texture is believed to be set) */
#endif
#ifndef SKEPT_SEE
#define SKEPT_SEE() ((void)0)        /* (the test's look at a part whose key is made) */
#endif
#define SKEPT_WHY(n) do { sk.c[n]++; SKEPT_WHY_TOO(n); } while (0)
#define SK_SEEN (1u << 15)
static uint32_t skept_seen[SK_SEEN];              /* keys of the last pictures: a part has to come twice before it is recorded */

#define SKL(a) SGL4(SGC((a) & 0x3FFFFu))
#define SKS(a, w) SGS4(SGC((a) & 0x3FFFFu), (w))
#define SKM(ea) (vm_base + (uint32_t)(ea))

SG_FN uint64_t sk_mix(uint64_t h, uint64_t w) { const unsigned __int128 m = (unsigned __int128)(h ^ w) * 0x9E3779B97F4A7C15ull; return (uint64_t)m ^ (uint64_t)(m >> 64); }
SG_FN uint64_t sk_hash(uint64_t h, const uint8_t* p, uint32_t n)
{
    uint64_t w;
    for (; n >= 8; n -= 8, p += 8) { memcpy(&w, p, 8); h = sk_mix(h + 0x2545F4914F6CDD1Dull, w); }
    if (n) { w = 0; memcpy(&w, p, n); h = sk_mix(h + 0x2545F4914F6CDD1Dull, w ^ (uint64_t)n << 56); }
    return h;
}

/* Is the 0x142C word of this vertex program 1? (what the program does behind loading it) */
SG_FN uint32_t skept_vp_bit(spu_context* ctx, uint32_t sp, uint32_t vprog)
{
    uint32_t r[16]; r[1] = sp; r[3] = SGL4(SKM(vprog));
    return (SKC_vpinfo(r) & 0xCu) != 0;
}

#define SK_BITS_NOW(st, two) SGS2(SGC((st) + SK_ST_BITS), (SGL2(SGC((st) + SK_ST_BITS)) & ~(SK_B_FOLLOW | SK_B_DEPTH | 0x100u << SK_B_TWO)) | (two) << (8u + SK_B_TWO))
/* The program knows nothing any more of what is set, but for the pass's own. bit: what it believes of 0x142C */
static void skept_forget(spu_context* ctx, uint32_t sp, uint32_t bit)
{
    const uint32_t st = SKEPT_STATE, cm = SKEPT_CMD;
    uint32_t r[16]; r[1] = sp;
    SK_BITS_NOW(st, bit);
    memset(SGC(st + SK_ST_SHADER), 0, 5 * 4);
    SKS(st + SK_ST_FORMAT, ~SKL(SKEPT_FORMAT));
    memset(SGC(st + SK_ST_TEX), 0xFF, 16 * 12);
    SKC_arrays(r);
    memset(SGC(cm + SK_CM_PROGS), 0, 16);
    memset(SGC(cm + SK_CM_TRACK), 0, 12);
    memset(SGC(cm + SK_CM_TRACK + 0x2B), 0xFF, 32);
    SKS(cm + SK_CM_DIRTY, SKL(cm + SK_CM_DIRTY) | 9u);
}

/* Room for so many words in the program's own way; NULL: there is none. */
SG_FN uint8_t* skept_room(spu_context* ctx, uint32_t sp, uint32_t words)
{
    const uint32_t cm = SKEPT_CMD;
    if (SG_RARE(SKL(cm + 8) + words * 4u > SKL(cm + 4))) {
        uint32_t r[16]; memset(r, 0, sizeof r);
        r[1] = sp; r[3] = cm; r[4] = words;
        if (SKC_room(r) & 0xFFu) return NULL;
    }
    const uint32_t at = SKL(cm + 8);
    SKS(cm + 8, at + words * 4u);
    return SGC(at & 0x3FFFFu);
}

/* Which constant comes next (the program says so while it makes them). 0: one that stands in the material; else a number for what it is:
 * its entry in the shader's list names a kind (a matrix, the camera's place, a light ...), 0xFFFF: a formula of the shader's own.
 * The order is: the vertex program's from the material, those by kind, then the same for the pixel program. Some kinds (the sky's
 * colours) use the procedure that writes the material's: once the pixel program's kinds have begun, nothing is from the material. */
#define SK_LAB_MATRIX 0xFFFFFFFFu                  /* written at the end, four rows a matrix: the list of matrices says which */
#define SK_LAB_OWN    0x20000000u                  /* made from the model's matrix */
#define SK_LAB_TRACK  0x80000000u                  /* ... of a model that stands where the track stands: the pass's */
#define SK_LAB_ONE(l) ((l) >> 28 == 1u)            /* this one car's: paint, dirt, lamps (skept_one), wherever it stands */
/* The kinds that are made from the model's matrix (the program's table of them, 0x26800 in 1.00, names what makes each). */
SG_FN int skept_own_kind(uint32_t k)
{
    return k == 0x13 || k == 0x15 || k == 0x1A || k == 0x1C || k == 0x1E || k == 0x20 || k == 0x23 || k == 0x26 || k == 0x41 || k == 0x4B || (k >= 0x61 && k <= 0x66) || k == 0x75 || k == 0x7C || k == 0x96;
}
static __attribute__((noinline)) void skept_label(spu_context* ctx, uint32_t entry, int pixel)
{
    uint32_t l = 0;
    if (!entry && sk.pixel) return;
    sk.pixel |= pixel;
    if (entry) {
        const uint32_t w1 = SGL4(SGA(entry, 4)), w2 = SGL4(SGA(entry, 8)), w3 = SGL4(SGA(entry, 12));
        uint64_t h = sk_mix(sk_mix((uint64_t)w2 << 32 | w3, 0x4B494E44ull), w1 >> 16);     /* (sk_mix begins with a ^ b: two small numbers may cancel out, as kind 0x77 with 3 and kind 0x70 with 4) */
        if ((w3 & 0xFFFFu) == 0xFFFFu) h = sk_mix(sk_mix(h, (uint64_t)sk.v->shader << 32 | w1), sk_mix((uint64_t)sk.v->z1 << 32 | sk.v->e1, sk.v->w120));
        l = (uint32_t)(h >> 32) & 0x0FFFFF00u; if (!l) l = 0x100u;
        if (skept_own_kind(w3 & 0xFFFFu)) l |= SK_LAB_OWN;
        SKEPT_NAMED(l, w3 & 0xFFFFu);
    }
    if (sk.nlb < 80u) { sk.lb[sk.nlb].at = SKL(SKEPT_CMD + 8) - sk.buf; sk.lb[sk.nlb++].lab = l; }
}
/* One constant into the rows; a later one for the same place takes the earlier one's. */
SG_FN int skept_row_put(uint32_t to, const uint8_t* v, int swap, uint32_t lab)
{
    skept_vals* const v_ = sk.v;
    int k;
    if (to < 512u) { k = sk.at[to]; if (k == 0xFF) { if (v_->n >= (int)RSX_SCENE_MAX_ROWS) return 0; sk.at[to] = (uint8_t)(k = v_->n++); } }
    else {
        for (k = 0; k < v_->n; k++) if (SGL4(v_->row[k].b) == to) break;
        if (k == v_->n) { if (v_->n >= (int)RSX_SCENE_MAX_ROWS) return 0; v_->n++; }
    }
    SGS4(v_->row[k].b, to); v_->lab[k] = lab;
    if (!swap) memcpy(v_->row[k].b + 4, v, 16);
    else for (int i = 0; i < 4; i++) { const uint32_t w = SGL4(v + 4 * i); SGS4(v_->row[k].b + 4 + 4 * i, w << 16 | w >> 16); }
    return 1;
}
/* Constants a shader has from the material, but the material from one instance of the model: a car's paint and dirt, its lamps, a flickering
 * sign. The shader's entry names them (+32 how many, +28 pairs {which constant, which value of the instance}). For a model there are several of
 * the program loads the instance's values and writes them. For one that there is once only (bit 2 of the halfword in front of its flags, every car) the main
 * thread puts them into the material's own table and into the pixel program in memory, and the program here writes nothing: a
 * brake light in a kept draw stayed as it was when it was recorded. So each of their places is a value of the draw, from the table
 * the program has loaded just now, which holds them either way. What else stands in that table belongs to the key. */
static int skept_one(spu_context* ctx, uint32_t h1, uint32_t v1, uint32_t table)
{
    const uint32_t n = SGL2(SGC(h1 + 32)), cnt = SGL2(SGC(h1 + 10));
    if (!table || cnt > 256u) return !n;
    if (!n) { sk.thash = sk_hash(sk.thash, SGC(table), 16u * cnt); return 1; }      /* (one the list doesn't name can be written like that, too: another key then) */
    const uint8_t* const l = SKM(SGL4(SGC(h1 + 28)));
    const uint8_t *const vl = SKM(SGL4(SGA(v1, 4))), *const fl = SKM(SGL4(SGA(v1, 8))), *const mc = SKM(SGL4(SKM(SGL4(SGA(v1, 16)))));
    const uint32_t nv = SGL2(SGA(v1, 0)), nf = SGL2(SGA(v1, 2)), nq = SGL4(mc + 20);      /* mc: the pixel program's head: how many constants, from +24 on where the list of each one's places begins */
    uint8_t mine[32] = { 0 };
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t c = SGL2(l + 4 * i);
        if (c >= cnt) return 0;
        mine[c >> 3] |= (uint8_t)(1u << (c & 7u));
        const uint8_t* const val = SGC(table + 16u * c);
        const uint32_t lab = 0x10000000u | ((uint32_t)(sk_mix((uint64_t)sk.v->shader << 32 | c, 0x4F4E45ull) >> 32) & 0x0FFFFC00u);
        for (uint32_t e = 0; e < nv; e++) {
            const uint32_t from = SGL2(vl + 8 * e), many = SGL2(vl + 8 * e + 4);
            if (c - from < many && !skept_row_put(SGL2(vl + 8 * e + 2) + c - from, val, 0, lab | 0x200u | e)) return 0;
        }
        for (uint32_t e = 0, at = 0; e < nf; e++) {
            const uint32_t from = SGL2(fl + 8 * e), many = SGL2(fl + 8 * e + 4), q = SGL2(fl + 8 * e + 2) + c - from;
            if (c - from >= many || q >= nq) continue;
            const uint8_t* const w = mc + SGL4(mc + 24 + 4 * q);
            for (uint32_t k = 0, z = SGL2(w); k < z; k++) if (!skept_row_put(RSX_SCENE_PIXEL_AT(16u * SGL2(w + 2 + 2 * k)), val, 0, lab | (at++ & 0x1FFu))) return 0;
        }
    }
    for (uint32_t c = 0; c < cnt; c++) if (!(mine[c >> 3] >> (c & 7u) & 1u)) sk.thash = sk_hash(sk.thash, SGC(table + 16u * c), 16);
    return 1;
}
static int skept_parse(spu_context* ctx, const uint8_t* p, const uint8_t* e, uint32_t h1, uint32_t v1, uint32_t table)
{
    const uint8_t* const p0 = p;
    uint32_t byte = ~0u, l = 0, k = 0;            /* l: the label; k: how many rows of it there were */
    sk.v->n = 0; sk.thash = 0; memset(sk.at, 0xFF, sizeof sk.at);
    for (uint32_t i = 0; p < e; ) {
        const uint32_t w = SGL4(p), n = w >> 18 & 0x7FFu, m = w & 0xFFFFu;
        const uint8_t* const d = p + 4;
        for (; i < sk.nlb && sk.lb[i].at <= (uint32_t)(p - p0); i++) { l = sk.lb[i].lab; k = 0; }
        p = d + 4u * n;
        if (w >> 29 || (w & 3u) || p > e) { SKEPT_ODD(w); return 0; }
        if (!n) continue;                         /* (nothing: words are filled up with it) */
        if (m == 0x1EFCu) {
            const uint32_t id = SGL4(d);
            if ((n & 3u) != 1u || id + (n >> 2) > 512u) { SKEPT_ODD(w); return 0; }
            for (uint32_t j = 0; j < n >> 2; j++, k++) {
                const uint32_t reg = id + j, lab = !l ? 0u : l != SK_LAB_MATRIX ? l + k : reg < 128u ? 0x40000000u | (uint32_t)sk.which[reg >> 2] << 2 | (reg & 3u) : 0x7F000000u | reg;
                if (!skept_row_put(reg, d + 4 + 16 * j, 0, lab)) return 0;
            }
        } else if (m == 0xA304u) {
            const uint32_t at = SGL4(d);
            byte = (at >> 16) * 4096u + (at & 0xFFFFu) * 4u;
        } else if (m == 0xA400u) {
            if (n != 4u || byte == ~0u || !skept_row_put(RSX_SCENE_PIXEL_AT(byte), d, 1, l ? l + k++ : 0u)) { SKEPT_ODD(w); return 0; }
            byte = ~0u;
        } else if ((m >= 0x1A00u && m < 0x1C00u) || (m >= 0x1840u && m < 0x1880u)) {      /* a texture: not a value but another part */
            sk.thash = sk_hash(sk.thash, p - 4u * n - 4, 4u * n + 4u);
        } else if (m != 0x6184u && m != 0x630Cu && m != 0x6300u) { SKEPT_ODD(w); return 0; }      /* (where patches go: the pixel program's address) */
    }
    if (v1 && !skept_one(ctx, h1, v1, table)) return 0;
    /* what stands in the material goes: its contents belong to the key */
    skept_vals* const v = sk.v;
    int n = 0;
    for (int i = 0; i < v->n; i++) {
        if (!v->lab[i]) { sk.thash = sk_hash(sk.thash, v->row[i].b, 20); continue; }
        if (n != i) { v->row[n] = v->row[i]; v->lab[n] = v->lab[i]; }
        n++;
    }
    v->n = n;
    return 1;
}

/* All constants of the shader pair v1 (LS), made by the program itself: it writes them into the buffer that is not in use, with
 * nothing believed to be set and loading of programs left out, and everything it changed is put back. r: SKC_consts' registers.
 * v1 0: those of the program for depth alone (SK_DEPTH). */
static __attribute__((noinline)) int skept_rows(spu_context* ctx, uint32_t* r, uint32_t v1, uint32_t copy, uint32_t h1, uint32_t table)
{
    const uint32_t st = SKEPT_STATE, cm = SKEPT_CMD, tr = cm + SK_CM_TRACK;
    uint8_t s0[0x28], s1[20], s2[16], s3[0x60], s4[16], s5[16 * 12];
    const uint32_t pprog = v1 ? SGL4(SGA(v1, 16)) : 0u;
    uint32_t patched = ~0u, was = 0;
    if (pprog) {                                  /* values already in the program's memory count as not written yet */
        const uint32_t rel = copy ? 0u : SGL4(SKM(pprog + 28));
        patched = (copy ? copy + 4u : rel ? rel + SKL(SKEPT_RELOC) : 0u) + 4u;
        was = SGL4(SGA(patched, 0));
        SGS4(SGA(patched, 0), SKL(SKEPT_TIME) + 0x80000000u);
    }
    memcpy(s0, SGC(st + SK_ST_BITS), sizeof s0); memcpy(s1, SGC(cm), sizeof s1); memcpy(s2, SGC(cm + SK_CM_PROGS), sizeof s2);
    memcpy(s3, SGC(tr), sizeof s3); memcpy(s4, SGC(cm + SK_CM_MOVED), sizeof s4);
    memcpy(s5, SGC(st + SK_ST_TEX), sizeof s5); memset(SGC(st + SK_ST_TEX), 0xFF, sizeof s5);      /* (a value can be a texture) */
    const uint32_t buf = cm + SK_CM_BUF + (SKL(cm) == cm + SK_CM_BUF ? 0x800u : 0u);
    SKS(cm, buf); SKS(cm + 4, buf + 0x7FCu); SKS(cm + 8, buf); SKS(cm + 12, 0);
    SGS1(SGC(st + SK_ST_BITS), SGL1(SGC(st + SK_ST_BITS)) & 0x3Fu);
    memset(SGC(st + SK_ST_FP), 0, 8); SKS(st + SK_ST_PATCH, 0);
    memset(SGC(cm + SK_CM_PROGS), 0, 16);
    memset(SGC(tr), 0, 12); memset(SGC(tr + 0x2B), 0xFF, 32);
    sk.mute = 1; sk.nlb = 0; sk.buf = buf; sk.pixel = 0;
    if (v1) SKC_consts(r);
    else { SKS(tr + 8, 1u); SGS1(SGC(tr + 12), 4u); }              /* what the program does behind loading it (1C518 in 1.00): registers 0 to 3 follow matrix 4 */
    memcpy(sk.which, SGC(tr + 12), 32);
    if (sk.nlb < 80u) { sk.lb[sk.nlb].at = SKL(cm + 8) - buf; sk.lb[sk.nlb++].lab = SK_LAB_MATRIX; }
    uint32_t f[16]; f[1] = r[1]; f[3] = cm; f[4] = 1; f[10] = 0;
    SKC_flush(f);
    sk.mute = 0;
    const uint32_t end = SKL(cm + 8);
    const int ok = end >= buf && end <= buf + 0x7FCu - 0x100u && sk.nlb < 80u && skept_parse(ctx, SGC(buf), SGC(end), h1, v1, table);
    memcpy(SGC(st + SK_ST_BITS), s0, sizeof s0); memcpy(SGC(cm), s1, sizeof s1); memcpy(SGC(cm + SK_CM_PROGS), s2, sizeof s2);
    memcpy(SGC(tr), s3, sizeof s3); memcpy(SGC(cm + SK_CM_MOVED), s4, sizeof s4);
    memcpy(SGC(st + SK_ST_TEX), s5, sizeof s5);
    if (pprog) SGS4(SGA(patched, 0), was);
    sk.c[SKN_ROWS]++;
    return ok;
}

/* The next part is written the ordinary way: the matrices are to be written for it. */
SG_FN void skept_unstill(spu_context* ctx)
{
    if (sk.still) { sk.still = 0; SKS(SKEPT_CMD + SK_CM_DIRTY, SKL(SKEPT_CMD + SK_CM_DIRTY) | 1u); }
}
SG_FN int skept_plain(spu_context* ctx) { skept_unstill(ctx); return 0; }
/* ... and always will be: a model with such a part in the picture is the program's. */
SG_FN int skept_never(spu_context* ctx)
{
    if (sk.pp && sk.pp->state != SKP_PLAIN) { sk.pp->state = SKP_PLAIN; if (sk.cur) __atomic_add_fetch(&sk.cur->gen, 1u, __ATOMIC_RELAXED); }     /* (the models are made without it) */
    return skept_plain(ctx);
}
/* It has no shader or material (yet). If it isn't in the picture either, it may just not be loaded. */
SG_FN int skept_bare(spu_context* ctx) { return sk.force ? skept_plain(ctx) : skept_never(ctx); }
static void skm_dear(skm_list* l, uint32_t w);
/* Was this key there in the picture before (or in this one already)? */
static int skept_again(uint64_t h)
{
    const uint32_t now = rsx_kept_pictures() & 0xFFFu, tag = (uint32_t)(h >> 44) << 12;
    uint32_t* const s = &skept_seen[(uint32_t)h & (SK_SEEN - 1u)];
    const uint32_t w = __atomic_load_n(s, __ATOMIC_RELAXED);
    if (SKEPT_AT_ONCE || w == (tag | now)) return 1;
    __atomic_store_n(s, tag | now, __ATOMIC_RELAXED);
    return !((w ^ tag) >> 12);
}
/* Does this part's data change again and again? A picture on a screen beside the track has its next one every few pictures, by another address in the
 * texture's description: each is another key, that would be recorded and hardly drawn. who: the part, in this kind of pass; data: skm_data. Such a part
 * is the program's own again until it has kept still for a while. */
#define SK_RESTLESS (1u << 12)
#define SK_REST_ONE 16u                           /* a change weighs so much, a picture without one takes 1 away: one every 16 pictures or more is no trouble */
#define SK_REST_MANY 64u
#define SK_REST_MOST 600u
static struct { uint32_t who, data, at; uint16_t load, off; } skept_rest[SK_RESTLESS];
static int skept_restless(uint64_t who, uint64_t data)
{
    __typeof__(skept_rest[0])* const s = &skept_rest[(uint32_t)who & (SK_RESTLESS - 1u)];
    const uint32_t now = rsx_kept_pictures(), w = (uint32_t)(who >> 32), d = (uint32_t)(data >> 32) ^ (uint32_t)data;
    if (__atomic_load_n(&s->who, __ATOMIC_RELAXED) != w) {
        /* (one that is restless keeps its place against another part) */
        if (s->off && now - __atomic_load_n(&s->at, __ATOMIC_RELAXED) < SK_REST_MOST) return 0;
        __atomic_store_n(&s->who, w, __ATOMIC_RELAXED); __atomic_store_n(&s->data, d, __ATOMIC_RELAXED); __atomic_store_n(&s->at, now, __ATOMIC_RELAXED); s->load = s->off = 0;
        return 0;
    }
    if (__atomic_load_n(&s->data, __ATOMIC_RELAXED) == d) {
        if (!s->off) return 0;
        if (now - __atomic_load_n(&s->at, __ATOMIC_RELAXED) >= s->load) s->off = 0;
        return s->off;
    }
    const uint32_t gone = now - __atomic_load_n(&s->at, __ATOMIC_RELAXED), left = s->load > gone ? s->load - gone : 0u, load = left + SK_REST_ONE;
    __atomic_store_n(&s->data, d, __ATOMIC_RELAXED); __atomic_store_n(&s->at, now, __ATOMIC_RELAXED);
    s->load = (uint16_t)(load < SK_REST_MOST ? load : SK_REST_MOST);
    if (load >= SK_REST_MANY && !s->off) { s->off = 1; s->load = SK_REST_MOST; }
    return s->off;
}
/* Everything the constants are made from beside the shader pair: the four matrices, the pass and its variables, what comes with the
 * model. What the program believes is set (0x40, 0x60 bytes of STATE; the textures) has no part in it. */
SG_FN void sk_hash4(uint64_t* h, const uint8_t* p, uint32_t n)
{
    for (; n >= 32; n -= 32, p += 32) {
        uint64_t w[4]; memcpy(w, p, 32);
        for (int i = 0; i < 4; i++) h[i] = sk_mix(h[i] + 0x2545F4914F6CDD1Dull, w[i]);
    }
    if (n) h[0] = sk_hash(h[0], p, n);
}
static __attribute__((noinline)) void skept_env_state(spu_context* ctx, uint32_t pose)
{
    const uint32_t st = SKEPT_STATE;
    uint64_t h[4] = { rsx_kept_pictures(), SKL(SKEPT_CMD + SK_CM_MODE), pose, 1 };
    sk_hash4(h, SGC(st), 0x40);
    sk_hash4(h, SGC(st + 0x64), 0x70 - 0x64);
    sk_hash4(h, SGC(st + 0xB0), SK_ST_TEX - 0xB0);                 /* (between them: the matrix a script has put aside, below) */
    sk_hash4(h, SGC(st + SK_ST_TEX + 0xC0), 0x180);                /* the shadows' matrices; behind them scratch: formulas, the list of constants */
    sk_hash4(h, SGC(SKEPT_BRANCH - 0x850), SKEPT_TIME - (SKEPT_BRANCH - 0x850));                   /* the variables */
    sk_hash4(h, SGC(SKEPT_FORMAT + 0x38), 0x58);                   /* the pass's own textures: shadows, reflections .. */
    if (pose) sk_hash4(h, SGA(pose, 0), 0x40);
    sk.envs = sk_mix(sk_mix(sk_mix(h[0], h[1]), h[2]), h[3]);
    sk.envpose = pose;
}
/* As long as the program believes its shader's constants are set (SK_MARK) only a matrix can be another one, and every load of a
 * matrix sets DIRTY's bit 0; whatever changes anything else makes it forget the shader. */
SG_FN void skept_env_now(spu_context* ctx, uint32_t pose)
{
    const uint32_t cm = SKEPT_CMD;
    if (sk.env && sk.envpose == pose && SKL(SKEPT_STATE + SK_ST_SHADER) == SK_MARK) { if (!(SKL(cm + SK_CM_DIRTY) & 1u)) return; }
    else skept_env_state(ctx, pose);
    uint64_t h[4] = { sk.envs, 1, 2, 3 }, m[4] = { 5, 6, 7, SGL1(SGC(SKEPT_STATE + SK_ST_BITS)) & SK_B_ASIDE };     /* (one of the two: it has put a matrix aside) */
    for (uint32_t i = 1; i < 4; i++) sk_hash4(h, SGC(SKL(cm + SK_CM_MODE + 8 + 16 * i) & 0x3FFF0u), 64);
    sk_hash4(m, SGC(SKL(cm + SK_CM_MODE + 8) & 0x3FFF0u), 64);     /* the model's: matrix 0, */
    sk_hash4(m, SGC(SKEPT_STATE + SK_ST_ASIDE), 64);               /* and the one its script has put aside */
    sk.envp = sk_mix(sk_mix(sk_mix(h[0], h[1]), h[2]), h[3]) | 1u;
    sk.env = sk_mix(sk.envp, sk_mix(sk_mix(sk_mix(m[0], m[1]), m[2]), m[3])) | 1u;
}
/* The constants of a shader pair as they are now. Never NULL; `what` says whether there are any. */
static __attribute__((noinline)) skept_vals* skept_values(spu_context* ctx, uint32_t fr, uint32_t shader, uint32_t pose, uint32_t e1, uint32_t z1, uint32_t w120)
{
    if (shader == SK_DEPTH) pose = e1 = z1 = w120 = 0;
    const uint32_t at = (uint32_t)(sk_mix((uint64_t)shader << 32 | e1, (uint64_t)z1 << 32 ^ w120 ^ sk.env) >> 40);
    skept_vals* v;
    for (uint32_t i = 0; i < 4; i++) {
        v = &sk.vt[(at + i) % SK_VALS];
        if (v->env == sk.env && v->shader == shader && v->pose == pose && v->e1 == e1 && v->z1 == z1 && v->w120 == w120) { SKEPT_SAME(v); return v; }
    }
    v = &sk.vt[(at + (sk.serial & 3u)) % SK_VALS];
    v->env = sk.env; v->shader = shader; v->pose = pose; v->e1 = e1; v->z1 = z1; v->w120 = w120;
    v->serial = ++sk.serial; v->n = 0; v->vhash = 0; v->bit = 0; v->inpass = 0;
    skept_unstill(ctx);
    const uint32_t cs = fr + 0x20u, h1 = SKEPT_H1 + (shader & 15u);
    uint32_t r[16];
    if (shader == SK_DEPTH) {
        r[1] = fr; sk.v = v; v->vp = 0;
        v->what = skept_rows(ctx, r, 0, 0, 0, 0) ? SKV_OK : SKV_FULL;
        v->vhash = sk_mix(sk.thash, 0x4445505448ull + (uint32_t)v->n);
        return v;
    }
    memcpy(SGC(h1), SKM(shader), 40);
    r[1] = fr; r[3] = h1; r[4] = (uint32_t)(int32_t)(int16_t)SGL2(SGC(SKEPT_STATE + SK_ST_PASS + 10));
    const uint32_t j1 = SKC_variant(r);
    if ((int32_t)j1 < 0) { v->what = SKV_UNSEEN; return v; }
    r[1] = fr; r[3] = h1; r[4] = j1;
    const uint32_t v1 = SKC_pair(r);
    if (!v1 || !SGL4(SGA(v1, 12)) || !SGL4(SGA(v1, 16))) { v->what = SKV_BARE; return v; }
    r[1] = fr; r[3] = h1; r[4] = v1; r[5] = w120; r[6] = e1; r[7] = j1;
    const uint32_t copy = SKC_blend(r);                            /* one of several copies of the pixel program: {its address, .., when patched} */
    const uint32_t a2 = SGL4(SGC(h1 + 12)), cnt = SGL2(SGC(h1 + 10));
    v->what = SKV_FULL;
    memset(SGA(cs, 0), 0, 32);
    SGS4(SGA(cs, 0), h1); SGS4(SGA(cs, 4), z1); SGS4(SGA(cs, 8), j1); SGS4(SGA(cs, 12), v1);
    SGS4(SGA(cs, 24), a2); SGS4(SGA(cs, 28), cnt);
    if (a2) {
        if (cnt > 256u) return v;
        SGS4(SGA(cs, 20), SKEPT_TABLE + (a2 & 15u));
        memcpy(SGC(SKEPT_TABLE + (a2 & 15u)), SKM(a2), cnt * 16u);
    }
    r[1] = fr; r[3] = v1; r[4] = cs; r[5] = pose; r[6] = copy;
    sk.v = v;
    if (!skept_rows(ctx, r, v1, copy, h1, a2 ? SKEPT_TABLE + (a2 & 15u) : 0u)) return v;
    v->what = SKV_OK;
    const uint32_t vp = SGL4(SGA(v1, 12));
    v->bit = skept_vp_bit(ctx, fr, vp); v->vp = SGL4(SKM(vp));
    uint64_t h = sk_hash(sk_hash(j1 ^ sk.thash, SGC(h1), 40), SGA(v1, 0), 32);
    h = sk_hash(sk_hash(h, SKM(vp), 40), SKM(SGL4(SGA(v1, 16))), 28);
    if (copy) { h = sk_mix(h, SGL4(SGA(copy, 0))); sk.c[SKN_COPY]++; }
    for (int i = 0; i < v->n; i++) h = sk_mix(h, SGL4(v->row[i].b));
    v->vhash = h;
    SKEPT_MADE(v);
    return v;
}

/* What belongs to the pass and still waits to be written stands in front of a kept part. */
SG_FN void skept_due(spu_context* ctx, uint32_t fr)
{
    const uint32_t due = SKL(SKEPT_CMD + SK_CM_DIRTY) & 0x36u;
    if (due) { uint32_t r[16]; r[1] = fr; r[3] = SKEPT_CMD; r[4] = due; r[10] = 0; SKC_flush(r); }
}
/* One DRAW. 0: there is no room for it. */
SG_FN int skept_draw(spu_context* ctx, uint32_t fr, const skept_vals* v, uint64_t key, uint32_t slot)
{
    const int same = sk.last == v->serial;
    uint8_t* const p = skept_room(ctx, fr, same ? RSX_SCENE_WORDS_DRAW_SAME : RSX_SCENE_WORDS_DRAW((uint32_t)v->n));
    if (!p) return 0;
    SGS4(p, 0x40000000u | (same ? 3u : 3u + 5u * (uint32_t)v->n) << 18 | RSX_SCENE_M_DRAW);
    SGS4(p + 4, slot); SGS4(p + 8, (uint32_t)key); SGS4(p + 12, (uint32_t)v->n | (same ? 0x80000000u : 0u));
    if (!same) memcpy(p + 16, v->row, 20u * (uint32_t)v->n);
    sk.last = v->serial;
    sk.c[SKN_KEPT]++; sk.c[SKN_SAME] += (uint32_t)same;
    return 1;
}
/* One whose vertices are other ones in every picture (skept_car): behind its values the blocks they lie in now. */
static __thread struct { uint32_t n, look, row[16][2]; } skept_mv;
SG_FN uint8_t* skept_put_moving(uint8_t* p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++, p += 20) { SGS4(p, RSX_SCENE_VERTS(i)); SGS4(p + 4, skept_mv.row[i][0]); SGS4(p + 8, skept_mv.row[i][1]); SGS4(p + 12, 0); SGS4(p + 16, 0); }
    return p;
}
SG_FN int skept_draw_moving(spu_context* ctx, uint32_t fr, const skept_vals* v, uint64_t key, uint32_t slot, uint32_t n)
{
    uint8_t* const p = skept_room(ctx, fr, RSX_SCENE_WORDS_DRAW((uint32_t)v->n + n));
    if (!p) return 0;
    SGS4(p, 0x40000000u | (3u + 5u * ((uint32_t)v->n + n)) << 18 | RSX_SCENE_M_DRAW);
    SGS4(p + 4, slot); SGS4(p + 8, (uint32_t)key); SGS4(p + 12, (uint32_t)v->n + n);
    memcpy(p + 16, v->row, 20u * (uint32_t)v->n);
    skept_put_moving(p + 16 + 20u * (uint32_t)v->n, n);
    sk.last = 0;                                  /* the next one writes its values again */
    sk.c[SKN_KEPT]++;
    return 1;
}
/* ... and behind the last one the program knows nothing any more of what is set. bit: the last one's (skept_vals) */
SG_FN void skept_drawn(spu_context* ctx, uint32_t fr, uint32_t bit)
{
    const uint32_t st = SKEPT_STATE, cm = SKEPT_CMD;
    /* (no program loaded since the last time: it has not set anything either) */
    if (SKL(st + SK_ST_FP) | SKL(st + SK_ST_VP) | SKL(cm + SK_CM_PROGS) | SKL(cm + SK_CM_PROGS + 4) | SKL(cm + SK_CM_TRACK + 8) | (sk.still ^ 1)) skept_forget(ctx, fr, bit);
    else { SK_BITS_NOW(st, bit); SKS(cm + SK_CM_DIRTY, SKL(cm + SK_CM_DIRTY) | 8u); }
    SKS(st + SK_ST_SHADER, SK_MARK);
    SKS(cm + SK_CM_DIRTY, SKL(cm + SK_CM_DIRTY) & ~1u);
    sk.still = 1; sk.off = SKL(cm + 8u);
    SKEPT_FORGOT();
}
/* The arrays of this mask are switched off next: 1: needn't be. A model ends with that for all 16, two words each, whether one is on or not. Behind a kept
 * draw the walker does it, once for all that stand in a row (rsx_scene.c, sc_arrays_off); here it would stand between two models that can go out
 * together. Only when not a word was written since that draw: anything else may have switched one on, a list that is called without a trace of it. */
SG_FN int skept_off(spu_context* ctx, uint32_t mask) { return (mask & 0xFFFFu) == 0xFFFFu && sk.off && sk.off == SKL(SKEPT_CMD + 8u); }

/* What a part's key is made from beside its values and the pass: its record, its material, state and textures. */
#define SKM_EACH(p_, DO) do { \
        const uint32_t m8_ = SGL4(SKM((p_)->mat + 8u)), m116_ = SGL4(SKM((p_)->mat + 116u)); \
        DO((p_)->mat, 120u); DO((p_)->d1, 52u); DO((p_)->n1, 160u); \
        if (m8_) DO(m8_, 8u * SGL1(SKM((p_)->mat + 24u))); \
        if (m116_) DO(m116_, 16u); \
        for (int i_ = 0; i_ < 16; i_++) if ((p_)->tex[i_]) DO((p_)->tex[i_], 68u); } while (0)
SG_FN uint64_t skm_data(const skm_part* p, const uint8_t* rec)
{
    uint64_t h[4] = { 1, 2, 3, 4 };
    sk_hash4(h, rec, 48);
#define SKM_DO(ea, n) sk_hash4(h, SKM(ea), (n))
    SKM_EACH(p, SKM_DO);
#undef SKM_DO
    return sk_mix(sk_mix(sk_mix(h[0], h[1]), h[2]), h[3]);
}
/* The vertex program in memory: a head of 32 bytes, behind it its lists and instructions (how long: as the program reads it, 21CF0 in 1.00). */
SG_FN uint32_t skept_vp_bytes(uint32_t ea)
{
    const uint8_t* const p = SKM(ea);
    const uint32_t lists = SGL2(p + 20), n = lists ? SGL2(p + 16) + 2u * lists : SGL2(p + 18) + 16u * SGL2(p);
    return n < 32u ? 32u : n > 0x4000u ? 0x4000u : (n + 15u) & ~15u;
}
/* A part the car job makes: its shape in main memory (the block its record at +44 names) has levels of detail, each a list of pieces. For
 * each piece the program leaves a place in the commands, which that job (or who has its batch ready: rsx_kept.h) fills. Read here as the
 * program reads it (1B488, 1ADD8, 1ABC0 in 1.00). */
#define SKC_PIECES 32u
typedef struct {
    float slide;                                                   /* how far on its way to the next level */
    uint32_t block, bytes, entry, shape, table, n;                 /* entry: its level's; shape: which of the entry's shapes, times 2, 1 more if that one goes over into the next; table: the matrices of this picture */
    uint32_t rec[SKC_PIECES], size[SKC_PIECES];                    /* the pieces' records; how much of their data the car job reads */
} skept_set;
static int skept_pieces(spu_context* ctx, const uint8_t* part, uint32_t level, skept_set* o)
{
    const uint32_t r44 = SGL4(part + 44), e = SGL4(SKM(r44 + 48)), base = SGL4(SKM(e + 8)), at = SGL4(SKM(e + 4));
    o->block = e; o->bytes = SGL4(SKM(r44 + 60)); o->n = 0;
    if (!e || !at) return 0;
    const uint8_t* const h = SKM(e + (at - base));
    const uint32_t levels = SGL1(h + 2), idx = SGL4(h + 8);
    float l; memcpy(&l, &level, 4);
    if (!levels) return 0;
    const float top = (float)(levels - 1u);
    l = l > top ? top : l > 0.0f ? l : 0.0f;
    const uint32_t k = (uint32_t)l;                                /* (not below 0: this is the floor) */
    o->entry = e + (SGL4(h + 4) - base) + 16u * SGL1(SKM(e + (idx - base) + k));
    const uint8_t* const t = SKM(o->entry);
    o->slide = l - (float)k;
    o->shape = (k - SGL1(t)) << 1 | (l != (float)k);               /* an entry stands for one level or more in a row, from its byte 0 on (1AC30 in 1.00) */
    const uint32_t n = SGL1(t + 7), list = SGL4(t + 8);
    if (n > SKC_PIECES || !n || !list) return 0;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t p = SGL4(SKM(e + (list - base) + 4u * i));
        if (!p) return 0;
        o->rec[i] = p + 32u; o->size[i] = SGL4(SKM(p + 28));
    }
    o->n = n;
    o->table = SGL2(part) >> 4 & 8u ? SKL(SKEPT_BRANCH - 12u) : 0u;
    return 1;
}
static void skm_view(spu_context* ctx, uint32_t fr);
/* Does all of this box lie between the near and the far plane? (native_w018CAD00.c, nc_box, but for its margin at the far one: half of what is
 * to be seen lies in the last thousandth of a depth buffer) */
SG_FN int skept_deep(const float* b)
{
    for (int i = 0; i < 8; i++) {
        const float x = b[i & 1 ? 3 : 0], y = b[i & 2 ? 4 : 1], z = b[i & 4 ? 5 : 2];
        const float d = sk.mvp[0][2] * x + sk.mvp[1][2] * y + sk.mvp[2][2] * z + sk.mvp[3][2], w = sk.mvp[0][3] * x + sk.mvp[1][3] * y + sk.mvp[2][3] * z + sk.mvp[3][3];
        if (!(w > 1e-4f) || !(d >= -w * 0.999f) || !(d <= w * 0.999999f)) return 0;
    }
    return 1;
}
/* A part of a car as it would be drawn now. 1: all of it can be had whole, *out is what its key needs beside the rest: its pieces (what their records
 * hold, too: another car may lie there one day), the pose each is in, whether it is between two levels, the format of the vertices (1A650 in 1.00: of the
 * model's list of them the one the level's entry names), and what the facing rule in a piece's draw is made of (nc_rule: the pass's cull state, a viewport
 * turned over). 0: not yet, not in this pose, not at this stage. -1: it touches a plane. -2: its pieces can't be read, however often it is drawn.
 * 2: as 1, but this car is looked at in this picture (rsx_kept.h, look): no list, no kept draw. 3: kept, but some of its pieces have other vertices in every
 * picture (skept_mv: where, for the command; look: as 2): never in a list. */
static __thread uint32_t skept_noted[8];          /* RSX_SCENE_NOTES: what skept_car went by, for the log */
static __attribute__((noinline)) int skept_car(spu_context* ctx, uint32_t fr, const uint8_t* part, uint32_t level, uint32_t head, uint64_t* out, float box[6])
{
#if SKEPT_CAR
    uint32_t (*const number)(uint32_t, uint32_t, uint32_t, float[6], uint32_t*) = __atomic_load_n(&g_rsx_kept_number, __ATOMIC_ACQUIRE);
    const uint32_t cm = SKEPT_CMD, target = cm + 0x60u + (SKL(cm + 0x520u) & 63u) * 160u;
    skept_set s;
    if (!number) return 0;
    if (!skept_pieces(ctx, part, level, &s)) return -2;
    int looked = 0;
    skept_mv.n = 0;
#ifdef RSX_KEPT_MOVING
    uint32_t (*const moving)(uint32_t, uint32_t, uint32_t, float, float[6], uint32_t*, uint32_t[2]) = __atomic_load_n(&g_rsx_kept_moving, __ATOMIC_ACQUIRE);
#endif
    uint64_t h = sk_hash(sk_mix((uint64_t)s.entry << 32 | s.shape, 0x434152ull), SKM(s.entry), 16);
    const uint32_t shape = SGL4(SGA(head, 148)), form = shape ? SGL4(SGA(SGL4(SGA(shape, 32)) + 8u * SGL2(SKM(s.entry + 2)) + 4u, 0)) : 0u;      /* (the list lies in local store, what it names in main memory) */
    if (!form) return -2;
    h = sk_hash(sk_mix(h, form), SKM(form), 12);
    h = sk_mix(h, (uint64_t)SKL(cm + SK_CM_CULL) << 32 | SKL(cm + SK_CM_CULL + 4));
    h = sk_mix(h, SKL(target + 0x20) >> 31 | SKL(target + 0x24) >> 31 << 1);
    for (uint32_t i = 0; i < s.n; i++) {
        float b[6]; uint32_t what = 0;                                       /* what: a number for what lies there, not where */
        uint32_t id = number(s.rec[i], s.table, s.shape, b, &what);
#ifdef RSX_KEPT_MOVING
        if (!id && moving && skept_mv.n < 16u) {
            id = moving(s.rec[i], s.table, s.shape, 1.0f - s.slide, b, &what, skept_mv.row[skept_mv.n]);
            skept_mv.n += id != 0;
        }
#endif
        if (!id) return 0;
#ifdef RSX_KEPT_LOOK
        int (*const look)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) = __atomic_load_n(&g_rsx_kept_look, __ATOMIC_ACQUIRE);
        if (look) looked |= look(s.rec[i], s.table, s.shape, id, SKL(SKEPT_BRANCH - 12u));
#endif
        h = sk_hash(sk_mix(sk_mix(h, (uint64_t)s.rec[i] << 32 | id), what), SKM(s.rec[i] - 32u), 112);
        if (!i) { const uint32_t v_[8] = { 1u, s.entry, s.rec[0], id, what, s.table, level, s.n }; memcpy(skept_noted, v_, 32); }
        for (int k = 0; k < 3; k++) { if (!i || b[k] < box[k]) box[k] = b[k]; if (!i || b[k + 3] > box[k + 3]) box[k + 3] = b[k + 3]; }
    }
    if (!sk.view || memcmp(sk.vm, SGC(SKL(cm + SK_CM_MODE + 8) & 0x3FFF0u), 64)) skm_view(ctx, fr);
    *out = h;
    skept_mv.look = (uint32_t)looked;
    return !skept_deep(box) ? -1 : skept_mv.n ? 3 : looked ? 2 : 1;
#else
    (void)ctx; (void)fr; (void)part; (void)level; (void)head; (void)out; (void)box;
    return 0;
#endif
}
/* The last stretch of a level only: t from 0 to 1 in it, 0 before. */
static float skept_slide = 0.15f;
SG_FN uint32_t skept_level(uint32_t level)
{
    float l; memcpy(&l, &level, 4);
    if (!(l > 0.0f && l < 64.0f)) return level;
    const float k = (float)(int)l, t = l - k, from = 1.0f - skept_slide;
    l = k + (t > from ? (t - from) / skept_slide : 0.0f);
    memcpy(&level, &l, 4);
    return level;
}
/* A part has passed every test. sp: the frame of the procedure that draws it. 1: it is done. */
static __attribute__((noinline)) int skept_part_(spu_context* ctx, uint32_t sp, uint32_t part, uint32_t kind, uint32_t head, uint32_t matea,
                                               uint32_t pose, uint32_t k0, uint32_t q0, uint32_t shno, uint32_t matvar, uint32_t mat, uint32_t e1, uint32_t level)
{
    const uint32_t st = SKEPT_STATE, cm = SKEPT_CMD, fr = sp - 0x100u;
    skm_part* const pp = sk.pp;
    sk.c[SKN_ASKED] += !sk.force;
    if (sk.old) return skept_plain(ctx);                                                          /* (a model that isn't worth it) */
    if (pp && ((!sk.box && !sk.force) || pp->state == SKP_NEVER)) { SKEPT_WHY_TOO(SKN_ODD); sk.odd = 1; }     /* the list would have left it out */
    if (kind == 4u || kind == 6u) { SKEPT_WHY(SKN_DEPTH); return skept_never(ctx); }                 /* (4: nothing is drawn; 6: with what the pass has set) */
    const int thin = kind == 3u && q0;            /* a shadow map's solid part: the program for depth alone */
    if (thin) {
        /* which side it leaves out is written only where the program believes it is another one. It doesn't see what a part with a shader pair
         * or a kept one has set, so it is written every time. (05B10 in 1.00) */
        SGS2(SGC(st + SK_ST_BITS), (SGL2(SGC(st + SK_ST_BITS)) & ~SK_B_CULL) | (shno >> 14 & 1u ? 0u : SK_B_CULL));
        SKEPT_THIN(kind, q0, (SGL4(SGA(part, 36)) & 0xFFFFFFu) && !SGL4(SGA(part, 12)));
    }
    if (!SGL4(SGA(head, 68)) || !mat) { SKEPT_WHY(SKN_BARE); return skept_bare(ctx); }
    const int car = (SGL4(SGA(part, 36)) & 0xFFFFFFu) && !SGL4(SGA(part, 12));
    uint64_t cars = 0; float box[6];
    int look = 0;                                 /* kept or not, it goes the ordinary way this time and is compared */
    uint32_t pieces = 0;                          /* of a car's part: as many draws a recording of it has to have */
    int teach = 0;                                /* it isn't in the picture and was never made: written unseen, only for the car job to make it */
    uint32_t moving = 0;                          /* so many of its pieces have other vertices in every picture */
    if (car) {
        SKEPT_CARS();
        const int is = skept_car(ctx, fr, SGA(part, 0), level, head, &cars, box);
        if (is == -1) { SKEPT_WHY(SKN_PLANE); return skept_plain(ctx); }
        if (is == -2 && sk.force) { SKEPT_WHY(SKN_PIECES); return skept_never(ctx); }                      /* (writing it unseen would teach the car job nothing) */
        look = (is == 2 || (is == 3 && skept_mv.look)) && !sk.force;
        if (is == 3) {
            if (sk.force) {                       /* only a list wants it when it isn't to be seen, and in a list it can't be */
                if (pp->taught > 12u) { SKEPT_WHY(SKN_PIECES); return skept_never(ctx); }
                pp->taught++;
                return skept_plain(ctx);
            }
            moving = skept_mv.n;
        }
        if (is > 0) pieces = skept_noted[7];
        if (is <= 0) {
            if (!SKEPT_CAR_ON() || (pp && pp->taught > 12u)) { SKEPT_WHY(SKN_PIECES); return skept_never(ctx); }
            if (!sk.force) { SKEPT_WHY(SKN_PIECES); return skept_plain(ctx); }
            pp->taught++; teach = 1;
        }
    }
    if (SGL2(SGA(mat, 14)) > 1u && pose) { SKEPT_WHY(SKN_MIXED); return skept_never(ctx); }       /* (1.00 has a word at 12 for it, 2.xx a halfword at 14) */

    /* the part's shader pair, state and textures: what 0x17D88 of 1.00 looks up */
    const uint32_t tab = SGL4(SGA(head, 68));
    const uint32_t nlev = SGL1(SGA(tab, 4)), nvar = SGL2(SGA(tab, 0));
    if (!nlev) return skept_bare(ctx);
    const uint32_t row = SGL2(SGA(part, 4)) + ((int32_t)nlev > (int32_t)k0 ? nvar / nlev * k0 : 0u);
    const uint8_t* const d1 = SKM(SGL4(SGA(tab, 8)) + row * 0x34u);
    const uint32_t shader = thin ? SK_DEPTH : SGL4(SGA(tab, 12)) + SGL2(d1 + 4) * 40u;
    const uint32_t tex = SGL4(SGA(tab, 20));
    skept_env_now(ctx, pose);
    const skept_vals* const v = skept_values(ctx, fr, shader, pose, e1, SGL4(SGA(head, 76)), SGL4(SGA(head, 120)));
    if (SKEPT_LACKS(shader)) return skept_never(ctx);
    if (v->what == SKV_UNSEEN) {                                   /* this pass has no shader for it: not drawn */
        if (pp) __atomic_store_n(&pp->state, SKP_NEVER, __ATOMIC_RELEASE);
        return 1;
    }
    if (v->what != SKV_OK) { SKEPT_WHY(v->what == SKV_BARE ? SKN_BARE : SKN_FULL); return skept_bare(ctx); }
    if (moving && (uint32_t)v->n + moving > RSX_SCENE_MAX_ROWS) { SKEPT_WHY(SKN_PIECES); return skept_plain(ctx); }
    /* the key */
    skm_part w;
    w.mat = matea; w.d1 = SGL4(SGA(tab, 8)) + row * 0x34u; w.n1 = SGL4(SGA(tab, 16)) + SGL2(d1 + 6) * 160u;
    for (uint32_t i = 0; i < 16; i++) {
        const int32_t t = (int16_t)SGL2(d1 + 16 + 2 * i);
        w.tex[i] = 0;
        if (thin || (t < 0 && t > -256)) continue;
        if (t < 0 && !pose) return skept_never(ctx);
        w.tex[i] = t >= 0 ? tex + (uint32_t)t * 68u : SGL4(SGA(pose, 40)) + (uint32_t)(-256 - t) * 68u;
    }
    w.data = skm_data(&w, SGA(part, 0));
    uint64_t h = sk_mix(v->vhash, 0x50617274ull);
    h = sk_mix(h, (uint64_t)SKL(st + SK_ST_PASS) << 32 | SKL(st + SK_ST_PASS + 8));
    h = sk_mix(h, (uint64_t)(SKL(st + SK_ST_FLAGS) & SKEPT_FLAGS) << 32 | SKL(SKEPT_BRANCH));
    const uint32_t target = cm + 0x60u + (SKL(cm + 0x520u) & 63u) * 160u;      /* (what 0x1D7C is made of beside the state) */
    h = sk_mix(h, (uint64_t)SKL(target + 8) << 8 | SGL1(SGC(target + 14)));
    h = sk_mix(h, (uint64_t)matvar << 32 | k0);
    const uint64_t who = h;
    h = sk_mix(h, w.data);
    if (car) h = sk_mix(h, cars);
    SKEPT_SEE();
    if (!car && skept_restless(sk_mix(sk_hash(who, SGA(part, 0), 48), ((uint64_t)matea << 32 | pose) ^ kind), w.data)) { SKEPT_WHY(SKN_REST); return skept_never(ctx); }
    uint32_t slot = 0;
    int what = -1;
    if (teach) { h = ~h; what = RSX_SCENE_RECORD; SKEPT_WHY(SKN_TAUGHT); }                                 /* (a key nobody asked for: nothing is written down) */
    for (int i = 0; i < sk.given; i++) if (sk.gk[i] == h) { what = RSX_SCENE_RECORD; sk.gk[i] = 0; }       /* asked already, for the whole model */
    if (what < 0) {
        if (!skept_again(h)) { SKEPT_WHY(SKN_NEW); return skept_plain(ctx); }                              /* is it there to stay? */
        what = rsx_scene_ask(h, kind, &slot);
    }
    if (what == RSX_SCENE_NO) { SKEPT_WHY(SKN_NO); return skept_plain(ctx); }
    if (pp && pp->due) __atomic_store_n(&pp->due, 0, __ATOMIC_RELAXED);
    look &= what == RSX_SCENE_KEPT;
    if (look) what = RSX_SCENE_RECORD;

    if (!(sk.force && what == RSX_SCENE_KEPT)) skept_due(ctx, fr);
    if (what == RSX_SCENE_RECORD) {
        uint32_t n = (uint32_t)v->n + moving;
#ifdef RSX_SCENE_MEMORY
        n += v->vp != 0;                                      /* what the commands were made from and the key doesn't hold: the renderer looks at it now and then */
#endif
        uint8_t* p = skept_room(ctx, fr, RSX_SCENE_WORDS_RECORD(n));
        if (!p) return skept_plain(ctx);
        SGS4(p, 0x40000000u | (4u + 5u * n) << 18 | RSX_SCENE_M_RECORD);
        SGS4(p + 4, (uint32_t)(h >> 32)); SGS4(p + 8, (uint32_t)h); SGS4(p + 12, kind | (sk.force ? RSX_SCENE_HIDDEN << 8 : 0u) | (car ? SKEPT_CAR_ONLY << 8 : 0u) | (look ? SKEPT_LOOK << 8 : 0u) | SKEPT_PIECES(pieces)); SGS4(p + 16, n);
        memcpy(p + 20, v->row, 20u * (uint32_t)v->n);
        p = skept_put_moving(p + 20 + 20 * v->n, moving);
#ifdef RSX_SCENE_MEMORY
        if (v->vp) { SGS4(p, RSX_SCENE_MEMORY); SGS4(p + 4, v->vp); SGS4(p + 8, skept_vp_bytes(v->vp)); SGS4(p + 12, 0); SGS4(p + 16, 0); }
#endif
        if (thin) {                               /* what the program sets only for a shader pair, so that it is the same every time: 0x142C, and in 0x1D7C the fine edges of leaves */
            if ((p = skept_room(ctx, fr, 2u)) != NULL) { SGS4(p, 0x4142Cu); SGS4(p + 4, 0); }
            SGS1(SGC(target + 13u), 0);
        }
        void (*const note)(uint64_t, const uint32_t*) = __atomic_load_n(&g_rsx_scene_note, __ATOMIC_ACQUIRE);
        if (note) { const uint32_t v_[8] = { 0u, part, 0, pose, w.d1, matea, level, 0 }; note(h, car ? skept_noted : v_); }
        skept_forget(ctx, fr, thin ? 0u : v->bit ^ 1u);
        sk.rec = 1; sk.key = h; skept_plain(ctx);
        sk.c[SKN_RECORD]++; sk.c[SKN_HIDDEN] += (uint32_t)sk.force;
        if (sk.cur) skm_dear(sk.cur, 1u);
        return 0;
    }
    sk.c[SKN_CAR] += (uint32_t)(car && !sk.force);
    if (!sk.force) {
        if (!(moving ? skept_draw_moving(ctx, fr, v, h, slot, moving) : skept_draw(ctx, fr, v, h, slot))) return skept_plain(ctx);
        skept_drawn(ctx, fr, v->bit);
    }
    if (moving) return 1;                                          /* (never in a list) */
    if (pp && pp->state != SKP_PLAIN) {                            /* for the list */
        if (pp->state != SKP_KNOWN || pp->key != h || pp->data != w.data || pp->vhash != v->vhash || pp->car != car || pp->cars != cars) {
            const int was = pp->state == SKP_KNOWN;                /* it changes again and again */
            if (was && pp->moved < 200u) pp->moved++;
            const int other = !car && pp->moved > 100u;
            if (was && car) { const uint32_t w_ = pp->moved < 6u ? pp->moved : 6u; pp->loose = (rsx_kept_pictures() + (60u << w_)) | 1u; }
            __atomic_store_n(&pp->state, SKP_NEW, __ATOMIC_RELEASE);
            if (sk.cur) __atomic_add_fetch(&sk.cur->gen, 1u, __ATOMIC_RELAXED);
            pp->car = (uint8_t)car; pp->cars = cars; if (car) memcpy(pp->box, box, sizeof box);
            pp->data = w.data; pp->vhash = v->vhash; pp->shader = shader; pp->mat = w.mat; pp->d1 = w.d1; pp->n1 = w.n1; memcpy(pp->tex, w.tex, sizeof w.tex);
            __atomic_store_n(&pp->key, h, __ATOMIC_RELAXED);
            __atomic_store_n(&pp->state, other ? SKP_PLAIN : SKP_KNOWN, __ATOMIC_RELEASE);
        }
    }
    return 1;
}

static int skept_part(spu_context* ctx, uint32_t sp, uint32_t part, uint32_t kind, uint32_t head, uint32_t matea, uint32_t pose, uint32_t k0, uint32_t q0,
                      uint32_t shno, uint32_t matvar, uint32_t mat, uint32_t e1, uint32_t level)
{
    if (sk.skip) { sk.skip = 0; return 1; }       /* (in a model that is sent) */
    const int done = skept_part_(ctx, sp, part, kind, head, matea, pose, k0, q0, shno, matvar, mat, e1, level);
    return done || (sk.force && !sk.rec);         /* one that isn't in the picture is only here to be recorded */
}

/* ---- whole models ------------------------------------------------------------------------------------------------------------- */
#define SKM_SETS 4096u
#define SKM_WAYS 4u
#define SKM_OLD  600u                              /* pictures: after so long nobody reads a list any more that was taken out */
static struct { uint64_t id; skm_list* l; } skm_tab[SKM_SETS][SKM_WAYS];
static struct { void* l; uint32_t at; } skm_gone[1024];
static uint32_t skm_gone_n, skm_gone_at, skm_lock;

static skm_list* skm_find(uint64_t id)
{
    for (uint32_t i = 0; i < SKM_WAYS; i++)
        if (__atomic_load_n(&skm_tab[id % SKM_SETS][i].id, __ATOMIC_ACQUIRE) == id) {
            skm_list* const l = __atomic_load_n(&skm_tab[id % SKM_SETS][i].l, __ATOMIC_ACQUIRE);
            return l && l->id == id ? l : NULL;
        }
    return NULL;
}
static void skm_take(void)
{
    const uint32_t now = rsx_kept_pictures();
    while (__atomic_exchange_n(&skm_lock, 1u, __ATOMIC_ACQUIRE)) { }                                /* (rare and short) */
    for (; skm_gone_n; skm_gone_n--, skm_gone_at++) {              /* what was taken out long ago */
        const uint32_t k = skm_gone_at % 1024u;
        if (now - skm_gone[k].at < SKM_OLD) break;
        free(skm_gone[k].l);
    }
}
SG_FN void skm_drop(void* l)                       /* (there is room: looked at before) */
{
    if (l) { const uint32_t k = (skm_gone_at + skm_gone_n++) % 1024u; skm_gone[k].l = l; skm_gone[k].at = rsx_kept_pictures(); }
}
SG_FN void skm_drop_one(skm_one* o) { if (o) { skm_drop(o->at); skm_drop(o); } }
static void skm_put(uint64_t id, const skm_part* p, uint32_t n, uint32_t off, uint32_t z1, uint32_t w120, const skm_plan* pl)
{
    const uint32_t now = rsx_kept_pictures();
    skm_list* const l = (skm_list*)malloc(sizeof *l + n * sizeof *p);
    if (!l) return;
    l->id = id; l->n = n; l->used = now; l->turn = 1; l->off = off; l->z1 = z1; l->w120 = w120; l->one[0] = l->one[1] = NULL; l->gone = 0;
    l->gen = l->wait = l->lacks = l->vain = l->cost = l->rest = l->old = 0; l->plan = NULL;
    if (pl && n) {
        const size_t z = sizeof *pl + pl->n * sizeof pl->s[0];
        if (!(l->plan = (skm_plan*)malloc(z))) { free(l); return; }
        memcpy(l->plan, pl, z);
    }
    for (uint32_t i = 0; i < n; i++) l->lacks |= p[i].state == SKP_NEW;
    if (n) memcpy(l->p, p, n * sizeof *p);
    skm_take();
    uint32_t w = 0, age = 0;
    for (uint32_t i = 0; i < SKM_WAYS; i++) {
        skm_list* const o = skm_tab[id % SKM_SETS][i].l;
        const uint32_t a = !o ? 0x7FFFFFFFu : skm_tab[id % SKM_SETS][i].id == id ? 0x80000000u : now - o->used;
        if (a > age) { age = a; w = i; }
    }
    skm_list* const o = skm_tab[id % SKM_SETS][w].l;
    if (age <= 2u || (o && skm_gone_n > 1016u)) { __atomic_store_n(&skm_lock, 0u, __ATOMIC_RELEASE); free(l->plan); free(l); return; }
    if (o && o->id == id) l->rest = o->rest;       /* (one that wasn't worth it) */
    if (o) {                                       /* (one[] emptied: a job that is still at this list would drop them a second time) */
        o->gone = 1;
        for (int t = 0; t < 2; t++) skm_drop_one(__atomic_exchange_n(&o->one[t], NULL, __ATOMIC_ACQ_REL));
        skm_drop(o->plan); skm_drop(o);
    }
    __atomic_store_n(&skm_tab[id % SKM_SETS][w].l, l, __ATOMIC_RELEASE);
    __atomic_store_n(&skm_tab[id % SKM_SETS][w].id, id, __ATOMIC_RELEASE);
    __atomic_store_n(&skm_lock, 0u, __ATOMIC_RELEASE);
}

/* Something of this model had to be recorded (1) or put together (more) again. Each picture in which it is sent as it was pays for one of them. A model that
 * runs up far more than being new costs (each part some four recordings) is the program's own again, with all its parts: for 600 pictures, then for twice as many.
 * Putting together costs the drawing thread nothing, and a car needs it whenever a wheel stands otherwise: not counted there. */
#ifndef SKM_DEAR
#define SKM_DEAR(parts) (16u + 6u * (parts))
#endif
static void skm_dear(skm_list* l, uint32_t w)
{
    const uint32_t c = __atomic_add_fetch(&l->cost, w, __ATOMIC_RELAXED);
    if ((int32_t)c < (int32_t)SKM_DEAR(l->n) || l->off) return;
    l->rest = !l->rest ? 600u : l->rest < 9600u ? 2u * l->rest : l->rest;
    l->old = 1; l->cost = 0;
    __atomic_store_n(&l->off, rsx_kept_pictures() | 1u, __ATOMIC_RELEASE);
    sk.c[SKN_OLD]++;
}

/* A script as it was looked through once: hash: its bytes; var: the values it asks its instance for. */
typedef struct { uint64_t hash; uint32_t ea, n; int simple, moves; uint32_t nv; uint16_t var[40]; } skm_script;
/* Does it name nothing but parts, skips, choices and steps that move matrices? Every instruction that can be reached is looked at. */
static __attribute__((noinline)) int skm_simple(uint32_t ea, uint32_t n, skm_script* s)
{
    const uint8_t* const d = SKM(ea);
    s->nv = 0; s->moves = 0;
    uint16_t todo[64]; uint32_t k = 1, seen[32] = { 0 };
    if (n > 1024u) return 0;
    todo[0] = 0;
#define SKM_VAR(v_) do { uint32_t k_ = 0; while (k_ < s->nv && s->var[k_] != (v_)) k_++; \
        if (k_ == s->nv) { if (k_ == sizeof s->var / sizeof s->var[0]) return 0; s->var[s->nv++] = (uint16_t)(v_); } } while (0)
#define SKM_GO(x) do { const uint32_t t_ = (x); if (t_ >= n || k >= 64u) return 0; if (!(seen[t_ >> 5] >> (t_ & 31) & 1u)) todo[k++] = (uint16_t)t_; } while (0)
    while (k) {
        const uint32_t i = todo[--k];
        if (seen[i >> 5] >> (i & 31) & 1u) continue;
        seen[i >> 5] |= 1u << (i & 31);
        const uint32_t room = n - i;
        switch (d[i]) {
        case 0x00: break;
        case 0x05: {
            if (room < 4u) return 0;
            const uint32_t v = SGL2(d + i + 1), c = d[i + 3];
            if (v < 10000u) SKM_VAR(v);                            /* a value of the instance, not one of the pass */
            if (room < 4u + 2u * c) return 0;
            for (uint32_t j = 0; j < c; j++) SKM_GO(i + 4u + 2u * j + 2u + (uint32_t)(int32_t)(int16_t)SGL2(d + i + 4 + 2 * j));
            SKM_GO(i + 4u + 2u * c);
            break;
        }
        case 0x09: if (room < 2u) return 0; SKM_GO(i + 2u + d[i + 1]); break;
        case 0x0A: case 0x41: if (room < 3u) return 0; SKM_GO(i + 3u + (uint32_t)(int32_t)(int16_t)SGL2(d + i + 1)); break;
        case 0x3B: SKM_GO(i + 3u); break;
        case 0x3C: SKM_GO(i + 5u); break;
        case 0x46: case 0x47: SKM_GO(i + 1u); break;               /* a car's body stands between these: the matrix is put aside, 3E loads it times the instance's */
        case 0x3E: if (room < 3u) return 0; s->moves |= SGL2(d + i + 1) != 0xFFFFu; SKM_GO(i + 3u); break;      /* ... number -1: by none, it stays what it was (skept_test looks) */
        case 0x0E: case 0x0F: s->moves = 1; SKM_GO(i + 1u); break; /* the matrix is kept, and taken back */
        case 0x06: if (room < 2u) return 0; s->moves = 1; SKM_VAR(d[i + 1]); SKM_GO(i + 2u); break;            /* one of the instance's own: a wheel turns */
        case 0x07: if (room < 3u) return 0; s->moves = 1; SKM_VAR(SGL2(d + i + 1)); SKM_GO(i + 3u); break;
        case 0x4A: if (room < 2u) return 0; SKM_GO(i + 4u + 2u * d[i + 1]); break;
        default: return 0;
        }
    }
#undef SKM_GO
#undef SKM_VAR
    return 1;
}

static __attribute__((noinline)) const skm_script* skm_script_of(uint32_t ea, uint32_t n)
{
    static __thread skm_script t[512];
    skm_script* const s = &t[(ea * 2654435761u ^ n * 0x9E3779B1u) >> 23];
    if (!ea || !n || n > 1024u) return NULL;
    const uint64_t h = sk_hash(n, SKM(ea), n) | 1u;
    if (s->ea != ea || s->n != n || s->hash != h) { s->ea = ea; s->n = n; s->hash = h; s->simple = skm_simple(ea, n, s); }
    return s->simple ? s : NULL;
}
/* What the instance answers (12BA8 in 1.00): at +8 it names a list of {number, where}, sorted, and there stand commands: turn, move, load a matrix, write
 * variables, at the end "the answer is n". A number that isn't in the list: 0 is the answer. acts: 1 the matrix is another one behind it, 2 something else
 * is (another matrix, a variable), 4 it writes variables. 0: something this file doesn't know (it sets the instance's own light, a matrix is left chosen). */
static int skm_answer(spu_context* ctx, uint32_t pose, uint32_t var, uint32_t* v, uint32_t* acts)
{
    static const uint8_t len[16] = { 0, 4, 8, 8, 8, 4, 4, 4, 20, 16, 68, 68, 4, 0, 4, 4 };
    const uint32_t t = pose ? SGL4(SGA(pose, 8)) : 0u;
    *v = *acts = 0;
    if (!t) return 1;
    const uint8_t* const q = SKM(t);
    uint32_t lo = 0, hi = SGL2(q), mode = 0; const uint32_t n = hi;
    while (lo < hi) { const uint32_t m = (lo + hi) >> 1; if (SGL2(q + 4 + 4 * m) < var) lo = m + 1u; else hi = m; }
    if (lo == n || SGL2(q + 4 + 4 * lo) != var) return 1;
    const uint8_t* c = q + 4u * SGL2(q + 6 + 4 * lo);
    for (int i = 0; i < 64; i++) {
        const uint32_t w = SGL4(c), k = w >> 28;
        if (!k) { *v = w; return !mode && !(w >> 27); }
        if (!len[k]) return 0;
        if (k == 1u) mode = w & 0x0FFFFFFFu, mode -= 0x1700u;
        else if (k == 12u) { const uint32_t m = w >> 25 & 7u; if (((w & 0x1FFFFFFu) + m) * 4u > SKEPT_TIME - (SKEPT_BRANCH - 0x850u)) return 0; *acts |= 6u; c += 4u * m; }
        else if (k != 14u) *acts |= mode ? 2u : 1u;                /* (14: a matrix of the instance's into the procedure's frame) */
        if (mode > 3u) return 0;
        c += len[k];
    }
    return 0;
}
/* A choice by something of the pass (numbers from 10000 on). */
SG_FN int skm_answer_pass(spu_context* ctx, uint32_t var, uint32_t kind)
{
    const uint32_t a = SGL2(SGC(SKEPT_STATE + SK_ST_PASS + 8)), b = SGL2(SGC(SKEPT_STATE + SK_ST_PASS + 12)), c = SGL2(SGC(SKEPT_STATE + SK_ST_PASS + 14));
    if (var == 10000u) return a == 1u ? 1 : kind == 5u ? 2 : 0;
    if (var == 10001u) return kind == 1u || kind == 4u ? 1 : kind == 2u ? 2 : 0;
    return var != 10002u || a != 1u ? 0 : !c ? 1 : b == 1u ? 2 : 0;
}
/* The steps of a script that skm_simple has been through, with these answers. 0: too many, or it does something else than thought. (Whether it is
 * the way the program goes shows when the list is learned: every part has to come in turn, and the same matrix with the same number.) */
static __attribute__((noinline)) int skm_plan_make(spu_context* ctx, uint32_t ea, uint32_t n, uint32_t pose, uint32_t kind, skm_plan* o)
{
    const uint8_t* const d = SKM(ea);
    uint8_t at[16] = { 0 }, aside = 0;                             /* at: which matrix is on each floor of the stack */
    uint32_t top = 0, rest = 0, rests = 0, i = 0; int on = 0;      /* on: between 46 and 47 */
    struct { uint8_t how, a, b; int16_t n; } made[32]; uint32_t nm = 1;
    memset(o, 0, sizeof *o); memset(made, 0, sizeof made);
#define SKM_MADE(how_, a_, b_, n_) do { uint32_t j_ = 1; \
        while (j_ < nm && !(made[j_].how == (how_) && made[j_].a == (a_) && made[j_].b == (b_) && made[j_].n == (int16_t)(n_))) j_++; \
        if (j_ == nm) { if (nm == 32u) return 0; made[nm].how = (how_); made[nm].a = (a_); made[nm].b = (b_); made[nm++].n = (int16_t)(n_); } \
        at[top] = (uint8_t)j_; } while (0)
#define SKM_STEP(op_, arg_, e1_) do { if (o->n >= SKM_STEPS) return 0; skm_step* const s_ = &o->s[o->n++]; s_->op = (op_); s_->ctx = 0; s_->arg = (int16_t)(arg_); s_->e1 = (uint16_t)(e1_); } while (0)
#define SKM_PART(idx_, e1_) do { uint32_t c_ = 0; \
        while (c_ < o->n_ctx && !(o->ctx[c_].mat == at[top] && o->ctx[c_].rest == rest)) c_++; \
        if (c_ == o->n_ctx) { if (c_ == SKM_CTX) return 0; o->ctx[c_].mat = at[top]; o->ctx[c_].rest = (uint8_t)rest; o->n_ctx++; } \
        if (o->parts++ >= SKM_PARTS) return 0; \
        SKM_STEP(SKO_PART, idx_, e1_); o->s[o->n - 1u].ctx = (uint8_t)c_; } while (0)
    for (uint32_t steps = 0; steps < 2048u; steps++) {
        if (i + 8u > n && i >= n) return 0;
        const uint32_t w = SGL2(d + i + 1);                        /* (behind the end of a script lies more memory) */
        uint32_t v, acts;
        switch (d[i]) {
        case 0x00: o->n_mat = nm; return !top;
        case 0x05: {
            const uint32_t c = d[i + 3];
            int go;
            if (w < 10000u) {
                if (!skm_answer(ctx, pose, w, &v, &acts)) return 0;
                go = (int)v;
                if (acts) { SKM_STEP(acts & 4u ? SKO_VARS : SKO_VAR, w, 0); if (acts & 1u) SKM_MADE(3, at[top], 0, w); if (acts & 2u) { if (rests == 255u) return 0; rest = ++rests; } }
            } else go = skm_answer_pass(ctx, w, kind);
            i += 4u;
            if ((int)c > go) { i += 2u * (uint32_t)go; i += 2u + (uint32_t)(int32_t)(int16_t)SGL2(d + i); }
            else i += 2u * c;
            break;
        }
        case 0x06: case 0x07:
            v = d[i] == 0x06u ? d[i + 1] : w;
            { uint32_t a; if (!skm_answer(ctx, pose, v, &a, &acts)) return 0; }
            if (acts) { SKM_STEP(acts & 4u ? SKO_VARS : SKO_VAR, v, 0); if (acts & 1u) SKM_MADE(3, at[top], 0, v); if (acts & 2u) { if (rests == 255u) return 0; rest = ++rests; } }
            i += d[i] == 0x06u ? 2u : 3u;
            break;
        case 0x09: i += 2u + d[i + 1]; break;
        case 0x0A: case 0x41: i += 3u + (uint32_t)(int32_t)(int16_t)w; break;
        case 0x0E: if (++top == 16u) return 0; at[top] = at[top - 1u]; SKM_STEP(SKO_PUSH, 0, 0); i++; break;
        case 0x0F: if (!top) return 0; top--; SKM_STEP(SKO_POP, 0, 0); i++; break;
        case 0x3B: SKM_PART(d[i + 1], d[i + 2]); i += 3u; break;
        case 0x3C: SKM_PART(w, SGL2(d + i + 3)); i += 5u; break;
        case 0x3E:
            if (++top == 16u) return 0;
            at[top] = at[top - 1u]; SKM_STEP(SKO_BONE, w, 0); i += 3u;
            if (!on) break;
            if ((int16_t)w < 0 && at[top] && made[at[top]].how == 1u) at[top] = aside;
            else SKM_MADE(2, at[top], aside, (int16_t)w < 0 ? -1 : (int16_t)w);
            break;
        case 0x46: aside = at[top]; on = 1; SKM_MADE(1, 0, 0, 0); SKM_STEP(SKO_SAVE, 0, 0); i++; break;
        case 0x47: at[top] = aside; on = 0; SKM_STEP(SKO_BACK, 0, 0); i++; break;
        case 0x4A: {
            const uint32_t c = d[i + 1], e = SGL2(d + i + 2u + 2u * c);
            for (uint32_t j = 0; j < c; j++) SKM_PART(SGL2(d + i + 2u + 2u * j), e);
            i += 4u + 2u * c;
            break;
        }
        default: return 0;
        }
    }
#undef SKM_MADE
#undef SKM_STEP
#undef SKM_PART
    return 0;
}

SG_FN float skm_f(const uint8_t* p) { const uint32_t w = SGL4(p); float f; memcpy(&f, &w, 4); return f; }
/* The matrix the boxes are tested with, and where the eye stands in the model's space, as the program makes them. */
static __attribute__((noinline)) void skm_view(spu_context* ctx, uint32_t fr)
{
    memcpy(sk.vm, SGC(SKL(SKEPT_CMD + SK_CM_MODE + 8) & 0x3FFF0u), 64);
    uint32_t r[16]; memset(r, 0, sizeof r);
    r[1] = fr; r[3] = SKEPT_CMD + 0x880u;
    const uint8_t* q = SGA(SKC_mvp(r), 0);
    for (int c = 0; c < 4; c++) for (int l = 0; l < 4; l++) sk.mvp[c][l] = skm_f(q + 16 * c + 4 * l);
    r[1] = fr; r[3] = SKEPT_CMD + 0x880u; r[4] = SKL(SKEPT_CMD + SK_CM_MODE);
    q = SGA(SKC_inverse(r), 0);
    for (int l = 0; l < 4; l++) sk.eye[l] = skm_f(q + 48 + 4 * l);
    sk.view = 1;
}
/* Is a part's box looked at at all? Not in passes that say so, not for models that say so. */
SG_FN int skm_boxed(spu_context* ctx, const skm_part* p, uint32_t pose) { return p->corners && !(SKL(SKEPT_BRANCH) & 1u) && !(pose && (SGL4(SGA(pose, 28)) >> 16 & 1u)); }
/* Is a part in the picture? Its box, then the cone from within which nothing of it is seen. */
SG_FN int skm_box(spu_context* ctx, const skm_part* p, uint32_t pose)
{
    if (pose && (SGL4(SGA(pose, 28)) >> 16 & 1u)) return 1;
    if (skm_boxed(ctx, p, pose)) {
        typedef float v4 __attribute__((vector_size(16)));
        typedef int32_t i4 __attribute__((vector_size(16)));
        const uint8_t* q = SKM(p->corners);
        v4 m[4]; memcpy(m, sk.mvp, 64);
        i4 over = { -1, -1, -1, -1 }, under = over;
        for (int i = 0; i < 8; i++, q += 12) {
            const v4 o = m[2] * skm_f(q + 8) + (m[1] * skm_f(q + 4) + (m[0] * skm_f(q) + m[3])), w = { o[3], o[3], o[3], o[3] };
            over &= o > w; under &= -w > o;
        }
        if (over[0] | over[1] | over[2] | under[0] | under[1] | under[2]) return 0;
    }
    if (p->cone) {
        const uint8_t* const q = SKM(p->cone);
        const float c = skm_f(q + 24);
        if (c != 0.0f) {
            const float x = sk.eye[0] - skm_f(q), y = sk.eye[1] - skm_f(q + 4), z = sk.eye[2] - skm_f(q + 8), l = x * x + y * y + z * z;
            if (x * skm_f(q + 12) + y * skm_f(q + 16) + z * skm_f(q + 20) > c * (l > 0.0f ? __builtin_sqrtf(l) : 0.0f)) return 0;
        }
    }
    return 1;
}
/* Is anything of a part of a model to be seen? As skm_box; and a car's part that has no box of its own has its pieces' (left, right, above, below: what lies
 * in front of or behind a shadow map's space counts there). */
SG_FN int skm_sees(spu_context* ctx, const skm_part* p, uint32_t pose)
{
    if (!skm_box(ctx, p, pose)) return 0;
    if (!p->car || skm_boxed(ctx, p, pose) || (SKL(SKEPT_BRANCH) & 1u)) return 1;
    typedef float v4 __attribute__((vector_size(16)));
    typedef int32_t i4 __attribute__((vector_size(16)));
    v4 m[4]; memcpy(m, sk.mvp, 64);
    i4 over = { -1, -1, -1, -1 }, under = over;
    for (int i = 0; i < 8; i++) {
        const v4 o = m[2] * p->box[i & 4 ? 5 : 2] + (m[1] * p->box[i & 2 ? 4 : 1] + (m[0] * p->box[i & 1 ? 3 : 0] + m[3])), w = { o[3], o[3], o[3], o[3] };
        over &= o > w; under &= -w > o;
    }
    return !(over[0] | over[1] | under[0] | under[1]);
}
/* What a part's flags and layer say for this kind of pass, whatever the camera does. */
SG_FN int skm_never(spu_context* ctx, uint32_t part, uint32_t idx, uint32_t kind)
{
    const uint32_t st = SKEPT_STATE, f = SGL2(SGA(part, 0)) >> 4, layer = SGL1(SGA(part, 6));
    const int32_t lo = (int16_t)SGL2(SGC(st + 0x28)), hi = (int16_t)SGL2(SGC(st + 0x2A)), l0 = (int16_t)SGL2(SGC(st + 0x24)), l1 = (int16_t)SGL2(SGC(st + 0x26));
    if (!(f & 4u) || lo > (int32_t)idx || (int32_t)idx > hi) return 1;
    if ((kind == 1u && (f & 0x200u)) || (kind == 2u && !(f & 0x200u))) return 1;
    if (SGL2(SGC(st + 0x20)) == 1u ? !(f & 0xF80u) : (f & 0x400u) != 0) return 1;
    return l0 > (int32_t)layer || (int32_t)layer > l1;
}

/* The program is at a part, before its own tests. */
static int skept_send(spu_context* ctx, uint32_t fr, const skm_one* o, uint32_t s);
static __attribute__((noinline)) void skept_test(spu_context* ctx, uint32_t sp, uint32_t part, uint32_t idx, uint32_t kind, uint32_t pose, uint32_t head, uint32_t e1)
{
    const uint32_t i = sk.ci++, ea = SGL4(SGA(head, 56)) + idx * 48u;
    skm_part* p;
    sk.pp = NULL; sk.force = sk.skip = 0;
    if (sk.run && i < sk.cur->n && sk.run->of[i] != 0xFFu && !(sk.bad >> sk.run->of[i] & 1u)) {     /* in a model: it is sent where its first part stands */
        const uint32_t g = sk.run->of[i];
        if (sk.cur->p[i].ea != ea || sk.cur->p[i].e1 != e1) sk.odd = 1;
        if (!(sk.runs >> g & 1u)) { sk.runs |= 1u << g; (void)skept_send(ctx, sp - 0x100u, sk.run, g); }
        sk.skip = 1;
        return;
    }
    uint32_t c = 0;                                                /* a part has its place in the plan, */
    if (sk.learn && sk.pl) {
        const skm_plan* const l = sk.pl;
        while (sk.ps < l->n && l->s[sk.ps].op != SKO_PART) sk.ps++;
        if (sk.ps >= l->n || l->s[sk.ps].arg != (int16_t)idx || l->s[sk.ps].e1 != (uint16_t)e1) { sk.odd = 1; return; }
        c = l->s[sk.ps++].ctx;
    } else if (sk.pl) { if (i >= sk.cur->n) { sk.odd = 1; return; } c = sk.cur->p[i].ctx; }
    {   /* ... and the same matrix has the same number (0 and -0 are the same) */
        const uint32_t m = sk.pl ? sk.pl->ctx[c].mat : 0u;
        const uint8_t *const a = SGC(SKL(SKEPT_CMD + SK_CM_MODE + 8) & 0x3FFF0u), *const b = (const uint8_t*)sk.mat[m];
        if (!(sk.mats >> m & 1u)) { memcpy(sk.mat[m], a, 64); sk.mats |= 1u << m; }
        else if (memcmp(a, b, 64)) for (int k = 0; k < 16; k++) if (skm_f(a + 4 * k) != skm_f(b + 4 * k)) { sk.odd = 1; return; }
        if (sk.pl && (!sk.view || memcmp(sk.vm, a, 64))) skm_view(ctx, sp - 0x100u);
    }
    if (sk.learn) {
        if (i >= SKM_PARTS || !part) { sk.odd = 1; return; }
        p = &sk.learn[i];
        memset(p, 0, sizeof *p);
        p->ea = ea; p->e1 = e1; p->ctx = (uint8_t)c;
    } else {
        if (i >= sk.cur->n || sk.cur->p[i].ea != ea || sk.cur->p[i].e1 != e1) { sk.odd = 1; return; }
        p = &sk.cur->p[i];
    }
    const uint32_t n = SGL1(SGA(part, 7)), corners = n ? SGL4(SGA(part, 40)) : 0u, cone = SGL4(SGA(part, 44));
    const int never = skm_never(ctx, part, idx, kind);
    if (p->corners != corners || p->cone != cone) { p->state = SKP_NEW; p->corners = corners; p->cone = cone; }
    if (never) __atomic_store_n(&p->state, SKP_NEVER, __ATOMIC_RELEASE);
    else if (p->state == SKP_NEVER) __atomic_store_n(&p->state, SKP_NEW, __ATOMIC_RELEASE);
    if ((n && (n != 8u || !corners)) || (SGL2(SGA(part, 0)) & 0x8000u)) __atomic_store_n(&p->state, SKP_PLAIN, __ATOMIC_RELEASE);
    sk.box = skm_box(ctx, p, pose);
    sk.force = SKEPT_WHOLE && skept_mode == 1 && !sk.box && (__atomic_load_n(&p->state, __ATOMIC_RELAXED) == SKP_NEW || __atomic_load_n(&p->due, __ATOMIC_RELAXED));
    sk.pp = p;
}

/* A car's part of a list: is it still what its key was made from? */
SG_FN int skm_car(spu_context* ctx, uint32_t fr, const skm_part* p)
{
    uint64_t c; float b[6];
    return skept_car(ctx, fr, SKM(p->ea), sk.level, sk.head, &c, b) == 1 && c == p->cars;
}

/* The model from its list. 0: something is missing, the program has to go through it. */
static __attribute__((noinline)) int skept_walk(spu_context* ctx, uint32_t fr, skm_list* l, uint32_t pose, uint32_t kind)
{
    struct { uint64_t key; const skept_vals* v; uint32_t slot, serial, i; } see[SKM_PARTS];
    uint32_t m = 0;
    if (!sk.view) skm_view(ctx, fr);
    for (uint32_t i = 0; i < l->n; i++) {
        const skm_part* const p = &l->p[i];
        const int state = __atomic_load_n(&p->state, __ATOMIC_ACQUIRE);
        if (state == SKP_NEVER || !skm_box(ctx, p, pose)) continue;
        if (state == SKP_PLAIN && !__atomic_load_n(&l->one[0], __ATOMIC_RELAXED) && !__atomic_load_n(&l->one[1], __ATOMIC_RELAXED) && ++l->vain > 8u) l->off = rsx_kept_pictures() | 1u;        /* (after a while it is looked at anew) */
        if (state != SKP_KNOWN || skm_data(p, SKM(p->ea)) != p->data) { SKEPT_WHY_TOO(state != SKP_KNOWN ? 40 + state : 44); return 0; }
        if (p->car && !skm_car(ctx, fr, p)) { SKEPT_WHY_TOO(51); if (++l->vain > 8u) l->off = rsx_kept_pictures() | 1u; return 0; }
        see[m].key = __atomic_load_n(&p->key, __ATOMIC_RELAXED);
        see[m++].i = i;
    }
    l->vain = 0;
#if SKEPT_WHOLE
    for (uint32_t i = 0; i < l->n; i++) {         /* those outside the picture that a refused model waits for: the program writes them unseen */
        skm_part* const p = &l->p[i];
        uint32_t slot;
        if (!__atomic_load_n(&p->due, __ATOMIC_RELAXED) || __atomic_load_n(&p->state, __ATOMIC_ACQUIRE) != SKP_KNOWN || skm_box(ctx, p, pose)) continue;
        const int what = rsx_scene_ask(p->key, kind, &slot);
        if (what == RSX_SCENE_KEPT) __atomic_store_n(&p->due, 0, __ATOMIC_RELAXED);
        if (what != RSX_SCENE_RECORD) continue;
        sk.gk[sk.given++] = p->key;
        if (sk.given == 8) break;
    }
    if (sk.given) { SKEPT_WHY_TOO(45); return 0; }
#endif
    if (!m) { sk.c[SKN_EMPTY]++; return 1; }
    for (uint32_t i = 0; i < m; i++) {
        const int what = rsx_scene_ask(see[i].key, kind, &see[i].slot);
        if (what == RSX_SCENE_RECORD && sk.given < 8) sk.gk[sk.given++] = see[i].key;
        if (what != RSX_SCENE_KEPT) { SKEPT_WHY_TOO(45); return 0; }
    }
    skept_env_now(ctx, pose);
    for (uint32_t i = 0; i < m; i++) {
        const skm_part* const p = &l->p[see[i].i];
        const skept_vals* const v = skept_values(ctx, fr, p->shader, pose, p->e1, l->z1, l->w120);
        if (v->what != SKV_OK || v->vhash != p->vhash) { SKEPT_WHY_TOO(46); return 0; }       /* another shader pair by now */
        see[i].v = v; see[i].serial = v->serial;
    }
    for (uint32_t i = 0; i < m; i++) if (see[i].v->serial != see[i].serial) return 0;      /* (more shader pairs than there is room for) */
    skept_due(ctx, fr);
    for (uint32_t i = 0; i < m; i++) if (!skept_draw(ctx, fr, see[i].v, see[i].key, see[i].slot)) break;
    skept_drawn(ctx, fr, see[m - 1].v->bit);
    sk.c[SKN_ASKED] += m; sk.c[SKN_LISTED] += m; sk.c[SKN_WHOLE]++;
    return 1;
}

/* ---- a model as one command */
#if SKEPT_WHOLE
static uint32_t skg_lab[SKG_ROWS], skg_n, skg_own[64], skg_own_n, skg_ver = 1;      /* the pass's rows, by label; labels found to be the object's */

#define SKG_CLIP 0x400000FCu                        /* the matrix the boxes are tested with: four rows, x, y, z, w = row . (point, 1) */
#define SKG_MVP  0x40000010u                        /* the vertex programs have the same: matrix 4 */
/* The row of the pass that has this label; matrices take four at once, one behind the other. ~0: there is no room. */
static uint32_t skg_row(uint32_t lab)
{
    const uint32_t four = lab & 0x40000000u ? 3u : 0u, first = lab & ~four;
    uint32_t n = __atomic_load_n(&skg_n, __ATOMIC_ACQUIRE);
    for (uint32_t i = 0; i < n; i++) if (skg_lab[i] == first) return i + (lab & four);
    skm_take();
    n = skg_n;
    uint32_t at = ~0u;
    for (uint32_t i = 0; i < n; i++) if (skg_lab[i] == first) at = i;
    if (at == ~0u && n + four < SKG_ROWS) {
        at = n;
        for (uint32_t i = 0; i <= four; i++) skg_lab[n + i] = first + i;
        __atomic_store_n(&skg_n, n + four + 1u, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&skm_lock, 0u, __ATOMIC_RELEASE);
    return at == ~0u ? ~0u : at + (lab & four);
}
SG_FN int skg_is_own(uint32_t lab)
{
    if (lab & 0x40000000u) { const uint32_t m = lab >> 2 & 15u; return m != 1u && m != 2u && m != 3u && m != 6u; }        /* the model's matrix, and what is made with it */
    if ((lab & SK_LAB_OWN) || SK_LAB_ONE(lab)) return 1;
    for (uint32_t i = 0, n = __atomic_load_n(&skg_own_n, __ATOMIC_ACQUIRE); i < n; i++) if (skg_own[i] == lab) return 1;
    return 0;
}
/* A formula that was taken for the pass's gave two models different values: it is the object's. */
static void skg_found(uint32_t row)
{
    const uint32_t lab = skg_lab[row];
    skm_take();
    if (!skg_is_own(lab) && skg_own_n < 64u) { skg_own[skg_own_n] = lab; __atomic_store_n(&skg_own_n, skg_own_n + 1u, __ATOMIC_RELEASE); __atomic_add_fetch(&skg_ver, 1u, __ATOMIC_RELEASE); }
    __atomic_store_n(&skm_lock, 0u, __ATOMIC_RELEASE);
}
/* Labels that have another value under another matrix of the same car though they aren't made from the model's: what a wheel sets beside its own
 * (its spin, a matrix in the wheel's place). Each pair {matrix, rest} has its own row for them. Matrices are named by their first row. */
static uint32_t skg_vary[64], skg_vary_n, skg_vver = 1, skg_alone;  /* alone: the boxes' matrix isn't the vertex programs' */
SG_FN uint32_t skg_first(uint32_t lab) { return lab & 0x40000000u ? lab & ~3u : lab; }
SG_FN int skg_varies(uint32_t lab)
{
    lab = skg_first(lab);
    for (uint32_t i = 0, n = __atomic_load_n(&skg_vary_n, __ATOMIC_ACQUIRE); i < n; i++) if (skg_vary[i] == lab) return 1;
    return 0;
}
static void skg_found_vary(uint32_t lab)
{
    skm_take();
    if (!skg_varies(lab) && skg_vary_n < 64u) { skg_vary[skg_vary_n] = skg_first(lab); __atomic_store_n(&skg_vary_n, skg_vary_n + 1u, __ATOMIC_RELEASE); __atomic_add_fetch(&skg_vver, 1u, __ATOMIC_RELEASE); }
    __atomic_store_n(&skm_lock, 0u, __ATOMIC_RELEASE);
}

SG_FN uint64_t skm_one_data(const skm_one* o)
{
    uint64_t h[4] = { 1, 2, 3, 4 };
    for (uint32_t i = 0; i < o->n_at; i++) sk_hash4(h, SKM(o->at[i].ea), o->at[i].n);
    return sk_mix(sk_mix(sk_mix(h[0], h[1]), h[2]), h[3]);
}

/* The steps of a plan, up to the first part under a matrix that hasn't been there: its number, -1: all are done. Without a plan there is one: 0. */
static int skm_next(spu_context* ctx, uint32_t fr, const skm_plan* pl, uint32_t pose, uint32_t* at, uint32_t* seen)
{
    const uint32_t mv = SKEPT_CMD + SK_CM_MOVED;
    uint32_t r[16];
    if (!pl) return (*at)++ ? -1 : 0;
    while (*at < pl->n) {
        const skm_step s = pl->s[(*at)++];
        if (s.op == SKO_PART) { if (*seen >> s.ctx & 1u) continue; *seen |= 1u << s.ctx; return s.ctx; }
        memset(r, 0, sizeof r);
        r[1] = fr; r[3] = SKEPT_STATE;
        switch (s.op) {
        case SKO_PUSH: SKC_push(r); break;
        case SKO_POP: SKC_pop(r); break;
        case SKO_SAVE: SKC_save(r); break;
        case SKO_BACK: SKC_back(r); break;
        case SKO_BONE: SKC_push(r); r[4] = (uint32_t)(int32_t)s.arg; SKC_bone(r); break;
        default: r[4] = pose; r[5] = (uint32_t)(int32_t)s.arg; (void)SKC_var(r); if (s.op == SKO_VARS) sk.env = 0; break;
        }
        sk.moved[0] |= SKL(mv); sk.moved[1] |= SKL(mv + 4);        /* (what is made from the matrices takes its bit away again) */
    }
    return -1;
}
/* What a plan's steps change, so that the program can go through the script itself after all. */
#define SKM_VARS (SKEPT_TIME - (SKEPT_BRANCH - 0x850u))
typedef struct { uint8_t st[0xB0 - SK_ST_BITS], ms[0x60], m[4][64], vars[0xA00]; } skm_kept;
SG_FN void skm_keep(spu_context* ctx, skm_kept* k)
{
    const uint32_t ms = SKEPT_CMD + SK_CM_MODE;
    memcpy(k->st, SGC(SKEPT_STATE + SK_ST_BITS), sizeof k->st); memcpy(k->ms, SGC(ms), sizeof k->ms);
    for (int i = 0; i < 4; i++) memcpy(k->m[i], SGC(SKL(ms + 8 + 16 * i) & 0x3FFF0u), 64);
    memcpy(k->vars, SGC(SKEPT_BRANCH - 0x850u), SKM_VARS);
    sk.moved[0] = sk.moved[1] = 0;
}
SG_FN void skm_back(spu_context* ctx, const skm_kept* k)
{
    const uint32_t ms = SKEPT_CMD + SK_CM_MODE, mv = SKEPT_CMD + SK_CM_MOVED;
    memcpy(SGC(SKEPT_STATE + SK_ST_BITS), k->st, sizeof k->st); memcpy(SGC(ms), k->ms, sizeof k->ms);
    for (int i = 0; i < 4; i++) memcpy(SGC(SKL(ms + 8 + 16 * i) & 0x3FFF0u), k->m[i], 64);
    memcpy(SGC(SKEPT_BRANCH - 0x850u), k->vars, SKM_VARS);
    SKS(mv, SKL(mv) | sk.moved[0]); SKS(mv + 4, SKL(mv + 4) | sk.moved[1]);        /* what was made from the others is out of date */
    SKS(SKEPT_CMD + SK_CM_DIRTY, SKL(SKEPT_CMD + SK_CM_DIRTY) | 1u);
    sk.env = 0; sk.view = 0;
}
_Static_assert(sizeof ((skm_kept*)0)->vars >= SKM_VARS, "variables");
SG_FN void skm_look(spu_context* ctx, uint32_t fr)
{
    if (!sk.view || memcmp(sk.vm, SGC(SKL(SKEPT_CMD + SK_CM_MODE + 8) & 0x3FFF0u), 64)) skm_view(ctx, fr);
}
SG_FN void skm_clip_row(uint8_t w[16], uint32_t k) { for (uint32_t c = 0; c < 4; c++) { uint32_t b; memcpy(&b, &sk.mvp[c][k], 4); SGS4(w + 4 * c, b); } }

/* Can this part be in a model now? */
SG_FN int skg_in(const skm_part* p, uint32_t now) { return __atomic_load_n(&p->state, __ATOMIC_ACQUIRE) == SKP_KNOWN && (!p->loose || (int32_t)(now - p->loose) >= 0); }
/* The list in the renderer's form. NULL: a part has no key yet, or it doesn't fit.
 * Other jobs draw from the same list meanwhile, and what a part is changes under this one: its room is what the first count says, so nothing may
 * come in later. `in` says which parts were counted; from there on one can only fall out of it. (Asked again each time, a car's part that another job
 * had just got to know went behind the ends of q, o->at and o->c.) */
typedef struct { uint64_t vhash; uint32_t shader, e1, n; uint8_t ctx; uint32_t lab[RSX_SCENE_MAX_ROWS]; uint8_t v[RSX_SCENE_MAX_ROWS][16]; } skg_set;
typedef struct { uint32_t n; struct { uint32_t lab, sym; } r[SKG_OWN]; } skg_names;
/* The number of an own row, new ones behind the others; ~0: no room. sym: which of the values this label has in the list */
static uint32_t skg_name(skg_names* o, uint32_t lab, uint32_t sym)
{
    const uint32_t f = lab & 0x40000000u ? 3u : 0u, w = lab & ~f;
    uint32_t k = 0;
    while (k < o->n && !(o->r[k].lab == w && o->r[k].sym == sym)) k++;
    if (k == o->n) { if (k + f >= SKG_OWN) return ~0u; for (uint32_t z = 0; z <= f; z++) { o->r[o->n].lab = w + z; o->r[o->n++].sym = sym; } }
    return k + (lab & f);
}
/* Which row a label's value is, under a matrix of the list's. */
static uint32_t skg_where(skg_names* o, uint32_t lab, const skm_plan* pl, uint32_t c, int track)
{
    const int own = skg_is_own(lab);
    uint32_t r = ~0u;
    if (pl && !SK_LAB_ONE(lab) && skg_varies(lab)) r = skg_name(o, lab, 0x100u + c);
    else {
        if (!own) r = skg_row(lab); else if (track && !SK_LAB_ONE(lab)) r = skg_row(lab | SK_LAB_TRACK);
        if (r != ~0u) return r;
        r = skg_name(o, lab, own && pl && !SK_LAB_ONE(lab) ? pl->ctx[c].mat : 0u);
    }
    return r == ~0u ? r : 0x8000u | r;
}
/* Into which model the next part goes: how its values and its boxes' matrix are named. 0: it doesn't fit any more. */
static int skg_add(skm_one* o, skg_names* nm, const skg_set* t, const skm_plan* pl, uint32_t g, int track, uint32_t* pair, uint32_t* clip)
{
    uint32_t c = 0, k = 0;
    while (c < o->n && !(o->c[c].seg == g && o->c[c].shader == t->shader && o->c[c].e1 == t->e1 && o->c[c].ctx == t->ctx)) c++;
    if (c == o->n) {
        for (uint32_t i = 0; i < t->n; i++) { const uint32_t w = skg_where(nm, t->lab[i], pl, t->ctx, track); if (w == ~0u) return 0; o->c[c].from[i] = (uint16_t)w; if (w < 0x8000u && w >= o->n_pass) o->n_pass = w + 1u; }
        o->c[c].vhash = t->vhash; o->c[c].shader = t->shader; o->c[c].e1 = t->e1; o->c[c].n = t->n; o->c[c].seg = (uint8_t)g; o->c[c].ctx = t->ctx;
    }
    while (k < o->n_clip && !(o->clip[k].seg == g && o->clip[k].ctx == t->ctx)) k++;
    if (k == o->n_clip) {
        if (k == SKM_SEGS + SKM_CTX) return 0;
        const uint32_t w = skg_where(nm, pl && !__atomic_load_n(&skg_alone, __ATOMIC_RELAXED) ? SKG_MVP : SKG_CLIP, pl, t->ctx, track); if (w == ~0u) return 0;
        if (w < 0x8000u && w + 4u > o->n_pass) o->n_pass = w + 4u;
        o->clip[k].seg = (uint8_t)g; o->clip[k].ctx = t->ctx; o->clip[k].row = (uint16_t)w; o->n_clip++;
    }
    if (c == o->n) o->n++;
    *pair = c; *clip = o->clip[k].row;
    return 1;
}
static __attribute__((noinline)) skm_one* skept_make(spu_context* ctx, uint32_t fr, skm_list* l, uint32_t pose, uint32_t kind, int track)
{
    const uint32_t now = rsx_kept_pictures(), ver = __atomic_load_n(&skg_ver, __ATOMIC_ACQUIRE), vver = __atomic_load_n(&skg_vver, __ATOMIC_ACQUIRE), gen = __atomic_load_n(&l->gen, __ATOMIC_ACQUIRE);
    const skm_plan* const pl = l->plan;
    uint32_t m = 0, until = 0, plain = 0; int cars = pl != NULL;
    if (l->n > SKM_PARTS || !l->n || (int32_t)(now - l->wait) < 0) return NULL;
    uint8_t in[SKM_PARTS], of[SKM_PARTS];          /* is a part one of them; which set it has */
    memset(in, 0, sizeof in); memset(of, 0xFF, sizeof of);
    for (uint32_t i = 0; i < l->n && !cars; i++) cars = l->p[i].car;
    for (uint32_t i = 0; i < l->n; i++) {
        const skm_part* const p = &l->p[i]; const int st = __atomic_load_n(&p->state, __ATOMIC_ACQUIRE);
        if (skg_in(p, now)) { in[i] = 1; m++; continue; }
        if (st == SKP_NEVER) continue;
        if (!cars && st == SKP_PLAIN) { plain++; continue; }       /* (a few that change too often to be kept: the others go without them) */
        if (!cars || (st == SKP_NEW && __atomic_load_n(&l->turn, __ATOMIC_RELAXED) < SKEPT_PATIENCE)) return NULL;        /* (a car goes without it) */
        const uint32_t end = st == SKP_KNOWN ? p->loose : (now + 600u) | 1u;                                    /* (one that is new may be known by then) */
        if ((st == SKP_KNOWN || st == SKP_NEW) && (!until || (int32_t)(end - until) < 0)) until = end;
    }
    if (!m || plain * 4u > m) return NULL;
    /* the values under each of its matrices */
    skg_set* const set = (skg_set*)malloc(SK_VALS * sizeof *set);
    skg_names* const nm = (skg_names*)malloc(sizeof *nm);
    skm_kept* const kp = pl ? (skm_kept*)malloc(sizeof *kp) : NULL;
    skm_one* const o = (skm_one*)calloc(1, sizeof *o + (m < 2u * SK_VALS ? m : 2u * SK_VALS) * sizeof o->c[0]);
    rsx_scene_part* const q = (rsx_scene_part*)calloc(m, sizeof *q);
    __typeof__(o->at) at = o ? (__typeof__(o->at))malloc(m * 22u * sizeof *o->at) : NULL;
    uint32_t ns = 0, na = 0, ia = 0, seen = 0; int c, alone = 0;
    int ok = set && nm && o && q && at && (!pl || kp);
    if (ok) {
        if (pl) skm_keep(ctx, kp);
        while (ok && (c = skm_next(ctx, fr, pl, pose, &ia, &seen)) >= 0) {
            skept_env_now(ctx, pose);
            uint8_t w[16];
            for (uint32_t i = 0; ok && i < l->n; i++) {
                const skm_part* const p = &l->p[i];
                if (p->ctx != c || !in[i]) continue;
                if (!skg_in(p, now)) { in[i] = 0; continue; }
                uint32_t j = 0;
                while (j < ns && !(set[j].ctx == c && set[j].shader == p->shader && set[j].e1 == p->e1)) j++;
                if (j == ns) {
                    const skept_vals* const v = ns < SK_VALS ? skept_values(ctx, fr, p->shader, pose, p->e1, l->z1, l->w120) : NULL;
                    if (!v || v->what != SKV_OK || v->vhash != p->vhash) { ok = 0; break; }
                    skg_set* const t = &set[ns++];
                    t->vhash = v->vhash; t->shader = p->shader; t->e1 = p->e1; t->n = (uint32_t)v->n; t->ctx = (uint8_t)c;
                    memcpy(t->lab, v->lab, 4u * t->n);
                    for (uint32_t k = 0; k < t->n; k++) memcpy(t->v[k], v->row[k].b + 4, 16);
                    if (pl) {                     /* is the boxes' matrix the one the vertex program has? */
                        skm_look(ctx, fr);
                        for (uint32_t k = 0; k < t->n; k++) if (skg_first(t->lab[k]) == SKG_MVP) { skm_clip_row(w, t->lab[k] & 3u); alone |= memcmp(w, t->v[k], 16) != 0; }
                    }
                } else if (set[j].vhash != p->vhash) ok = 0;
                of[i] = (uint8_t)j;
            }
        }
        if (pl) skm_back(ctx, kp);
    }
    if (ok && alone && !__atomic_exchange_n(&skg_alone, 1u, __ATOMIC_ACQ_REL)) __atomic_add_fetch(&skg_vver, 1u, __ATOMIC_RELEASE);
    /* one label, two values: per matrix, not the pass's */
    if (ok && pl) for (uint32_t i = 0; i < ns; i++) for (uint32_t a = 0; a < set[i].n; a++) {
        const uint32_t lab = set[i].lab[a]; const int own = skg_is_own(lab);
        if (SK_LAB_ONE(lab) || skg_varies(lab)) continue;
        for (uint32_t j = 0; j < i; j++) {
            if (own && pl->ctx[set[i].ctx].mat != pl->ctx[set[j].ctx].mat) continue;
            for (uint32_t b = 0; b < set[j].n; b++) if (set[j].lab[b] == lab && memcmp(set[j].v[b], set[i].v[a], 16)) { skg_found_vary(lab); j = i; break; }
        }
    }
    /* which part goes where */
    if (ok) {
        memset(o->of, 0xFF, sizeof o->of);
        o->ver = ver; o->vver = pl ? __atomic_load_n(&skg_vver, __ATOMIC_ACQUIRE) : vver; o->gen = gen; o->until = until;
        nm->n = 0; m = 0;
        int open = 0;                             /* a model that can take another part */
        for (uint32_t i = 0; ok && i < l->n; i++) {
            const skm_part* const p = &l->p[i];
            uint32_t pair, clip;
            if (!in[i] || !skg_in(p, now)) { if (__atomic_load_n(&p->state, __ATOMIC_ACQUIRE) != SKP_NEVER && __atomic_load_n(&p->seen, __ATOMIC_RELAXED)) open = 0; continue; }
            if (of[i] >= ns) { ok = 0; break; }                    /* (its matrix never came) */
            if (o->n >= 2u * SK_VALS) { ok = cars; break; }
            if (open && !skg_add(o, nm, &set[of[i]], pl, o->n_seg - 1u, track, &pair, &clip)) open = 0;
            else if (open) goto in;
            if (o->n_seg == SKM_SEGS) { ok = cars; break; }        /* (the rest one by one) */
            nm->n = 0; o->seg[o->n_seg].first = i; o->seg[o->n_seg].key = 0x6D6F64656Cull ^ l->id ^ (uint64_t)track << 63 ^ (uint64_t)o->n_seg << 48; o->n_seg++;
            if (!skg_add(o, nm, &set[of[i]], pl, o->n_seg - 1u, track, &pair, &clip)) { ok = 0; break; }
            open = 1;
        in:;
            skm_seg* const g = &o->seg[o->n_seg - 1u];
            rsx_scene_part* const t = &q[m++];
            o->of[i] = (uint8_t)(o->n_seg - 1u);
            o->in[i] = (uint8_t)g->n; o->pair[i] = (uint8_t)pair;
            g->n++; g->end = i; g->last = pair; g->n_own = nm->n;
            t->key = __atomic_load_n(&p->key, __ATOMIC_RELAXED); t->kind = kind;
            t->n_from = o->c[pair].n; t->from = o->c[pair].from;
            t->clip = RSX_SCENE_NO_BOX;
            if (skm_boxed(ctx, p, pose)) {
                t->clip = (uint16_t)clip;
                for (int k = 0; k < 24; k++) {
                    const float f = skm_f(SKM(p->corners) + 4 * k);
                    if (k < 3) t->lo[k] = t->hi[k] = f;
                    else { if (f < t->lo[k % 3]) t->lo[k % 3] = f; if (f > t->hi[k % 3]) t->hi[k % 3] = f; }
                }
            } else if (p->car && !(SKL(SKEPT_BRANCH) & 1u)) { t->clip = (uint16_t)clip; memcpy(t->lo, p->box, 12); memcpy(t->hi, p->box + 3, 12); }
            g->key = sk_mix(g->key, t->key);
            if (skm_data(p, SKM(p->ea)) != p->data) { ok = 0; break; }
#define SKM_DO(ea_, n_) do { const uint32_t e_ = (ea_), z_ = (n_); uint32_t k_ = 0; while (k_ < na && at[k_].ea != e_) k_++; if (k_ == na) { at[na].ea = e_; at[na++].n = z_; } } while (0)
            SKM_DO(p->ea, 48u); SKM_EACH(p, SKM_DO);
#undef SKM_DO
        }
        ok = ok && o->n_seg;
    }
    if (ok) {
        o->at = at; o->n_at = na; o->data = skm_one_data(o);
        const rsx_scene_part* t = q;
        for (uint32_t g = 0; ok && g < o->n_seg; t += o->seg[g++].n) {
            o->seg[g].key = sk_mix(sk_mix(o->seg[g].key, o->ver), pl ? o->vver : 0u) | 1u;
            ok = rsx_scene_model_put(o->seg[g].key, t, o->seg[g].n, o->n_pass, o->seg[g].n_own);
            sk.c[SKN_PUT] += (uint32_t)(ok != 0);
            if (ok && !pl) skm_dear(l, 1u + o->seg[g].n / 4u);
        }
    }
    free(q); free(set); free(nm); free(kp);
    if (!ok) { free(o); free(at); l->wait = rsx_kept_pictures() + 60u; return NULL; }
    return o;
}

/* The pass's rows into the commands, with room for all that are known by now. */
SG_FN int skept_pass(spu_context* ctx, uint32_t fr)
{
    const uint32_t cm = SKEPT_CMD, n = __atomic_load_n(&skg_n, __ATOMIC_ACQUIRE);
    uint8_t* const p = skept_room(ctx, fr, RSX_SCENE_WORDS_PASS(n));
    if (!p) return 0;
    SGS4(p, 0x40000000u | (1u + 4u * n) << 18 | RSX_SCENE_M_PASS); SGS4(p + 4, n);
    for (uint32_t i = 0; i < n; i++) if (sk.passe[i]) memcpy(p + 8 + 16 * i, sk.pass[i], 16); else memset(p + 8 + 16 * i, 0, 16);
    sk.pass_n = n; sk.pass_buf = SKL(cm); sk.pass_ea = SKL(cm + SK_CM_EA);
    sk.pass_ls = (uint32_t)(p - SGC(0)) + 8u;
    sk.c[SKN_PASS]++;
    return 1;
}
/* One of them, now that a model needs it: PASS may still lie in the program's buffer or be in main memory already. */
SG_FN void skept_pass_row(spu_context* ctx, uint32_t i, const uint8_t* v)
{
    const uint32_t cm = SKEPT_CMD;
    memcpy(sk.pass[i], v, 16); sk.passe[i] = sk.stage->envp;
    /* Word by word: a buffer is sent up to its last whole 16 bytes, what is behind them moves into the next one, so a row can lie in both. */
    const uint32_t ea = sk.pass_ea + (sk.pass_ls - sk.pass_buf) + 16 * i, buf = SKL(cm), at = SKL(cm + SK_CM_EA), len = SKL(cm + 8) - buf;
    for (uint32_t k = 0; k < 16; k += 4) {
        if (ea + k - at < len) memcpy(SGC((buf + (ea + k - at)) & 0x3FFFFu), v + k, 4);
        else { memcpy(SKM(ea + k), v + k, 4); SKEPT_PATCHED(ea + k, v + k, 4); }
    }
}

/* One value where it belongs. 0: it can't be: a label was taken for something else (the list is made anew, with what is known now). */
static int skg_set1(skm_list* l, const skm_one* o, uint32_t g, uint32_t c, uint32_t lab, uint32_t t, const uint8_t* z)
{
    skm_stage* const st = sk.stage;
    const skm_plan* const pl = l->plan;
    if (t & 0x8000u) {
        const uint32_t k = t & 0x7FFFu;
        if (st->have[g][k] && memcmp(st->own[g][k], z, 16)) {      /* two shader pairs, one name, two values */
            if (pl && lab == SKG_CLIP) { if (!__atomic_exchange_n(&skg_alone, 1u, __ATOMIC_ACQ_REL)) __atomic_add_fetch(&skg_vver, 1u, __ATOMIC_RELEASE); }
            else if (pl && !SK_LAB_ONE(lab) && !skg_varies(lab)) skg_found_vary(lab);
            else { l->wait = rsx_kept_pictures() + 600u; __atomic_add_fetch(&l->gen, 1u, __ATOMIC_RELAXED); }
            return 0;
        }
        st->have[g][k] = 1; memcpy(st->own[g][k], z, 16);
        return 1;
    }
    const int rest = pl && pl->ctx[c].rest;       /* a wheel has set something of its own */
    if (sk.passe[t]) {
        if (!memcmp(sk.pass[t], z, 16)) return 1;
        if (rest && !st->other) { skg_found_vary(lab); return 0; }
        if (sk.passe[t] == sk.envp && !(skg_lab[t] & SK_LAB_TRACK)) { if (pl && c) skg_found_vary(lab); else skg_found(t); return 0; }
        st->again = st->other = 1;                                 /* another value than the models before had */
    }
    if (st->at[t]) {
        if (!memcmp(st->fill[st->at[t] - 1].v, z, 16)) return 1;
        if (pl) skg_found_vary(lab);
        else if (skg_lab[t] & SK_LAB_TRACK) { l->wait = rsx_kept_pictures() + 600u; __atomic_add_fetch(&l->gen, 1u, __ATOMIC_RELAXED); }
        else skg_found(t);
        return 0;
    }
    st->fill[st->nf].to = t; memcpy(st->fill[st->nf++].v, z, 16); st->at[t] = (uint8_t)st->nf;
    (void)o;
    return 1;
}
/* The pass's rows, before the first model that needs them. */
static int skept_send_pass(spu_context* ctx, uint32_t fr)
{
    skm_stage* const st = sk.stage;
    if (st->passed) return 1;
    st->passed = 1;
    if (!st->again) { for (uint32_t i = 0; i < st->nf; i++) skept_pass_row(ctx, st->fill[i].to, st->fill[i].v); return 1; }
    for (uint32_t i = 0; i < st->nf; i++) { memcpy(sk.pass[st->fill[i].to], st->fill[i].v, 16); sk.passe[st->fill[i].to] = st->envp; }
    sk.pass_no += (uint32_t)(st->other || !sk.pass_n);             /* (what stood in it stands in the new one too, but for other values) */
    return skept_pass(ctx, fr);
}
static int skept_send(spu_context* ctx, uint32_t fr, const skm_one* o, uint32_t s)
{
    const skm_seg* const g = &o->seg[s];
    skm_stage* const st = sk.stage;
    if (!st->shown[s]) { sk.c[SKN_UNSEEN] += g->n; return 1; }
    /* The program goes on with what the last part leaves in 0x142C. The renderer may draw one that isn't seen or not, so both have to leave the same. */
    if (st->bit[o->pair[st->end[s]]] != st->bit[g->last] && (st->hide[s][o->in[g->end] >> 5] >> (o->in[g->end] & 31u) & 1u)) { st->hide[s][o->in[g->end] >> 5] &= ~(1u << (o->in[g->end] & 31u)); st->shown[s]++; }
    const uint32_t some = st->shown[s] < g->n ? RSX_SCENE_BITS(g->n) : 0u;
    skept_due(ctx, fr);
    if (!skept_send_pass(ctx, fr)) return 0;
    uint8_t* const p = skept_room(ctx, fr, RSX_SCENE_WORDS_MODEL(g->n_own) + some);
    if (!p) return 0;
    SGS4(p, 0x40000000u | (3u + 4u * g->n_own + some) << 18 | RSX_SCENE_M_MODEL);
    SGS4(p + 4, st->number[s]); SGS4(p + 8, (uint32_t)g->key); SGS4(p + 12, g->n_own | (some ? RSX_SCENE_M_SOME : 0u));
    if (g->n_own) memcpy(p + 16, st->own[s], 16u * g->n_own);
    for (uint32_t i = 0; i < some; i++) SGS4(p + 16 + 16u * g->n_own + 4u * i, st->hide[s][i]);
    skept_drawn(ctx, fr, st->bit[g->last]);
    sk.last = 0;
    sk.c[SKN_ONE]++; sk.c[SKN_INONE] += st->shown[s]; sk.c[SKN_UNSEEN] += g->n - st->shown[s];
    return 1;
}

/* A part of model g: is it to be seen in this picture? What the program's own two tests leave out is left out here, too. */
SG_FN void skm_shown(spu_context* ctx, uint32_t fr, const skm_list* l, const skm_one* o, uint32_t i, uint32_t pose)
{
    skm_stage* const st = sk.stage;
    const uint32_t g = o->of[i], k = o->in[i];
    skm_look(ctx, fr);
    if (!skm_sees(ctx, &l->p[i], pose)) { st->hide[g][k >> 5] |= 1u << (k & 31u); return; }
    if (!st->shown[g]++ || i > st->end[g]) st->end[g] = i;
}
/* A part that is in no model: 0: not in the picture; 1: it is, and the program draws it at its place. If that is within a model, the model
 * isn't sent and is made anew in two: what lies on the same depth is drawn in the script's order. */
static int skm_between(spu_context* ctx, uint32_t fr, skm_list* l, const skm_one* o, uint32_t i, uint32_t pose)
{
    skm_part* const p = &l->p[i];
    if (__atomic_load_n(&p->state, __ATOMIC_ACQUIRE) == SKP_NEVER) return 0;
    skm_look(ctx, fr);
    if (!skm_box(ctx, p, pose)) return 0;
    __atomic_store_n(&p->seen, 1, __ATOMIC_RELAXED);
    for (uint32_t g = 0; g < o->n_seg; g++) if (i > o->seg[g].first && i < o->seg[g].end) { sk.bad |= 1u << g; __atomic_add_fetch(&l->gen, 1u, __ATOMIC_RELAXED); SKEPT_WHY_TOO(53); break; }
    return 1;
}
/* A car's part of model g: is it what the model has? If not, that model isn't sent in this picture, and the part stays out of the next one for a while:
 * one that is in another pose now is new again, so that it gets its key also where nobody sees it. */
static void skm_fits(spu_context* ctx, uint32_t fr, skm_list* l, uint32_t i, uint32_t g)
{
    skm_part* const p = &l->p[i];
    uint64_t c = 0; float b[6];
    const int is = skept_car(ctx, fr, SKM(p->ea), sk.level, sk.head, &c, b);
    if (is == 1 && c == p->cars) return;
    sk.bad |= 1u << g; SKEPT_WHY_TOO(52);
    if (is == 2) return;                          /* (this car is looked at: only now) */
    const uint32_t w = p->moved < 6u ? p->moved : 6u;
    __atomic_store_n(&p->loose, (rsx_kept_pictures() + (is == -1 ? 120u : 60u << w)) | 1u, __ATOMIC_RELAXED);
    if (is == 1) { if (p->moved < 255u) p->moved++; __atomic_store_n(&p->state, SKP_NEW, __ATOMIC_RELEASE); l->lacks = 1; }
    __atomic_add_fetch(&l->gen, 1u, __ATOMIC_RELAXED);
}

/* The renderer refuses a model: it isn't ready, or a part of it wasn't drawn for a while or has to be looked at again (rsx_scene_ask). Such a part is
 * recorded when it is drawn the next time, but one that is out of the picture or seen from behind would never be: they are asked for now, too.
 * One that can't be recorded in all that time stays out of the model for a while, one of the track's for good. */
static void skm_refused(skm_list* l, skm_one* o, uint32_t g)
{
    const uint32_t now = rsx_kept_pictures(), since = __atomic_load_n(&o->seg[g].refused, __ATOMIC_RELAXED), t = since ? now - since : 0u;
    const int late = since && t > 120u;
    uint32_t n = 0;
    if (!since) __atomic_store_n(&o->seg[g].refused, now ? now : 1u, __ATOMIC_RELAXED);
    else if (t & 15u) return;
    for (uint32_t i = 0; i < l->n; i++) {
        skm_part* const p = &l->p[i];
        if (o->of[i] != g) continue;
        if (late && __atomic_load_n(&p->due, __ATOMIC_RELAXED)) {
            if (!l->plan && !p->car) { __atomic_store_n(&p->state, SKP_PLAIN, __ATOMIC_RELEASE); sk.c[SKN_LEFT]++; }
            else __atomic_store_n(&p->loose, (now + 600u) | 1u, __ATOMIC_RELAXED);
            n++;
        }
        __atomic_store_n(&p->due, 1, __ATOMIC_RELAXED);
    }
    if (n) __atomic_add_fetch(&l->gen, 1u, __ATOMIC_RELAXED);
}

/* 1: the model is one command, or a few. 2: some, and between them the program goes through the script for the parts that are in none. */
static __attribute__((noinline)) int skept_whole(spu_context* ctx, uint32_t fr, skm_list* l, uint32_t pose, uint32_t kind)
{
    const uint32_t cm = SKEPT_CMD, now = rsx_kept_pictures();
    const skm_plan* const pl = l->plan;
    const int track = !pl && !memcmp(SGC(SKL(cm + SK_CM_MODE + 8) & 0x3FFF0u), SGC(cm + SK_CM_VIEW), 64);
    skm_one* o = __atomic_load_n(&l->one[track], __ATOMIC_ACQUIRE);
    if (!o || o->ver != __atomic_load_n(&skg_ver, __ATOMIC_ACQUIRE) || o->gen != __atomic_load_n(&l->gen, __ATOMIC_ACQUIRE) || (pl && o->vver != __atomic_load_n(&skg_vver, __ATOMIC_ACQUIRE))
        || (o->until && (int32_t)(now - o->until) >= 0)) {
        skm_one* const n = skept_make(ctx, fr, l, pose, kind, track);
        if (!n) return 0;
        skm_take();
        const int room = skm_gone_n < 1016u && !l->gone && __atomic_load_n(&l->one[track], __ATOMIC_RELAXED) == o;
        if (room) { __atomic_store_n(&l->one[track], n, __ATOMIC_RELEASE); skm_drop_one(o); }
        __atomic_store_n(&skm_lock, 0u, __ATOMIC_RELEASE);
        if (!room) { free(n->at); free(n); return 0; }
        o = n;
    }
    if (skm_one_data(o) != o->data) { SKEPT_WHY_TOO(50); return 0; }                                /* the parts say which of them it is */
    const uint32_t all = (1u << o->n_seg) - 1u;
    int loose = 0;                                /* a part that is in none of them, and in the picture */
    skm_stage* const st = sk.stage;
    sk.bad = 0;
    for (uint32_t g = 0; g < o->n_seg; g++) { st->shown[g] = st->end[g] = 0; memset(st->hide[g], 0, 4u * RSX_SCENE_BITS(o->seg[g].n)); }
    if (!pl) {
        uint32_t in = 0;
        for (uint32_t i = 0; i < l->n; i++) {
            if (o->of[i] == 0xFFu) { loose |= skm_between(ctx, fr, l, o, i, pose); continue; }
            if (l->p[i].car) skm_fits(ctx, fr, l, i, o->of[i]);
            skm_shown(ctx, fr, l, o, i, pose);
        }
        for (uint32_t g = 0; g < o->n_seg; g++) in += st->shown[g];
        if (!in && !loose && !sk.bad) { sk.c[SKN_EMPTY]++; return 1; }        /* all of it is seen from behind or out of the picture */
    }
    for (uint32_t g = 0; g < o->n_seg; g++) {
        const int what = rsx_scene_model_ask(o->seg[g].key, &st->number[g]);
        if (what == RSX_SCENE_KEPT) { if (o->seg[g].refused) __atomic_store_n(&o->seg[g].refused, 0u, __ATOMIC_RELAXED); continue; }
        if (what != RSX_SCENE_NEW) { sk.bad |= 1u << g; skm_refused(l, o, g); continue; }                 /* (not yet) */
        /* a part has other commands by now, or the renderer has forgotten the list: it is made anew from what the parts are now */
        skm_take();
        if (skm_gone_n < 1016u && __atomic_compare_exchange_n(&l->one[track], &o, NULL, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) skm_drop_one(o);
        __atomic_store_n(&skm_lock, 0u, __ATOMIC_RELEASE);
        return 0;
    }
    if (sk.bad == all) return 0;
    /* the values: into the pass if it has none there yet, the object's into the command */
    skm_kept kp;
    uint32_t n_in = 0, at = 0, seen = 0; int c, ok = 1;
    struct { skept_vals* v; uint32_t serial; } in[SK_VALS];
    st->nf = 0; st->again = o->n_pass > sk.pass_n; st->other = st->passed = 0;
    memset(st->at, 0, sizeof st->at);
    for (uint32_t g = 0; g < o->n_seg; g++) memset(st->have[g], 0, o->seg[g].n_own);
    const int bare = !pl && o->n_seg == 1u && !o->seg[0].n_own;    /* all of its rows are the pass's */
    skept_env_now(ctx, pose);
    st->envp = sk.envp;
    if (pl) { skm_keep(ctx, &kp); SKS(SKEPT_STATE + SK_ST_SHADER, SK_MARK); }          /* (from here on only matrices change, as skept_env_now sees it; VARS says so) */
    while (ok && (c = skm_next(ctx, fr, pl, pose, &at, &seen)) >= 0) {
        if (pl) {
            skept_env_now(ctx, pose);
            SKS(SKEPT_STATE + SK_ST_SHADER, SK_MARK);
            for (uint32_t i = 0; ok && i < l->n; i++) {
                const skm_part* const p = &l->p[i];
                if (p->ctx != c) continue;
                if (o->of[i] == 0xFFu) loose |= skm_between(ctx, fr, l, o, i, pose);
                else {
                    if (p->car) skm_fits(ctx, fr, l, i, o->of[i]);
                    skm_shown(ctx, fr, l, o, i, pose);
                }
            }
        }
        for (uint32_t k = 0; ok && k < o->n; k++) {
            if (o->c[k].ctx != c) continue;
            skept_vals* const v = skept_values(ctx, fr, o->c[k].shader, pose, o->c[k].e1, l->z1, l->w120);
            const uint32_t g = o->c[k].seg;
            if (sk.bad >> g & 1u) continue;
            if (v->what != SKV_OK || v->vhash != o->c[k].vhash) { sk.bad |= 1u << g; __atomic_add_fetch(&l->gen, 1u, __ATOMIC_RELAXED); continue; }
            st->bit[k] = v->bit;
            if (bare && sk.pass_n && v->inpass == sk.pass_no) continue;
            if (bare && n_in < SK_VALS) { in[n_in].v = v; in[n_in++].serial = v->serial; }
            for (uint32_t i = 0; ok && i < o->c[k].n; i++) ok = skg_set1(l, o, g, (uint32_t)c, v->lab[i], o->c[k].from[i], v->row[i].b + 4);
        }
        if (ok && (!bare || !sk.pass_n || sk.clip_no != sk.pass_no || sk.clip_env != sk.env)) for (uint32_t k = 0; ok && k < o->n_clip; k++) {
            if (o->clip[k].ctx != c) continue;
            skm_look(ctx, fr);
            for (uint32_t i = 0; ok && i < 4; i++) { uint8_t w[16]; skm_clip_row(w, i); ok = skg_set1(l, o, o->clip[k].seg, (uint32_t)c, SKG_CLIP, o->clip[k].row + i, w); }
        }
    }
    if (sk.bad == all) ok = 0;
    if (pl && ok) { uint32_t in = 0; for (uint32_t g = 0; g < o->n_seg; g++) in += st->shown[g]; ok = in != 0; }      /* (nothing of a car: the program goes through it, that costs next to nothing) */
    if (pl && (!ok || loose || sk.bad)) skm_back(ctx, &kp);
    if (!ok) return 0;
    if (loose || sk.bad) {
        sk.c[SKN_LOOSE]++;
        sk.run = o; sk.runs = 0;
        return 2;
    }
    if (pl) { sk.env = 0; sk.view = 0; }
    for (uint32_t g = 0; g < o->n_seg; g++) if (!skept_send(ctx, fr, o, g)) return 1;
    if (bare) { sk.clip_no = sk.pass_no; sk.clip_env = sk.env; for (uint32_t i = 0; i < n_in; i++) if (in[i].v->serial == in[i].serial) in[i].v->inpass = sk.pass_no; }
    return 1;
}
#else
SG_FN int skept_whole(spu_context* ctx, uint32_t fr, skm_list* l, uint32_t pose, uint32_t kind) { (void)ctx; (void)fr; (void)l; (void)pose; (void)kind; return 0; }
static int skept_send(spu_context* ctx, uint32_t fr, const skm_one* o, uint32_t s) { (void)ctx; (void)fr; (void)o; (void)s; return 0; }
#endif

/* A model has passed every test and has its mark; its script comes next. sp: that procedure's frame; level: of its material, by its size.
 * 1: it is done. */
static __attribute__((noinline)) int skept_model(spu_context* ctx, uint32_t sp, uint32_t rec, uint32_t pose, uint32_t head, uint32_t kind)
{
    const uint32_t st = SKEPT_STATE, cm = SKEPT_CMD, fr = sp - 0x100u, now = rsx_kept_pictures();
    sk.c[SKN_MODELS]++;
    if (SKEPT_CAR_ON()) SGS4(SGA(sp, SKEPT_LEVEL), skept_level(SGL4(SGA(sp, SKEPT_LEVEL))));      /* (nothing reads it but the car's parts) */
    sk.level = SGL4(SGA(sp, SKEPT_LEVEL)); sk.head = head;
    sk.cur = NULL; sk.learn = NULL; sk.pp = NULL; sk.odd = sk.given = sk.view = sk.old = 0; sk.msp = sp; sk.ci = 0;
    sk.force = sk.skip = 0; sk.run = NULL; sk.pl = NULL;
    if (skept_mode > 2 || kind == 4u || kind > 5u) return 0;
    /* which model, in which kind of pass */
    uint8_t w[48]; memcpy(w, SGA(rec, 0), 48); w[46] &= 0x1Fu;     /* without the marks and "not loaded" */
    uint64_t h = sk_hash(sk_mix(kind | (uint64_t)SGL4(SGA(sp, SKEPT_LEVEL)) << 32, 0x4C495354ull), w, 48);
    h = sk_mix(h, (uint64_t)SGL4(SGA(head, 56)) << 32 | SGL4(SGA(head, 64)));
    h = sk_mix(h, (uint64_t)SGL4(SGA(head, 68)) << 32 | SGL4(SGA(head, 76)));
    h = sk_mix(h, (uint64_t)SGL4(SGA(head, 72)) << 32 | SGL4(SGA(head, 120)));
    h = sk_hash(h, SGC(st + SK_ST_PASS), 24);
    h = sk_mix(h, (uint64_t)(SKL(st + SK_ST_FLAGS) & SKEPT_FLAGS) << 32 | SKL(SKEPT_BRANCH));
    const uint32_t target = cm + 0x60u + (SKL(cm + 0x520u) & 63u) * 160u;
    h = sk_mix(h, (uint64_t)SKL(target + 8) << 8 | SGL1(SGC(target + 14)));
    h = sk_mix(h, (uint64_t)SKL(cm + SK_CM_CULL) << 32 | SKL(cm + SK_CM_CULL + 4));
    if (pose) h = sk_mix(sk_mix(h, (uint64_t)SGL4(SGA(pose, 0)) << 32 | SGL4(SGA(pose, 40))), SGL4(SGA(pose, 28)));
    const skm_script* const sc = skm_script_of(SGL4(SGA(rec, 24)), SGL4(SGA(rec, 28)));
    if (!sc) { SKEPT_WHY_TOO(47); SKEPT_SCRIPT(rec, pose, kind); return 0; }
    h = sk_mix(h, sc->hash);
    int moves = sc->moves;
    for (uint32_t i = 0; i < sc->nv; i++) {
        uint32_t v, acts;
        if (!skm_answer(ctx, pose, sc->var[i], &v, &acts)) { SKEPT_WHY_TOO(47); return 0; }
        h = sk_mix(h, (uint64_t)sc->var[i] << 32 | v | acts << 28);
        moves |= acts != 0;
    }
    if (moves && (!SKEPT_WHOLE || skept_mode != 1)) return 0;
    h |= 1u;
    memcpy(sk.mat[0], SGC(SKL(cm + SK_CM_MODE + 8) & 0x3FFF0u), 64); sk.mats = 1;
    skm_list* const l = skm_find(h);
    if (!l || (l->off && l->off != ~0u && now - l->off > (l->old ? l->rest : 300u))) {
        if (!skept_again(h)) return 0;                             /* it has to come twice, as a part has */
        if (moves) {
            if (!skm_plan_make(ctx, sc->ea, sc->n, pose, kind, sk.plan)) { skm_put(h, NULL, 0, now | 1u, 0, 0, NULL); sk.c[SKN_ODD]++; return 0; }
            sk.pl = sk.plan; sk.ps = 0;
        }
        sk.learn = sk.lt; sk.ln = 0;
    } else {
        if (l->used != now) l->used = now;
        if (l->off) { sk.old = l->old != 0; SKEPT_WHY_TOO(48); return 0; }
        /* (every other time while the renderer can't get the list yet) */
        const uint32_t turn = __atomic_fetch_add(&l->turn, 1u, __ATOMIC_RELAXED);
        if (turn & (SKEPT_WHOLE && skept_mode == 1 && l->lacks && turn < (l->plan ? SKEPT_PATIENCE : 400u) ? 1u : 127u)) {
            const int w_ = SKEPT_WHOLE && skept_mode == 1 ? skept_whole(ctx, fr, l, pose, kind) : 0;
            if (w_ == 1 || (!w_ && !l->plan && skept_walk(ctx, fr, l, pose, kind))) { if ((int32_t)l->cost > 0) __atomic_sub_fetch(&l->cost, 1u, __ATOMIC_RELAXED); sk.msp = 0; return 1; }
        } else SKEPT_WHY_TOO(49);
        sk.cur = l; sk.pl = l->plan;
    }
    if (!sk.view) skm_view(ctx, fr);
    sk.id = h; sk.z1 = SGL4(SGA(head, 76)); sk.w120 = SGL4(SGA(head, 120));
    return 0;
}
/* The program is through with a model. */
static __attribute__((noinline)) void skept_done(uint32_t sp)
{
    if (sp != sk.msp) return;
    if (sk.learn) {
        if (!sk.odd && !(sk.pl && sk.ci != sk.pl->parts)) { skm_put(sk.id, sk.learn, sk.ci, 0, sk.z1, sk.w120, sk.pl); sk.c[SKN_LEARNED]++; }
        else { skm_put(sk.id, NULL, 0, rsx_kept_pictures() | 1u, 0, 0, NULL); sk.c[SKN_ODD]++; }
    } else if (sk.cur && (sk.odd || sk.ci != sk.cur->n) && !sk.cur->off) { sk.cur->off = rsx_kept_pictures() | 1u; sk.c[SKN_ODD]++; }
    else if (sk.cur && sk.cur->lacks) {
        uint32_t k = 0;
        for (uint32_t i = 0; i < sk.cur->n; i++) k |= sk.cur->p[i].state == SKP_NEW;
        sk.cur->lacks = k;
    }
    sk.cur = NULL; sk.learn = NULL; sk.pp = NULL; sk.msp = 0; sk.given = sk.force = sk.skip = sk.old = 0; sk.run = NULL; sk.pl = NULL;
}
static __attribute__((noinline)) void skept_over(spu_context* ctx, uint32_t sp)
{
    sk.rec = 0;
    uint8_t* const p = skept_room(ctx, sp, RSX_SCENE_WORDS_END);
    if (p) { SGS4(p, 0x40000000u | 2u << 18 | RSX_SCENE_M_END); SGS4(p + 4, (uint32_t)(sk.key >> 32)); SGS4(p + 8, (uint32_t)sk.key); }
}

SG_COLD void skept_print(void)
{
    static long long was[SKN_N];
    long long d[SKN_N];
    for (int i = 0; i < SKN_N; i++) { const long long v = __atomic_load_n(&skept_n[i], __ATOMIC_RELAXED); d[i] = v - was[i]; was[i] = v; }
    if (!d[SKN_ASKED] && !d[SKN_MODELS]) return;
    fprintf(stderr, "[scene-job] %s: %lld parts: %lld kept (%lld with their neighbour's values), %lld recorded, %lld as before (%lld of cars, their job draws them, %lld of cars at a plane, "
            "%lld new, %lld refused, %lld whose data changes too often, %lld mixed, %lld depth only, %lld without a shader, %lld too many values); values made %lld times, %lld for copies of a program; "
            "parts of cars: %lld kept, %lld written unseen for their job; models: %lld, %lld from their list (%lld parts) and %lld with nothing in the picture, %lld as one command (%lld times the pass; %lld parts in them and %lld that weren't to be seen, %lld times others stood between), %lld learned, %lld given to the renderer, %lld taken back, %lld parts recorded unseen; left to the game: %lld parts that can't be recorded, %lld models that cost more than they save\n",
            SG_IMG_NAME, d[SKN_ASKED], d[SKN_KEPT], d[SKN_SAME], d[SKN_RECORD], d[SKN_ASKED] - d[SKN_KEPT] - d[SKN_RECORD], d[SKN_PIECES], d[SKN_PLANE],
            d[SKN_NEW], d[SKN_NO], d[SKN_REST], d[SKN_MIXED], d[SKN_DEPTH], d[SKN_BARE], d[SKN_FULL], d[SKN_ROWS], d[SKN_COPY],
            d[SKN_CAR], d[SKN_TAUGHT], d[SKN_MODELS], d[SKN_WHOLE], d[SKN_LISTED], d[SKN_EMPTY], d[SKN_ONE], d[SKN_PASS], d[SKN_INONE], d[SKN_UNSEEN], d[SKN_LOOSE], d[SKN_LEARNED], d[SKN_PUT], d[SKN_ODD], d[SKN_HIDDEN], d[SKN_LEFT], d[SKN_OLD]);
    fflush(stderr);
}
SG_FN void skept_begin(void)
{
    if (SG_RARE(skept_mode < 0)) {
        const char* e = getenv("GT5_SCENE_JOB");
        sg_more = skept_print;
        skept_mode = e && *e >= '0' && *e <= '3' ? *e - '0' : 1;
        e = getenv("GT5_CAR_SLIDE");
        const int p = e && *e ? atoi(e) : 15;
        skept_slide = p < 1 ? 0.001f : p > 100 ? 1.0f : (float)p * 0.01f;
    }
    sk.on = skept_mode && g_rsx_scene_on;
    sk.rec = sk.mute = 0; sk.msp = 0;
    if (!sk.on) return;
    if (SG_RARE(!sk.vt)) {
        sk.vt = (skept_vals*)calloc(SK_VALS, sizeof *sk.vt); sk.lt = (skm_part*)malloc(SKM_PARTS * sizeof *sk.lt);
        sk.plan = (skm_plan*)malloc(sizeof *sk.plan + SKM_STEPS * sizeof sk.plan->s[0]); sk.stage = (skm_stage*)malloc(sizeof *sk.stage);
        if (!sk.vt || !sk.lt || !sk.plan || !sk.stage) { free(sk.vt); free(sk.lt); free(sk.plan); free(sk.stage); sk.vt = NULL; sk.lt = NULL; sk.plan = NULL; sk.stage = NULL; sk.on = 0; return; }
    }
    sk.env = 0; sk.last = 0;
    sk.still = sk.given = sk.force = sk.old = sk.off = 0;
    if (sk.pass_n) { sk.pass_n = 0; memset(sk.passe, 0, sizeof sk.passe); }
    sk.cur = NULL; sk.learn = NULL; sk.pp = NULL; sk.run = NULL; sk.pl = NULL; sk.skip = 0;
}
SG_FN void skept_end(void)
{
    if (sk.c[SKN_ASKED] | sk.c[SKN_MODELS]) for (int i = 0; i < SKN_N; i++) if (sk.c[i]) { __atomic_add_fetch(&skept_n[i], sk.c[i], __ATOMIC_RELAXED); sk.c[i] = 0; }
}
#undef SG_JOB_BEGIN
#undef SG_JOB_END
#define SG_JOB_BEGIN() skept_begin()
#define SG_JOB_END() skept_end()
#define SKEPT_part(ctx, sp, part, kind, head, matea, pose, k0, q0, shno, matvar, mat, e1, level) \
    (SG_RARE(sk.on) && skept_part((ctx), (sp), (part), (kind), (head), (matea), (pose), (k0), (q0), (shno), (matvar), (mat), (e1), (level)))
#define SKEPT_over(ctx, sp) do { if (SG_RARE(sk.rec)) skept_over((ctx), (sp)); } while (0)
#define SKEPT_mute(ctx) SG_RARE(sk.mute)
#define SKEPT_box(ctx) SG_RARE(sk.force)
#define SKEPT_off(ctx, mask) (SG_RARE(sk.on) && skept_off((ctx), (mask)))
#define SKEPT_label(ctx, entry) do { if (SG_RARE(sk.mute)) skept_label((ctx), (entry), 0); } while (0)
#define SKEPT_pixel(ctx, entry) do { if (SG_RARE(sk.mute)) skept_label((ctx), (entry), 1); } while (0)
#define SKEPT_fixed(ctx) do { if (SG_RARE(sk.mute)) skept_label((ctx), 0u, 0); } while (0)
#define SKEPT_model(ctx, sp, rec, pose, head, kind) (SG_RARE(sk.on) && skept_model((ctx), (sp), (rec), (pose), (head), (kind)))
#define SKEPT_test(ctx, sp, part, idx, kind, pose, head, e1) do { if (SG_RARE(sk.msp && (sk.cur || sk.learn))) skept_test((ctx), (sp), (part), (idx), (kind), (pose), (head), (e1)); } while (0)
#define SKEPT_done(ctx, sp) do { if (SG_RARE(sk.msp)) skept_done(sp); } while (0)
#else
#define SKEPT_part(...) 0
#define SKEPT_over(...) ((void)0)
#define SKEPT_mute(...) 0
#define SKEPT_box(...) 0
#define SKEPT_off(...) 0
#define SKEPT_label(...) ((void)0)
#define SKEPT_pixel(...) ((void)0)
#define SKEPT_fixed(...) ((void)0)
#define SKEPT_model(...) 0
#define SKEPT_test(...) ((void)0)
#define SKEPT_done(...) ((void)0)
#endif
#endif
