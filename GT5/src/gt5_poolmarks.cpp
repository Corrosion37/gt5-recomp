// gt5_poolmarks.cpp -- the memory for a picture's drawing commands, without the reservation marks of earlier pictures.
//
// A line (128 bytes) of the console's memory that an SPU has reserved is marked for good in the port: a store of the game's
// main thread to it takes the line's lock, tells whoever holds a reservation, and lets go again, some 20 ns instead of
// less than one. That is right for the few lines the threads talk through. But the game has two pools for the drawing commands,
// one a picture in turn, and in time nearly all of their lines were reserved once by some job. The main thread writes a
// snapshot of its drawing state there for each model list, much of it word by word and byte by byte.
//
// When the game starts a picture's pool anew, nothing in it is in use any more. So its marks go away then, except in its first
// line, which holds how much is taken and which every job reserves. Whoever reserves a line again marks it again.
//
//   GT5_POOL_MARKS=0   the marks stay, as before
//
// The log says after 600 pictures, and ever more rarely after that, how many marks there were.
#include <chrono>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "ppu_context.h"
#include "spu_coherency.h"

extern "C" uint8_t* vm_base;
extern "C" int ps3_ab_on(const char* what);           // sys_ppu_thread.c: PS3_AB_PERIOD tests

namespace {

bool on()
{
    static const bool v = [] {
        const char* const e = getenv("GT5_POOL_MARKS");
        const bool y = !(e && *e == '0');
        if (!y) fprintf(stderr, "[pool-marks] off (GT5_POOL_MARKS=0)\n");
        return y;
    }();
    return v;
}

}  // namespace

// "Start this pool anew": r3 its memory, r4 its size (src/native/ppu_natives.txt, wrap:pool_start). The game's thread that
// draws calls it, once a picture. Its own work comes after this.
extern "C" int gt5_pre_pool_start(ppu_context* ctx)
{
    const uint32_t mem = (uint32_t)ctx->gpr[3], size = (uint32_t)ctx->gpr[4];
    if (!on() || mem < 0x10000u || size < 0x1000u || size > 0x08000000u || mem > 0xD0000000u - size) return 0;
    if (ps3_ab_on("poolmarks") == 0) return 0;
    const auto t0 = std::chrono::steady_clock::now();
    unsigned kept = 0;
    const unsigned gone = spu_coh_forget_marks(((mem + 127u) & ~127u) + 128u, mem + size, &kept);
    static uint64_t s_gone, s_kept, s_ns;
    static unsigned s_first, s_n, s_say = 600;
    s_ns += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
    if (s_n < 2) s_first += gone; else s_gone += gone;     // the two pools' first turn: the marks of all the time before
    s_kept += kept;
    if (++s_n >= s_say) {
        fprintf(stderr, "[pool-marks] drawing commands' memory: %u lines were slow to write to, then %.0f new ones a picture (%.0f kept); "
                "%.3f ms a picture to clear them (GT5_POOL_MARKS=0: they stay slow)\n",
                s_first, (double)s_gone / (s_n - 2), (double)s_kept / s_n, (double)s_ns / 1e6 / s_n);
        s_say = s_say < 100000000u ? s_say * 10u : 0xFFFFFFFFu;
    }
    return 0;
}
extern "C" void gt5_hook_pool_start(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
