// gt5_cardirt.cpp -- how fast cars get dirty and how far, and how easily a contact leaves marks.
//
// GT5 paints dirt and scratches into a small picture laid over each car (its file for it: car_dirt.cxx), once a picture for every car
// it keeps one for. The function (2.11 0x002CC620) first adds the dirt: for each wheel its speed x the ground's own amount x a rate,
// five times that in full rain; what has gathered is painted in portions of 0.2, until 40 in all for the colour and 0.6 for how dull
// the paint gets. Then it takes the contacts since the last picture: each of 300 or more leaves one to four marks whose size grows
// with it, up to 0.15.
//
// These numbers lie together in memory, the same in all versions of the game, and are read each time. They are changed here just
// before the function runs, so a choice counts from the next picture on, and the game's own come back with "Original".
//
//   GT5_CAR_DIRT=<n>     n times as fast: 0 (none), 1 (the game's), 3, 10, 30; anything from 0 to 100
//   GT5_DIRT_LIMIT=<%>   how much at most, in percent of the game's 40 and 0.6
//   GT5_CAR_MARKS=<n>    0 none, 1 the game's, 2 more (from 120 on, twice as many), 3 many (from 50 on, up to eight each)
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ppu_context.h"
#include "gt5_find.h"

extern "C" uint8_t* vm_base;
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" int gt5_setting_int(const char* key, int def);
extern "C" int gt5_ppu_hook_in_build(const char* name, uint32_t* addr, const char** how);

namespace {

struct Number { uint32_t at, own; };           // where in the block, and the game's own word
enum { kSize, kSpot, kMarks, kPerAll, kFrom, kRate, kLimit, kDull, kNumbers };
constexpr Number k_n[kNumbers] = {
    { 0x10, 0x3D4CCCCDu },     // 0.05   a scratch's size at the smallest contact that leaves one
    { 0x20, 0x3DA3D70Au },     // 0.08   the same for a contact that doesn't slide
    { 0x18, 4u },              // marks a contact at most, a whole number
    { 0x1C, 0x45DAC000u },     // 7000   the strength that leaves all of them, by chance fewer
    { 0x3C, 0x43960000u },     // 300    the smallest contact that leaves one
    { 0x60, 0x3CF5C28Fu },     // 0.03   the dirt's rate
    { 0x80, 0x42200000u },     // 40     colour at most
    { 0x84, 0x3F19999Au },     // 0.6    dullness at most
};

uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + a, &v, 4); }
float f_of(uint32_t w) { float f; memcpy(&f, &w, 4); return f; }
uint32_t w_of(float f) { uint32_t w; memcpy(&w, &f, 4); return w; }

uint32_t s_block;                              // 0: not looked for, 1: not as expected, nothing is changed

uint32_t block()
{
    uint32_t a = 0;
    switch (gt5_find_release()) {
    case GT5_REL_EU100: case GT5_REL_AS100: a = 0x018F032Cu; break;
    case GT5_REL_AS201: a = 0x01A8D4A8u; break;
    case GT5_REL_211: case GT5_REL_217: a = 0x017E316Cu; break;
    }
    for (const Number& n : k_n) if (!a || rd32(a + n.at) != n.own) {
        fprintf(stderr, "[car-dirt] the numbers aren't where they are in the versions known here: dirt and scratches stay the game's\n");
        return 1;
    }
    return a;
}

void apply(uint32_t a)
{
    int dirt = gt5_setting_int("GT5_CAR_DIRT", 1), limit = gt5_setting_int("GT5_DIRT_LIMIT", 100), marks = gt5_setting_int("GT5_CAR_MARKS", 1);
    if (dirt < 0 || dirt > 100) dirt = 1;
    if (limit < 1 || limit > 1000) limit = 100;
    uint32_t v[kNumbers];
    for (int i = 0; i < kNumbers; i++) v[i] = k_n[i].own;
    if (dirt != 1) v[kRate] = w_of(f_of(v[kRate]) * dirt);
    if (limit != 100) { v[kLimit] = w_of(f_of(v[kLimit]) * limit / 100.0f); v[kDull] = w_of(f_of(v[kDull]) * limit / 100.0f); }
    if (marks == 0) v[kFrom] = w_of(1e30f);
    if (marks == 2 || marks == 3) {
        // The size goes by the strength over the smallest one: with a smaller smallest it is made smaller by as much, so that a
        // contact the game marks too leaves marks of the game's size.
        const float from = marks == 2 ? 120.0f : 50.0f;
        v[kFrom] = w_of(from); v[kSize] = w_of(0.05f * from / 300.0f); v[kSpot] = w_of(0.08f * from / 300.0f);
        v[kPerAll] = w_of(marks == 2 ? 3500.0f : 1750.0f);
        if (marks == 3) v[kMarks] = 8;
    }
    bool changed = false;
    for (int i = 0; i < kNumbers; i++) if (rd32(a + k_n[i].at) != v[i]) { wr32(a + k_n[i].at, v[i]); changed = true; }
    if (changed) fprintf(stderr, "[car-dirt] dirt %dx, at most %d %%, scratches %d\n", dirt, limit, marks);
}

}  // namespace

// North America's 2.11 and 2.17 have the function and keep the numbers elsewhere.
extern "C" int gt5_cardirt_found(void)
{
    if (!gt5_ppu_hook_in_build("car_dirt", nullptr, nullptr)) return 0;
    if (!s_block) s_block = block();
    return s_block != 1;
}

// src/native/ppu_natives.txt, wrap:car_dirt: the function above is about to run for a car.
extern "C" int gt5_pre_car_dirt(ppu_context*)
{
    static unsigned gen = ~0u;
    if (g_gt5_settings_gen == gen) return 0;
    gen = g_gt5_settings_gen;
    if (!s_block) {
        if (gt5_setting_int("GT5_CAR_DIRT", 1) == 1 && gt5_setting_int("GT5_DIRT_LIMIT", 100) == 100 && gt5_setting_int("GT5_CAR_MARKS", 1) == 1) return 0;
        s_block = block();
    }
    if (s_block != 1) apply(s_block);
    return 0;
}
extern "C" void gt5_hook_car_dirt(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
