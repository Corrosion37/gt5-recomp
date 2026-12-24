// gt5_extradetail.cpp - what a race measures once a second, and what may change while it runs.
//
// Once a second of a race or a replay: how many of the frames due were shown, how long the card worked, the busiest thread
// (gt5_threadstats.cpp) and how full the memory for drawing commands got (gt5_cmdpool.cpp). Two things use that:
//   - gt5_auto.cpp decides from it at the next track load what is on Automatic: resolution, shadows, reflections, detail
//     distance. How far out the detailed models go is one number for a whole race. When it moved in a race (till 23 Dec 2026),
//     models changed in plain view, which a player saw as scenery popping up.
//   - two things nobody sees change go by the rule in gt5_extradetail.h at once: the trees in the mirrors (gt5_trees.cpp) and
//     how much tyre smoke and dust is drawn straight into the picture (gt5_smoke.cpp, with limits of its own: kSmoke). Up a
//     step after some seconds in a row with every frame shown and room to spare; back at once when frames are lost, no new
//     try for a while, and never as high again in that race. Not known what the card or the threads do: nothing is raised.
//
// Detail distance changes only the number the game's own level picker reads (gt5_carlod.cpp): the cars and the track in the
// view and the mirror. The picture reflected in the paint and the shadows keep the game's. One [extra-detail] line for each
// change of the two others, at most 40.
#include <atomic>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "gt5_auto_api.h"
#include "gt5_autorate.h"
#include "gt5_cmdpool.h"
#include "gt5_extradetail.h"
#include "gt5_smoke.h"
#include "gt5_trees.h"

extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" unsigned long long ps3_qpc_us(void);
extern "C" uint32_t cellGcm_flip_present_count(void);
extern "C" unsigned cellGcm_refresh_us(void);
extern "C" void rsx_card_time_read(unsigned long long* us, unsigned* pictures);   // libs/video/rsx_frame_rate.h
extern "C" int rsx_frame_rate_half(void);
extern "C" int rsx_high_rate_want(void);                                          // the same: above 60, thousandths of a picture a second
extern "C" unsigned gt5_highfps_serial(void);                                     // gt5_highfps.cpp: 0 = no more than 60 now
extern "C" long long gt5_race_view_age_ms(void);                                  // gt5_freecam.cpp
extern "C" int gt5_carlod_extra(float factor);                                    // gt5_carlod.cpp: 0 = can't act here
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void (*g_gt5_beat_also)(void);                                         // gt5_framerate.cpp
extern "C" void (*g_gt5_busiest)(double);                                         // gt5_threadstats.cpp

namespace {

gt5_extradetail_rule s_smoke, s_trees;    // the refresh thread's alone, as everything below but the two loads
std::atomic<float> s_busy{-1.0f};        // the busiest thread of the last period of gt5_threadstats.cpp
std::atomic<uint64_t> s_busy_at{0};

enum { kSmoke = 2, kTrees = 4 };

// What the settings leave to the rule.
int settings_allow()
{
    static unsigned gen = ~0u;
    static int ok;
    if (gen == g_gt5_settings_gen) return ok;
    gen = g_gt5_settings_gen;
    const auto own = [](const char* key) {   // the player set it to something else than the game's
        const double v = gt5_setting_float(key, 100.0);
        return v == v && v != 0.0 && v != 100.0;
    };
    ok = !own("PS3_CAR_DETAIL") && !own("PS3_WORLD_DETAIL") && !(gt5_setting_float("PS3_WORLD_ROUGHEST", 0.0) > 0.5) ? kTrees : 0;
    if (gt5_setting_is("GT5_SMOKE_FULL", "")) ok |= kSmoke;
    return ok;
}

void look()
{
    static uint64_t t0, card0;
    static uint32_t shown0;
    static unsigned pics0, seconds;
    static bool raced = true;
    const uint64_t now = ps3_qpc_us();
    const long long view = gt5_race_view_age_ms();
    if (view < 0 || view > 1000) raced = false;
    if (now - t0 < 1000000) return;
    unsigned long long card;
    unsigned pics;
    rsx_card_time_read(&card, &pics);
    const uint32_t shown = cellGcm_flip_present_count();
    const double span = (double)(now - t0), beat = cellGcm_refresh_us();
    gt5_extradetail_rule::second s;
    s.race = raced && t0 && span < 1500000.0;
    const int may = rsx_frame_rate_half() ? 0 : settings_allow();
    // [highfps] Above 60 all frames shown means all of the rate that was chosen: the extra detail must not eat it up. With
    // no limit there is no such number; then the card or a thread has no time to spare, which keeps the detail down.
    const int want = gt5_highfps_serial() ? rsx_high_rate_want() : 0;
    const double full = want > 0 ? fmin(beat, 1e9 / want) : beat;
    s.shown = (float)((double)(shown - shown0) * full / span);
    const float of60 = (float)((double)(shown - shown0) * beat / span);
    s.card = pics != pics0 ? (float)((double)(card - card0) / span) : -1.0f;   // of the second, whatever the frame rate
    s.busy = now - s_busy_at.load(std::memory_order_relaxed) < 12000000 ? s_busy.load(std::memory_order_relaxed) : -1.0f;
    const float pool = gt5_cmdpool_share();
    const bool first = !t0;
    t0 = now; card0 = card; pics0 = pics; shown0 = shown; raced = true;
    if (first) return;
    seconds++;
    gt5_auto_second(s.race, rsx_frame_rate_half() ? 2.0f * of60 : of60, s.shown, s.card, s.busy < 0.0f ? -1.0f : s.busy / 100.0f, pool);
    const auto turn = [&](gt5_extradetail_rule& rule, bool allowed, const char* what, double (*now_at)(int)) {
        s.allowed = allowed;
        const int was = rule.step;
        if (!rule.tick(s)) return;
        static int said;
        if (++said > 40) return;
        fprintf(stderr, "[extra-detail] %u s: %s %.1f (was %.1f): %s; frames shown %.1f %%, card busy %.0f %%, busiest thread %.0f %%\n",
                seconds, what, now_at(rule.step), now_at(was), rule.why, 100.0 * s.shown, 100.0 * s.card, s.busy);
    };
    s.pool = pool;                                 // trees are more drawing commands, smoke isn't
    turn(s_trees, (may & kTrees) != 0, "trees in the mirrors, times as far:", [](int k) { return k + 1.0; });
    s.pool = -1.0f;
    turn(s_smoke, (may & kSmoke) != 0, "smoke straight into the picture, screens of it:", [](int k) { return 0.8 + gt5_smoke_extra(k); });
}

// At every vblank beat.
void beat()
{
    static float at = 1.0f;
    static int smoke_at;
    static int trees_at;
    static bool no_distance, no_smoke, no_trees;   // not found in this executable
    gt5_cmdpool_beat();
    gt5_autorate_beat();
    const bool chooses = gt5_auto_beat() != 0;       // it needs what is measured here
    if (no_smoke && no_trees && !chooses) return;
    look();
    if (s_trees.step != trees_at && !no_trees) {
        trees_at = s_trees.step;
        if (!gt5_trees_step(trees_at)) no_trees = true;
    }
    const int smoke = s_smoke.step;
    if (smoke != smoke_at && !no_smoke) {
        smoke_at = smoke;
        if (!gt5_smoke_step(smoke)) no_smoke = true;
    }
    const float want = gt5_auto_distance();          // moves while a track loads
    if (at == want || no_distance) return;
    at = want;
    if (!gt5_carlod_extra(at)) no_distance = true;
}

// Every period of the thread statistics: the busiest thread, 100 = one processor.
void busy(double busiest)
{
    s_busy.store((float)busiest, std::memory_order_relaxed);
    s_busy_at.store(ps3_qpc_us(), std::memory_order_relaxed);
}

const int s_loaded = (s_smoke.lim = gt5_extradetail_rule::kSmoke, ps3_on_loaded([] { g_gt5_busiest = busy; g_gt5_beat_also = beat; }), 0);

}  // namespace
