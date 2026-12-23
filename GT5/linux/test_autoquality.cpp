// test_autoquality.cpp - gt5_autoquality.cpp without the game: its rule on made-up races, the place where a track's loading
// starts on a real executable, and the driver with a clock of its own.
// Build: clang++ -std=c++17 -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_autoquality.cpp ../src/gt5_find.cpp
// test_function_table.o (test_function_table.c, as C); run: test_autoquality EBOOT.elf. Exit 0 = all right.
#include "../src/gt5_autoquality.cpp"

#include <map>
#include <random>
#include <stdlib.h>
#include <string>
#include <vector>

extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
void test_function_table_add(uint64_t addr, void (*func)(void*));   // test_function_table.c
static std::map<uint64_t, void (*)(ppu_context*)> s_fn;
void ppu_register_function(uint64_t at, void (*fn)(ppu_context*)) { s_fn[at] = fn; }
static std::string s_sh, s_re;
int gt5_setting_is(const char* key, const char* value) { return (!strcmp(key, "LD_SHADOWS") ? s_sh : s_re) == value; }
volatile unsigned g_gt5_settings_gen = 1;
static void (*s_on)(void);
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
static long long s_view = -1;
long long gt5_race_view_age_ms(void) { return s_view; }
static int s_sets, s_got_sh = 1, s_got_re = 1;
static int s_asked;
int rsx_auto_quality_asked(void) { return s_asked; }
void rsx_auto_quality_set(int a, int b) { s_sets++; s_got_sh = a; s_got_re = b; }
}

static int s_bad;
static void check(const char* what, bool ok, double got)
{
    if (!ok) s_bad++;
    printf("  %s %s (%.6g)\n", ok ? "ok   " : "WRONG", what, got);
}
static void race(gt5_autoquality_rule& r, int seconds, float card, int lost_every = 0)
{
    for (int i = 1; i <= seconds; i++) r.second(true, lost_every && i % lost_every == 0 ? 0.9f : 1.0f, card);
}
static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static int s_called;
static void after(void*) { s_called += 10; }
static void game_load(void*) { s_called++; g_trampoline_fn = after; }

int main(int argc, char** argv)
{
    typedef gt5_autoquality_rule rule;
    const auto is = [](const rule& r, int s, int e) { return r.now().shadows == s && r.now().reflections == e; };
    rule r;
    check("nothing on Automatic: no steps", !r.steps() && !r.load() && is(r, 1, 1), r.steps());
    r.settings(true, true);
    check("both: High and the game's size first", is(r, 1, 1), r.step);
    check("no race yet: the same", !r.load() && is(r, 1, 1), r.step);
    race(r, 44, 0.2f);
    check("44 s: too little", !r.load() && is(r, 1, 1), r.raced);
    race(r, 1, 0.2f);
    check("45 s with room (the 44 count): reflections 2x", r.load() && is(r, 1, 2), r.step);
    race(r, 100, 0.40f);
    check("still room: shadows Ultra", r.load() && is(r, 2, 2), r.step);
    race(r, 100, 0.60f);
    check("60 % busy: stays", !r.load() && is(r, 2, 2), r.step);
    race(r, 100, 0.50f);
    check("50 %: reflections 4x", r.load() && is(r, 2, 4), r.step);
    race(r, 100, 0.60f, 8);
    check("lost frames right after it: back, whatever the card says", r.load() && is(r, 2, 2), r.step);
    race(r, 100, 0.30f);
    check("and not up again", !r.load() && is(r, 2, 2), r.step);
    race(r, 100, 0.60f, 8);
    check("lost frames, the card not busy, no step before: stays", !r.load() && is(r, 2, 2), r.step);
    race(r, 100, 0.80f, 8);
    check("lost frames with a busy card: back", r.load() && is(r, 1, 2), r.step);
    race(r, 100, 0.97f);
    check("a full card and no frame lost (no frame limit): stays", !r.load() && is(r, 1, 2), r.step);
    for (int i = 0; i < 9; i++) { race(r, 100, 0.95f, 5); r.load(); }
    check("a slow card: down to Standard and 1x, no farther", is(r, 0, 1), r.step);
    r.settings(true, true);
    race(r, 100, 0.30f);
    check("a setting changed: tried again", r.load() && is(r, 1, 1), r.step);
    r.settings(true, false);
    race(r, 100, 0.30f);
    check("shadows alone: High to Ultra", r.load() && is(r, 2, 1), r.step);
    r.settings(false, true);
    check("reflections alone: from 1x", is(r, 1, 1), r.step);
    for (int i = 0; i < 5; i++) { race(r, 100, 0.30f); r.load(); }
    check("up to 4x, no farther", is(r, 1, 4), r.step);
    r.settings(false, true);
    race(r, 100, -1.0f);
    check("no card time: stays", !r.load() && r.step == 2, r.step);
    r.settings(true, false);
    r.settings(false, true);
    for (int i = 0; i < 100; i++) r.second(i < 9, 1.0f, 0.1f);
    check("9 s at the game's own distance: not enough", !r.load(), r.step);
    for (int i = 0; i < 100; i++) r.second(i < 50, 1.0f, i < 44 ? 0.2f : 0.9f);
    check("the busiest tenth counts", !r.load(), r.step);
    for (int i = 0; i < 100; i++) r.second(true, 1.0f, i < 95 ? 0.2f : 0.9f);
    check("one second in twenty doesn't", r.load(), r.step);
    std::mt19937 rng(7);
    bool inside = true, one = true;
    for (int t = 0; t < 20000; t++) {
        const int was = r.step;
        if (rng() % 20 == 0) { r.settings(rng() & 1, rng() & 1); continue; }
        for (int i = (int)(rng() % 90); i > 0; i--) r.second(rng() & 1, 0.9f + (rng() % 11) * 0.01f, (int)(rng() % 140) * 0.01f - 0.1f);
        r.load();
        inside = inside && r.step >= 0 && r.step <= r.top && (r.steps() ? r.top < r.steps() : r.top == 0);
        one = one && abs(r.step - was) <= 1;
    }
    check("20000 random races: always on the ladder, a step at a time", inside && one, r.step);

    vm_base = (unsigned char*)calloc(1, 0x02100000);
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f) { printf("test_autoquality EBOOT.elf\n"); return 1; }
    std::vector<unsigned char> d;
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
    const uint32_t opd = gt5_autoquality_find(), code = gt5_find_opd_code(opd);
    printf("the call that starts a track's loading: %08X -> %08X\n", opd, code);
    check("found", opd && code, opd);
    if (!opd) { printf("FAILED\n"); return 1; }
    test_function_table_add(code, game_load);
    s_on();
    static ppu_context ctx;
    const auto load = [&] { s_fn[gt5_find_rd32(opd)](&ctx); };
    const auto drive = [&](int seconds, float card, float shown = 1.0f) {
        s_view = 5;
        for (int i = 0; i < seconds; i++) {
            for (int b = 0; b < 60; b++) gt5_autoquality_beat();
            gt5_autoquality_second(true, true, shown, card);
        }
    };
    const auto beats = [](int n) { for (int i = 0; i < n; i++) gt5_autoquality_beat(); };
    check("neither on Automatic: nothing to do", gt5_autoquality_beat() == 0, 0);
    drive(100, 0.1f);
    s_view = 4000;
    load();
    check("the game's own call, and where it went on to", s_called == 11, s_called);
    beats(400);
    check("still nothing set", s_sets == 0, s_sets);
    s_sh = s_re = "auto";
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    check("no renderer has asked yet: nothing", gt5_autoquality_beat() == 0, 0);
    s_asked = 1;
    check("Vulkan: the shadows alone", gt5_autoquality_beat() == 1 && s_rule.steps() == 3 && s_sets == 0, s_rule.steps());
    s_asked = 3;
    check("DirectX 12: measured, both", gt5_autoquality_beat() == 1 && s_sets == 0, s_sets);
    drive(100, 0.3f);
    check("a race with room: nothing changes in it", s_sets == 0, s_sets);
    s_view = 100;
    load();
    beats(30);
    check("a load with the race still on the screen: waits", s_sets == 0, s_sets);
    s_view = 1200;
    beats(2);
    check("a second later: reflections 2x, once", s_sets == 1 && s_got_sh == 1 && s_got_re == 2, s_got_re);
    drive(100, 0.3f);
    s_view = 10;
    load();
    beats(400);
    s_view = 5000;
    beats(400);
    check("the race went on for 5 s: not at all", s_sets == 1, s_sets);
    load();
    beats(1);
    check("the next load: shadows Ultra", s_sets == 2 && s_got_sh == 2 && s_got_re == 2, s_got_sh);
    s_sh = "high";
    s_re = "";
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    check("off again: back to what they start at", gt5_autoquality_beat() == 0 && s_sets == 3 && s_got_sh == 1 && s_got_re == 1, s_got_sh);
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad ? 1 : 0;
}
