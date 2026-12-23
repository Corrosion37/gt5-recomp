// gt5_autoquality.cpp - "Automatic" for Shadows and Car reflections: sizes chosen while a track loads, from how much time
// the graphics card had left in the races before.
//
// Both settings draw pictures the PS3 kept small: the sun's shadow map (LD_SHADOWS) and the cube of surroundings the cars'
// paint reflects (LD_REFLECTIONS). A bigger one costs card time in every frame and its memory is made anew, so the size
// must not change in a race. With a setting on "auto" (only then) this file measures races as gt5_extradetail.cpp does and
// decides once at each track load (gt5_autoquality.h):
//   up a step      when the card worked 55 % of the time or less in nine seconds of ten, and hardly a frame was lost
//   back a step    when frames were lost in a tenth of the seconds and the card was busy, or right after a step up; that
//                  step isn't tried again until a setting changes
// The first race of a session runs at what both settings are when unset: High and the game's own size. Nothing is kept
// from one session to the next. DirectX 12 also asks whether the card has the memory (ld_auto_room in rsx_live_draw.c).
//
// The load: function 3 of GTRender::AsyncCourseRenderer starts the loading of a course, once for each. Its descriptor
// leads here first; here a counter goes up, nothing else. Not found: both stay at their first sizes, one line in the log.
#include <atomic>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gt5_autoquality.h"
#include "gt5_find.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" long long gt5_race_view_age_ms(void);                   // gt5_carlod.cpp; below 0: no race view yet
extern "C" void rsx_auto_quality_set(int shadows, int reflections);   // libs/video/rsx_frame_rate.h
extern "C" int rsx_auto_quality_asked(void);
extern "C" volatile unsigned g_gt5_settings_gen;
struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };   // generated/ppu_recomp_table.cpp
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

void (*s_load)(ppu_context*);
std::atomic<unsigned> s_loads{0};
std::atomic<bool> s_found{false};
gt5_autoquality_rule s_rule;                 // the refresh thread's alone

const char* shadows_name(int k) { return k == 2 ? "Ultra" : k == 1 ? "High" : "Standard"; }

void loading(ppu_context* ctx)
{
    s_loads.fetch_add(1, std::memory_order_relaxed);
    s_load(ctx);
    while (g_trampoline_fn) {                // what it jumped to at its end
        void (*next)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        next(ctx);
    }
}

void loaded()
{
    const uint32_t opd = gt5_autoquality_find(), code = gt5_find_opd_code(opd);
    for (uint64_t i = 0; code && i < function_table_count && !s_load; i++)
        if (function_table[i].addr == code) s_load = function_table[i].func;
    if (!s_load) return;
    ppu_register_function(opd, loading);
    const uint32_t v = __builtin_bswap32(opd);
    memcpy(vm_base + opd, &v, 4);            // the descriptor names itself: the function registered for it
    s_found.store(true, std::memory_order_relaxed);
}

const int s_loaded = (ps3_on_loaded(loaded), 0);

}  // namespace

void gt5_autoquality_second(bool race, bool own_detail, float shown, float card)
{
    if (race && s_rule.steps()) s_rule.second(own_detail, shown, card);
}

int gt5_autoquality_beat(void)
{
    static unsigned gen, seen;
    static int asked, waits, said;
    if (gen != g_gt5_settings_gen || asked != rsx_auto_quality_asked()) {
        gen = g_gt5_settings_gen;
        asked = rsx_auto_quality_asked();   // a setting this renderer doesn't know must not take up steps
        const auto was = s_rule.now();
        s_rule.settings((asked & 1) && gt5_setting_is("LD_SHADOWS", "auto"), (asked & 2) && gt5_setting_is("LD_REFLECTIONS", "auto"));
        if (s_rule.now() != was) rsx_auto_quality_set(s_rule.now().shadows, s_rule.now().reflections);
        static bool told;
        if (s_rule.steps() && !told && !s_found.load(std::memory_order_relaxed)) {
            told = true;
            fprintf(stderr, "[auto-quality] the loading of tracks wasn't found in this executable: shadows and car reflections stay as they are\n");
        }
    }
    const unsigned loads = s_loads.load(std::memory_order_relaxed);
    if (loads != seen) { seen = loads; waits = 300; }
    if (!s_rule.steps()) return 0;
    if (!waits) return 1;
    waits--;
    const long long view = gt5_race_view_age_ms();
    if (view >= 0 && view < 1000) return 1;   // a race is still on the screen: within the next 5 seconds or not at all
    waits = 0;
    const auto was = s_rule.now();
    const int raced = s_rule.raced, lost = s_rule.lost;
    const float busy = s_rule.busy();
    const bool changed = s_rule.load();
    const auto to = s_rule.now();
    if (changed) rsx_auto_quality_set(to.shadows, to.reflections);
    if (++said <= 40)
        fprintf(stderr, "[auto-quality] a track loads: shadows %s, car reflections x%d (%s %s, x%d): %s; %d s raced, %d with lost frames, card busy up to %.0f %%\n",
                shadows_name(to.shadows), to.reflections, changed ? "were" : "as before,", shadows_name(was.shadows), was.reflections, s_rule.why,
                raced, lost, busy < 0 ? -1.0 : 100.0 * busy);
    return 1;
}

uint32_t gt5_autoquality_find(void)
{
    const uint32_t vt = gt5_find_vtable("N8GTRender19AsyncCourseRendererE");
    const uint32_t opd = vt ? gt5_find_slot_opd(vt, 3) : 0, code = gt5_find_opd_code(opd);
    if (!code || !gt5_find_slot_opd(vt, 20)) return 0;
    // It keeps the course's settings, its second argument, right at its start: mr r27,r4; mr r4,r3.
    for (uint32_t ea = code; ea < code + 0x40; ea += 4)
        if (gt5_find_rd32(ea) == 0x7C9B2378u && gt5_find_rd32(ea + 4) == 0x7C641B78u) return opd;
    return 0;
}
