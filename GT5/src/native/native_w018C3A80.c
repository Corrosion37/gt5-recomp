/*
 * native_w018C3A80.c -- the program that makes the car jobs, with kept car parts left out of the queue (GT5_CAR_KEEP,
 * native_carkeep.h; without it these three hooks are a test each).
 *
 * w018C3A80 walks the parts a model job left places for: 0x41A0(r3 a buffer for the place's bytes, r4 48 bytes of its main function's
 * frame, r5 the model's 256 bytes, r6 the part's 32 bytes and its record), once a part; nothing comes back in a register. For a part with a
 * geometry job of its own (w018CAD00) it has, at 0x8750:
 *   r96 / r85  the place's bytes in local store, in two transfers of r84 and r87 bytes, to r94 and r94 + r84: a jump to itself,
 *              which holds the graphics side up until the job has written the draw there, and room for it. The sizes are the part's own words
 *              (+16, +20), and w01695680 writes the first as 0 (0x1A970): it is one transfer, the second
 *   r82        the job's block in local store, r74 bytes for r72: the list of the pieces of the job's input (0x40 to 0x340 bytes seen), its
 *              program, its header, the attributes with the place's address, the blend (these 0xB0 to 0xF0 bytes together)
 *   r99        the transfers' tag
 * then sends all three and calls 0x4030(r3 the car jobs' list, r4 an entry of 8 bytes, r5 its slot, r6 the array). The slot was taken for this
 * part when its place was (w01695680, 0x19900; that program fills those it took and didn't need itself, 0x19B38): the job manager goes through a
 * list slot by slot and WAITS at one that is 0, so every part has to fill its own, with a job or without. For "nothing to do here" the
 * game has the kind 3 (this program at 0x8D98, w01695680 at 0x19B9C).
 * When the part's batch is kept, ck_early writes the finished draw over the place's bytes at 0x8750; they go out as they would have, and the slot
 * gets the entry of kind 3. A part that was drawn this way before doesn't need 0x41A0 at all: ck_part has the draw at once, and it is
 * sent from here, the slot filled behind it. (Both ways, without and with the game's job manager behind them: deck1221/max/rig/slots.c.)
 */
#include "spu_recomp.h"
#include "spu_helpers.h"
#include "spu_context.h"
#include <stdint.h>
#include <stddef.h>

#ifdef NATIVE_HOOKED
SPU_SV void gt5_w018C3A80_spu_func_000041A0_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018C3A80_spu_func_00008750_orig_sv(spu_context* ctx);
SPU_SV void gt5_w018C3A80_spu_func_00004030_orig_sv(spu_context* ctx);

typedef int c3_early(uint8_t* ls, uint32_t block, uint32_t block_ea, uint32_t place, uint32_t place_ea, uint32_t bytes, uint32_t head, uint32_t item, uint32_t frame);
typedef uint32_t c3_part(uint8_t* ls, uint32_t head, uint32_t item, uint32_t frame, uint32_t place);
extern c3_early* g_rsx_kept_early;               /* rsx_kept.h */
extern c3_part* g_rsx_kept_part;
static SPU_THREAD_LOCAL struct {
    const spu_context *drawn, *in;               /* drawn: the draw of the part with this slot is in its place, no job. in: a part's function runs, called with these */
    uint32_t slot, head, item, frame, place;
    uint32_t buf[2], tag[2];                     /* the function's two buffers and the tag each is sent under */
} t_c3;

static inline uint32_t c3_be(const uint8_t* ls, uint32_t a) { return ((uint32_t)ls[a] << 24) | ((uint32_t)ls[a + 1] << 16) | ((uint32_t)ls[a + 2] << 8) | ls[a + 3]; }
static inline void c3_wr(spu_context* ctx, int ch, uint32_t x) { u128 v; v._u32[0] = v._u32[1] = v._u32[2] = v._u32[3] = x; spu_wrch(ctx, ch, v); }

/* what goes into a slot without a job */
static inline void c3_nothing(spu_context* ctx) { u128 v; v._u32[0] = 3u; v._u32[1] = v._u32[2] = v._u32[3] = 0u; ctx->gpr[4] = v; }

/* 1: the part's draw is in its place, the registers are 0x4030's: its slot is still to be filled */
static __attribute__((noinline)) int c3_whole(spu_context* ctx, c3_part* part)
{
    const uint32_t place = ctx->gpr[3]._u32[0], frame = ctx->gpr[4]._u32[0], head = ctx->gpr[5]._u32[0], item = ctx->gpr[6]._u32[0];
    t_c3.in = NULL;
    if (item > SPU_LS_SIZE - 0x100u || (ctx->ls[item] != 2u)) return 0;
    const int b = t_c3.buf[0] == place ? 0 : t_c3.buf[1] == place ? 1 : -1;
    const uint32_t to = c3_be(ctx->ls, item + 8u);
    if (b >= 0 && t_c3.tag[b] && to >= 0x10000u && !(to & 15u) && !c3_be(ctx->ls, item + 16u) && !((frame | item) & 15u) && c3_be(ctx->ls, frame + 8u) >= 0x10000u && ctx->ls[frame + 13u] < 4u) {
        const uint32_t n = part(ctx->ls, head, item, frame, place);
        if (n) {
            const int ie = ctx->int_enable;
            ctx->int_enable = 0;
            c3_wr(ctx, MFC_LSA, place); c3_wr(ctx, MFC_EAL, to); c3_wr(ctx, MFC_Size, n); c3_wr(ctx, MFC_TagID, t_c3.tag[b]); c3_wr(ctx, MFC_Cmd, 32u);
            ctx->int_enable = ie;
            ctx->gpr[3]._u32[0] = c3_be(ctx->ls, frame + 8u); ctx->gpr[5]._u32[0] = c3_be(ctx->ls, item + 28u); ctx->gpr[6]._u32[0] = ctx->ls[frame + 13u];
            c3_nothing(ctx);
            return 1;
        }
    }
    t_c3.in = ctx; t_c3.head = head; t_c3.item = item; t_c3.frame = frame; t_c3.place = place;
    return 0;
}
SPU_SV void gt5_w018C3A80_spu_func_000041A0_sv(spu_context* ctx)
{
    c3_part* const part = __atomic_load_n(&g_rsx_kept_part, __ATOMIC_ACQUIRE);
    /* (0x4030 leaves the stack and the link as they are: its way back is this function's) */
    if (__builtin_expect(part != NULL, 0) && (g_spu_ls_rdiag | g_spu_ls_wdiag) == 0 && c3_whole(ctx, part)) { __attribute__((musttail)) return gt5_w018C3A80_spu_func_00004030_orig_sv(ctx); }
    __attribute__((musttail)) return gt5_w018C3A80_spu_func_000041A0_orig_sv(ctx);
}

static __attribute__((noinline)) void c3_try(spu_context* ctx, c3_early* early)
{
    const uint32_t first = ctx->gpr[84]._u32[0], rest = ctx->gpr[87]._u32[0], at = ctx->gpr[96]._u32[0], at2 = ctx->gpr[85]._u32[0];
    const uint32_t block = ctx->gpr[82]._u32[0], size = ctx->gpr[74]._u32[0], tag = ctx->gpr[99]._u32[0], item = ctx->gpr[83]._u32[0];
    const int known = t_c3.in == ctx && t_c3.place == at;
    t_c3.in = NULL;
    t_c3.drawn = NULL;
    /* How long a list may be is ck_early's to say. Until 25 Dec 2026 0x200 bytes were the most here: whatever had more than some 38 pieces, the largest parts of
     * the nearest cars, went to its job in every picture, though it was kept and stood still (64 a picture in a race's first corner), and the scene never kept what it belongs to. */
    if (first || rest > 0x1000u || at != at2 || size < 0x80u || size > 0x500u || item > SPU_LS_SIZE - 0x70u) return;
    if (known && tag < 32u) { const int b = t_c3.buf[0] == at || !t_c3.buf[0] ? 0 : 1; t_c3.buf[b] = at; t_c3.tag[b] = tag; }
    if (!early(ctx->ls, block, ctx->gpr[72]._u32[0], at, ctx->gpr[94]._u32[0], rest, known ? t_c3.head : 0u, t_c3.item, t_c3.frame)) return;
    t_c3.drawn = ctx; t_c3.slot = c3_be(ctx->ls, item + 28u);
}
SPU_SV void gt5_w018C3A80_spu_func_00008750_sv(spu_context* ctx)
{
    c3_early* const early = __atomic_load_n(&g_rsx_kept_early, __ATOMIC_ACQUIRE);
    if (__builtin_expect(early != NULL, 0) && (g_spu_ls_rdiag | g_spu_ls_wdiag) == 0) c3_try(ctx, early);
    __attribute__((musttail)) return gt5_w018C3A80_spu_func_00008750_orig_sv(ctx);
}
SPU_SV void gt5_w018C3A80_spu_func_00004030_sv(spu_context* ctx)
{
    if (__builtin_expect(t_c3.drawn == ctx, 0)) { t_c3.drawn = NULL; if (ctx->gpr[5]._u32[0] == t_c3.slot) c3_nothing(ctx); }
    __attribute__((musttail)) return gt5_w018C3A80_spu_func_00004030_orig_sv(ctx);
}
#endif
