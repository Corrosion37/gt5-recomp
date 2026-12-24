/* native_trees_2xx.c -- native_trees.c for the trees' job of 2.11 and 2.17 (w01534E80): the same job at other addresses and in
 * other registers, with a look at the memory that is left before every tree. */
#define NT_VER 211
#define NT_ORIG_SV   gt5_w01534E80_spu_func_00006954_orig_sv
#define NT_NATIVE_SV gt5_w01534E80_spu_func_00006954_sv
#define NT_FREE_SV   gt5_w01534E80_spu_func_000045B0_sv          /* how much is left */
#define NT_FREE      0x45B0u
#define NT_LINK      0x5DE0u                                     /* after a call of it */
#define NT_ALLOC     0x79F0u                                     /* where that memory is described; the job's DMA tag */
#define NT_TAG       0x79C0u
#define NT_R_I      120
#define NT_R_N      121
#define NT_R_LIST   109
#define NT_R_BASE   95
#define NT_R_NIDX   104
#define NT_R_GROUP  103
#define NT_R_VIEW   108
#define NT_R_EYE    106
#define NT_R_STRIDE 105
#define NT_R_TREES  122
#define NT_R_SRCV   125
#define NT_R_DSTV   124
#define NT_R_DSTI   101
#define NT_R_SRCX   127
#define NT_R_PLANES 114            /* the picture's four sides, from + 0x20 */
#define NT_SRCI(ls, sp) nt_w(ls, (sp) + 0x320u)
#define NT_DSTX(ls, sp) nt_w(ls, (sp) + 0x310u)
#define NT_G_EXTRA  52u
#include "spu_recomp.h"
SPU_SV void gt5_w01534E80_spu_func_00006954_orig_sv(spu_context* ctx);
#include "native_trees.c"
