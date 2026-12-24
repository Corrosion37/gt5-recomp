// gt5_crowdsheet.cpp -- the spectators' sheet, drawn thirty times a second instead of in every picture.
//
// GT5's stands are flat cards with one picture on them: a sheet of 512x128 with 15 spectators, whom the game draws anew, as
// 15 small models with joints, in every picture (GTCourse::AudienceManager). That is 0.7 to 0.9 ms of the thread that draws
// (players' logs, 2.11), about 45 car jobs, as many draws and a chain of smaller copies of the sheet.
//
// Since 2.01 the game itself moves each of them only in every second picture, half of them in one and half in the next. So a
// sheet drawn in every second picture still shows every pose of each, half of them one picture late. 1.00 moves all of them in
// every picture; there the sheet gets the thirty poses a second that the later versions have. Above 60 pictures a second the
// sheet stays at about thirty, below 45 it is as before in 1.00 and every second picture's in the later versions.
//
// Left out is the whole call, as the game does it on a course without spectators; the sheet has memory of its own and stays
// what it was. The first pictures after a course has been loaded always have it.
//
//   GT5_CROWD_SHEET=0   the sheet is drawn in every picture, as before
//
// The log says after 600 pictures, and ever more rarely after that, how many had it drawn.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>

#include "ppu_context.h"
#include "gt5_find.h"

extern "C" uint8_t* vm_base;
extern "C" int ps3_ab_on(const char* what);           // sys_ppu_thread.c: PS3_AB_PERIOD tests

#ifdef GT5_CROWD_TEST
extern "C" double gt5_crowd_test_now(void);           // the test's own clock and version of the game
extern "C" int gt5_crowd_test_old(void);
#endif

namespace {

constexpr double kEvery = 1.0 / 30.0;                 // seconds

bool on()
{
    static const bool v = [] {
        const char* const e = getenv("GT5_CROWD_SHEET");
        const bool y = !(e && *e == '0');
        if (!y) fprintf(stderr, "[crowd-sheet] off (GT5_CROWD_SHEET=0)\n");
        return y;
    }();
    return v;
}

double now()
{
#ifdef GT5_CROWD_TEST
    return gt5_crowd_test_now();
#else
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
#endif
}

bool old_version()                                    // 1.00: other first pictures, everybody moves in every picture
{
#ifdef GT5_CROWD_TEST
    return gt5_crowd_test_old() != 0;
#else
    static const bool v = [] { const int r = gt5_find_release(); return r == GT5_REL_EU100 || r == GT5_REL_AS100; }();
    return v;
#endif
}

uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
bool in_ram(uint32_t a, uint32_t n) { return a >= 0x10000u && a < 0xD0000000u && n <= 0xD0000000u - a; }

uint32_t s_obj;                                       // whose sheet it is
double s_last, s_drawn;                               // the last call, the last sheet
int s_since;                                          // pictures since that sheet, this one counted
uint64_t s_pictures, s_without, s_say = 600;

bool leave_out(uint32_t self)
{
    if (!in_ram(self, 0x340)) return false;
    // A new course's sheet: the game counts its first pictures down (their smaller copies are made another way).
    const bool first = old_version() ? (int32_t)rd32(self + 0x33C) > 0 : vm_base[self + 5] != 0;
    const double t = now(), one = t - s_last;
    s_last = t;
    s_pictures++;
    s_since++;
    // Half a picture early is on time: at 60 a second the second picture is it, whether it comes after 32 or 34 ms.
    const bool due = t - s_drawn + 0.5 * one >= kEvery && (s_since >= 2 || old_version());
    if (self != s_obj || first || due || !(one >= 0.0 && one < 0.25)) {
        s_obj = self; s_drawn = t; s_since = 0;
        return false;
    }
    s_without++;
    return true;
}

}  // namespace

// "Draw the spectators' sheet": r3 -> the AudienceManager (src/native/ppu_natives.txt, wrap:crowd_sheet). The game's thread
// that draws calls it once a picture.
extern "C" int gt5_pre_crowd_sheet(ppu_context* ctx)
{
    if (!on() || ps3_ab_on("crowdsheet") == 0) return 0;
    const bool out = leave_out((uint32_t)ctx->gpr[3]);
    if (s_pictures >= s_say) {
        fprintf(stderr, "[crowd-sheet] the spectators' sheet was drawn in %llu of %llu pictures (GT5_CROWD_SHEET=0: in every one)\n",
                (unsigned long long)(s_pictures - s_without), (unsigned long long)s_pictures);
        s_say *= 10u;
    }
    return out;
}
extern "C" void gt5_hook_crowd_sheet(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
