// test_auto.cpp - what is on Automatic and goes by earlier races (gt5_auto.h and .cpp) without the game: the rule on made-up PCs and
// evenings, what is kept between sessions, the place where a track's loading starts on a real executable, and the driver. Run it in a
// folder of its own: it writes scratch/measured_pc.txt there.
// Build: clang++ -std=c++17 -I../src -I<runtime>/runtime/ppu -I<runtime>/include -I<runtime>/libs/video test_auto.cpp ../src/gt5_find.cpp
// test_function_table.o (test_function_table.c, as C); run: test_auto [EBOOT.elf]. Exit 0 = all right.
#include "../src/gt5_auto.cpp"

#include <map>
#include <random>

typedef gt5_auto_rule R;
static int s_bad, s_n;
static void check(const char* what, bool ok, double got)
{
    s_n++;
    if (!ok) s_bad++;
    printf("  %s %s (%.6g)\n", ok ? "ok   " : "WRONG", what, got);
}

// ---- the game and the runtime, by hand ---------------------------------------------------------------------------------
static std::map<std::string, std::string> s_set;
static long long s_view = -1;
static int s_stop, s_gov, s_asked = 3, s_shared, s_lines_set, s_guess = 1080, s_window = 1080, s_exact_set = -1, s_sh = -1, s_re = -1, s_filter = -1, s_smoke = -1, s_finer = -1;
static unsigned s_card_mb = 8000;
static float s_part, s_part_seen;
static std::map<uint64_t, void (*)(ppu_context*)> s_fn;
static void (*s_on)(void);
extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
void test_function_table_add(uint64_t addr, void (*func)(void*));   // test_function_table.c
void ppu_register_function(uint64_t at, void (*fn)(ppu_context*)) { s_fn[at] = fn; }
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
volatile unsigned g_gt5_settings_gen = 1;
size_t gt5_setting_str(const char* k, char* out, size_t n) { return (size_t)snprintf(out, n, "%s", s_set[k].c_str()); }
int gt5_setting_is(const char* k, const char* v) { return s_set[k] == v; }
double gt5_setting_float(const char* k, double d) { return s_set[k].empty() ? d : atof(s_set[k].c_str()); }
long long gt5_race_view_age_ms(void) { return s_view; }
int gt5_governor_step(void) { return s_gov; }
int rsx_refl_choice(const char* v) { return !*v || !strcmp(v, "auto") ? 0 : atoi(v) >= 4 ? 4 : atoi(v) >= 2 ? 2 : 1; }
void rsx_auto_quality_set(int a, int b) { s_sh = a; s_re = b; }
void rsx_auto_aniso_set(int v) { s_filter = v; }
void rsx_smoke_whole_set(int v) { s_smoke = v; }
void rsx_finer_set(int v) { s_finer = v; }
int rsx_finer_auto(void) { return 1; }
int rsx_auto_quality_asked(void) { return s_asked; }
int rsx_auto_shadows(void) { s_asked |= 1; return 1; }
int rsx_auto_reflections(void) { s_asked |= 2; return 1; }
void (*g_rsx_auto_tell)(void);
int rsx_auto_res_on(void) { return s_set["LD_RES_TARGET"] == "auto" || s_set["LD_RES_TARGET"].empty(); }
int rsx_auto_res_most(void) { return s_lines_set ? s_lines_set : s_guess; }
int rsx_auto_res_window(void) { return s_window; }
int rsx_auto_res_top(void) { return s_window; }
void rsx_auto_res_set(int l) { s_lines_set = l; }
int rsx_card_known(char* n, size_t c, unsigned* mb, int* shared) { if (n) snprintf(n, c, "a card"); if (mb) *mb = s_card_mb; if (shared) *shared = s_shared; return 1; }
void rsx_full_size_set(int r) { s_exact_set = r; }
void rsx_full_size_seen(float s) { s_part_seen = s; }
float rsx_full_size_share(void) { return s_part; }
int rsx_high_rate_stop(void) { return s_stop; }
}

// ---- a race on a made-up PC: ms a picture for the card at 1080 lines with High shadows, ms from picture to picture without it ----
static std::mt19937 s_rng(11);
static double u() { return std::uniform_real_distribution<double>(0.0, 1.0)(s_rng); }
struct sec { float of60, full, card, thread; };
static sec second(const R& r, double card, double loop, double hz, double slower)
{
    const double c = card * r.cost(r.p) * (0.95 + 0.1 * u()) * slower, l = loop * (0.95 + 0.1 * u()), fps = fmin(hz, fmin(1000.0 / c, 1000.0 / l));
    return {(float)(fps / 59.94), (float)(fps / hz), (float)fmin(1.0, fps * c / 1000.0), (float)fmin(1.0, 0.1 + 0.6 * fps * l / 1000.0)};
}
static bool race(R& r, double card, double loop, double hz, double slower = 1.0, double hitches = 0.0)
{
    for (int i = 0; i < 100; i++) {
        sec s = second(r, card, loop, hz, slower);
        if (u() < hitches) { s.of60 = fminf(s.of60, 0.9f); s.full *= 0.9f; s.card *= 0.9f; }
        r.m.second(s.of60, s.full, s.card, s.thread, 0.3f);
    }
    return r.load();
}
static R pc(int klass, int window, int guess = 1080)
{
    R r;
    r.opt = {true, true, true, true, true, window, window};
    r.start(klass, guess);
    return r;
}
static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static int s_called;
static void after(void*) { s_called += 10; }
static void game_load(void*) { s_called++; g_trampoline_fn = after; }

static void rules()
{
    {   // the start, and the ladder
        const auto is = [](const R::plan& p, int l, int s, int r, int e, int d) { return p.lines == l && p.shadows == s && p.reflections == r && p.exact == e && p.distance == d; };
        check("graphics that share the memory, 720 lines guessed: the least", is(pc(0, 1080, 720).p, 720, 0, 0, 0, 0), 0);
        check("4 GB at 1080: High, exact pixels", is(pc(1, 1080).p, 1080, 1, 0, 1, 0), 0);
        check("8 GB at 1080: larger reflections too", is(pc(2, 1080).p, 1080, 1, 1, 1, 0), 0);
        check("16 GB, 4K guessed for 4K: Ultra too", is(pc(3, 2160, 2160).p, 2160, 2, 1, 1, 0), 0);
        check("... 1080 guessed: the rest waits for the lines", is(pc(3, 2160, 1080).p, 1080, 1, 0, 0, 0), 0);
        bool ok = true;
        for (int i = 0; i < 4 * 32 * 5; i++) {
            static const int w[5] = {540, 800, 1080, 1440, 2160};
            R q;
            q.opt = {(i & 1) != 0, (i & 2) != 0, (i & 4) != 0, (i & 8) != 0, (i & 16) != 0, w[i / 32 % 5], w[i / 32 % 5]};
            q.start(i / 160, 1080);
            R::plan l[R::kRungs];
            int base;
            const int n = q.ladder(l, &base);
            ok = ok && n >= 1 && n <= R::kRungs && base >= 0 && base < n;
            for (int k = 1; k < n; k++) ok = ok && R::within(l[k - 1], l[k]) && !(l[k - 1] == l[k]);
            ok = ok && R::rung_of(l, n, q.p) <= base;
        }
        check("every ladder goes up only, and the start is on it", ok, 0);
    }
    {   // more than 60 costs nothing
        R r = pc(3, 1440, 1440);
        const R::plan first = r.p;
        bool still = true;
        for (int i = 0; i < 100; i++) still = !race(r, 4.0, 5.0, 240.0) && still;
        check("a card that makes 100 of 240 a second: the picture stays as it began, 100 races", still && r.p == first, r.p.lines);
        for (int i = 0; i < 100; i++) race(r, 1.0, 2.5, 120.0);
        check("one that shows all of 120 with time to spare: extras", r.p.distance == 3 && r.p.reflections == 3 && r.p.lines == 1440, r.p.reflections);
        const R::plan most = r.p;
        race(r, 4.4, 2.5, 120.0); race(r, 4.4, 2.5, 120.0);
        check("... which go at once when they cost pictures", !(r.p == most) && r.p.distance == 0 && r.p.reflections == 1 && r.p.shadows == 2, r.p.distance);
        check("... and nothing else does", r.p.lines == 1440 && r.p.exact, r.p.lines);
    }
    {   // texture filtering, smoke, more samples than pixels
        const auto pc2 = [](int klass, int window, int guess) { R r = pc(klass, window, guess); r.opt.filter = r.opt.smoke = true; r.opt.finer = 2; r.start(klass, guess); return r; };
        check("16x where the lines are what the window has, on any card", pc2(0, 1080, 1080).p.filter == 2 && pc2(3, 2160, 2160).p.filter == 2, 0);
        check("... the game's own where 720 were guessed", pc2(0, 1080, 720).p.filter == 0 && !pc2(3, 1080, 1080).p.finer, 0);
        R r = pc2(1, 1080, 1080);
        for (int i = 0; i < 100; i++) race(r, 5.0, 25.0, 144.0);
        check("a processor that makes 40: 16x stays, nothing is added", r.p.filter == 2 && !r.p.finer && !r.p.smoke, r.p.filter);
        r = pc2(1, 1080, 1080);
        for (int i = 0; i < 20; i++) race(r, 15.0, 8.0, 60.0);
        check("a card a little too slow for 60: the filtering goes before the lines", r.lines(r.p) == 1080 && r.p.filter < 2 && !r.p.exact, r.p.filter);
        r = pc2(3, 1080, 1080);
        for (int i = 0; i < 100; i++) race(r, 3.0, 4.0, 240.0);
        check("200 of 240: neither smoke nor samples", !r.p.finer && !r.p.smoke, r.p.finer);
        r = pc2(3, 1080, 1080);
        for (int i = 0; i < 100; i++) race(r, 0.8, 2.5, 120.0);
        check("all of 120 and time to spare: twice the lines", r.p.finer == 2 && r.p.smoke && r.finer(r.p) == 2, r.p.finer);
        race(r, 3.0, 2.5, 120.0); race(r, 3.0, 2.5, 120.0);
        check("... gone when it costs pictures, the rest stays", !r.p.finer && !r.p.smoke && r.p.filter == 2 && r.p.lines == 1080 && r.p.exact, r.p.finer);
    }
    {   // 60 isn't held
        R r = pc(1, 1080);
        check("one bad race on a new PC: as many rungs as it takes, at once", race(r, 26.0, 8.0, 60.0) && r.p.lines <= 900 && !r.p.shadows, r.p.lines);
        int moves = 0;
        for (int i = 0; i < 90; i++) moves += race(r, 26.0, 8.0, 60.0);
        check("then it stays for 90 races", moves <= 1, moves);
        r = pc(1, 1080);
        for (int i = 0; i < 5; i++) race(r, 8.0, 8.0, 60.0);
        const R::plan was = r.p;
        check("one bad race after good ones: nothing", !race(r, 8.0, 8.0, 60.0, 2.2) && r.p == was, r.bad);
        race(r, 8.0, 8.0, 60.0);
        for (int i = 0; i < 5; i++) race(r, 8.0, 8.0, 60.0, 2.2);
        check("an evening on half the card's speed: less", !(r.p == was), r.p.lines);
        race(r, 8.0, 8.0, 60.0);
        for (int i = 0; i < 2; i++) race(r, 8.0, 8.0, 60.0);
        check("... all of it is back within three races", r.p == was, r.p.lines);
        check("pictures lost while nothing is at its limit: nothing, five races", [&] { bool any = false; for (int i = 0; i < 5; i++) any |= race(r, 8.0, 8.0, 60.0, 1.0, 0.3); return !any; }(), r.p.lines);
        r = pc(2, 1080);
        for (int i = 0; i < 20; i++) race(r, 5.0, 25.0, 60.0);
        check("a processor that makes 40: the card's picture stays, no detail farther out", r.p.lines == 1080 && r.p.exact && !r.p.distance, r.p.distance);
    }
    {   // the memory for drawing commands
        R r = pc(3, 1080);
        for (int i = 0; i < 40; i++) race(r, 1.0, 2.0, 60.0);
        for (int i = 0; i < 100; i++) r.m.second(1.0f, 1.0f, 0.2f, 0.3f, 0.9f);
        const int d = r.p.distance;
        check("nearly full: the distance goes back at once", d == 3 && r.load() && r.p.distance == 0, r.p.distance);
    }
    {   // the file
        R a = pc(2, 1440);
        a.opt.filter = a.opt.smoke = true; a.opt.finer = 1; a.p.filter = 1;
        for (int i = 0; i < 6; i++) race(a, 9.0, 8.0, 60.0);
        for (int i = 0; i < 3; i++) race(a, 9.0, 8.0, 60.0, 2.0);
        char t[512], v[512];
        const int n = a.write(t, sizeof t, 7, 9);
        R b = pc(2, 1440);
        b.opt = a.opt;
        check("written and read: the same", b.read(t, 7, 9) && b.p == a.p && b.failed.races == a.failed.races && b.failed.at == a.failed.at, b.p.lines);
        R c = pc(2, 1440);
        c.opt = a.opt;
        check("other settings: the plan stays, what was too much is forgotten", c.read(t, 7, 10) && c.p == a.p && !c.failed.races, c.failed.races);
        check("another card: nothing", !c.read(t, 8, 9), 0);
        R d = pc(2, 1440);
        check("the file of the builds before: its plan", d.read("gt5 measured on this PC, 1. Delete this file to start over.\ncard 00000007 setup 00000003\nplan 900 1 0 0 0 rates 0 0 0 menus 0 0\n", 7, 9) &&
              d.p.lines == 900 && d.p.shadows == 1, d.p.lines);
        int took = 0;
        for (int i = 0; i < 40000; i++) {
            strcpy(v, t);
            for (int k = 1 + (int)(s_rng() % 3); k > 0; k--) { const size_t at = s_rng() % n; v[at] = s_rng() % 4 ? "0123456789 -x\n"[s_rng() % 14] : 0; }
            R e = pc(2, 1440);
            e.opt = a.opt;
            if (!e.read(v, 7, 9)) continue;
            took++;
            if (e.p.lines < 240 || e.p.lines > 2160 || e.p.shadows < 0 || e.p.shadows > 2 || e.p.reflections < 0 || e.p.reflections > 3 || e.p.distance < 0 || e.p.distance > 3 ||
                e.p.filter < 0 || e.p.filter > 2 || e.p.smoke < 0 || e.p.smoke > 1 || e.p.finer < 0 || e.p.finer > 2 ||
                e.failed.races < 0 || e.failed.races > R::kRaces) took = -1000000;
            race(e, 9.0, 8.0, 60.0);
        }
        check("40000 damaged files: refused, or sound", took >= 0, took);
    }
    {   // PCs of every kind, 200 races each
        int swings = 0, slow = 0, most = 0, runs = 400;
        for (int i = 0; i < runs; i++) {
            const auto between = [](double a, double b) { return a * pow(b / a, u()); };
            static const double hz[5] = {60, 120, 144, 165, 240};
            static const int w[3] = {1080, 1440, 2160};
            const double card = between(1.0, 40.0), loop = between(2.5, 15.0), rate = hz[s_rng() % 5];
            R r = pc(card > 14 ? 0 : card > 7 ? 1 : card > 3 ? 2 : 3, w[s_rng() % 3]);
            r.opt.filter = r.opt.smoke = true; r.opt.finer = (int)(s_rng() % 3);
            int moves = 0;
            for (int k = 0; k < 200; k++) { const bool m = race(r, card * (0.85 + 0.3 * u()), loop, rate); moves += m && k >= 50; }
            most = moves > most ? moves : most;
            swings += moves > 8;
            if (card * r.cost(r.p) * 0.06 > 1.0 && r.lines(r.p) > 540) slow++;
        }
        printf("  %d PCs, 200 races each: more than 8 changes in the last 150 on %d, at most %d; %d end with a picture too large for 60\n", runs, swings, most, slow);
        check("they settle", swings * 100 <= runs * 5, swings);
        check("none keeps a picture the card can't make 60 times a second", slow * 100 <= runs, slow);
    }
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);           // what it had done is there when it stops
    rules();

    // ---- the driver ----
    uint32_t opd = 0;
    if (argc > 1) {
        FILE* f = fopen(argv[1], "rb");
        if (!f) return 2;
        std::string d;
        char b[65536];
        for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) d.append(b, n);
        fclose(f);
        vm_base = (unsigned char*)calloc(1, 0x02100000);
        const unsigned char* e = (const unsigned char*)d.data();
        const uint32_t ph = be(e + 0x24);
        for (int i = 0; i < e[0x39]; i++) {
            const unsigned char* p = e + ph + 0x38 * i;
            const uint32_t off = be(p + 12), va = be(p + 20), fs = be(p + 36);
            if (be(p) == 1 && fs && va + fs <= 0x02000000) memcpy(vm_base + va, e + off, fs);
        }
        opd = gt5_auto_find();
        const uint32_t code = gt5_find_opd_code(opd);
        printf("%s: a track's loading starts at %08X\n", argv[1], code);
        check("found", opd && code, opd);
        if (!opd) return 1;
        test_function_table_add(code, game_load);
        s_on();
    }
    remove("scratch/measured_pc.txt");
    static ppu_context ctx;
    const auto beats = [](int n) { for (int i = 0; i < n; i++) gt5_auto_beat(); };
    const auto now = [] { g_gt5_settings_gen = g_gt5_settings_gen + 1; };
    const auto load = [&] { if (opd) s_fn[gt5_find_rd32(opd)](&ctx); else s_loads.fetch_add(1); s_view = 5000; beats(310); };
    const auto drive = [&](double card, double hz, int seconds = 100, double slower = 1.0) {
        s_view = 0;
        for (int i = 0; i < seconds; i++) { const sec s = second(s_rule, card, 5.0, hz, slower); beats(60); gt5_auto_second(true, s.of60, s.full, s.card, s.thread, 0.3f); }
        gt5_auto_second(false, 0, 0, -1, -1, -1);
        load();
    };
    s_asked = 0;
    s_set["LD_RES_TARGET"] = "auto"; s_set["LD_SHADOWS"] = "auto"; s_set["PS3_DETAIL_DIST"] = "auto";
    beats(5);
    check("the renderer hasn't said what it can do: nothing yet", s_sh == -1 && !s_lines_set, s_sh);
    s_asked = 3;
    s_window = 1440;
    beats(1);
    check("the filtering isn't asked for: the player's", s_filter == 2 && !s_finer && !s_smoke, s_filter);
    s_asked = 7; beats(1);
    check("... asked for: 16x", s_filter == 2 && s_rule.opt.filter, s_filter);
    check("a card with 8 GB: the launcher's lines and High", s_lines_set == 1080 && s_sh == 1 && s_re == 1, s_lines_set);
    drive(4.0, 144);
    if (opd) check("the game's own call, and where it went on to", s_called == 11, s_called);
    check("a race with time for it at 60: the window's lines, larger reflections, exact pixels", s_lines_set == 1440 && s_re == 2 && s_exact_set == 1, s_lines_set);
    drive(4.0, 144); drive(4.0, 144);
    check("... not more while 144 isn't reached", s_sh == 1 && s_re == 2 && gt5_auto_distance() == 1.0f, gt5_auto_distance());
    drive(1.2, 144);
    check("144 with time to spare: more", gt5_auto_distance() > 1.0f, gt5_auto_distance());
    {
        const R::plan p = s_rule.p;
        s_stop = 1; drive(30.0, 144); drive(30.0, 144); s_stop = 0;
        check("held at 30: nothing counts", s_rule.p == p, s_rule.p.lines);
        drive(30.0, 144, 40);
        check("40 seconds: too little", s_rule.p == p && s_rule.m.raced == 32, s_rule.m.raced);
        s_view = 0; beats(400);
        check("a race on the screen: nothing changes", s_rule.p == p, 0);
    }
    s_rule.m = gt5_auto_measure();
    drive(30.0, 144); drive(30.0, 144); drive(30.0, 144);
    check("a slow card: fewer lines", s_lines_set < 1080 && s_sh == 0 && s_exact_set == 0, s_lines_set);
    s_set["LD_SHADOWS"] = "ultra"; now(); beats(1);
    check("the player's shadows at once, the rest stays", s_sh == 2 && s_lines_set < 1080, s_sh);
    s_part = 0.9f; s_view = 5000;
    for (int i = 0; i < 10; i++) { beats(1); std::this_thread::sleep_for(std::chrono::milliseconds(50)); }   // it is written on a thread of its own
    const int lines = s_lines_set;
    {   // the next session
        std::string t;
        if (FILE* f = fopen("scratch/measured_pc.txt", "rb")) { char b[2048]; t.assign(b, fread(b, 1, sizeof b, f)); fclose(f); }
        check("one file has it, and the launcher finds the lines", t.find("\nplan " + std::to_string(lines) + " ") != std::string::npos && t.find("shown 0.9") != std::string::npos, (double)t.size());
        s_rule = R(); s_begun = false; s_lines_set = 0; s_text = t;
        beats(1);
        check("the next session begins where this one ended", s_lines_set == lines && s_sh == 2, s_lines_set);
        s_rule = R(); s_begun = false; s_lines_set = 0; s_text = t; s_text.replace(s_text.find("card ") + 5, 8, "12345678");
        beats(1);
        check("another card's file: from the start", s_lines_set == 1080, s_lines_set);
    }
    s_set["LD_RES_TARGET"] = ""; s_set["LD_SHADOWS"] = ""; s_card_mb = 2000; s_text.clear(); s_rule = R(); s_begun = false; s_lines_set = 0;
    beats(1);
    check("nobody chose anything, 2 GB: the lines guessed for the card, and what suits it", s_lines_set == 1080 && s_sh == 0 && s_rule.opt.distance, s_lines_set);
    {
        const R::plan unset = s_rule.p;
        s_set["LD_RES_TARGET"] = "auto"; s_set["LD_SHADOWS"] = "auto"; s_set["PS3_DETAIL_DIST"] = "auto";
        s_text.clear(); s_rule = R(); s_begun = false; s_lines_set = 0;
        beats(1);
        check("... the same as with \"auto\" written", s_rule.p == unset, s_rule.p.shadows);
    }
    s_set["LD_RES_TARGET"] = "1080"; s_set["LD_SHADOWS"] = "standard"; s_set["LD_REFLECTIONS"] = "1"; s_set["LD_RES_FILL"] = "0"; s_set["PS3_DETAIL_DIST"] = "100"; s_set["GT5_SMOKE_FULL"] = "0"; s_asked = 3;
    now(); beats(1);
    check("nothing on Automatic: nothing to do", gt5_auto_beat() == 0 && s_sh == 0 && s_re == 1 && s_exact_set == 0, s_sh);
    s_rule = R(); s_begun = false; s_sh = -1; s_asked = 0; s_set["LD_SHADOWS"] = "auto";
    g_rsx_auto_tell();
    check("--prepare-shaders: what the next start begins with", s_sh >= 0, s_sh);
    printf("%s (%d checks)\n", s_bad ? "FAILED" : "all ok", s_n);
    return s_bad ? 1 : 0;
}
