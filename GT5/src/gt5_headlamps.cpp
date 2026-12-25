// gt5_headlamps.cpp - a car's headlights on whatever the light on the track (PS3_HEADLIGHTS; the row "Headlights"). Off (the
// game's own way) unless chosen.
//
// What the game does (all five releases have the same code; addresses Europe 1.00 / 2.11):
//   - Each car in a race has a light mode, the game's LightingMode: 0 automatic, 1 off, 2 position lamps, 3 low beam, 4 high beam.
//     It comes from the race's own settings ("lighting_mode", automatic in nearly every event) when the car enters the race
//     (2.11 0x0016FFCC) and doesn't change after that.
//   - Every picture of a race and of a replay is drawn from the captured state of the cars (the class at 2.11 0x016D6320), not from
//     the live cars (0x016D7640: that one's answer is never asked for; seen in a race on 2.11, 25 Dec 2026). The car's drawing
//     asks it for the mode (2.11 0x002BB850: slot +0x148, 0x002A5DF0; 1.00 +0x140, 0x00316418): three bits of the double word at
//     +0xDD8 (1.00 +0xD98) of the car's captured state. When
//     it is automatic, the light on the track where the car is decides: bright = off, dusk = position lamps, dark = low or high
//     beam. A track whose light never changes has no such measure: always off (0x002FB984 / 0x002BB9A0).
//   - R1 doesn't turn the lamps on: it switches between low and high beam (a bit in the word after the mode), and flashes them
//     where they are off (a premium car's; 0x002BB840).
// So nothing in the track's files forbids the lamps. What this does: the answer "automatic" becomes low or high beam by that
// same bit, for the car a player drives (bit 51 of the double word at +8 of the car's record, which only that car has; read in a
// race of twelve on 1.00) or for all. The captured state is not touched, so nothing of it is saved or sent to others; a replay is
// drawn the same way and shows the lamps too. An event that sets the lamps itself keeps its own.
// Seen: with low beam as the answer, all cars of a wet race at High Speed Ring drive with their lamps on (2.11).
#include "ppu_context.h"

#include <cstdint>
#include <cstdio>

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" int gt5_setting_int(const char* key, int def);

namespace {

uint32_t s_state_at;       // where a car's captured state keeps the double word with the mode (read from the game's code); 0 = not this copy
int s_beam_bit;            // the bit of it for the high beam
int s_want;                // 0 the game's, 1 the player's car, 2 all cars
unsigned s_gen = ~0u;
bool s_said;

uint32_t rd32(uint32_t a) { const unsigned char* p = vm_base + a; return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
bool guest(uint64_t a) { return a >= 0x10000 && a < 0xCFFF0000ull && !(a & 3); }

uint64_t rd64(uint32_t a) { return (uint64_t)rd32(a) << 32 | rd32(a + 4); }

// rldicl r3,r3,sh,mb: which bit it brings to the bottom; -1: something else
int field(uint32_t w, unsigned mb) { return (w & 0xFFFF07FDu) == (0x78630000u | (mb & 31) << 6 | (mb & 32)) ? (int)(64 - ((w >> 11 & 31) | (w & 2) << 4)) & 63 : -1; }

void loaded()
{
    unsigned at = 0;
    if (!gt5_ppu_hook_in_build("car_light_mode", &at, nullptr) || !guest(at)) return;
    // lwz r9,0x14(r3); ld r3,D(r9); rldicl r3,r3,s,61; blr; and right behind it the same for one bit, the high beam
    const uint32_t ld = rd32(at + 4);
    const int beam = field(rd32(at + 24), 63);
    if (rd32(at) != 0x81230014u || (ld & 0xFFFF0003u) != 0xE8690000u || field(rd32(at + 8), 61) < 0 || rd32(at + 12) != 0x4E800020u) return;
    if (rd32(at + 16) != 0x81230014u || rd32(at + 20) != ld || beam < 0 || rd32(at + 28) != 0x4E800020u) return;
    s_beam_bit = beam;
    s_state_at = ld & 0xFFFC;
}

struct AtLoad { AtLoad() { ps3_on_loaded(loaded); } } s_at_load;

}  // namespace

// For the menu: whether this copy of the game can have it.
extern "C" int gt5_headlamps_found(void) { return s_state_at ? 1 : 0; }

// src/native/ppu_natives.txt, hook:car_light_mode: runs after the captured car's "which light mode" (r3 on entry the car's view: its
// +8 the car's record, +0x14 its captured state; the result the mode).
extern "C" void gt5_hook_car_light_mode(ppu_context* ctx, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    if (g_gt5_settings_gen != s_gen) {
        s_gen = g_gt5_settings_gen;
        const int v = gt5_setting_int("PS3_HEADLIGHTS", 0);
        s_want = v == 1 || v == 2 ? v : 0;
        s_said = false;
    }
    if (!s_want || !s_state_at || (uint32_t)ctx->gpr[3] != 0 || !guest((uint32_t)r3)) return;
    const uint32_t state = rd32((uint32_t)r3 + 0x14);
    if (!guest(state)) return;
    if (s_want == 1) {
        const uint32_t car = rd32((uint32_t)r3 + 8);
        if (!guest(car) || !(rd64(car + 8) >> 51 & 1)) return;
    }
    const bool high = (rd64(state + s_state_at) >> s_beam_bit & 1) != 0;
    ctx->gpr[3] = high ? 4 : 3;
    if (!s_said) {
        s_said = true;
        fprintf(stderr, "[headlights] on for %s: automatic becomes %s beam\n", s_want == 1 ? "the player's car" : "all cars", high ? "high" : "low");
    }
}
