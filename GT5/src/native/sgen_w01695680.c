/* sgen_w01695680.c -- the WWS job w01695680 ("MdlSetJobArray": what is seen of every model of the track and scenery, and
 * its drawing commands) as ordinary C, which sgen_gen.py writes at build time from this copy's own game files.
 * Switch GT5_SGEN_W01695680 (else GT5_SGEN) = 0 lifted, 1 native; native_sgen.h has the rest. */
#define SG_IMG_NAME "w01695680"
#define SG_ENV "GT5_SGEN_W01695680"
#include "native_sgen.h"
#if __has_include("sgen_w01695680_gen.inc")
#  include "sgen_w01695680_gen.inc"
#endif
#ifdef SGEN_PROCS
SG_HOOK(w01695680, 00004030)
#else
SG_HOOK_LIFTED(w01695680, 00004030)
#endif
