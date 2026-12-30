// gt5_rain.cpp - Rain on any track (GT5_RAIN=rain, changing; not set = every race has the weather GT5 gave it).
//
// GT5 lets it rain on the few tracks that have a wet version. Nothing in the race asks the track, though: the weather is worked
// out from the race's own numbers, the clock and a random number, and from the weather how much water lies on the road and how warm it is;
// that goes to every car's tyres on every track. The drops on the glass follow the weather too. What a dry track lacks is
// in its own files: a grey sky, fog and a road that looks wet. Those stay as they are.
//
// So the race gets other weather numbers as it starts: at the function that takes them from the game's script (Europe 1.00:
// 0040FD44; r3 the race, r4 the numbers, which are the starter's own copy). A replay is set up by another function, and
// the numbers are saved with it: a race driven in the rain is a replay in the rain, here and on any other copy of GT5.
//
//   rain      what GT5's own "it rains" set-up writes (Europe 1.00: 003EFB74 with 2 as the weather asked for), the same bits
//   changing  as the career's own wet races: it comes and goes, no two races alike; the road is dry at the start
//
// Left alone: a race with other players (all need the same weather), one that has weather of its own already, time and drift
// trials and overtaking (their times and medals are made for a dry road), and the demonstration races of the menus.
//
// Log, one line for each race started: [rain] this race: rain | this race: changing | left alone: online ...
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ppu_context.h"
#include "gt5_career.h"

extern "C" uint8_t* vm_base;
extern "C" size_t gt5_setting_str(const char* key, char* out, size_t n);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp

namespace {

// In a race's numbers (the same in all five releases):
constexpr uint32_t kType = 0x04;          // 0 race, 1 time trial, 2 drift trial, 3 demonstration, 4 overtaking
constexpr uint32_t kOnline = 0x48;
constexpr uint32_t kRoad = 0xA7;          // bits 0-2 the weather asked for (0 none, 1 dry, 2 rain, 3 snow), 3-6 water on the road at the start (0..10), 7 it stays
constexpr uint32_t kCourse = 0xA8;        // 8 bytes: how the weather goes, four points over the race's time; the mark of a career race (gt5_career.h)
constexpr uint32_t kFlags = 0xB4;

constexpr uint32_t kNoRain = 0x80000000u, kNoWind = 0x40000000u, kRainOnly = 0x20000000u, kSnowOnly = 0x10000000u;
constexpr uint32_t kNoCourse = 0x08000000u, kRandom = 0x04000000u;     // not by the four points; from a new random number
constexpr uint32_t kSix = kNoRain | kNoWind | kRainOnly | kSnowOnly | kNoCourse | kRandom;

uint32_t rd32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return __builtin_bswap32(v); }
void wr32(uint8_t* p, uint32_t v) { v = __builtin_bswap32(v); memcpy(p, &v, 4); }

enum Want { kGames, kRain, kChanging };
Want wanted()
{
    char v[16] = "";
    gt5_setting_str("GT5_RAIN", v, sizeof v);
    return !strcmp(v, "rain") ? kRain : !strcmp(v, "changing") ? kChanging : kGames;
}

const char* change(uint8_t* d, Want w)
{
    if (d[kOnline]) return "left alone: online";
    const int type = (int16_t)(d[kType] << 8 | d[kType + 1]);
    if (type != 0) return "left alone: a trial, or not the player's";
    const uint32_t flags = rd32(d + kFlags);
    if (!(flags & kNoRain)) return "left alone: it has weather of its own";

    career::Mark m;                      // a career race is known by its times: it keeps them
    const bool career_race = career::unpack(rd32(d + kCourse), rd32(d + kCourse + 4), &m);
    const uint32_t late = career_race ? rd32(d + kCourse + 4) & career::kTimesMask[1] : 0x78000000u;
    if (!career_race) wr32(d + kCourse, 0x40B403C0u);      // four points; 180 s in all, 60 s and 120 s: the numbers of GT5's own
    if (w == kRain) {
        wr32(d + kCourse + 4, late | 0x00861861u);     // rain at each of the four
        wr32(d + kFlags, (flags & ~kSix) | kRainOnly | kRandom);
        d[kRoad] = (uint8_t)((d[kRoad] & 0x80) | 10 << 3 | 2);
        return "this race: rain";
    }
    wr32(d + kCourse + 4, late);
    wr32(d + kFlags, (flags & ~kSix) | kRainOnly | kNoCourse | kRandom);
    d[kRoad] = 0;
    return "this race: changing";
}

}  // namespace

// wrap:race_live in src/native/ppu_natives.txt: r3 the race, r4 its numbers (a word that leads to them).
extern "C" int gt5_pre_race_live(ppu_context* ctx)
{
    const Want w = wanted();
    if (w == kGames) return 0;
    const auto ok = [](uint32_t ea) { return !(ea & 3u) && ea >= 0x00010000u && ea < 0xE0000000u; };
    const uint32_t h = (uint32_t)ctx->gpr[4];
    if (!ok(h)) return 0;
    const uint32_t d = rd32(vm_base + h);
    if (!ok(d)) return 0;
    fprintf(stderr, "[rain] %s\n", change(vm_base + d, w));
    fflush(stderr);
    return 0;
}
extern "C" void gt5_hook_race_live(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

extern "C" int gt5_rain_found(void) { return gt5_ppu_hook_in_build("race_live", nullptr, nullptr) != 0; }
