/* native_grass_2xx.c -- native_grass.c for the grass job of 2.01, 2.11 and 2.17 (w017A5980): the same job at other
 * addresses and in other registers, with one thing more: right beside a car the grass is pushed away and down. */
#define NG_2XX 1
#define NG_ORIG_SV   gt5_w017A5980_spu_func_00006388_orig_sv
#define NG_NATIVE_SV gt5_w017A5980_spu_func_00006388_sv
#define NG_AFTER(ctx) SPU_DIRECT_SV(ctx, 0x71C0, gt5_w017A5980_spu_func_000071C0)
#define NG_VERTEX_SV gt5_w017A5980_spu_func_00004AE0_sv
#define NG_VERTEX    0x4AE0u
#define NG_LINK      0x5974u
#define NG_R_BLOCK 82
#define NG_R_PAGE  85
#define NG_R_COUNT 89
#define NG_R_TIME  118
#define NG_S_WIND  0x150u
#include "spu_recomp.h"
SPU_SV void gt5_w017A5980_spu_func_00006388_orig_sv(spu_context* ctx);
#include "native_grass.c"
