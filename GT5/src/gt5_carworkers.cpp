// gt5_carworkers.cpp - more workers for the car jobs (22 Dec 2026).
//
// The jobs that prepare every car part for the graphics side ("GPUSyncArray", some 700 a frame in a full race) run on
// the PlayStation's SPUs less one: 4 of them. The game takes the number from its SPU manager once, at start-up, and
// sizes everything by it: the job list's worker limit, the output rings (one per worker, the game's struct has room
// for six) and each ring's label. The port has seven worker threads, so in the car part of a frame three of them slept
// while the drawing waited for car jobs (player recordings: 27.6 fps on a Steam Deck, drawing busy 38 % of that time).
//
// Here the game is told a larger number at that one place. The rings share the memory the game asks for anyway (4 MB):
// six of 683 KB, not four of 1 MB. The call that makes the rings also makes a second job list ("feArray"), with the same
// limit. The model-set jobs, which take their limit from the same number, keep theirs.
//
//   GT5_CAR_WORKERS=N   4 the game's own, 5, 6; not set: 6 on 8 logical processors or more, 5 on 6 or 7, else 4
//   PS3_AB_WHAT=carworkers alternates between 4 and all of them in one run (libs/spurs/cellSpurs.c spurs_maxcont)
//
// How: SpursForJobManager's virtual function 5 (`lwz r3,N(r3); blr`) is called just before each of the three set-ups
// that use the number, at three return addresses found from the code around them. It is hooked until the third of those
// calls has been made; there the number (a saved register of the caller, which lifted code reads again after a call) is
// raised before the first and put back before the last. Not found: the game as it is, with a line in the log.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#  include <windows.h>
#else
#  include <sched.h>
#endif

#include "ppu_context.h"
#include "gt5_find.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));

namespace {

uint32_t s_opd, s_code, s_disp;      // the getter's descriptor, its code, what it reads
uint32_t s_at[3];                    // return addresses: before the job list, before the rings, before the model sets
int s_reg = 25, s_n;

inline void wr32(uint32_t ea, uint32_t v)
{
    unsigned char* p = vm_base + ea;
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
}
inline uint32_t rd32(uint32_t ea)
{
    const unsigned char* p = vm_base + ea;
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

int logical_processors()
{
#ifdef _WIN32
    DWORD_PTR own = 0, all = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &own, &all) && own) { int n = 0; for (; own; own &= own - 1) n++; return n; }
    return (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
#else
    cpu_set_t s;
    CPU_ZERO(&s);
    return sched_getaffinity(0, sizeof s, &s) == 0 ? CPU_COUNT(&s) : 0;
#endif
}

void getter(ppu_context* ctx)
{
    const uint32_t lr = (uint32_t)ctx->lr;
    ctx->gpr[3] = rd32((uint32_t)ctx->gpr[3] + s_disp);
    static uint64_t was;
    if (lr == s_at[0]) {
        was = ctx->gpr[s_reg];
        if (was == 4) {
            ctx->gpr[s_reg] = (uint64_t)s_n;
            fprintf(stderr, "[car-workers] %d workers for the car jobs (the game's own number: 4)\n", s_n);
        } else {
            fprintf(stderr, "[car-workers] the game asks for %llu workers, not 4: left alone\n", (unsigned long long)was);
        }
    } else if (lr == s_at[2]) {
        if (was) ctx->gpr[s_reg] = was;
        wr32(s_opd, s_code);           // done: the game's own function again
    }
}

void find_all()
{
    const char* e = getenv("GT5_CAR_WORKERS");
    const int lp = logical_processors();
    s_n = e && *e ? atoi(e) : lp >= 8 ? 6 : lp >= 6 ? 5 : 4;
    if (s_n > 6) s_n = 6;
    if (s_n <= 4) { fprintf(stderr, "[car-workers] the game's own number (GT5_CAR_WORKERS, %d logical processors)\n", lp); return; }
    // clrlwi r27,r3,16 | mr r3,r28 | addi r27,r27,-1 | lwz r9,16(r10) | extsw r25,r27 | slwi r27,r27,20
    static const uint32_t kWord[6] = {0x547B043Eu, 0x7F83E378u, 0x3B7BFFFFu, 0x812A0010u, 0x7F7907B4u, 0x577BA016u};
    static const uint32_t kMask[6] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    uint32_t at[2] = {0, 0};
    const int k = gt5_find_pattern_all(kWord, kMask, 6, at, 2);
    const uint32_t vt = gt5_find_vtable("N6PDIPS318SpursForJobManagerE");
    s_opd = vt ? gt5_find_slot_opd(vt, 5) : 0;
    s_code = s_opd ? gt5_find_opd_code(s_opd) : 0;
    const uint32_t w = s_code ? gt5_find_rd32(s_code) : 0;
    // Six virtual calls follow, two before each set-up; the second of each pair is function 5.
    int n = 0;
    int disp = -1;                     // what the last `lwz rX,D(rY)` with a slot's offset read
    bool slots = true;
    if (k == 1)
        for (uint32_t a = at[0] + 24; a < at[0] + 0x200 && n < 6; a += 4) {
            const uint32_t c = gt5_find_rd32(a);
            if ((c >> 26) == 32 && ((c & 0xFFFF) == 0x10 || (c & 0xFFFF) == 0x14)) disp = (int)(c & 0xFFFF);
            if (c != 0x4E800421u) continue;                          // bctrl
            if (n && disp != (n & 1 ? 0x14 : 0x10)) slots = false;   // the first one's load is in the pattern
            if (n & 1) s_at[n / 2] = a + 4;
            n++;
        }
    if (k != 1 || n != 6 || !slots || (w >> 16) != 0x8063u || gt5_find_rd32(s_code + 4) != 0x4E800020u) {
        fprintf(stderr, "[car-workers] the place isn't as expected in this executable (%d, %d, %08X): the game's own number\n", k, n, w);
        return;
    }
    s_disp = w & 0xFFFFu;
    ppu_register_function(s_opd, getter);
    wr32(s_opd, s_opd);                // the descriptor's own address stands in for the function: the call lands here
}

const int s_registered = (ps3_on_loaded(find_all), 0);

}  // namespace
