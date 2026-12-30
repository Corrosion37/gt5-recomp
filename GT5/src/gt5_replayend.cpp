// gt5_replayend.cpp -- a replay whose recording can't be read any further.
//
// A replay is a recording of what every car did, one entry for each 60th of a second. When an entry makes no sense, the
// game's own step (Europe 1.00: 0x0028B448) sets the replay's time past its end, so that it is over, and answers with no
// state of the race. That alone ends badly: the failed read has already written nonsense into the state the cars are
// drawn from, and until the replay is taken away the step is asked again, picture after picture, reads on from the middle
// of the broken entry and sooner or later "succeeds". Writes to address 0x34 follow and the game ends itself, or the next
// replay stays black. So the state is kept before every step of a replay (up to 464 KB, 60 times a second) and put back
// when the read fails, and that play isn't read any further: the last good picture stands until the menu comes.
//
// The log says where that was: [replay] the recording can't be read at step <n> of <length> (<n> pictures a second): the
// replay ends here. A replay that is over, or that the player leaves, only says what the keeping cost: [replay] <n> steps,
// the state kept in <n> us before each (longest <n>). It is done on the race's own thread, 60 times a second whatever the
// pictures; the drawing thread has no part in it.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>

#include "ppu_context.h"
#include "gt5_find.h"

extern "C" uint8_t* vm_base;
extern "C" uint32_t cellGcm_flip_present_count(void);      // cellGcmSys.c: pictures put on the display

namespace {

// In the object the step works on: the recording, "a replay plays" (a byte), the step it is at. The recording's length
// in steps is at +0x248 of it in every release.
// `state`: what reads the recording, with the cars' state of the last two steps, which of the two is the newer one and its
// time, `state_n` bytes in all (Europe 1.00: 0x713F4 and 0x713F8 of it).
struct Rel { int rel; uint32_t recording, plays, step, state, state_n; };
const Rel kRel[] = {
    {GT5_REL_EU100, 0x71C3C, 0x71CEA, 0x71CEC, 0x1D0, 0x713FC},
    {GT5_REL_AS100, 0x71C3C, 0x71CEA, 0x71CEC, 0x1D0, 0x713FC},
    {GT5_REL_AS201, 0x462FC, 0x463AA, 0x463AC, 0x1E0, 0x45288},
    {GT5_REL_211, 0x468FC, 0x469AA, 0x469AC, 0x1E0, 0x45888},
    {GT5_REL_217, 0x468FC, 0x469AA, 0x469AC, 0x1E0, 0x45888},
    {GT5_REL_JP211, 0x468FC, 0x469AA, 0x469AC, 0x1E0, 0x45888},
};

bool ok(uint32_t ea) { return !(ea & 3u) && ea >= 0x00010000u && ea < 0xE0000000u; }
uint32_t rd(uint32_t ea)
{
    uint32_t v = 0;
    if (ok(ea)) memcpy(&v, vm_base + ea, 4);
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
long long now_us() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
long long now_ms() { return now_us() / 1000; }

// All on the race's thread.
uint32_t s_step;                       // the step before this call: 2.xx move it past the end themselves
long long s_t0 = -1, s_said = -100000;
uint32_t s_pictures0;
int s_rate;                            // pictures a second, over the last second

uint8_t* s_kept;                       // the state before this step, and whose it is
uint32_t s_kept_of;
uint32_t s_good;                       // what this play's last good step answered
long long s_keep_us, s_keep_max;       // what the keeping has cost in this play so far, over s_keeps steps
unsigned s_keeps;

// The play that can't go on: its recorder, the step it stands at, when it was last asked. The next play starts at step 0
// and after a pause in which nothing asks.
uint32_t s_lost, s_lost_step;
long long s_lost_t;

void said_cost()                       // a play is over
{
    if (s_keeps >= 60) {
        fprintf(stderr, "[replay] %u steps, the state kept in %.0f us before each (longest %lld)\n", s_keeps, (double)s_keep_us / s_keeps, s_keep_max);
        fflush(stderr);
    }
    s_keeps = 0;
    s_keep_us = s_keep_max = 0;
}

}  // namespace

// wrap:replay_step in src/native/ppu_natives.txt: r3 the race's recorder, r4 the state of the race; -> the state from now on.
extern "C" int gt5_pre_replay_step(ppu_context* ctx)
{
    const Rel* r = here();
    if (r) s_step = rd((uint32_t)ctx->gpr[3] + r->step);
    const long long t = now_ms();
    if (s_t0 < 0 || t - s_t0 >= 1000) {
        const uint32_t p = cellGcm_flip_present_count();
        if (s_t0 >= 0 && t - s_t0 < 3000) s_rate = (int)((p - s_pictures0) * 1000.0 / (double)(t - s_t0) + 0.5);
        s_t0 = t;
        s_pictures0 = p;
    }
    const uint32_t o = (uint32_t)ctx->gpr[3];
    s_kept_of = 0;
    if (!r || !ok(o & ~3u) || !vm_base[o + r->plays]) { s_lost = 0; said_cost(); return 0; }
    if (s_lost) {
        if (o == s_lost && s_step == s_lost_step && t - s_lost_t < 1000) {
            s_lost_t = t;
            ctx->gpr[3] = s_good ? s_good : ctx->gpr[4];
            return 1;                  // the game's own step stays out
        }
        s_lost = 0;
    }
    if (!s_step) { s_good = 0; said_cost(); }
    if (!s_kept) s_kept = (uint8_t*)malloc(r->state_n);
    if (s_kept) {
        const long long t0 = now_us();
        memcpy(s_kept, vm_base + o + r->state, r->state_n);
        s_kept_of = o;
        const long long us = now_us() - t0;
        s_keep_us += us;
        if (us > s_keep_max) s_keep_max = us;
        s_keeps++;
        if (s_step + 1 == rd(rd(o + r->recording) + 0x248)) said_cost();
    }
    return 0;
}

extern "C" void gt5_hook_replay_step(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t, uint64_t)
{
    const Rel* r = here();
    const uint32_t o = (uint32_t)r3;
    if (!r || !s_kept_of || s_kept_of != o) return;                       // no replay plays
    if ((uint32_t)ctx->gpr[3]) { s_good = (uint32_t)ctx->gpr[3]; return; }
    if (!(uint32_t)r4) return;
    memcpy(vm_base + o + r->state, s_kept, r->state_n);
    ctx->gpr[3] = s_good ? s_good : r4;
    const long long t = now_ms();
    s_lost = o;
    s_lost_step = rd(o + r->step);
    s_lost_t = t;
    if (t - s_said > 5000) {
        fprintf(stderr, "[replay] the recording can't be read at step %u of %u (%d pictures a second): the replay ends here\n",
                s_step, rd(rd(o + r->recording) + 0x248), s_rate);
        fflush(stderr);
    }
    s_said = t;
}
