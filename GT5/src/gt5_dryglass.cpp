// gt5_dryglass.cpp -- the water on a car's windows, worked out ten times a second while the windows are dry.
//
// For the car whose windows show rain, the game starts four jobs a picture (its name for them: windowUpdate), one a window:
// each reads that window's grid of water, 512 KB for the windscreen, moves the drops, and writes the grid back. It does so in
// a dry race too: zeros read and written, 2 to 4 ms of a worker thread's time a picture on a fast PC, and nothing comes of it.
//
// Each job also says how much water its window has, and the game draws none when that is next to nothing. While it is so for
// all four, the jobs now run once in a tenth of a second instead of once a picture, with the time that has passed. So the
// first drops of a shower show up to a tenth of a second later; with them every picture has its jobs again.
//
//   GT5_DRY_GLASS=0   the jobs run for every picture, as before
//
// The log says after 600 pictures, and ever more rarely after that, how many pictures did without them.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ppu_context.h"

extern "C" uint8_t* vm_base;
extern "C" int ps3_ab_on(const char* what);           // sys_ppu_thread.c: PS3_AB_PERIOD tests

namespace {

constexpr int kWindows = 4;
// The windows' object (the first word of what the function gets), the same in all versions of the game:
constexpr uint32_t kTexture = 8 + 18;         // pictures until the function has to look after a texture (0: nothing to do)
constexpr uint32_t kWater = 0x280 + 0x180, kState = 0x200;       // how much water a window has, by its last job
constexpr float kNone = 1e-5f;                // the game draws no water below this
constexpr double kEvery = 0.1;                // seconds

bool on()
{
    static const bool v = [] {
        const char* const e = getenv("GT5_DRY_GLASS");
        const bool y = !(e && *e == '0');
        if (!y) fprintf(stderr, "[dry-glass] off (GT5_DRY_GLASS=0)\n");
        return y;
    }();
    return v;
}

uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
float rdf(uint32_t a) { const uint32_t v = rd32(a); float f; memcpy(&f, &v, 4); return f; }
bool in_ram(uint32_t a, uint32_t n) { return a >= 0x10000u && a < 0xD0000000u && n <= 0xD0000000u - a; }

struct Seen { uint32_t obj; double due; };    // a windows' object, and how long it has been without jobs, in seconds
Seen s_seen[4];                               // one a player's car
unsigned s_next;
uint64_t s_pictures, s_without, s_say = 600;

// True: this picture does without the jobs. Else ctx's f1, the time they are given, may be longer than one picture's.
bool leave_out(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    if (!in_ram(self, 16) || !vm_base[self + 8]) return false;                // the game's own test: nothing to do then
    const uint32_t obj = rd32(self);
    if (!in_ram(obj, 0x1880)) return false;
    s_pictures++;
    Seen* s = nullptr;
    for (Seen& q : s_seen) if (q.obj == obj) s = &q;
    if (!s) { s_seen[s_next++ % 4u] = { obj, 0.0 }; return false; }
    bool dry = !vm_base[obj + kTexture];
    for (int i = 0; i < kWindows && dry; i++) dry = rdf(obj + kWater + (uint32_t)i * kState) < kNone;       // not for a NaN
    const double dt = ctx->fpr[1];
    if (!dry || !(dt >= 0.0 && dt < kEvery)) { s->due = 0.0; return false; }
    s->due += dt;
    if (s->due + dt * 0.5 < kEvery) { s_without++; return true; }
    ctx->fpr[1] = (float)s->due;
    s->due = 0.0;
    return false;
}

}  // namespace

// "Move the water on the windows": r3 -> the windows' object, f1 the time since the last picture (src/native/ppu_natives.txt,
// wrap:window_water). The game's thread that draws calls it once a picture.
extern "C" int gt5_pre_window_water(ppu_context* ctx)
{
    if (!on() || ps3_ab_on("dryglass") == 0) return 0;
    const bool out = leave_out(ctx);
    if (s_pictures >= s_say) {
        fprintf(stderr, "[dry-glass] the water on the car's windows: %llu of %llu pictures did without its 4 jobs, the windows being "
                "dry (GT5_DRY_GLASS=0: they run for every picture)\n", (unsigned long long)s_without, (unsigned long long)s_pictures);
        s_say *= 10u;
    }
    return out;
}
extern "C" void gt5_hook_window_water(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
