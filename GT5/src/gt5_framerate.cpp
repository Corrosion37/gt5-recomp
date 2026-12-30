// Frame rate: the game's own 30 fps screens run at 60, and the 60 / 30 setting gets GT5's half-rate switch.
//
// [screens60] GT5's scripts hold many screens at 30 frames a second: the main menu while its tips show, car dealers,
// licence introductions, the screen before a race, B-Spec's full view and live timing, Photo Mode, the manual, films
// (main::menu::FrameInterval = 2, refreshes per frame). A PS3 needed that to draw them; nothing in the game steps by
// it: the race runs in its own 60 Hz thread (gt5_ticks.cpp), menus move by the time that passed, and what counts in
// frames (a held button's repeat) reads this same number, which is why the number itself is changed and not only
// the wait. A value of 2 to 4 is set to 1 in three places:
//   - right after the script native that sets it (a wrapper: the native's descriptor points at itself, and that address
//     is registered as the wrapper). The screen before a race sets it again in every picture, a moment before the frame
//     pacer reads it, so the beat alone came too late there and the screen stayed at 30 (JohnnyGusta's logs of test
//     build 60: asked every 31 ms, pictures of 33.3 ms; moonphase saw it);
//   - right after the race's draw step (the Organizer's vtable slot 0x30, in every version of the game). That step writes
//     the number itself in every picture, and 2 before a race and in other scenes at the track: the script's wrapper never
//     saw that one, and the pacer had read it before the next beat came, so a PC that draws a picture in less than one
//     refresh always waited for two (test build 63, JohnnyGusta: the first 5 to 6 s after every restart at 30);
//   - at every vblank beat, for whatever else writes it.
// GT5_GAME_30FPS=1 leaves the game's own. Frame rate 30 and Menu frame rate 30 (the player's choice) work through the
// switch below and are not touched.
//
// Where the number is: the application object at +0x1C, through a global that these pieces of code load:
//   Europe / Asia 1.00, Asia 2.01   the script native itself (words in kSetter), its global in a TOC slot
//   Europe 2.11 and 2.17            the script native (kSetter2), its global by lis / lwz
//                                   else the end of a race's screen, which sets it to 1: lis / li 1 / lwz / stw (kReset)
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
#include <atomic>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gt5_find.h"
#include "ppu_context.h"

struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };   // generated/ppu_recomp_table.cpp
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" volatile unsigned g_gt5_settings_gen;             // goes up with every changed setting (gt5_settings.h)
extern "C" unsigned long long cellPad_now_ms(void);
extern "C" void rsx_frame_rate_set_switch(int* half_rate);   // ps3recomp libs\video\rsx_frame_rate.h
extern "C" void rsx_frame_rate_set_beat(void (*fn)(void));
extern "C" void (*g_gt5_beat_also)(void);
void (*g_gt5_beat_also)(void) = nullptr;   // called at every beat as well (gt5_extradetail.cpp)
extern "C" void (*g_gt5_draw_also)(uint32_t org);
void (*g_gt5_draw_also)(uint32_t org) = nullptr;   // called after the race's draw step as well, on the game's main thread (gt5_courselive.cpp)
extern "C" void gt5_highfps_beat(void);          // gt5_highfps.cpp: puts the frame pacer back when a race went away
extern "C" void gt5_highfps_interval(int before);   // ... the script is about to read or set the number, and has

namespace {

const uint32_t kInterval = 0x1C;   // the application object's refreshes per frame

uint32_t s_app;                    // the global that holds the application object
uint32_t s_set_opd;                // the script native's descriptor, 0 = not found
void (*s_set)(ppu_context*);       // the native itself, lifted
void (*s_draw)(ppu_context*);      // the race's draw step, lifted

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
    s_set_opd = 0;
    if (gt5_find_pattern_all(kSetter, kSetterMask, 8, at, 2) == 1) {
        const uint32_t opd = gt5_find_word(at[0], s->data_lo, s->data_hi);
        const uint32_t slot = opd ? gt5_find_opd_toc(opd) + (uint32_t)low(rd32(at[0])) : 0;
        const uint32_t g = gt5_find_in_image(slot) ? gt5_find_rd32(slot) : 0;
        if (g >= s->data_lo && gt5_find_in_image(g)) { s_set_opd = opd; return g; }
    }
    // lis r9,HI / mflr / cmpwi cr7,r4,0 / bl / stdu r1,-160 / mr r30,r3 / lwz r31,LO(r9) / lwz r28,0x1C(r31)
    static const uint32_t kSetter2[8] = {0x3D200000, 0x7C0802A6, 0x2F840000, 0x48000001,
                                         0xF821FF61, 0x7C7E1B78, 0x83E90000, 0x839F001C};
    static const uint32_t kSetter2Mask[8] = {0xFFFF0000, ~0u, ~0u, 0xFC000003, ~0u, ~0u, 0xFFFF0000, ~0u};
    if (gt5_find_pattern_all(kSetter2, kSetter2Mask, 8, at, 2) == 1) {
        const uint32_t g = (rd32(at[0]) << 16) + (uint32_t)low(rd32(at[0] + 24));
        if (g >= s->data_lo && gt5_find_in_image(g)) { s_set_opd = gt5_find_word(at[0], s->data_lo, s->data_hi); return g; }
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

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

// 2 to 4 refreshes a picture become 1; what it was, else 0. Only a word the game just wrote is changed, by the thread that
// wrote it or at the beat: both write the same 1.
uint32_t to_60()
{
    const uint32_t app = rd32(s_app);
    if (app < 0x10000 || app >= 0xD0000000u || (app & 3)) return 0;   // not made yet
    const uint32_t v = rd32(app + kInterval);
    if (v < 2 || v > 4) return 0;
    const uint32_t one = __builtin_bswap32(1);
    memcpy(vm_base + app + kInterval, &one, 4);
    return v;
}

std::atomic<bool> s_keep{true};    // GT5_GAME_30FPS=1, and until the first beat has read the settings
std::atomic<unsigned> s_asked{0};  // how often one of the two wrappers found less than 60, what, and which one it was
std::atomic<uint32_t> s_asked_v{0};
std::atomic<bool> s_asked_race{false};

// One of the game's functions that set the number, and 60 again before the frame pacer reads it.
void then_60(void (*fn)(ppu_context*), ppu_context* ctx, bool race)
{
    fn(ctx);
    while (g_trampoline_fn) {                // what it jumped to at its end
        void (*next)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        next(ctx);
    }
    if (s_keep.load(std::memory_order_relaxed)) return;
    if (const uint32_t v = to_60()) {
        s_asked_v.store(v, std::memory_order_relaxed);
        s_asked_race.store(race, std::memory_order_relaxed);
        s_asked.fetch_add(1, std::memory_order_relaxed);
    }
}
void set_interval(ppu_context* ctx)      // the game's script: reads the number, and sets it when it gives one
{
    gt5_highfps_interval(1);
    then_60(s_set, ctx, false);
    gt5_highfps_interval(0);
}
void draw_step(ppu_context* ctx)         // the race, once a picture
{
    const uint32_t org = (uint32_t)ctx->gpr[3];
    then_60(s_draw, ctx, true);
    if (void (*const also)(uint32_t) = g_gt5_draw_also) also(org);
}

// At every vblank beat (the runtime's ticker thread). A line per screen that asks: the first time, and again after two
// seconds without.
void beat()
{
    gt5_highfps_beat();
    if (void (*const also)(void) = g_gt5_beat_also) also();
    if (!s_app) return;
    static unsigned gen = ~0u;
    static unsigned seen;
    static int said;
    static unsigned long long last;
    if (gen != g_gt5_settings_gen) {
        gen = g_gt5_settings_gen;
        s_keep.store(gt5_setting_is("GT5_GAME_30FPS", "1") != 0, std::memory_order_relaxed);
    }
    if (s_keep.load(std::memory_order_relaxed)) return;
    const uint32_t late = to_60();
    const unsigned n = s_asked.load(std::memory_order_relaxed);
    if (!late && n == seen) return;
    const unsigned long long t = cellPad_now_ms();
    if ((!last || t - last > 2000) && said < 60) {
        said++;
        fprintf(stderr, "[frame-rate] t=%llu the game asked for %u fps on this screen: stays at 60%s%s\n", t,
                60 / (late ? late : s_asked_v.load(std::memory_order_relaxed)),
                n == seen ? " (seen at the beat)" : s_asked_race.load(std::memory_order_relaxed) ? " (the race's drawing)" : "",
                said == 60 ? " (not said again)" : "");
    }
    seen = n;
    last = t ? t : 1;
}

// The descriptor's own address stands in for the function, so every call through it lands in the wrapper.
bool wrap(uint32_t opd, void (**fn)(ppu_context*), void (*wrapper)(ppu_context*))
{
    if (!opd || (*fn = lifted(rd32(opd))) == nullptr) return false;
    ppu_register_function(opd, wrapper);
    const uint32_t self = __builtin_bswap32(opd);
    memcpy(vm_base + opd, &self, 4);
    return true;
}

// The descriptor of the race's draw step, 0 unless the Organizer is the only class that has it.
uint32_t find_draw_step()
{
    const gt5_find_segs* s = gt5_find_segments();
    const uint32_t vt = gt5_find_vtable("N11GTFramework9Organizer4ImplE");
    const uint32_t opd = vt ? gt5_find_slot_opd(vt, 0x30 / 4) : 0;
    const uint32_t a = gt5_find_opd_code(opd) ? gt5_find_word(opd, s->data_lo, s->data_hi) : 0;
    return a && !gt5_find_word(opd, a + 4, s->data_hi) ? opd : 0;
}

void loaded()
{
    s_app = find_app();
    if (s_app && !wrap(s_set_opd, &s_set, set_interval))
        fprintf(stderr, "[frame-rate] the script's own setting of the frame rate wasn't found: some screens stay at 30\n");
    if (s_app && !wrap(find_draw_step(), &s_draw, draw_step))
        fprintf(stderr, "[frame-rate] the race's own setting of the frame rate wasn't found: the screen before a race stays at 30\n");
    rsx_frame_rate_set_beat(beat);
    if (!s_app) fprintf(stderr, "[frame-rate] this game version's own 30 fps screens weren't found: they stay at 30\n");
}

const int s_loaded = (ps3_on_loaded(loaded), 0);

}  // namespace

// [highfps] The application object, 0 = not made yet or not found.
extern "C" uint32_t gt5_framerate_app(void)
{
    if (!s_app) return 0;
    const uint32_t app = rd32(s_app);
    return app < 0x10000 || app >= 0xD0000000u || (app & 3) ? 0 : app;
}

// The application object's global, for the check in GT5\linux\test_framerate.cpp.
extern "C" uint32_t gt5_framerate_find_app(void) { return s_app; }

#if defined(GT5_HAVE_HALF_RATE) && GT5_HAVE_HALF_RATE
extern "C" int g_mod_half_rate;

namespace {
const int s_registered = (rsx_frame_rate_set_switch(&g_mod_half_rate), 0);
}  // namespace
#endif
