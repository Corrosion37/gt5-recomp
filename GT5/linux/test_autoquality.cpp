// test_autoquality.cpp - gt5_autoquality.cpp without the game: its rules on made-up races, what it keeps between sessions,
// the place where a track's loading starts on a real executable, and the driver with a clock of its own. Run it in a folder
// of its own: it writes scratch/measured_races.txt there.
// Build: clang++ -std=c++17 -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_autoquality.cpp ../src/gt5_find.cpp
// test_function_table.o (test_function_table.c, as C); run: test_autoquality EBOOT.elf. Exit 0 = all right.
#include "../src/gt5_autoquality.cpp"

#include <chrono>
#include <map>
#include <math.h>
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
static std::map<std::string, std::string> s_set;
static std::string set_of(const char* key) { const auto i = s_set.find(key); return i == s_set.end() ? std::string() : i->second; }
int gt5_setting_is(const char* key, const char* value) { return set_of(key) == value; }
size_t gt5_setting_str(const char* key, char* out, size_t n) { return (size_t)snprintf(out, n, "%s", set_of(key).c_str()); }
double gt5_setting_float(const char* key, double d) { const std::string v = set_of(key); return v.empty() ? d : atof(v.c_str()); }
static unsigned s_card_mb = 4096;
static int s_card_shared;
int rsx_card_known(char* name, size_t n, unsigned* mb, int* shared) { snprintf(name, n, "a card"); *mb = s_card_mb; *shared = s_card_shared; return 1; }
int rsx_refl_choice(const char* v) { return !*v || !strcmp(v, "auto") ? 0 : atoi(v) >= 4 ? 4 : atoi(v) >= 2 ? 2 : 1; }   // rsx_frame_rate.c
volatile unsigned g_gt5_settings_gen = 1;
static void (*s_on)(void);
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
static long long s_view = -1;
long long gt5_race_view_age_ms(void) { return s_view; }
static int s_sets, s_got_sh = 1, s_got_re = 1;
static int s_asked;
int rsx_auto_quality_asked(void) { return s_asked; }
void rsx_auto_quality_set(int a, int b) { s_sets++; s_got_sh = a; s_got_re = b; }
static float s_times, s_share;                  // the picture at the window's own pixels
static int s_room = -1;
void rsx_full_size_set(int room) { s_room = room; }
float rsx_full_size_now(void) { return s_times; }
void rsx_full_size_seen(float share) { s_share = share; }
float rsx_full_size_share(void) { return s_share; }
}

// the frame rate goes first (gt5_autorate.cpp, test_autorate.cpp)
void gt5_autorate_beat(void) {}
static bool s_battery;
bool gt5_autorate_on_battery(void) { return s_battery; }

static int s_bad;
static void check(const char* what, bool ok, double got)
{
    if (!ok) s_bad++;
    printf("  %s %s (%.6g)\n", ok ? "ok   " : "WRONG", what, got);
}
static gt5_race_measure s_m;                    // the races since the last choice
static void race(gt5_autoquality_rule&, int seconds, float card, int lost_every = 0, float busy = 0.4f, float pool = 0.3f)
{
    for (int i = 1; i <= seconds; i++) s_m.second(lost_every && i % lost_every == 0 ? 0.9f : 1.0f, card, busy, pool);
}
static bool load_of(gt5_autoquality_rule& r)    // as gt5_autoquality_beat does it
{
    const bool changed = r.load(s_m);
    if (s_m.enough()) s_m = gt5_race_measure();
    return changed;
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
    check("nothing on Automatic: no steps", !r.steps() && !load_of(r) && is(r, 1, 1), r.steps());
    r.settings(true, true);
    check("both: High and the game's size first", is(r, 1, 1), r.step);
    check("no race yet: the same", !load_of(r) && is(r, 1, 1), r.step);
    race(r, 44, 0.2f);
    check("44 s: too little", !load_of(r) && is(r, 1, 1), s_m.raced);
    race(r, 1, 0.2f);
    check("45 s with room (the 44 count): reflections 2x", load_of(r) && is(r, 1, 2), r.step);
    race(r, 100, 0.40f);
    check("still room: shadows Ultra", load_of(r) && is(r, 2, 2), r.step);
    race(r, 100, 0.60f);
    check("60 % busy: stays", !load_of(r) && is(r, 2, 2), r.step);
    race(r, 100, 0.50f);
    check("50 %: reflections 4x", load_of(r) && is(r, 2, 4), r.step);
    race(r, 100, 0.60f, 8);
    check("lost frames right after it: back, whatever the card says", load_of(r) && is(r, 2, 2), r.step);
    race(r, 100, 0.30f);
    check("and not up again", !load_of(r) && is(r, 2, 2), r.step);
    race(r, 100, 0.60f, 8);
    check("lost frames, the card not busy, no step before: stays", !load_of(r) && is(r, 2, 2), r.step);
    race(r, 100, 0.80f, 8);
    check("lost frames with a busy card: back", load_of(r) && is(r, 1, 2), r.step);
    race(r, 100, 0.97f);
    check("a full card and no frame lost (no frame limit): stays", !load_of(r) && is(r, 1, 2), r.step);
    for (int i = 0; i < 9; i++) { race(r, 100, 0.95f, 5); load_of(r); }
    check("a slow card: down to Standard and 1x, no farther", is(r, 0, 1), r.step);
    r.settings(true, true);
    race(r, 100, 0.30f);
    check("a setting changed: tried again", load_of(r) && is(r, 1, 1), r.step);
    {   // one bad evening: back after 30 good races, then 60, then 100, never later
        rule e;
        e.settings(true, true);
        const auto good = [&](float card) { race(e, 100, card); load_of(e); };
        const auto until = [&](int step) { int n = 0; while (e.step < step && n < 400) { good(0.30f); n++; } return n; };
        until(4);
        for (const int want : {30, 60, 100, 100}) {
            while (e.step > 2) { race(e, 100, 0.95f, 5); load_of(e); }
            e.again.times = want == 30 ? 1 : want == 60 ? 2 : 3; e.again.wait = want;     // as if it were that time
            const int n = until(3);
            check("a step that was too much is tried again after its wait", n >= want && n <= want + 1, n);
            until(4);
        }
        for (int i = 0; i < 20; i++) good(0.60f);
        check("it holds: the count is at nothing again", !e.again.times && e.step == 4, e.again.times);
        race(e, 100, 0.95f, 5); load_of(e);
        check("... and the next one waits for 30", e.again.wait == 30, e.again.wait);
        // the file of a build before: held down, and no word about waiting
        char b[1024];
        gt5_detaildist_rule d, d2;
        rule f; f.settings(true, true);
        gt5_race_measure m, m2;
        gt5_autoquality_memory::write(b, sizeof b, 7, e, d, m);
        char* const line = strstr(b, "again");
        check("the file has it", line && gt5_autoquality_memory::read(b, 7, f, d2, m2) && f.again.wait == 30 && f.top == e.top, f.again.wait);
        if (line) *line = 0;
        check("an older file is read as before", gt5_autoquality_memory::read(b, 7, f, d2, m2) && f.step == e.step && f.top == e.top && !f.again.wait, f.step);
        race(f, 100, 0.30f);
        check("... and what it held down is tried after one good race", load_of(f) && f.step == e.step + 1, f.step);
    }
    r.settings(true, false);
    race(r, 100, 0.30f);
    check("shadows alone: High to Ultra", load_of(r) && is(r, 2, 1), r.step);
    r.settings(false, true);
    check("reflections alone: from 1x", is(r, 1, 1), r.step);
    for (int i = 0; i < 5; i++) { race(r, 100, 0.30f); load_of(r); }
    check("up to 4x, no farther", is(r, 1, 4), r.step);
    r.settings(false, true);
    race(r, 100, -1.0f);
    check("no card time: stays", !load_of(r) && r.step == 2, r.step);
    s_m = gt5_race_measure();
    r.settings(true, false);
    r.settings(false, true);
    for (int i = 0; i < 100; i++) s_m.second(1.0f, i < 9 ? 0.1f : -1.0f, 0.4f, 0.3f);
    check("9 s with a card time: not enough", !load_of(r), r.step);
    for (int i = 0; i < 100; i++) s_m.second(1.0f, i < 44 ? 0.2f : i < 50 ? 0.9f : -1.0f, 0.4f, 0.3f);
    check("the busiest tenth counts", !load_of(r), r.step);
    for (int i = 0; i < 100; i++) s_m.second(1.0f, i < 95 ? 0.2f : 0.9f, 0.4f, 0.3f);
    check("one second in twenty doesn't", load_of(r), r.step);
    std::mt19937 rng(7);
    bool inside = true, one = true;
    for (int t = 0; t < 20000; t++) {
        const int was = r.step;
        if (rng() % 20 == 0) { r.settings(rng() & 1, rng() & 1); continue; }
        for (int i = (int)(rng() % 90); i > 0; i--) s_m.second(0.9f + (rng() % 11) * 0.01f, (int)(rng() % 140) * 0.01f - 0.1f, 0.4f, 0.3f);
        load_of(r);
        inside = inside && r.step >= 0 && r.step <= r.top && (r.steps() ? r.top < r.steps() : r.top == 0);
        one = one && abs(r.step - was) <= 1;
    }
    check("20000 random races: always on the ladder, a step at a time", inside && one, r.step);

    {   // The first size by the card, before any race.
        check("6 GB of its own: twice the size at once", rule::first_for(6144, false) == 2 && rule::first_for(5600, false) == 2, 0);
        check("4 GB, or the computer's memory: the game's", rule::first_for(4096, false) == 1 && rule::first_for(16384, true) == 1, 0);
        rule f;
        f.first = 2;
        f.settings(false, true);
        check("reflections alone from there", is(f, 1, 2), f.step);
        f.settings(true, true);
        check("both from there: High and 2x", is(f, 1, 2), f.step);
        s_m = gt5_race_measure();
        race(f, 100, 0.9f, 5);
        check("a card that can't: back to the game's size after its first race", load_of(f) && is(f, 1, 1), f.step);
    }
    {   // One distance for a whole race.
        gt5_detaildist_rule d;
        const auto go = [&](float card, float busy, int lost_every = 0, float pool = 0.3f, bool may = true) {
            s_m = gt5_race_measure();
            race(r, 100, card, lost_every, busy, pool);
            return d.load(s_m, may);
        };
        check("not on Automatic: nothing", !go(0.2f, 0.2f) && d.step == 0, d.step);
        d.settings(true);
        s_m = gt5_race_measure();
        race(r, 44, 0.2f, 0, 0.2f);
        check("44 s: the game's", !d.load(s_m, true) && d.step == 0, d.step);
        check("a thread at 55 %: the game's", !go(0.3f, 0.54f) && d.step == 0, d.step);
        check("a card at 65 %: the game's", !go(0.64f, 0.4f) && d.step == 0, d.step);
        check("the commands' memory more than half full: the game's", !go(0.3f, 0.4f, 0, 0.6f) && d.step == 0, d.step);
        check("a size went up at this load: the distance waits", !go(0.3f, 0.4f, 0, 0.3f, false) && d.step == 0, d.step);
        check("room everywhere: x 1.3 for the next race", go(0.3f, 0.4f) && d.step == 1, d.step);
        check("still: x 1.6", go(0.3f, 0.45f) && d.step == 2, d.step);
        check("frames lost right after it: back", go(0.3f, 0.4f, 8) && d.step == 1 && d.top == 1, d.step);
        check("and not up again", !go(0.2f, 0.2f) && d.step == 1, d.step);
        check("a race with frames lost for something else: stays", !go(0.2f, 0.2f, 8) && d.step == 1, d.step);
        check("the commands' memory nearly full: back", go(0.2f, 0.2f, 0, 0.85f) && d.step == 0, d.step);
        d.settings(true);
        for (int i = 0; i < 5; i++) go(0.2f, 0.2f);
        check("a fast PC: x 2.0, no farther", d.step == 3, d.step);
        s_m = gt5_race_measure();
        race(r, 100, 0.2f, 0, -1.0f);
        check("the threads' times not known: stays", !d.load(s_m, true) && d.step == 3, d.step);
    }
    {   // From one session to the next.
        rule a, b;
        gt5_detaildist_rule da, db;
        gt5_race_measure ma, mb;
        a.first = b.first = 2;
        a.settings(true, true); b.settings(true, true);
        da.settings(true); db.settings(true);
        a.step = 3; a.top = 3; a.went_up = true; da.step = 1; da.top = 2;
        std::swap(s_m, ma);
        race(a, 77, 0.43f, 9, 0.37f, 0.21f);
        std::swap(s_m, ma);
        char t[1024];
        const size_t n = gt5_autoquality_memory::write(t, sizeof t, 0x1234u, a, da, ma);
        check("written", n > 100 && n < sizeof t - 1, (double)n);
        check("read again, all of it", gt5_autoquality_memory::read(t, 0x1234u, b, db, mb) && b.step == 3 && b.top == 3 && b.went_up &&
              db.step == 1 && db.top == 2 && !db.went_up && mb.raced == 77 && mb.lost == ma.lost && mb.card() == ma.card() &&
              mb.thread() == ma.thread() && fabsf(mb.pool - ma.pool) < 0.002f, mb.raced);
        rule c;
        gt5_detaildist_rule dc;
        gt5_race_measure mc;
        c.settings(true, true); dc.settings(true);
        check("another card or other settings: not taken", !gt5_autoquality_memory::read(t, 0x1235u, c, dc, mc) && c.step == 1, c.step);
        int taken = 0, wild = 0;
        for (int i = 0; i < 200000; i++) {      // a damaged file: refused, or something the rules could have written
            std::string x(t, n);
            for (int k = 1 + (int)(rng() % 3); k > 0; k--) x[24 + rng() % (n - 24)] = "0123456789 -\nx"[rng() % 14];
            if (rng() % 4 == 0) x.resize(rng() % n);
            rule e;
            gt5_detaildist_rule de;
            gt5_race_measure me;
            e.settings(true, true); de.settings(true);
            if (!gt5_autoquality_memory::read(x.c_str(), 0x1234u, e, de, me)) continue;
            taken++;
            wild += e.step < 0 || e.step > e.top || e.top > 4 || de.step < 0 || de.step > de.top || de.top > 3 || me.lost > me.raced;
        }
        check("200000 damaged files: nothing wild", !wild, taken);
    }
    s_m = gt5_race_measure();

    {   // the picture at the window's own pixels
        gt5_fullsize_rule f;
        const float t = 1.0f / 0.9f;
        const auto go = [&](int seconds, float card, float times, int lost_every = 0) {
            gt5_race_measure m;
            for (int i = 1; i <= seconds; i++) m.second(lost_every && i % lost_every == 0 ? 0.9f : 1.0f, card, 0.4f, 0.3f);
            return f.load(m, times);
        };
        check("full size: 44 s say nothing", !go(44, 0.99f, t, 3) && f.room, f.room);
        check("a full card and no frame lost: stays on", !go(60, 0.95f, t) && f.room, f.room);
        check("lost frames, the card not busy: stays on", !go(100, 0.60f, t, 5) && f.room, f.room);
        check("lost frames and a full card: off", go(100, 0.93f, t, 5) && !f.room, f.room);
        check("what the same card then needs is no room yet", !go(100, 0.77f, -t) && !f.room, f.room);
        check("a lighter track: on again", go(100, 0.50f, -t) && f.room, f.room);
        check("no card time: stays", !go(100, -1.0f, t, 2) && f.room, f.room);
        int worst = 0;                          // one card and one track must not go back and forth
        for (float need = 0.30f; need < 1.6f; need += 0.01f) {
            gt5_fullsize_rule g;
            int n = 0;
            for (int l = 0; l < 20; l++) {
                const float with = need * (g.room ? 1.0f + gt5_fullsize_rule::kPixels * (t * t - 1.0f) : 1.0f);
                gt5_race_measure m;
                for (int i = 0; i < 90; i++) m.second(with > 1.0f ? 1.0f / with : 1.0f, with > 1.0f ? 1.0f : with, 0.4f, 0.3f);
                n += g.load(m, g.room ? t : -t);
            }
            if (n > worst) worst = n;
        }
        check("20 loads with the same work: changes once at most", worst <= 1, worst);
    }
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
            gt5_autoquality_second(true, shown, card, 0.4f, 0.3f);
        }
    };
    const auto beats = [](int n) { for (int i = 0; i < n; i++) gt5_autoquality_beat(); };
    const auto now = [] { g_gt5_settings_gen = g_gt5_settings_gen + 1; };
    remove("scratch/measured_races.txt");
    s_set["LD_REFLECTIONS"] = "1";
    s_asked = 0;
    check("none on Automatic: nothing to do", gt5_autoquality_beat() == 0, 0);
    drive(100, 0.1f);
    s_view = 4000;
    load();
    check("the game's own call, and where it went on to", s_called == 11, s_called);
    beats(400);
    check("still nothing set", s_sets == 0, s_sets);
    // The exact pixels are measured too where nothing else is on Automatic (reflections by hand, shadows Standard).
    s_times = 1.2f;
    beats(1);
    check("exact pixels alone: on for a start", s_room == 1, s_room);
    drive(100, 0.99f, 0.6f);
    s_view = 4000;
    load();
    beats(400);
    check("and off after a race with lost frames and a full card", s_room == 0 && s_sets == 0, s_room);
    s_times = 0.0f;
    s_set["LD_SHADOWS"] = "auto";
    s_set["LD_REFLECTIONS"] = "";
    now();
    check("no renderer has asked yet: nothing", gt5_autoquality_beat() == 0, 0);
    s_asked = 3;
    check("a renderer that does both, a card with 4 GB: High and the game's size", gt5_autoquality_beat() == 1 && s_sets == 0 && s_rule.steps() == 5, s_sets);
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
    s_set["GT5_DETAIL"] = "light";
    now();
    beats(1);
    check("a lighter Detail preset: reflections as the game draws them", s_sets == 3 && s_got_re == 1, s_got_re);
    s_set["GT5_DETAIL"] = "";
    s_set["LD_SHADOWS"] = "high";
    s_set["LD_REFLECTIONS"] = "1";
    now();
    check("off again: back to what they start at", gt5_autoquality_beat() == 0 && s_got_sh == 1 && s_got_re == 1, s_got_sh);
    // The distance: never while a race is on the screen, whatever happens in it.
    s_set["PS3_DETAIL_DIST"] = "auto";
    now();
    check("Detail distance on Automatic: the game's for a start", gt5_autoquality_beat() == 1 && gt5_autoquality_distance() == 1.0f, gt5_autoquality_distance());
    bool still = true;
    const auto lap = [&](float shown) {
        const float d = gt5_autoquality_distance();
        for (int i = 0; i < 100; i++) { drive(1, 0.3f, shown); still = still && gt5_autoquality_distance() == d; }
        s_view = 5000;
        load();
        beats(400);
        return gt5_autoquality_distance();
    };
    check("a race with room, the next track: x 1.3", lap(1.0f) == 1.3f, gt5_autoquality_distance());
    check("and the next: x 1.6", lap(1.0f) == 1.6f, gt5_autoquality_distance());
    check("a race that loses frames: x 1.3 for the next", lap(0.9f) == 1.3f, gt5_autoquality_distance());
    check("it never moved in a race", still, 0);
    s_battery = true;
    check("races on the battery that lose frames: nothing counts, the distance stays", lap(0.6f) == 1.3f && lap(0.6f) == 1.3f && s_races.raced == 0, s_races.raced);
    s_battery = false;
    {   // a rate above 60 takes nothing away: only frames missing at 60 count (shown: of 60 a second)
        const float was = gt5_autoquality_distance();
        s_races = gt5_race_measure();
        for (int i = 0; i < 100; i++) gt5_autoquality_second(true, 1.7f, 0.98f, 0.4f, 0.3f);
        check("102 of 240 a second with a full card: no second counts as lost", s_races.lost == 0, s_races.lost);
        s_view = 5000; load(); beats(400);
        check("... and nothing goes down", gt5_autoquality_distance() == was, gt5_autoquality_distance());
    }
    s_set["GT5_VOLUME"] = "50";
    now();
    beats(2);
    check("a setting that costs nothing changed: stays", gt5_autoquality_distance() == 1.3f, gt5_autoquality_distance());
    s_set["PS3_DETAIL_DIST"] = "";
    now();
    beats(1);
    check("Original chosen: at once", gt5_autoquality_distance() == 1.0f, gt5_autoquality_distance());
    s_set["PS3_DETAIL_DIST"] = "auto";
    now();
    lap(1.0f);
    check("on again: from the start", gt5_autoquality_distance() == 1.3f, gt5_autoquality_distance());
    {   // the file, as the next session finds it
        char t[1024] = "";
        for (int i = 0; i < 200 && !t[0]; i++) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            if (FILE* g = fopen("scratch/measured_races.txt", "rb")) { t[fread(t, 1, sizeof t - 1, g)] = 0; fclose(g); }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        beats(2);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (FILE* g = fopen("scratch/measured_races.txt", "rb")) { t[fread(t, 1, sizeof t - 1, g)] = 0; fclose(g); }
        rule e;
        gt5_detaildist_rule de;
        gt5_race_measure me;
        e.settings(false, false); de.settings(true);
        check("kept for the next session", gt5_autoquality_memory::read(t, s_key, e, de, me) && de.step == 1, de.step);
    }
    // the picture at the window's own pixels: at a load only, before the others, and kept
    s_set["PS3_DETAIL_DIST"] = "";
    now();
    beats(1);
    check("nothing else on Automatic: nothing to do", gt5_autoquality_beat() == 0, 0);
    s_times = 1.111f;
    check("full size drawn: measured", gt5_autoquality_beat() == 1 && s_room == 1, s_room);
    drive(100, 1.0f, 0.8f);
    check("a race that loses frames: nothing changes in it", s_room == 1, s_room);
    s_view = 5000;
    load();
    beats(1);
    check("the next load: off", s_room == 0, s_room);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    if (FILE* g = fopen(kFullFile, "rb")) { int room = -1; unsigned key = 0; const int n = fscanf(g, "room %d key %x", &room, &key); fclose(g); check("kept", n == 2 && room == 0 && key == s_key, room); }
    else check("kept", false, 0);
    s_set["LD_RES_TARGET"] = "1440";
    now();
    beats(1);
    check("another resolution: on again", s_room == 1, s_room);
    s_set["LD_RES_TARGET"] = "";
    now();
    beats(1);
    check("back to the one it was too much for: off", s_room == 0, s_room);
    s_set["LD_RES_TARGET"] = "1440";
    s_set["GT5_DETAIL"] = "vlight";
    now();
    beats(1);
    check("Detail preset Very light: off", s_room == 0, s_room);
    s_times = -1.111f;
    drive(100, 0.2f);
    s_view = 5000;
    load();
    beats(1);
    check("and stays off with room to spare", s_room == 0, s_room);
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad ? 1 : 0;
}
