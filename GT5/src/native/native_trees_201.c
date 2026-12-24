/* native_trees_201.c -- native_trees.c for the trees' job of 2.01 (w017A9900): the same job at other addresses and in
 * other registers, with a look at the memory that is left before every tree. */
#define NT_VER 201
#define NT_ORIG_SV   gt5_w017A9900_spu_func_000066EC_orig_sv
#define NT_NATIVE_SV gt5_w017A9900_spu_func_000066EC_sv
#define NT_FREE_SV   gt5_w017A9900_spu_func_00004588_sv          /* how much is left */
#define NT_FREE      0x4588u
#define NT_LINK      0x5D78u                                     /* after a call of it */
#define NT_ALLOC     0x7770u                                     /* where that memory is described; the job's DMA tag */
#define NT_TAG       0x7740u
#define NT_R_I      117
#define NT_R_N      108
#define NT_R_LIST   101
#define NT_R_BASE   91
#define NT_R_NIDX   95
#define NT_R_GROUP  94
#define NT_R_VIEW   127
#define NT_R_EYE    99
#define NT_R_STRIDE 97
#define NT_R_TREES  120
#define NT_R_SRCV   121
#define NT_R_DSTV   124
#define NT_R_DSTI   92
#define NT_R_SRCX   125
#define NT_SRCI(ls, sp) nt_w(ls, (sp) + 0xA0u)
#define NT_DSTX(ls, sp) nt_w(ls, (sp) + 0x90u)
#define NT_G_EXTRA  52u
#include "spu_recomp.h"
SPU_SV void gt5_w017A9900_spu_func_000066EC_orig_sv(spu_context* ctx);
#include "native_trees.c"
