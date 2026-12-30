// gt5_auto.cpp - what nobody chose and goes by earlier races, set in one place; not set and "auto" mean the same: resolution
// (LD_RES_TARGET), shadows (LD_SHADOWS), reflections (LD_REFLECTIONS), detail distance (PS3_DETAIL_DIST), exact screen pixels
// (LD_RES_FILL), texture filtering (LD_ANISO), smoke (GT5_SMOKE_FULL) and more samples than pixels in a race (LD_FINER; Resolution not
// chosen either, no DLSS, FSR or XeSS). The rule, two sentences of it, is in gt5_auto.h.
//
//   once a second     gt5_extradetail.cpp measures: pictures shown, the card, the busiest thread, the memory for drawing commands
//   a track loads     the rule decides; one [auto] line in the log says what holds from now on, and why. Nothing here moves in a race
//   between sessions  scratch/measured_pc.txt, for one card
//
// Before any race: the launcher's guess for the lines (LD_RES_FIRST), the rest by the card's memory. The frame rate isn't decided here:
// on Automatic it is the screen's own (gt5_autorate.cpp).
//
// Two smaller things move in a race, where nobody sees them change (gt5_extradetail.cpp: trees in the mirrors, tyre smoke), and so does
// Automatic detail (gt5_governor.cpp, GT5_AUTO_DETAIL) for a processor that can't keep up. While that one holds something down, the
// processor counts as busy.
//
// The load: function 3 of GTRender::AsyncCourseRenderer starts the loading of a course, once for each (the menus' course pictures too).
// Its descriptor leads here first; here a counter goes up, nothing else. Not found: all stay as they start, one line in the log.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>
#include <string>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#include "gt5_auto.h"
#include "gt5_auto_api.h"
#include "gt5_find.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" size_t gt5_setting_str(const char* key, char* out, size_t n);
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" long long gt5_race_view_age_ms(void);             // gt5_freecam.cpp; below 0: no race view yet
extern "C" int gt5_governor_step(void);                      // gt5_governor.cpp: what Automatic detail holds down now, 0 = nothing
extern "C" int rsx_refl_choice(const char* setting);         // libs/video/rsx_frame_rate.h, all of these
extern "C" void rsx_auto_quality_set(int shadows, int reflections);
extern "C" int rsx_auto_quality_asked(void);
extern "C" int rsx_auto_shadows(void);
extern "C" int rsx_auto_reflections(void);
extern "C" void rsx_auto_aniso_set(int level);
extern "C" void rsx_smoke_whole_set(int on);
extern "C" void rsx_finer_set(int step);
extern "C" int rsx_finer_auto(void);
extern "C" void (*g_rsx_auto_tell)(void);
extern "C" int rsx_auto_res_on(void);
extern "C" int rsx_auto_res_most(void);
extern "C" int rsx_auto_res_window(void);
extern "C" int rsx_auto_res_top(void);
extern "C" void rsx_auto_res_set(int most_lines);
extern "C" int rsx_card_known(char* name, size_t n, unsigned* own_mb, int* shared);
extern "C" void rsx_full_size_set(int room);
extern "C" void rsx_full_size_seen(float share);
extern "C" float rsx_full_size_share(void);
extern "C" int rsx_high_rate_stop(void);
struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };   // generated/ppu_recomp_table.cpp
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

typedef gt5_auto_rule rule;

constexpr char kFile[] = "scratch/measured_pc.txt";
void (*s_load)(ppu_context*);
std::atomic<unsigned> s_loads{0};
std::atomic<bool> s_found{false};
// the refresh thread's alone, all of these
rule s_rule;
float s_shown;                            // the height of the part of the picture that is shown, for the renderer's first picture
uint32_t s_card, s_setup;
bool s_begun, s_unsaved, s_decided;       // decided: a race of this session has had its say
int s_raced;                              // seconds of this race

// ---- the load ----
void loading(ppu_context* ctx)
{
    s_loads.fetch_add(1, std::memory_order_relaxed);
    s_load(ctx);
    while (g_trampoline_fn) {             // what it jumped to at its end
        void (*next)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        next(ctx);
    }
}
void loaded()
{
    const uint32_t opd = gt5_auto_find(), code = gt5_find_opd_code(opd);
    for (uint64_t i = 0; code && i < function_table_count && !s_load; i++)
        if (function_table[i].addr == code) s_load = function_table[i].func;
    if (!s_load) return;
    ppu_register_function(opd, loading);
    const uint32_t v = __builtin_bswap32(opd);
    memcpy(vm_base + opd, &v, 4);         // the descriptor names itself: the function registered for it
    s_found.store(true, std::memory_order_relaxed);
}
const int s_loaded = (ps3_on_loaded(loaded), 0);

// ---- the settings ----
uint32_t hash(uint32_t h, const char* p) { do h = (h ^ (unsigned char)*p) * 16777619u; while (*p++); return h; }

// The settings a picture's cost depends on.
uint32_t setup_now()
{
    static const char* const keys[] = {
        "GT5_RENDERER", "LD_RES_TARGET", "LD_RES_FILL", "PS3_VIDEO_MODE", "LD_AA", "LD_DLSS_SCALE", "LD_FRAMEGEN", "LD_SHADOWS", "LD_REFLECTIONS",
        "PS3_DETAIL_DIST", "PS3_CAR_DETAIL", "PS3_WORLD_DETAIL", "GT5_DETAIL", "GT5_AUTO_DETAIL", "PS3_RACE_CARS", "PS3_SHADOW_REACH", "PS3_TRACK_SHADOWS",
        "LD_ANISO", "LD_FINER", "GT5_SMOKE_FULL",
    };
    uint32_t h = 2166136261u;
    for (const char* k : keys) {
        char v[64];
        gt5_setting_str(k, v, sizeof v);
        h = hash(h, v);
    }
    return h;
}

// What is left to the rule; the player's own word for the rest, at once.
void options()
{
    char detail[64], shadows[64], fill[64], v[64], smoke[64], aa[64];
    gt5_setting_str("GT5_DETAIL", detail, sizeof detail);
    gt5_setting_str("LD_SHADOWS", shadows, sizeof shadows);
    gt5_setting_str("LD_RES_FILL", fill, sizeof fill);
    gt5_setting_str("LD_REFLECTIONS", v, sizeof v);
    gt5_setting_str("GT5_SMOKE_FULL", smoke, sizeof smoke);
    gt5_setting_str("LD_AA", aa, sizeof aa);
    const bool lighter = detail[0] && strcmp(detail, "custom") != 0, light = !strcmp(detail, "vlight") || !strcmp(detail, "1999");
    const auto own = [](const char* k) {   // the player set it to something else than the game's
        const double x = gt5_setting_float(k, 100.0);
        return x == x && x != 0.0 && x != 100.0;
    };
    const int asked = rsx_auto_quality_asked();   // a setting this renderer doesn't know takes no part
    const int refl = atoi(v) >= 8 ? 8 : rsx_refl_choice(v);   // 8: the whole track in them too (gt5_envshadow.cpp)
    const rule::options was = s_rule.opt;
    rule::options o;
    o.top = rsx_auto_res_top();
    o.window = rsx_auto_res_window();
    if (o.top <= 0) o.top = 1080;
    if (o.window <= 0) o.window = o.top;
    o.lines = rsx_auto_res_on() != 0;
    o.shadows = (asked & 1) && (!shadows[0] || !strcmp(shadows, "auto"));
    o.reflections = (asked & 2) && !lighter && refl == 0;
    o.exact = !fill[0] && !light && !gt5_setting_is("LD_FILL", "0");
    gt5_setting_str("PS3_DETAIL_DIST", v, sizeof v);
    o.distance = (!v[0] || !strcmp(v, "auto")) && !lighter && !own("PS3_CAR_DETAIL") && !own("PS3_WORLD_DETAIL") && !(gt5_setting_float("PS3_WORLD_ROUGHEST", 0.0) > 0.5);

    unsigned mb = 0;
    int shared = 1;
    rsx_card_known(nullptr, 0, &mb, &shared);
    o.filter = (asked & 4) != 0;
    o.smoke = !smoke[0] && !light && rsx_smoke_whole_fits(o.window, mb, shared);
    // DLSS, FSR and XeSS size the 3D view themselves.
    o.finer = rsx_finer_auto() && rsx_auto_res_on() && !light && strncmp(aa, "dl", 2) && strncmp(aa, "fsr", 3) && strncmp(aa, "xess", 4) ? rsx_finer_most(o.window, mb, shared) : 0;
    rule start;
    start.opt = o;
    start.start(rule::class_of(mb, shared != 0), rsx_auto_res_most());
    const auto part = [](bool mine, bool before, int& now, int first, int players) { if (!mine) now = players; else if (!before) now = first; };
    rule::plan& p = s_rule.p;
    part(o.lines, was.lines, p.lines, start.p.lines, o.top);
    part(o.shadows, was.shadows, p.shadows, start.p.shadows, !strcmp(shadows, "ultra") ? 2 : !strcmp(shadows, "standard") ? 0 : 1);
    part(o.reflections, was.reflections, p.reflections, start.p.reflections, refl >= 8 ? 3 : refl >= 4 ? 2 : refl >= 2 ? 1 : 0);
    part(o.exact, was.exact, p.exact, start.p.exact, fill[0] && atoi(fill) != 0);
    part(o.distance, was.distance, p.distance, 0, 0);
    part(o.filter, was.filter, p.filter, start.p.filter, 2);
    part(o.smoke, was.smoke, p.smoke, 0, 0);
    if (p.finer > o.finer) p.finer = o.finer;
    s_rule.card_class = start.card_class;
    s_rule.opt = o;
}
// For the menu: what the rule has in force, a digit each from the right: lines (16 bits), shadows, reflections, filtering, distance (4 bits
// each), then a bit for each of the five that is the rule's.
std::atomic<uint64_t> s_menu{0};
void apply()
{
    const rule::plan& q = s_rule.p;
    const rule::options& o = s_rule.opt;
    s_menu.store((uint64_t)(q.lines & 0xFFFF) | (uint64_t)q.shadows << 16 | (uint64_t)q.reflections << 20 | (uint64_t)q.filter << 24 | (uint64_t)q.distance << 28 |
                 (uint64_t)(o.lines | o.shadows << 1 | o.reflections << 2 | o.filter << 3 | o.distance << 4) << 32, std::memory_order_relaxed);
    if (s_rule.opt.lines) rsx_auto_res_set(s_rule.p.lines);
    rsx_auto_quality_set(s_rule.p.shadows, s_rule.p.reflections > 2 ? 4 : 1 << s_rule.p.reflections);
    rsx_full_size_set(s_rule.p.exact);
    rsx_auto_aniso_set(s_rule.p.filter);
    rsx_smoke_whole_set(s_rule.p.smoke);
    rsx_finer_set(s_rule.finer(s_rule.p));
}

// ---- from one session to the next ----
std::string s_text;                               // the file as it was found
void first_look()                                 // before the renderer's first picture, as far as it goes
{
    static bool done;
    if (done) return;
    done = true;
    if (FILE* f = fopen(kFile, "rb")) {
        char b[2048];
        s_text.assign(b, fread(b, 1, sizeof b, f));
        fclose(f);
    }
    float shown = 0.0f;
    const size_t at = s_text.find("\nshown ");
    if (at != std::string::npos && sscanf(s_text.c_str() + at, "\nshown %f", &shown) == 1 && shown > 0.5f && shown <= 1.0f) rsx_full_size_seen(s_shown = shown);
}
void recall()
{
    if (!s_text.empty() && !s_rule.read(s_text.c_str(), s_card, s_setup)) fprintf(stderr, "[auto] from the start again: the last session had another graphics card\n");
}
// Written on a thread of its own: this one gives the game its beat.
void keep()
{
    static std::atomic<bool> busy{false};
    char b[512];
    int n = s_rule.write(b, sizeof b, s_card, s_setup);
    if (busy.exchange(true)) return;              // again at the next beat
    s_unsaved = false;
    snprintf(b + n, sizeof b - (size_t)n, "shown %.5f\n", s_shown);
    std::thread([text = std::string(b)] {
#ifdef _WIN32
        _mkdir("scratch");
#else
        mkdir("scratch", 0777);
#endif
        const std::string tmp = std::string(kFile) + ".new";
        if (FILE* f = fopen(tmp.c_str(), "wb")) {
            const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
            if (fclose(f) == 0 && ok) {
                remove(kFile);
                rename(tmp.c_str(), kFile);
            }
        }
        for (const char* old : {"scratch/measured_races.txt", "scratch/measured_rates.txt", "scratch/measured_size.txt", "scratch/full_size.txt"}) remove(old);   // builds before 24 Dec
        busy.store(false);
    }).detach();
}

// The card and the settings, when they have changed; the window's height, which has no setting.
void settings()
{
    static unsigned gen;
    static int asked, top, window, waited;
    char card[160] = "";
    if (!rsx_card_known(card, sizeof card, nullptr, nullptr)) return;
    const int asked_now = rsx_auto_quality_asked(), top_now = rsx_auto_res_top(), window_now = rsx_auto_res_window();
    const bool same = gen == g_gt5_settings_gen && asked == asked_now && top == top_now && window == window_now;
    if (s_begun && same) return;
    // The renderer says with its first pictures which sizes it can do on Automatic; never, when the player has set both.
    if (!s_begun && !asked_now && ++waited < 600) return;
    const bool late = s_begun && !s_decided && (asked_now & ~asked);
    gen = g_gt5_settings_gen; asked = asked_now; top = top_now; window = window_now;
    options();
    const uint32_t setup = setup_now();
    if (!s_begun) {
        s_begun = true;
        s_card = hash(2166136261u, card);
        s_setup = setup;
        recall();
    } else if (setup != s_setup) {
        s_setup = setup;
        s_rule.other_setup();
        s_unsaved = true;
    } else if (late) recall();                    // it does after all: with what the last session had for them
    apply();
}

// gt5.exe --prepare-shaders: no renderer's pictures and no beat, one thread. What the next start begins with on this card, from the same
// file by the same rule; nothing is written.
void tell()
{
    char card[160] = "";
    if (!rsx_card_known(card, sizeof card, nullptr, nullptr)) return;
    rsx_auto_shadows();                           // "asked for", as Direct3D 12 does with its first picture
    rsx_auto_reflections();
    first_look();
    options();
    s_card = hash(2166136261u, card);
    s_setup = setup_now();
    recall();
    apply();
}
const int s_tell = (g_rsx_auto_tell = tell, 0);

void track_loads()
{
    const gt5_auto_measure m = s_rule.m;
    if (!m.enough()) return;                      // the menus' course pictures load too
    const bool changed = s_rule.load();
    s_unsaved = s_decided = true;
    if (changed) apply();
    static int said;
    if (++said > 60) return;
    static const char* const sh[3] = {"Standard", "High", "Ultra"};
    static const char* const fi[3] = {"the game's", "8x", "16x"};
    const rule::plan& p = s_rule.p;
    fprintf(stderr, "[auto] a track loads: %d lines, shadows %s, reflections x%d%s, exact pixels %s, detail distance x%.1f, filtering %s, smoke %s, the 3D view's lines x%.3g (%s: %s). Measured: %d s, %d of them under 60 pictures a "
                    "second, %d under the screen's rate; card busy up to %.0f %%, %.0f %% for 60 pictures; busiest thread %.0f %%, commands %.0f %%\n",
            s_rule.lines(p), sh[p.shadows], p.reflections > 2 ? 4 : 1 << p.reflections, p.reflections > 2 ? " of the whole track" : "", s_rule.exact(p) ? "on" : "off", rule::factor(p.distance), fi[p.filter], p.smoke ? "fine" : "the game's",
            rsx_finer_factor(s_rule.finer(p)), changed ? "new" : "as before", s_rule.why, m.raced, m.lost, m.missed,
            100.0 * m.card.busiest(), 100.0 * m.card60.busiest(), 100.0 * m.thread.busiest(), 100.0 * m.pool);
}

}  // namespace

float gt5_auto_distance(void) { return s_rule.opt.distance ? rule::factor(s_rule.p.distance) : 1.0f; }

void gt5_auto_second(bool race, float of60, float full, float card, float thread, float pool)
{
    // A race's first seconds are shaders and the start's cameras; what is held at 30 for a while says nothing.
    if (!race) { s_raced = 0; return; }
    if (++s_raced <= 8 || !s_begun || rsx_high_rate_stop()) return;
    s_rule.m.second(of60, full, card, gt5_governor_step() > 0 ? 1.0f : thread, pool);
}

// At every vertical blank. 0 when nothing here is on Automatic.
int gt5_auto_beat(void)
{
    static unsigned seen;
    static int waits;
    first_look();
    settings();
    if (!s_begun) return 0;
    const bool any = s_rule.opt.any();
    static bool told;
    if (any && !told && !s_found.load(std::memory_order_relaxed)) {
        told = true;
        fprintf(stderr, "[auto] the loading of tracks wasn't found in this executable: everything stays as it starts\n");
    }
    const float shown = rsx_full_size_share();
    if (shown > 0.0f && fabsf(shown - s_shown) > 0.0001f) { s_shown = shown; s_unsaved = true; }
    const unsigned loads = s_loads.load(std::memory_order_relaxed);
    if (loads != seen) { seen = loads; waits = 300; }
    const long long view = gt5_race_view_age_ms();
    const bool on = view >= 0 && view < 1000;
    if (s_unsaved && (view < 0 || view > 3000)) keep();
    if (waits) {
        waits--;                                  // a race still on the screen: within the next 5 seconds or not at all
        if (!on) { waits = 0; if (any) track_loads(); }
    }
    return any;
}

uint32_t gt5_auto_find(void)
{
    const uint32_t vt = gt5_find_vtable("N8GTRender19AsyncCourseRendererE");
    const uint32_t opd = vt ? gt5_find_slot_opd(vt, 3) : 0, code = gt5_find_opd_code(opd);
    if (!code || !gt5_find_slot_opd(vt, 20)) return 0;
    // It keeps the course's settings, its second argument, right at its start: mr r27,r4; mr r4,r3.
    for (uint32_t ea = code; ea < code + 0x40; ea += 4)
        if (gt5_find_rd32(ea) == 0x7C9B2378u && gt5_find_rd32(ea + 4) == 0x7C641B78u) return opd;
    return 0;
}

// Car reflections on Automatic: 1 = the whole track in them now (gt5_envshadow.cpp). Any thread.
extern "C" int gt5_auto_scenery(void) { return (s_menu.load(std::memory_order_relaxed) >> 20 & 15) > 2; }

// The value nobody chose, as the setting would have it ("ultra", "2"): what holds now, after what the races took down. 0: `key` isn't
// left to the rule, or nothing has been decided yet. Any thread.
extern "C" int gt5_auto_in_use(const char* key, char* out, size_t n)
{
    const uint64_t v = s_menu.load(std::memory_order_relaxed);
    static const char* const keys[] = {"LD_RES_TARGET", "LD_SHADOWS", "LD_REFLECTIONS", "LD_ANISO", "PS3_DETAIL_DIST"};
    static const char* const shadows[] = {"standard", "high", "ultra"};
    for (int i = 0; i < 5; i++) {
        if (strcmp(key, keys[i])) continue;
        if (!(v >> (32 + i) & 1)) return 0;
        const int is = i ? (int)(v >> (12 + 4 * i) & 15) : (int)(v & 0xFFFF);
        if (i == 1) snprintf(out, n, "%s", shadows[is > 2 ? 2 : is]);
        else snprintf(out, n, "%d", !i ? is : i == 2 ? 1 << is : i == 3 ? 4 << is : (int)(rule::factor(is) * 100.0f + 0.5f));
        return 1;
    }
    return 0;
}
