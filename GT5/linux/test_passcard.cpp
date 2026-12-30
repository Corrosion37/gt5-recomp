// test_passcard.cpp - gt5_passcard.cpp without the game: when a change of places is an overtake, the cards one after the other, what it
// finds in a real executable given as argument, and how it asks the game for a car's name (stand-ins for the game's two functions).
// Build: clang++ -std=c++17 -I../src -I<ps3recomp>/runtime/ppu test_passcard.cpp ../src/gt5_passcard.cpp ../src/gt5_find.cpp
// Run: test_passcard, or once per executable: test_passcard <EBOOT.elf>. Exit 0 = all right.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "gt5_find.h"
#include "gt5_passcard.h"
#include "ppu_context.h"

typedef void (*Fn)(ppu_context*);
struct Entry { uint64_t addr; Fn func; const char* name; };
static int s_race = 1, s_hook = 1, s_replay = 0, s_set = 1, s_asked, s_wants;
static std::vector<uint64_t> s_in;                 // the cars entered so far
typedef void (*Changed)(const char*, const char*, const char*, void*);
static Changed s_changed;
static std::vector<Changed> s_changes;
extern "C" {
unsigned char* vm_base;
Entry function_table[3];
uint64_t function_table_count = 3;
int gt5_setting_bool(const char*, int) { return s_set; }
static int s_cars;
int gt5_setting_is(const char* k, const char* v) { return s_cars && !strcmp(k, "GT5_HUD_NAMES") && !strcmp(v, "cars"); }
int gt5_hud_rows_found(void) { return 0; }
int gt5_pre_row_name(ppu_context* ctx);
int gt5_passcard_row(uint32_t slot, char out[32]);
int gt5_passcard_rows_found(void);
void gt5_settings_on_change(const char* key, Changed fn, void*) { s_changes.push_back(fn); if (!strcmp(key, "GT5_HUD_OVERTAKE")) s_changed = fn; }
int gt5_ppu_hook_in_build(const char*, unsigned*, int*) { return s_hook; }
void gt5_telemetry_refresh_wants(void) { s_wants++; }
int gt5_telemetry_race_found(void) { return s_race; }
int gt5_telemetry_race_cars(uint32_t, uint64_t* car, int max)
{
    int n = 0;
    for (uint64_t c : s_in) if (n < max) car[n++] = c;
    return n;
}
int rsx_replay_on(void) { return s_replay; }
void gt5_passcard_start(void);
void gt5_passcard_race_enter(ppu_context* ctx, uint32_t organizer);
int gt5_hook_note(void) { return 0; }
}

static int s_bad;
static void ok(bool good, const char* what) { printf("  %s %s\n", good ? "ok   " : "WRONG", what); s_bad += !good; }
static void put(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }

// ---- the game's two functions, played here ----
static uint32_t s_name, s_short, s_maker, s_toc_name, s_toc_maker;
extern "C" void ps3_indirect_call_to(ppu_context* ctx, uint32_t target)
{
    const uint64_t n = ctx->gpr[3];
    s_asked += target != s_short;
    if (target == s_short) {
        if (ctx->gpr[2] != s_toc_name) ok(false, "the short name's table pointer");
        const std::string s = n == 10 ? "" : n == 11 ? std::string(16, 'x') + "\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9" : n == 8 ? "SKYLINE GT-R V\xE3\x83\xBBspec II (R32) '94" :
                              n == 5 ? "SKYLINE GTS-t (R32) '89" : "Short " + std::to_string(n);
        memcpy(vm_base + (uint32_t)ctx->gpr[4], s.c_str(), s.size() + 1);
        ctx->gpr[3] = 1;
    } else if (target == s_name) {
        s_toc_name = (uint32_t)ctx->gpr[2];
        std::string s = n == 0x100000007ull ? "SKYLINE GT-R V\xE3\x83\xBBspec II (R32) '94" : n == 8 ? "Alfa Romeo Giulia '65" : n == 10 ? "" :
                        n == 11 ? std::string(126, 'x') + "\xC3\xA9 and more" : "Car " + std::to_string(n);
        const size_t cap = (size_t)ctx->gpr[5];
        if (s.size() >= cap) s.resize(cap - 1);
        memcpy(vm_base + (uint32_t)ctx->gpr[4], s.c_str(), s.size() + 1);
        ctx->gpr[3] = 1;
    } else if (target == s_maker) {
        s_toc_maker = (uint32_t)ctx->gpr[2];
        put((uint32_t)ctx->gpr[4], 1);
        put((uint32_t)ctx->gpr[5], n == 8 ? 3 : n == 10 ? 0 : 28);
        ctx->gpr[3] = n != 10;
    } else ok(false, "another function is called");
    for (int r : {0, 5, 6, 7, 8, 9, 10, 11, 12}) ctx->gpr[r] = 0xDEAD;      // as any function may leave them
    ctx->lr = 0xBAD;
}

static void rule()
{
    printf("when it counts:\n");
    using passcard::Rule;
    const auto run = [](Rule& r, double& t, double secs, std::vector<int> order, int me, std::vector<float> away = {}) {
        std::vector<int> hits;
        for (const double end = t + secs; t < end; t += 1.0 / 60.0) {
            const int k = r.feed(t, order.data(), (int)order.size(), me, away.empty() ? nullptr : away.data());
            if (k >= 0) hits.push_back(k);
        }
        return hits;
    };
    typedef std::vector<int> V;
    Rule r; double t = 10.0;
    ok(run(r, t, 5, {2, 1, 0, 3}, 0).empty(), "third of four, nothing happens: no card");
    ok(run(r, t, 0.6, {2, 0, 1, 3}, 0).empty() && run(r, t, 0.2, {2, 0, 1, 3}, 0) == V{1}, "past the car in front: after it has stayed behind 0.7 s");
    ok(run(r, t, 20, {2, 0, 1, 3}, 0).empty(), "once");
    ok(run(r, t, 1, {2, 1, 0, 3}, 0).empty() && run(r, t, 5, {2, 0, 1, 3}, 0).empty(), "back and forth within three seconds: not again");
    ok(run(r, t, 4, {2, 1, 0, 3}, 0).empty() && run(r, t, 1, {2, 0, 1, 3}, 0) == V{1}, "it was ahead for four seconds: an overtake again");
    ok(run(r, t, 3.5, {2, 1, 0, 3}, 0).empty() && run(r, t, 2, {2, 0, 1, 3}, 0).empty(), "again within ten seconds: not shown");
    ok(run(r, t, 0.5, {0, 2, 1, 3}, 0).empty() && run(r, t, 0.1, {2, 0, 1, 3}, 0).empty() && run(r, t, 0.6, {0, 2, 1, 3}, 0).empty() &&
       run(r, t, 0.3, {0, 2, 1, 3}, 0) == V{2}, "side by side: only when it holds");
    Rule a; t = 10.0; run(a, t, 5, {1, 2, 3, 0}, 0);
    ok(run(a, t, 1, {0, 1, 2, 3}, 0) == (V{1, 2, 3}), "three at once: one after the other");
    Rule b; t = 10.0; run(b, t, 5, {1, 2, 0}, 0, {0, 30, 30});
    ok(run(b, t, 2, {1, 0, 2}, 0, {0, 30, 900}).empty(), "one that is 900 m away (in the pits): not overtaken here");
    ok(run(b, t, 2, {0, 1, 2}, 0, {0, 30, 900}) == V{1}, "the one beside it: yes");
    Rule c; t = 10.0; run(c, t, 5, {1, 0}, 0); t += 3.0;
    ok(run(c, t, 2, {0, 1}, 0).empty(), "after a pause the places are taken as they are");
    Rule d; t = 10.0; run(d, t, 5, {1, 0, 2}, 0);
    ok(run(d, t, 2, {0, 1}, 0).empty() && run(d, t, 1, {5, 5}, 0).empty() && run(d, t, 1, {1, 1}, 0).empty(), "another race, or no order at all: nothing");
    ok(d.feed(t, nullptr, 0, 0, nullptr) == -1 && d.feed(t, nullptr, 90, 0, nullptr) == -1, "no cars, too many cars: nothing");
    ok(!strcmp(passcard::maker_name(15), "Honda") && !strcmp(passcard::maker_name(59), "Amuse") && !strcmp(passcard::maker_name(112), "Lamborghini") &&
       !strcmp(passcard::maker_name(119), "Tesla Motors") && !*passcard::maker_name(0) && !*passcard::maker_name(120) && !*passcard::maker_name(-1), "the makers' numbers");
    ok(!passcard::beyond_latin("Citro\xC3\xABn 2CV '54") && passcard::beyond_latin("V\xE3\x83\xBBspec"), "letters beyond Latin");
}

// The running order names the cars: after cards(), whose cars are the race's
static void rows()
{
    printf("the running order:\n");
    ppu_context ctx;
    memset(&ctx, 0, sizeof ctx);
    const uint32_t state = 0x05000000u, table = state + 0x3375u, theirs = 0x05100000u;
    strcpy((char*)vm_base + theirs, "A. Driver");
    const auto row = [&](uint32_t car) {
        if (car < 64) memset(vm_base + table + 64 * car, 0x55, 64);
        ctx.gpr[3] = state; ctx.gpr[4] = car; ctx.gpr[5] = theirs;
        return gt5_pre_row_name(&ctx);
    };
    const char* at = (const char*)vm_base + table;
    ok(gt5_passcard_rows_found() && !row(0) && at[0] == 0x55, "off: the game writes the driver's name");
    s_cars = 1; for (auto f : s_changes) f("", "", "", nullptr);
    ok(row(0) && !strcmp(at, "SKYLINE GTS-t (R32)") && row(1) && !strcmp(at + 64, "Short 4294967303") && row(2) && !strcmp(at + 128, "SKYLINE GT-R V\xE3\x83\xBB" "s..."),
       "on: the cars' short names, in the order they entered; long ones without the year, the brackets, the end");
    ok(!row(4) && !row(5) && !row(63) && !row(64) && !row(0xFFFFFFFFu), "a car without a name, a place without a car, no place at all: the game does it");
    ok(row(6) && !strcmp(at + 6 * 64, "xxxxxxxxxxxxxxxx\xC3\xA9..."), "cut between two letters");
    s_in = {8}; ctx.gpr[1] = 0x0B010000ull; ctx.gpr[2] = 0x01846AF0ull; gt5_passcard_race_enter(&ctx, 0x40000000u);
    ok(row(0) && !strncmp(at, "SKYLINE GT-R V", 14) && !row(1), "the next race: its own cars only");
    s_cars = 0; for (auto f : s_changes) f("", "", "", nullptr);
    ok(!row(0), "off again");
}

static void cards()
{
    printf("the names and the cards:\n");
    ppu_context ctx;
    memset(&ctx, 0, sizeof ctx);
    const uint64_t r1 = 0x0B010000ull, r2 = 0x01846AF0ull;
    const auto enter = [&](uint64_t car) {
        s_in.push_back(car);
        ctx.gpr[1] = r1; ctx.gpr[2] = r2; ctx.gpr[3] = 0x1234; ctx.lr = 0x169A68;
        gt5_passcard_race_enter(&ctx, 0x40000000u);
        return ctx.gpr[1] == r1 && ctx.gpr[2] == r2 && ctx.gpr[3] == 0x1234 && ctx.lr == 0x169A68;
    };
    ok(enter(5) && s_asked == 2 && enter(0x100000007ull) && enter(8) && enter(5) && enter(0) && enter(10) && enter(11) && s_asked == 10,
       "each car is asked for once, and the game's registers are as they were");
    ok(gt5_passcard_beyond_latin(), "a name with letters the menu's font may not have is known before the first card");
    int order[7] = {1, 2, 3, 4, 5, 6, 0};
    uint64_t car[7] = {5, 0x100000007ull, 8, 5, 77, 10, 11};
    Gt5PassCard c;
    double t = 100.0;
    const auto go = [&](double s) { for (const double end = t + s; t < end; t += 1.0 / 60.0) gt5_passcard_update(t, order, 7, 0, nullptr, car); };
    go(4);
    ok(!gt5_passcard_read(&c), "no card yet");
    int o2[7] = {2, 3, 4, 5, 6, 0, 1};
    memcpy(order, o2, sizeof order); go(1);
    ok(gt5_passcard_read(&c) && !strcmp(c.maker, "Nissan") && !strcmp(c.name, "SKYLINE GT-R V\xE3\x83\xBBspec II (R32) '94") && c.place == 6 && c.alpha < 0.5f,
       "the first: maker, name, the new place, coming up softly");
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    ok(gt5_passcard_read(&c) && c.alpha == 1.0f, "... and there");
    int o3[7] = {3, 4, 5, 6, 0, 2, 1};
    memcpy(order, o3, sizeof order); go(1);
    ok(gt5_passcard_read(&c) && !strcmp(c.maker, "Nissan"), "a second car: the first card has its moment");
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));
    ok(gt5_passcard_read(&c) && !strcmp(c.maker, "Alfa Romeo") && c.place == 5, "... then the second");
    int o4[7] = {0, 3, 4, 5, 6, 2, 1};
    memcpy(order, o4, sizeof order); go(1);
    std::this_thread::sleep_for(std::chrono::milliseconds(1600));
    ok(gt5_passcard_read(&c) && !strcmp(c.name, "Car 5") && c.place == 1, "four more at once, one without a name and one the game has none for: the next that has one");
    std::this_thread::sleep_for(std::chrono::milliseconds(1600));
    ok(gt5_passcard_read(&c) && c.name[125] == 'x' && strlen(c.name) == 126, "a very long name is cut between two letters");
    std::this_thread::sleep_for(std::chrono::milliseconds(4100));
    ok(!gt5_passcard_read(&c), "and after four seconds none");
    s_replay = 1; int o5[7] = {1, 2, 3, 4, 5, 6, 0};
    memcpy(order, o5, sizeof order); go(5); memcpy(order, o2, sizeof order); go(2);
    ok(!gt5_passcard_read(&c), "a replay: none");
    s_replay = 0; memcpy(order, o5, sizeof order); go(5);
    s_set = 0; s_changed("", "", "", nullptr);
    memcpy(order, o2, sizeof order);
    ok(!gt5_passcard_wanted() && !gt5_passcard_read(&c) && !gt5_passcard_beyond_latin() && s_wants == 2, "switched off: nothing is read or shown");
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    vm_base = (unsigned char*)calloc(1, 0x0B100000u);
    if (!vm_base) { printf("no memory\n"); return 3; }
    if (argc < 2) { rule(); printf(s_bad ? "FAILED: %d\n" : "all right\n", s_bad); return s_bad != 0; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { printf("%s can't be read\n", argv[1]); return 3; }
    std::vector<unsigned char> d;
    fseek(f, 0, SEEK_END); d.resize((size_t)ftell(f)); rewind(f);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 3;
    fclose(f);
    const auto be = [&](size_t at, int n) { uint64_t v = 0; while (n--) v = v << 8 | d[at++]; return v; };
    const size_t ph = (size_t)be(0x20, 8);
    for (size_t i = 0; i < be(0x38, 2); i++) {
        const size_t p = ph + i * (size_t)be(0x36, 2);
        if (be(p, 4) == 1 && be(p + 16, 8) < 0x02000000u) memcpy(vm_base + be(p + 16, 8), &d[(size_t)be(p + 8, 8)], (size_t)be(p + 32, 8));
    }
    static const struct { int rel; uint32_t name, brief, maker, toc; } k[] = {
        {GT5_REL_EU100, 0x5383CC, 0x538358, 0x5390DC, 0x1866624}, {GT5_REL_AS100, 0x5383D0, 0x53835C, 0x5390E0, 0x186661C},
        {GT5_REL_AS201, 0x5CAFD4, 0x5CAF60, 0x5CBD0C, 0x19FE194}, {GT5_REL_211, 0x495D48, 0x495CE0, 0x4969AC, 0}, {GT5_REL_217, 0x496A60, 0x4969F8, 0x4976C4, 0}};
    const int rel = gt5_find_release();
    printf("%s (%s):\n", argv[1], gt5_find_release_name());
    for (const auto& e : k) if (e.rel == rel) {
        s_name = e.name; s_short = e.brief; s_maker = e.maker;
        function_table[2].addr = e.brief;
        function_table[0].addr = e.name; function_table[1].addr = 1;
        gt5_passcard_start();
        ok(!gt5_passcard_found(), "a build that can't call one of the functions: not there");
        function_table[1].addr = e.maker; s_race = 0;
        gt5_passcard_start();
        ok(!gt5_passcard_found() && !gt5_passcard_wanted(), "no race order (Asia 2.01): not there");
        s_race = 1; s_hook = 0;
        gt5_passcard_start();
        ok(!gt5_passcard_found(), "no car entry in the build: not there");
        s_hook = 1;
        gt5_passcard_start();
        ok(gt5_passcard_found() && gt5_passcard_wanted() && s_wants == 1, "all there: found, and on");
        cards();
        rows();
        ok(s_toc_name == (e.toc ? e.toc : 0x01846AF0u) && s_toc_maker == s_toc_name, "both run with their own table pointer");
        // 1.00's rows: the function that writes a label's text sits behind a stub, in the module of the names (another table pointer)
        static const uint32_t w[] = {0x7B630020u, 0x48000001u, 0x60000000u, 0x78640020u, 0x7FE3FB78u, 0x48000001u, 0xE8410028u, 0x7FE3FB78u, 0x38800001u};
        static const uint32_t m[] = {~0u, 0xFC000003u, ~0u, ~0u, ~0u, 0xFC000003u, ~0u, ~0u, ~0u};
        const uint32_t at = gt5_find_pattern(w, m, 9, 0);
        if (rel == GT5_REL_EU100 || rel == GT5_REL_AS100) {
            ok(at && gt5_find_call_toc(at + 20, 0x01846AF0u) == e.toc, "the label's text is written with its own table pointer");
            ok(at && gt5_find_call_toc(at + 4, 0x01846AF0u) == 0x01846AF0u, "a call without a stub keeps the caller's");
            ok(!gt5_find_call_toc(at, 0x01846AF0u), "no call, no table pointer");
        }
    }
    if (!s_name) ok(false, "a known release");
    printf(s_bad ? "FAILED: %d\n" : "all right\n", s_bad);
    return s_bad != 0;
}
