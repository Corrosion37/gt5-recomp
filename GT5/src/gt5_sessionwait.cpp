// gt5_sessionwait.cpp -- a race that starts while the one before it is still being put away.
//
// The start grid drives a small demonstration of its own; Start ends that one and begins the race. The game's scripts call
// endSession, which waits until the race's own thread says "no session", and startSession right after it. The race's thread
// says so first and lets go of the start lock a moment later (Europe 1.00: 0x00405664, then 0x0016E078). A startSession in
// between finds the lock taken, does nothing and answers "started": the page of the race comes, no race is under it, and the
// picture stays black. On the console the race's thread went first and was never held up there. On a busy PC it can be, for
// longer than the scripts need to get to the start. The same holds for a replay that begins again.
//
// So a start that finds "no session" and the lock still taken waits until the lock is free, 2 seconds at the most, and one
// more step of the race's thread. A session that runs has the lock too: that start is left to the game, as before.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <chrono>
#include <thread>

#include "ppu_context.h"
#include "gt5_find.h"

extern "C" uint8_t* vm_base;
extern "C" void gt5_courselive_session(int started);   // gt5_courselive.cpp: a change of the road and the game's own sessions take turns

namespace {

// lock: in the Organizer's own object; phase: in the race's object, 3 = no session.
struct Rel { int rel; uint32_t lock, phase; };
const Rel kRel[] = {
    {GT5_REL_EU100, 0x122F8, 0x64},
    {GT5_REL_AS100, 0x122F8, 0x64},
    {GT5_REL_AS201, 0x2BE3C, 0x5C},
    {GT5_REL_211, 0x32A0C, 0x5C},
    {GT5_REL_217, 0x32A0C, 0x5C},
    {GT5_REL_JP211, 0x32A0C, 0x5C},
};
const uint32_t kRace = 0xA6C;      // the Organizer's object -> the race's (every release)

bool ok(uint32_t ea) { return !(ea & 3u) && ea >= 0x00010000u && ea < 0xE0000000u; }
uint32_t rd(uint32_t ea)
{
    if (!ok(ea)) return 0;
    const uint32_t v = *(volatile uint32_t*)(vm_base + ea);
    return __builtin_bswap32(v);
}
const Rel* here()
{
    static const Rel* const r = [] {
        const int rel = gt5_find_release();
        for (const Rel& x : kRel) if (x.rel == rel) return &x;
        return (const Rel*)nullptr;
    }();
    return r;
}

}  // namespace

// Before the game's startSession (r3 -> the Organizer's handle).
extern "C" int gt5_pre_session_start(ppu_context* ctx)
{
    const Rel* const at = here();
    const uint32_t org = at ? rd((uint32_t)ctx->gpr[3]) : 0, race = org ? rd(org + kRace) : 0;
    if (!race) return 0;
    const auto held = [&] { return rd(org + at->lock) != 0 && rd(race + at->phase) == 3; };
    if (!held()) return 0;
    const auto t0 = std::chrono::steady_clock::now();
    const auto ms = [&] { return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count(); };
    while (held() && ms() < 2000) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    const bool free_now = rd(org + at->lock) == 0;
    if (free_now) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    fprintf(stderr, "[session] a start waited %lld ms for the session before it to be put away%s\n", ms(),
            free_now ? "" : ": it still is not");
    return 0;
}
extern "C" void gt5_hook_session_start(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) { gt5_courselive_session(1); }

// Before the game's endSession.
extern "C" int gt5_pre_session_end(ppu_context*) { gt5_courselive_session(0); return 0; }
extern "C" void gt5_hook_session_end(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
