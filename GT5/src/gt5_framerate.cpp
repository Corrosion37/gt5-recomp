// Frame rate: the game's own 30 fps screens run at 60, and the 60 / 30 setting gets GT5's half-rate switch.
//
// [screens60] GT5's scripts hold many screens at 30 frames a second: the main menu while its tips show, car dealers,
// licence introductions, the screen before a race, B-Spec's full view and live timing, Photo Mode, the manual, films
// (main::menu::FrameInterval = 2, refreshes per frame). A PS3 needed that to draw them; nothing in the game steps by
// it: the race runs in its own 60 Hz thread (gt5_ticks.cpp), menus move by the time that passed, and what counts in
// frames (a held button's repeat) reads this same number, which is why the number itself is changed and not only
// the wait. At every vblank beat a value of 2 to 4 is set to 1. GT5_GAME_30FPS=1 leaves the game's own. Frame rate
// 30 and Menu frame rate 30 (the player's choice) work through the switch below and are not touched.
//
// Where the number is: the application object at +0x1C, through a global that two pieces of code load:
//   Europe / Asia 1.00, Asia 2.01   the script native itself (words in kSetter), its global in a TOC slot
//   Europe 2.11 and 2.17            the end of a race's screen, which sets it to 1: lis / li 1 / lwz / stw (kReset)
// Exactly one match or nothing is touched (one [frame-rate] line says so).
//
// The half-rate mod (GT5\mods\half-rate, scripts\mods.py) makes the lifted frame pacer read a plain global,
// g_mod_half_rate, at every frame instead of the game's own refresh interval: 1 = wait two refreshes a frame
// (real speed at 30 frames a second). The runtime's Frame rate setting (ps3recomp libs\video\rsx_frame_rate.c) sets
// it from GT5_SPEED while the game runs: no re-lift, nothing in the generated code or in the mod changes. Its
// start-up value is the mod's switch (GT5_MOD_HALF_RATE); Frame rate 30, or any change of it, sets it from the first
// vblank beat on.
//
// GT5_HAVE_HALF_RATE comes from CMakeLists.txt when src\gen\mods.cpp defines g_mod_half_rate (the mod applies
// to this EBOOT and the tree has it). Without it nothing is registered and the menu has no Frame rate row.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gt5_find.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" volatile unsigned g_gt5_settings_gen;             // goes up with every changed setting (gt5_settings.h)
extern "C" unsigned long long cellPad_now_ms(void);
extern "C" void rsx_frame_rate_set_switch(int* half_rate);   // ps3recomp libs\video\rsx_frame_rate.h
extern "C" void rsx_frame_rate_set_beat(void (*fn)(void));

namespace {

const uint32_t kInterval = 0x1C;   // the application object's refreshes per frame

uint32_t s_app;                    // the global that holds the application object

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

int32_t low(uint32_t w) { return (int16_t)(w & 0xFFFF); }

uint32_t find_app()
{
    const gt5_find_segs* s = gt5_find_segments();
    uint32_t at[2];
    // lwz r9,X(r2) / mflr / cmpwi cr7,r4,0 / bl / stdu r1,-160 / mr r28,r3 / lwz r31,0(r9) / lwz r30,0x1C(r31)
    static const uint32_t kSetter[8] = {0x81220000, 0x7C0802A6, 0x2F840000, 0x48000001,
                                        0xF821FF61, 0x7C7C1B78, 0x83E90000, 0x83DF001C};
    static const uint32_t kSetterMask[8] = {0xFFFF0000, ~0u, ~0u, 0xFC000003, ~0u, ~0u, ~0u, ~0u};
    if (gt5_find_pattern_all(kSetter, kSetterMask, 8, at, 2) == 1) {
        const uint32_t opd = gt5_find_word(at[0], s->data_lo, s->data_hi);
        const uint32_t slot = opd ? gt5_find_opd_toc(opd) + (uint32_t)low(rd32(at[0])) : 0;
        const uint32_t g = gt5_find_in_image(slot) ? gt5_find_rd32(slot) : 0;
        if (g >= s->data_lo && gt5_find_in_image(g)) return g;
    }
    // lis r9,HI / li r0,1 / lwz r11,LO(r9) / stw r0,0x1C(r11)
    static const uint32_t kReset[4] = {0x3D200000, 0x38000001, 0x81690000, 0x900B001C};
    static const uint32_t kResetMask[4] = {0xFFFF0000, ~0u, 0xFFFF0000, ~0u};
    if (gt5_find_pattern_all(kReset, kResetMask, 4, at, 2) == 1) {
        const uint32_t g = (rd32(at[0]) << 16) + (uint32_t)low(rd32(at[0] + 8));
        if (g >= s->data_lo && gt5_find_in_image(g)) return g;
    }
    return 0;
}

// At every vblank beat (the runtime's ticker thread). The game writes the number when a screen opens, so a screen
// that asks for 30 shows at most one frame at that pace.
void beat()
{
    static unsigned gen = ~0u;
    static bool keep;
    static int said;
    if (gen != g_gt5_settings_gen) {
        gen = g_gt5_settings_gen;
        keep = gt5_setting_is("GT5_GAME_30FPS", "1") != 0;
    }
    if (keep) return;
    const uint32_t app = rd32(s_app);
    if (app < 0x10000 || app >= 0xD0000000u || (app & 3)) return;   // not made yet
    const uint32_t v = rd32(app + kInterval);
    if (v < 2 || v > 4) return;
    const uint32_t one = __builtin_bswap32(1);
    memcpy(vm_base + app + kInterval, &one, 4);
    if (said < 60) {
        said++;
        fprintf(stderr, "[frame-rate] t=%llu the game asked for %u fps on this screen: stays at 60%s\n",
                cellPad_now_ms(), 60 / v, said == 60 ? " (not said again)" : "");
    }
}

void loaded()
{
    s_app = find_app();
    if (s_app) rsx_frame_rate_set_beat(beat);
    else fprintf(stderr, "[frame-rate] this game version's own 30 fps screens weren't found: they stay at 30\n");
}

const int s_loaded = (ps3_on_loaded(loaded), 0);

}  // namespace

// The application object's global, for the check in GT5\linux\test_framerate.cpp.
extern "C" uint32_t gt5_framerate_find_app(void) { return find_app(); }

#if defined(GT5_HAVE_HALF_RATE) && GT5_HAVE_HALF_RATE
extern "C" int g_mod_half_rate;

namespace {
const int s_registered = (rsx_frame_rate_set_switch(&g_mod_half_rate), 0);
}  // namespace
#endif
