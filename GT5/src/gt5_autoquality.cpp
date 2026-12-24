// gt5_autoquality.cpp - "Automatic" for Shadows, Reflection quality and Detail distance: chosen while a track loads, from
// what this PC had left in the races before, and never moved in a race.
//
// The first two draw pictures the PS3 kept small: the sun's shadow map (LD_SHADOWS=auto) and the cube of surroundings the
// cars' paint reflects (LD_REFLECTIONS, Automatic when it isn't set). A bigger one costs card time in every frame and its
// memory is made anew. The third is how far out cars and scenery keep their detailed models (PS3_DETAIL_DIST=auto): when that
// moved in a race, models changed in plain view (23 Dec 2026). The rules (gt5_autoquality.h), at each track load after at
// least 45 seconds of racing:
//   up a step      sizes: when the card worked 55 % of the time or less in nine seconds of ten; the distance: card 60 % and
//                  busiest thread 50 % or less, and half of the memory for drawing commands free. Hardly a frame lost, and
//                  one step of one of them at a time, so that it is known what was too much
//   back a step    when frames were lost in a tenth of the seconds and the card (or a thread) was busy, or right after a
//                  step up; that step is tried again after 30 good races, then after 60 and 100 (gt5_try_again)
// Races on a laptop's battery don't count.
// Before any race: High shadows, the game's distance, and reflections at twice the game's size on a card with 6 GB of its own,
// at the game's on others. DirectX 12 also asks whether the card has the memory (ld_auto_room in rsx_live_draw.c). A lighter
// Detail preset keeps the reflections at the game's size.
//
// The same measurements decide "Exact screen pixels" on Automatic (LD_RES_FILL unset, gt5_fullsize_rule): before the others, and
// when it changes, nothing else does at that load. Its answer is in scratch/full_size.txt, with the height of the part of the
// picture that is shown, which the renderer wants to know before its first picture.
// Lost frames are those of 60 a second: a rate above that never takes anything of the picture away.
//
// The steps and what was measured stay for the next session (scratch/measured_races.txt), as long as the card and the
// settings that change what a race costs are the same.
//
// The load: function 3 of GTRender::AsyncCourseRenderer starts the loading of a course, once for each (the menus' course
// pictures too). Its descriptor leads here first; here a counter goes up, nothing else. Not found: all stay at their first
// steps, one line in the log.
#include <atomic>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#include "gt5_autoquality.h"
#include "gt5_autorate.h"
#include "gt5_find.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" size_t gt5_setting_str(const char* key, char* out, size_t n);
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" long long gt5_race_view_age_ms(void);                   // gt5_carlod.cpp; below 0: no race view yet
extern "C" void rsx_auto_quality_set(int shadows, int reflections);   // libs/video/rsx_frame_rate.h
extern "C" int rsx_auto_quality_asked(void);
extern "C" int rsx_card_known(char* name, size_t n, unsigned* own_mb, int* shared);
extern "C" int rsx_refl_choice(const char* setting);
extern "C" void rsx_full_size_set(int room);                       // libs/video/rsx_frame_rate.h, these four
extern "C" float rsx_full_size_now(void);
extern "C" void rsx_full_size_seen(float share);
extern "C" float rsx_full_size_share(void);
extern "C" volatile unsigned g_gt5_settings_gen;
struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };   // generated/ppu_recomp_table.cpp
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

void (*s_load)(ppu_context*);
std::atomic<unsigned> s_loads{0};
std::atomic<bool> s_found{false};
// the refresh thread's alone, all of these
gt5_autoquality_rule s_rule;
gt5_detaildist_rule s_dist;
gt5_race_measure s_races;
gt5_fullsize_rule s_full;
int s_far;                                   // the distance's step in force
bool s_unsaved;                              // something the file doesn't have: a choice, or a race measured
uint32_t s_key;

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

// ---- from one session to the next ------------------------------------------------------------------------------------
constexpr char kFile[] = "scratch/measured_races.txt";

// The card and what a picture of a race costs by the settings: the measurements hold for these.
uint32_t key_now(const char* card)
{
    static const char* const keys[] = {
        "LD_RES_TARGET", "PS3_VIDEO_MODE", "LD_RES_FILL", "LD_AA", "LD_DLSS_SCALE", "LD_FRAMEGEN", "GT5_SPEED", "LD_SHADOWS", "LD_REFLECTIONS",
        "PS3_DETAIL_DIST", "PS3_CAR_DETAIL", "PS3_WORLD_DETAIL", "GT5_DETAIL", "PS3_RACE_CARS", "PS3_SHADOW_REACH", "PS3_TRACK_SHADOWS",
    };
    uint32_t h = 2166136261u;
    const auto add = [&h](const char* p) { do h = (h ^ (unsigned char)*p) * 16777619u; while (*p++); };
    add(card);
    for (const char* k : keys) {
        char v[64];
        gt5_setting_str(k, v, sizeof v);
        add(v);
    }
    return h;
}
void recall()
{
    char b[1024];
    FILE* f = fopen(kFile, "rb");
    if (!f) return;
    const size_t n = fread(b, 1, sizeof b - 1, f);
    fclose(f);
    b[n] = 0;
    if (gt5_autoquality_memory::read(b, s_key, s_rule, s_dist, s_races))
        fprintf(stderr, "[auto-quality] from the last session: shadows %s, car reflections x%d, detail distance x%.1f; %d s of racing measured\n",
                shadows_name(s_rule.now().shadows), s_rule.now().reflections, s_dist.factor(s_dist.step), s_races.raced);
    else fprintf(stderr, "[auto-quality] another card or other settings than in the last session: measured anew\n");
}
void keep()
{
    char b[1024];
    const size_t n = gt5_autoquality_memory::write(b, sizeof b, s_key, s_rule, s_dist, s_races);
    if (gt5_measured_keep(kFile, std::string(b, n))) s_unsaved = false;   // else at the next beat
}

// Which of the three the settings leave to the rules. A key that hasn't changed: what was measured still holds.
void settings();

}  // namespace

// Written on a thread of its own: the caller's gives the game its beat.
bool gt5_measured_keep(const char* file, const std::string& text)
{
    static std::atomic<bool> busy{false};
    if (busy.exchange(true)) return false;
    std::thread([path = std::string(file), text] {
#ifdef _WIN32
        _mkdir("scratch");
#else
        mkdir("scratch", 0777);
#endif
        const std::string tmp = path + ".new";
        if (FILE* f = fopen(tmp.c_str(), "wb")) {
            const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
            if (fclose(f) == 0 && ok) {
                remove(path.c_str());
                rename(tmp.c_str(), path.c_str());
            }
        }
        busy.store(false);
    }).detach();
    return true;
}

namespace {

// ---- the picture at the window's own pixels ---------------------------------------------------------------------------
constexpr char kFullFile[] = "scratch/full_size.txt";
struct { bool read; int room; unsigned key; float share; } s_full_kept = {false, 1, 0, 0.0f};
bool s_full_light;                           // Detail preset Very light or 1999: never

void full_keep()
{
    s_full_kept.room = s_full.room;
    s_full_kept.key = s_key;
    s_full_kept.share = rsx_full_size_share();
    char b[128];
    snprintf(b, sizeof b, "room %d key %08x shown %.5f\n", s_full_kept.room, s_full_kept.key, s_full_kept.share);
    std::thread([text = std::string(b)] {
#ifdef _WIN32
        _mkdir("scratch");
#else
        mkdir("scratch", 0777);
#endif
        if (FILE* f = fopen(kFullFile, "wb")) { fwrite(text.data(), 1, text.size(), f); fclose(f); }
    }).detach();
}
// At every beat: the file at the start, and the shown part when the renderer saw another one.
void full_look()
{
    if (!s_full_kept.read) {
        s_full_kept.read = true;
        if (FILE* f = fopen(kFullFile, "rb")) {
            float shown = 0.0f;
            if (fscanf(f, "room %d key %x shown %f", &s_full_kept.room, &s_full_kept.key, &shown) == 3 && shown > 0.5f && shown <= 1.0f)
                rsx_full_size_seen(s_full_kept.share = shown);
            fclose(f);
        }
    }
    const float seen = rsx_full_size_share();
    if (seen > 0.0f && fabsf(seen - s_full_kept.share) > 0.001f) full_keep();
}
// Other settings, or the last session's: what was found holds for the same card and settings.
void full_settings()
{
    char v[64];
    gt5_setting_str("GT5_DETAIL", v, sizeof v);
    s_full_light = !strcmp(v, "vlight") || !strcmp(v, "1999");
    const bool room = !s_full_light && (s_full_kept.key != s_key || s_full_kept.room != 0);
    if (room != s_full.room)
        fprintf(stderr, "[full-size] the picture at the window's own pixels: %s\n", room ? "on, other settings" :
                s_full_light ? "off with this Detail preset" : "off, the card had no room for it with these settings");
    s_full.room = room;
    rsx_full_size_set(room);
}
bool full_load(const gt5_race_measure& m)
{
    static int said;
    const float times = rsx_full_size_now();
    if (times == 0.0f || s_full_light) return false;
    const bool changed = s_full.load(m, times);
    if (changed) { rsx_full_size_set(s_full.room); full_keep(); }
    if (m.enough() && ++said <= 40)
        fprintf(stderr, "[full-size] a track loads: the picture at the window's own pixels %s%s: %s; %d s raced, %d with lost frames, card busy up to %.0f %%\n",
                s_full.room ? "on" : "off", changed ? " from now" : " as before", s_full.why, m.raced, m.lost, 100.0 * m.card());
    return changed;
}

// Which of the three the settings leave to the rules. A key that hasn't changed: what was measured still holds.
void settings()
{
    static bool begun;
    static int asked;
    static unsigned gen;
    if (begun && gen == g_gt5_settings_gen && asked == rsx_auto_quality_asked()) return;
    gen = g_gt5_settings_gen;
    const int was_asked = asked;
    asked = rsx_auto_quality_asked();        // a setting this renderer doesn't know must not take up steps
    char card[160] = "", v[64];
    unsigned mb = 0;
    int shared = 1;
    rsx_card_known(card, sizeof card, &mb, &shared);
    const uint32_t key = key_now(card);
    if ((begun || !asked) && key == s_key && asked == was_asked) return;   // nothing asked: the exact pixels alone are measured
    gt5_setting_str("GT5_DETAIL", v, sizeof v);
    const bool lighter = v[0] && strcmp(v, "custom") != 0;
    gt5_setting_str("LD_REFLECTIONS", v, sizeof v);
    const auto was = s_rule.now();
    s_rule.first = gt5_autoquality_rule::first_for(mb, shared != 0);
    s_rule.settings((asked & 1) && gt5_setting_is("LD_SHADOWS", "auto"), (asked & 2) && !lighter && rsx_refl_choice(v) == 0);
    const auto own = [](const char* k) {      // the player set it to something else than the game's
        const double x = gt5_setting_float(k, 100.0);
        return x == x && x != 0.0 && x != 100.0;
    };
    s_dist.settings(gt5_setting_is("PS3_DETAIL_DIST", "auto") && !own("PS3_CAR_DETAIL") && !own("PS3_WORLD_DETAIL") &&
                    !(gt5_setting_float("PS3_WORLD_ROUGHEST", 0.0) > 0.5));
    if (!s_dist.on) s_far = 0;               // the player's word counts at once; a farther distance waits for the next track
    s_races = gt5_race_measure();
    s_key = key;
    if (asked && !begun) {                   // the renderer is there: the last session's
        begun = true;
        recall();
    }
    full_settings();
    if (s_rule.now() != was) rsx_auto_quality_set(s_rule.now().shadows, s_rule.now().reflections);
}

}  // namespace

void gt5_autoquality_second(bool race, float shown, float card, float busy, float pool)
{
    if (!race || gt5_autorate_on_battery() || !(s_rule.steps() || s_dist.on || rsx_full_size_now() != 0.0f)) return;
    // What was taken away for the sake of 60 comes back when 60 a second have room for it, however many are drawn now.
    if (shown > 1.0f && (s_rule.step < s_rule.start() || rsx_full_size_now() < 0.0f)) card /= shown;
    s_races.second(shown, card, busy, pool);
    if (s_races.enough()) s_unsaved = true;
}

float gt5_autoquality_distance(void) { return s_dist.factor(s_far); }

int gt5_autoquality_beat(void)
{
    static unsigned seen;
    static int waits, said;
    full_look();
    gt5_autorate_beat();
    settings();
    const bool any = s_rule.steps() || s_dist.on || rsx_full_size_now() != 0.0f;
    static bool told;
    if (any && !told && !s_found.load(std::memory_order_relaxed)) {
        told = true;
        fprintf(stderr, "[auto-quality] the loading of tracks wasn't found in this executable: shadows, car reflections and detail distance stay as they are\n");
    }
    const unsigned loads = s_loads.load(std::memory_order_relaxed);
    if (loads != seen) { seen = loads; waits = 300; }
    const long long view = gt5_race_view_age_ms();
    if (any && s_unsaved && (view < 0 || view > 3000)) keep();   // not in a race
    if (!waits) return any;
    waits--;
    if (view >= 0 && view < 1000) return any;   // a race is still on the screen: within the next 5 seconds or not at all
    waits = 0;
    if (!any) return 0;
    const auto was = s_rule.now();
    const int far_was = s_far;
    const gt5_race_measure m = s_races;
    const bool full = full_load(m);          // a change of it alone: then nobody could tell the others'
    const bool changed = !full && s_rule.load(m);
    if (!full) s_dist.load(m, !(changed && s_rule.went_up));
    if (m.enough()) { s_races = gt5_race_measure(); s_unsaved = true; }
    const auto to = s_rule.now();
    if (changed) rsx_auto_quality_set(to.shadows, to.reflections);
    s_far = s_dist.on ? s_dist.step : 0;
    if ((m.enough() || s_far != far_was) && ++said <= 40)   // the menus' course pictures load too: nothing to say then
        fprintf(stderr, "[auto-quality] a track loads: shadows %s, car reflections x%d (%s %s, x%d): %s; detail distance x%.1f (was x%.1f): %s; "
                        "%d s raced, %d with lost frames, card busy up to %.0f %%, busiest thread %.0f %%, commands %.0f %%\n",
                shadows_name(to.shadows), to.reflections, changed ? "were" : "as before,", shadows_name(was.shadows), was.reflections, s_rule.why,
                s_dist.factor(s_far), s_dist.factor(far_was), s_dist.on ? s_dist.why : "not on Automatic",
                m.raced, m.lost, 100.0 * m.card(), 100.0 * m.thread(), 100.0 * m.pool);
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
