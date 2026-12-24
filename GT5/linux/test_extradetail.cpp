// test_extradetail.cpp - extra detail without the game. Three parts:
//   the rule (gt5_extradetail.h) on made-up PCs;
//   gt5_carlod.cpp itself on real executables given as arguments: is everything found that the distance needs, and what
//   do the level words hold for the track, the cars and the reflection pass while the distance is raised;
//   the driver (gt5_extradetail.cpp) with a clock of the test's own. What gt5_auto.cpp chooses is a stand-in here.
// Build: clang++ -std=c++17 -I../src -I<runtime>/runtime/ppu test_extradetail.cpp ../src/gt5_extradetail.cpp
// ../src/gt5_shadowreach.cpp test_function_table.o (test_function_table.c, as C); run: test_extradetail [EBOOT.elf...], one process for each file. Exit 0 = all right.
#include "../src/gt5_carlod.cpp"

#include "../src/gt5_extradetail.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

// ---- what the game and the runtime would give -----------------------------------------------------------------------
extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
void test_function_table_add(uint64_t addr, void (*func)(void*));   // test_function_table.c
void gt5_envshadow_refresh(void) {}
int ps3_ab_on(const char*) { return -1; }
uint64_t gt5_envshadow_car_begin(void) { return 0; }
void gt5_envshadow_car_end(uint64_t) {}
void gt5_carshadow_init(uint32_t, uint32_t) {}
void gt5_carshadow_refresh(void) {}
int gt5_carshadow_active(void) { return 0; }
int gt5_carshadow_skip(ppu_context*) { return 0; }
void gt5_carshadow_gov_near(int) {}
int gt5_carshadow_fade_begin(ppu_context*) { return 0; }
void gt5_carshadow_fade_end(ppu_context*) {}
void ppu_register_function(uint64_t, void (*)(ppu_context*)) {}
static std::map<std::string, double> s_set;
volatile unsigned g_gt5_settings_gen = 1;
double gt5_setting_float(const char* k, double d) { const auto i = s_set.find(k); return i == s_set.end() ? d : i->second; }
int gt5_setting_is(const char* k, const char* v)      // 1 stands for "auto"
{
    const auto i = s_set.find(k);
    if (!strcmp(v, "auto")) return i != s_set.end() && i->second == 1;
    return i == s_set.end() ? !*v : *v && i->second == atof(v);
}
size_t gt5_setting_str(const char*, char* b, size_t n) { if (n) b[0] = 0; return 0; }
void gt5_settings_on_change(const char*, void (*)(const char*, const char*, const char*, void*), void*) {}
static std::vector<void (*)(void)> s_on;
void ps3_on_loaded(void (*fn)(void)) { s_on.push_back(fn); }
static unsigned long long s_us = 1000000, s_card_sum;
static unsigned s_flips, s_pics;
static long long s_view = 0;
unsigned long long ps3_qpc_us(void) { return s_us; }
uint32_t cellGcm_flip_present_count(void) { return s_flips; }
unsigned cellGcm_refresh_us(void) { return 16683; }
void rsx_card_time_read(unsigned long long* us, unsigned* n) { *us = s_card_sum; *n = s_pics; }
int rsx_frame_rate_half(void) { return 0; }
static int s_high;                           // the chosen rate above 60, thousandths of a picture a second
int rsx_high_rate_want(void) { return s_high; }
unsigned gt5_highfps_serial(void) { return s_high ? 7u : 0u; }
long long gt5_race_view_age_ms(void) { return s_view; }
static int s_smoke;
int gt5_smoke_step(int step) { s_smoke = step; return 1; }
static int s_trees = -1;
int gt5_trees_step(int step) { s_trees = step; return 1; }
void (*g_gt5_beat_also)(void);
void (*g_gt5_busiest)(double);
}
static int s_raced;
static float s_busy_seen, s_far_wanted = 1.0f;
void gt5_auto_second(bool race, float, float, float, float busy, float) { s_raced += race; s_busy_seen = busy; }   // gt5_auto.cpp, test_auto.cpp
int gt5_auto_beat(void) { return 0; }
void gt5_autorate_beat(void) {}
float gt5_auto_distance(void) { return s_far_wanted; }
void gt5_cmdpool_beat() {}
float gt5_cmdpool_share() { return -1.0f; }

static int s_bad;
static void check(const char* what, bool ok, double got)
{
    if (!ok) s_bad++;
    printf("  %s %s (%.4g)\n", ok ? "ok   " : "WRONG", what, got);
}

// ---- the rule ---------------------------------------------------------------------------------------------------------
// A PC that needs `card` of a frame's time and `busy` of a processor at the game's detail, and that much more for each
// whole step of the distance; frames are lost once either is over the top.
struct Pc { float card, busy, card_more, busy_more; };
static float shown_at(const Pc& pc, float f)
{
    const float c = pc.card + pc.card_more * (f - 1.0f), b = (pc.busy + pc.busy_more * (f - 1.0f)) / 100.0f;
    const float most = c > b ? c : b;
    return most > 1.0f ? 1.0f / most : 1.0f;
}
static int run(gt5_extradetail_rule& r, const Pc& pc, int seconds, int* lost, int* top)
{
    *lost = 0;
    *top = 0;
    for (int i = 0; i < seconds; i++) {
        const float f = (1.0f + 0.33f * r.step), sh = shown_at(pc, f);
        if (sh < 1.0f && r.step > 0) ++*lost;
        r.tick({true, true, sh, std::min(1.0f, pc.card + pc.card_more * (f - 1.0f)), std::min(100.0f, pc.busy + pc.busy_more * (f - 1.0f))});
        *top = std::max(*top, r.step);
    }
    return r.step;
}
static void rule()
{
    int lost, top;
    { gt5_extradetail_rule r; const int s = run(r, {0.25f, 40, 0.05f, 10}, 120, &lost, &top); check("a fast PC gets all three steps", s == 3 && !lost, s); }
    { gt5_extradetail_rule r; run(r, {0.25f, 40, 0.05f, 10}, 11, &lost, &top); check("nothing in the first 11 seconds", top == 0, top); }
    { gt5_extradetail_rule r; run(r, {0.9f, 40, 0.05f, 10}, 600, &lost, &top); check("a card nearly full gets nothing", top == 0, top); }
    { gt5_extradetail_rule r; run(r, {0.3f, 92, 0.05f, 10}, 600, &lost, &top); check("a processor nearly full gets nothing", top == 0, top); }
    { gt5_extradetail_rule r; run(r, {0.3f, 130, 0.05f, 10}, 600, &lost, &top); check("a PC that isn't holding 60 gets nothing", top == 0, top); }
    { gt5_extradetail_rule r; const int s = run(r, {0.3f, 55, 0.05f, 40}, 600, &lost, &top); check("where a step fills the processor it stops before frames are lost", s == 1 && !lost, s); }
    { gt5_extradetail_rule r; const int s = run(r, {0.3f, 58, 0.05f, 200}, 600, &lost, &top); check("where the first step loses frames: one second of it, then never again in this race", s == 0 && lost == 1, lost); }
    { gt5_extradetail_rule r; r.lim = r.kSmoke; const int s = run(r, {0.68f, 33, 0.05f, 2}, 20, &lost, &top); check("smoke, the PC of #199 (card 68 %, busiest thread 33 %): all of it within 20 seconds", s == 3 && !lost, s); }
    { gt5_extradetail_rule r; run(r, {0.68f, 33, 0.05f, 2}, 600, &lost, &top); check("the trees there: the game's", top == 0, top); }
    { gt5_extradetail_rule r; r.lim = r.kSmoke; const int s = run(r, {0.78f, 33, 0.35f, 2}, 600, &lost, &top); check("smoke that fills the card stops before frames are lost", s == 1 && !lost, s); }
    { gt5_extradetail_rule r; r.lim = r.kSmoke; run(r, {0.85f, 33, 0.05f, 2}, 600, &lost, &top); check("smoke with a card nearly full: the game's", top == 0, top); }
    { gt5_extradetail_rule r; r.lim = r.kSmoke; int t; for (int k = 0; k < 3; k++) { run(r, {0.5f, 33, 0.02f, 2}, 200, &lost, &t); r.tick({true, true, 0.9f, 0.5f, 33}); }
      run(r, {0.5f, 33, 0.02f, 2}, 200, &lost, &t); check("smoke after three hitches of something else: its first step stays", r.step == 1, r.step); }
    gt5_extradetail_rule r;
    int t;
    run(r, {0.25f, 40, 0.05f, 10}, 60, &lost, &t);
    r.tick({true, true, 0.8f, 0.3f, 45});
    check("a hitch at the third step: the game's detail at once", r.step == 0 && r.top == 2, r.step);
    run(r, {0.25f, 40, 0.05f, 10}, 43, &lost, &t);
    check("no new try for 45 seconds", t == 0, t);
    run(r, {0.25f, 40, 0.05f, 10}, 60, &lost, &t);
    check("then up again, one step lower at most", r.step == 2, r.step);
    r.tick({false, true, 1.0f, 0.3f, 45});
    check("the race is over: the game's detail", r.step == 0, r.step);
    run(r, {0.25f, 40, 0.05f, 10}, 120, &lost, &t);
    check("the next race may reach the top", r.step == 3, r.step);
    r.tick({true, false, 1.0f, 0.3f, 45});
    check("a setting of the player's: the game's detail", r.step == 0, r.step);
    {   // The memory for drawing commands: a step is taken back before it is full, and none is taken when it is half full.
        gt5_extradetail_rule p;
        run(p, {0.25f, 40, 0.05f, 10}, 60, &lost, &t);
        const int before = p.step;
        p.tick({true, true, 1.0f, 0.3f, 45, 0.85f});
        check("the commands' memory 85 % full: one step back at once", before == 3 && p.step == 2, p.step);
        for (int i = 0; i < 100; i++) p.tick({true, true, 1.0f, 0.3f, 45, 0.7f});
        check("70 %: stays", p.step == 2, p.step);
        gt5_extradetail_rule q;
        for (int i = 0; i < 100; i++) q.tick({true, true, 1.0f, 0.3f, 45, 0.6f});
        check("60 %: no step up", q.step == 0, q.step);
        for (int i = 0; i < 13; i++) q.tick({true, true, 1.0f, 0.3f, 45, 0.3f});
        check("30 %: a step up", q.step == 1, q.step);
    }
    gt5_extradetail_rule u;
    for (int i = 0; i < 100; i++) u.tick({true, true, 1.0f, -1.0f, 40});
    check("no time from the card: nothing raised", u.step == 0, u.step);
}

// ---- gt5_carlod.cpp ------------------------------------------------------------------------------------------------------
static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static bool near_to(float a, float b) { return fabsf(a / b - 1.0f) < 1e-3f; }

static int s_mode;                         // what the game's function in the wrapper is: 1 the per-view push, 2 a car
static bool s_env;                         // the push: a view of the reflection pass
static float s_seen_k, s_seen_t;
static void game_fn(ppu_context* ctx)
{
    if (s_mode == 1) {                     // 0x004C2440: x = discreteBase / height, K = 1 / x, T = x * base
        const uint32_t block = (uint32_t)ctx->gpr[3] + 0x10 + s_lod + (s_env ? 0x1C : 0);
        const float x = rdf(block) / (s_env ? 128.0f : 1080.0f);
        wrf(s_k, 1.0f / x);
        wrf(s_t, x * rdf(block + 4));
    } else {
        s_seen_k = rdf(s_k);
        s_seen_t = rdf(s_t);
    }
}
static void push(bool env)
{
    static ppu_context ctx;
    int i = 0;
    while (i < s_slots && !(s_slot[i].iface == kCourse && s_slot[i].this_adj)) i++;
    s_slot[i].fn = game_fn;
    s_slot[i].thunk_here = true;           // the wrapper does the thunk's one instruction, as with no lifted thunk
    ctx.gpr[3] = 0x02000000u + s_slot[i].this_adj;
    s_mode = 1;
    s_env = env;
    env_push(i, &ctx);
}
static float car(int i)
{
    static ppu_context ctx;
    s_mode = 2;
    s_render[i] = game_fn;
    car_render(i, &ctx);
    return s_seen_k;
}

static int elf(const char* path)
{
    std::vector<unsigned char> d;
    FILE* f = fopen(path, "rb");
    if (!f) { printf("%s: can't open\n", path); return 1; }
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 1;
    fclose(f);
    const uint32_t ph = be(&d[0x24]);
    for (int i = 0; i < d[0x39]; i++) {
        const unsigned char* p = &d[ph + 0x38 * i];
        const uint32_t off = be(p + 12), va = be(p + 20), fs = be(p + 36);
        if (be(p) == 1 && fs && va + fs <= 0x02000000) memcpy(vm_base + va, &d[off], fs);
    }
    // Every descriptor's function (a word that points at code, then the table of contents) is one the lifted code has.
    for (uint32_t ea = 0x01600000; ea < 0x01C00000; ea += 4)
        if (rd32(ea) >= 0x10000 && rd32(ea) < 0x01300000 && !(rd32(ea) & 3) && rd32(ea + 4) >= 0x01600000 && rd32(ea + 4) < 0x02000000)
            test_function_table_add(rd32(ea), (void (*)(void*))game_fn);
    gt5_carlod_loaded();
    printf("%s: render calls %d, level words %08X %08X, per-view calls %d, lod +0x%X\n", path, s_calls_found, s_k, s_t,
           s_slots, s_lod);
    check("everything the distance needs is found", gt5_world_detail_found() == 1, s_calls_found);
    if (!gt5_world_detail_found()) return 1;
    const uint32_t param = 0x02000010u;
    for (int same = 0; same < 2; same++) {
        const float env_base = same ? 700.0f : 300.0f;
        wrf(param + s_lod, 10.0f);
        wrf(param + s_lod + 4, 700.0f);
        wrf(param + s_lod + 0x1C, 20.0f);
        wrf(param + s_lod + 0x1C + 4, env_base);
        gt5_carlod_extra(1.0f);
        push(false);
        const float k0 = rdf(s_k), t0 = rdf(s_t);
        check("not raised: the game's K for the view and the cars", near_to(k0, 108) && near_to(car(0), 108) && near_to(car(3), 108), k0);
        check("raising it works here", gt5_carlod_extra(1.5f) == 1, 1);
        push(false);
        check("the view: K x 1.5, T / 1.5", near_to(rdf(s_k), k0 * 1.5f) && near_to(rdf(s_t), t0 / 1.5f), rdf(s_k));
        check("the track's own numbers are back after it", rdf(param + s_lod) == 10.0f && rdf(param + s_lod + 0x1C) == 20.0f &&
              rdf(param + s_lod + 0x1C + 4) == env_base, rdf(param + s_lod));
        check("a car in the view: x 1.5, once", near_to(car(0), k0 * 1.5f) && near_to(car(1), k0 * 1.5f), car(0));
        check("a car in the shadow and the reflection pass: the game's", near_to(car(2), k0) && near_to(car(3), k0), car(2));
        push(true);
        check("the reflection pass: the game's K", near_to(rdf(s_k), 6.4f), rdf(s_k));
        check("and T, but for a thousandth", fabsf(rdf(s_t) / (20.0f / 128.0f * env_base) - 1.0f) < 0.002f, rdf(s_t));
        check("a reflected car: the game's", near_to(car(3), 6.4f), car(3));
        s_gov_on = true;                    // automatic detail holds the track and the cars down
        gt5_carlod_gov_world(0.5f);
        gt5_carlod_gov_caps(0.5f, 0, 0, -1, 0, -1);
        push(false);
        check("held down by automatic detail: that, nothing raised", near_to(rdf(s_k), k0 * 0.5f) && near_to(car(0), k0 * 0.5f), rdf(s_k));
        gt5_carlod_gov_world(0);
        gt5_carlod_gov_caps(0, 0, 0, -1, 0, -1);
        s_gov_on = false;
    }
    gt5_carlod_extra(1.0f);
    push(false);
    check("let go: the game's again", near_to(rdf(s_k), 108) && near_to(car(0), 108), rdf(s_k));

    // The driver: a minute of a race on a fast PC, a hitch, and the menu after it.
    for (void (*fn)(void) : s_on) if (fn != gt5_carlod_loaded) fn();
    const auto play = [](double s, float shown, float card, double busy) {
        static double due;
        for (int i = 0; i < (int)(s * 59.94); i++) {
            s_us += 16683;
            due += shown;
            while (due >= 1.0) { due -= 1.0; s_flips++; s_pics++; s_card_sum += (unsigned long long)(card * 16683); }
            if (i % 300 == 0) g_gt5_busiest(busy);
            g_gt5_beat_also();
        }
    };
    play(300, 1, 0.3f, 40);
    check("five minutes on a fast PC: the game's distance; the trees in the mirrors and the smoke at their last step",
          s_extra == 1.0f && s_trees == 3 && s_smoke == 3, s_extra);
    check("every second of it counted, with the busiest thread as a share", s_raced > 295 && s_raced <= 300 && near_to(s_busy_seen, 0.4f), s_raced);
    s_far_wanted = 1.6f;                    // chosen while a track loaded
    play(1 / 59.9, 1, 0.3f, 40);
    check("a distance was chosen: all of it at once", s_extra == 1.6f, s_extra);
    play(60, 0.8f, 0.9f, 95);
    check("frames lost for a minute: the distance stays, the trees and the smoke go back", s_extra == 1.6f && s_trees == 0 && s_smoke <= 1, s_extra);
    s_far_wanted = 1.0f;
    play(100, 1, 0.3f, 40);
    check("the next track: the game's again; trees and smoke a step less than before", s_extra == 1.0f && s_trees == 2 && s_smoke > 0, s_trees);
    s_view = 5000;
    play(3, 1, 0.3f, 40);
    check("a menu: trees and smoke at the game's", s_trees == 0 && s_smoke == 0, s_trees);
    s_view = 0;
    s_set["PS3_CAR_DETAIL"] = 50;
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    play(100, 1, 0.3f, 40);
    check("Car detail set by the player: no more trees, the smoke yes", s_trees == 0 && s_smoke > 0, s_trees);
    s_set.clear();
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    play(3, 0.5f, 0.3f, 40);
    play(300, 2, 0.45f, 40);
    check("twice the pictures at 45 % of a frame each: the card is 90 % busy, nothing raised", s_trees == 0 && s_smoke == 0, s_trees);
    // A frame rate of 120 was chosen.
    s_high = 119880;
    play(3, 0.5f, 0.1f, 40);
    play(300, 1.5f, 0.2f, 40);
    check("120 chosen, 90 reached: nothing raised, though it is more than 60", s_trees == 0, s_trees);
    play(900, 2, 0.2f, 40);
    check("all 120 reached with time to spare: raised", s_trees > 0, s_trees);
    play(4, 1.8f, 0.2f, 40);
    check("108 of 120: the game's", s_trees == 0, s_trees);
    s_high = -1;
    play(1200, 1, 0.2f, 40);
    check("no limit chosen: 60 a second and more is all", s_trees > 0, s_trees);
    s_high = 0;
    s_set["GT5_SMOKE_FULL"] = 0;
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    play(100, 1, 0.3f, 40);
    check("the smoke set to the game's: left alone", s_smoke == 0, s_smoke);
    return 0;
}

int main(int argc, char** argv)
{
    printf("the rule\n");
    rule();
    vm_base = (unsigned char*)calloc(1, 0x02100000);
    if (argc > 1) s_bad += elf(argv[1]);
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad ? 1 : 0;
}
