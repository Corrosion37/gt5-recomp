// test_carpower.cpp - engines stronger than the game's 16-bit torque curve (src/gt5_carstats.cpp, [bigcurve]): a mod.json and a small car
// database of its own go through the real module; the game's own code, run from its executable, copies each row into a car's data, sets
// the engine up and works out the power it shows. No game, no window.
// Build: clang++ -std=c++20 -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_carpower.cpp ../src/gt5_carstats.cpp ../src/gt5_find.cpp
// Run: test_carpower EBOOT.elf, and once more with "nohook" after it (a build without the set-up's wrap). Exit 0 = all right.
#include <math.h>
#include <stdlib.h>
#include <algorithm>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include "ppc_run.h"
#include "../src/gt5_find.h"

typedef void (*Got)(const char*, const unsigned char*, unsigned);
static void (*s_loaded)(void);
static bool s_wrap;
static void files(Got got);
extern "C" {
uint8_t* vm_base;
void ps3_on_loaded(void (*fn)(void)) { s_loaded = fn; }
int gt5_volread_specdb(Got got, unsigned) { files(got); return 0; }
void gt5_volread_specdb_more(int) {}
size_t gt5_volread_files_line(char*, size_t) { return 0; }
int gt5_modfiles_count(void) { return 0; }
int gt5_grip_rows(const char**, int*, const char**, int) { return 0; }
int gt5_grip_now(void) { return 0; }
int gt5_ppu_hook_note(const char* name, unsigned addr, int how);
void gt5_hook_specdb_row_id(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t);
void gt5_hook_specdb_row_index(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t);
int gt5_pre_engine_setup(ppu_context*);
void gt5_hook_engine_setup(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t);
}

// row -> car's data; the engine's set-up; the figures it shows; the surroundings (temperature, pressure) as they are normally; table pointer
struct Place { int rel; uint32_t copy, setup, shown, air, toc; };
static const Place kPlaces[] = {
    {GT5_REL_EU100, 0x5328CC, 0x55EA40, 0x55F1F8, 0x56DC64, 0x01866624},
    {GT5_REL_AS100, 0x5328D0, 0x55EA44, 0x55F1FC, 0x56DC68, 0x0186661C},
    {GT5_REL_AS201, 0x5C546C, 0x5F275C, 0x5F2FC8, 0x60280C, 0x019FE194},
    {GT5_REL_211, 0x490668, 0x4BE604, 0x4BEEBC, 0x4CECD8, 0x017727C8},
    {GT5_REL_217, 0x4910D4, 0x4C01D8, 0x4C0A90, 0x4D08AC, 0x017727E0},
};
static const Place* P;
static int s_bad;
static void check(const char* what, bool good) { printf("  %-100s %s\n", what, good ? "ok" : "WRONG"); s_bad += !good; }

static bool ppc_enter(uint32_t to, ppu_context* c)
{
    if (to != P->setup || !s_wrap) return false;
    const uint64_t r3 = c->gpr[3], r4 = c->gpr[4], r5 = c->gpr[5], r6 = c->gpr[6];
    if (!gt5_pre_engine_setup(c)) { ppc_run(to, c); gt5_hook_engine_setup(c, r3, r4, r5, r6); }
    return true;
}
static bool ppc_syscall(ppu_context*) { return false; }
static void call(uint32_t code, std::vector<uint64_t> a)
{
    ppu_context c = ppu_context();
    c.gpr[1] = 0x0FE00000u; c.gpr[2] = P->toc; c.lr = 0x10200;
    for (size_t i = 0; i < a.size(); i++) c.gpr[3 + i] = a[i];
    ppc_call(code, &c);
}
static int half16(uint32_t ea) { return vm_base[ea] << 8 | vm_base[ea + 1]; }
static void put16(uint8_t* p, int v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

// ---- the database: ENGINE rows and the list of cars ----
typedef std::vector<uint8_t> Row;
struct Car { std::string name; Row row; };
static std::vector<Car> s_cars;
static Row engine(double ps, int points = 16, bool figures = true)       // a curve with its top in the middle, 1000 to 7000 rpm, and that much power
{
    Row r(116, 0);
    double t[24] = {}, most = 0, top = 0;
    for (int i = 0; i < points; i++) {
        const double x = i / (points - 1.0);
        r[88 + i] = (uint8_t)(10 + floor(60 * x + 0.5));
        t[i] = 0.62 + 0.38 * sin(3.14159 * (0.12 + 0.8 * x));
        most = std::max(most, t[i] * r[88 + i] * 100 / 716.2);
    }
    for (int i = 0; i < points; i++) { t[i] *= ps / most; top = std::max(top, t[i]); put16(&r[34 + 2 * i], (int)(t[i] * 100 + 0.5)); }
    if (figures) { put16(&r[28], (int)(ps + 0.5)); put16(&r[30], (int)(top * 100 + 0.5)); }
    put16(&r[32], 80); r[84] = 68; r[85] = 70; r[86] = 80; r[87] = (uint8_t)points; r[112] = 68; r[114] = 100;
    return r;
}
static void w32(std::vector<uint8_t>* f, uint32_t v) { for (int i = 24; i >= 0; i -= 8) f->push_back((uint8_t)(v >> i)); }
static std::vector<uint8_t> table(const std::vector<Row>& rows)
{
    std::vector<uint8_t> f;
    w32(&f, 0x47544442u); w32(&f, 0); w32(&f, (uint32_t)rows.size()); w32(&f, (uint32_t)rows[0].size());
    for (size_t i = 0; i < rows.size(); i++) { w32(&f, 100 + (uint32_t)i); w32(&f, (uint32_t)(i * rows[0].size())); }
    for (const Row& r : rows) f.insert(f.end(), r.begin(), r.end());
    return f;
}
static std::vector<uint8_t> labels(const char* before, const char* after)
{
    std::vector<uint8_t> f, s;
    w32(&f, 0x47544944u); w32(&f, (uint32_t)s_cars.size()); w32(&f, 0); w32(&f, 0);
    for (size_t i = 0; i < s_cars.size(); i++) {
        const std::string l = before + s_cars[i].name + after;
        w32(&f, (uint32_t)s.size()); w32(&f, 100 + (uint32_t)i);
        s.push_back(0); s.push_back((uint8_t)l.size()); s.insert(s.end(), l.begin(), l.end());
    }
    f.insert(f.end(), s.begin(), s.end());
    return f;
}
static std::vector<uint8_t> engines() { std::vector<Row> r; for (const Car& c : s_cars) r.push_back(c.row); return table(r); }
static void files(Got got)
{
    const auto give = [&](const char* name, const std::vector<uint8_t>& f) { got(name, f.data(), (unsigned)f.size()); };
    give("/specdb/T/ENGINE.dbt", engines()); give("/specdb/T/ENGINE.idi", labels("en_", "_a"));
    give("/specdb/T/GENERIC_CAR.dbt", table(std::vector<Row>(s_cars.size(), Row(47, 0)))); give("/specdb/T/GENERIC_CAR.idi", labels("", ""));
    got(nullptr, nullptr, 0);
}

// ---- one car through the game's code ----
constexpr uint32_t DATA = 0x02100000u, TABLE = 0x02180000u, BUF = 0x02181000u, SPEC = 0x02182000u, ENG = 0x02183000u, FIG = 0x02184000u, AIR = 0x02185000u;
struct Got1 { Row row; double ps, torque, point[24], ratio; int over; };
static Row given(const std::string& name)                   // the row as the game gets it: both hooks see it, one after the other
{
    for (size_t i = 0; i < s_cars.size(); i++) if (s_cars[i].name == name) {
        memcpy(vm_base + BUF, s_cars[i].row.data(), 116);
        ppu_context c = ppu_context(); c.gpr[3] = 116;
        gt5_hook_specdb_row_id(&c, TABLE, 100 + i, BUF, 0);
        const Row once(vm_base + BUF, vm_base + BUF + 116);
        gt5_hook_specdb_row_index(&c, TABLE, i, BUF, 0);
        const Row twice(vm_base + BUF, vm_base + BUF + 116);
        if (once != twice) check((name + ": the second hook of a look-up changes nothing").c_str(), false);
        return twice;
    }
    return Row();
}
static Got1 run(const Row& row, int ratio = 0)              // ratio: an event's power limit, permille
{
    Got1 g = {row, 0, 0, {}, 0, 0};
    memset(vm_base + SPEC, 0, 0x400);
    memcpy(vm_base + BUF, row.data(), 116);
    call(P->copy, {0, SPEC, BUF});
    put16(vm_base + SPEC + 0x10A, 1000); put16(vm_base + SPEC + 0x10C, 100);        // no tuning parts
    if (ratio) put16(vm_base + SPEC + 0x108, ratio);
    const int was = half16(SPEC + 0x108);
    for (int twice = 0; twice < 2; twice++) {               // the same data set up again gives the same engine
        const double before = g.ps;
        memset(vm_base + ENG, 0, 0x400); memset(vm_base + FIG, 0, 0x100); memset(vm_base + AIR, 0, 0x100);
        call(P->air, {AIR});
        call(P->setup, {ENG, SPEC, 0, AIR, 0});
        for (int i = 0; i < 24; i++) g.point[i] = rf(ENG + 0x6C + 4 * i) / 9.8 / 9.8 * 9.8;
        g.ratio = rf(ENG + 0x108);
        call(P->shown, {ENG, FIG, AIR});
        g.ps = rf(FIG); g.torque = rf(FIG + 4);
        if (twice && fabs(g.ps - before) > 1e-3 * fabs(before)) check("set up twice from the same data: the same power", false);
    }
    if (half16(SPEC + 0x108) != was) check("the car's data is as it was after the set-up", false);
    return g;
}
static bool near_(double a, double b, double part = 0.001) { return fabs(a - b) <= part * fabs(b); }
static double shape(const Got1& a, const Got1& b)           // how far the two curves are from being each other's multiple
{
    double top_a = 0, top_b = 0, worst = 0;
    for (int i = 0; i < 24; i++) { top_a = std::max(top_a, a.point[i]); top_b = std::max(top_b, b.point[i]); }
    if (top_a <= 0 || top_b <= 0) return 1;
    for (int i = 0; i < 24; i++) worst = std::max(worst, fabs(a.point[i] / top_a - b.point[i] / top_b));
    return worst;
}

static LONG WINAPI touch(EXCEPTION_POINTERS* e)
{
    const uintptr_t at = e->ExceptionRecord->ExceptionInformation[1], b = (uintptr_t)vm_base;
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || at < b || at >= b + 0x100000000ull) return EXCEPTION_CONTINUE_SEARCH;
    return VirtualAlloc((void*)(at & ~0xFFFFull), 0x10000, MEM_COMMIT, PAGE_READWRITE) ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
}
static uint64_t be(const uint8_t* p, int n) { uint64_t v = 0; while (n--) v = v << 8 | *p++; return v; }

int main(int argc, char** argv)
{
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f) { printf("test_carpower EBOOT.elf [nohook]\n"); return 1; }
    std::vector<uint8_t> d;
    fseek(f, 0, SEEK_END); d.resize((size_t)ftell(f)); fseek(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 1;
    fclose(f);
    s_wrap = argc < 3;
    vm_base = (uint8_t*)VirtualAlloc(nullptr, 0x100010000ull, MEM_RESERVE, PAGE_READWRITE);
    AddVectoredExceptionHandler(1, touch);
    const uint64_t ph = be(&d[0x20], 8);
    for (uint64_t i = 0, n = be(&d[0x38], 2); i < n; i++) {
        const uint8_t* p = &d[ph + i * be(&d[0x36], 2)];
        const uint64_t off = be(p + 8, 8), va = be(p + 16, 8), sz = be(p + 32, 8);
        if (be(p, 4) == 1 && va + sz <= 0x02000000) memcpy(vm_base + va, &d[off], sz);
    }
    const int rel = gt5_find_release();
    for (const Place& p : kPlaces) if (p.rel == rel) P = &p;
    if (!P) return 1;
    printf("%s, %s the set-up's wrap\n", gt5_find_release_name(), s_wrap ? "with" : "without");

    const Row z06 = engine(411), x2011 = engine(1504), race = engine(700, 24, false);
    Row last0 = engine(411), half = engine(411), odd = engine(300, 12);
    put16(&last0[34 + 30], 0); half[114] = 50;
    for (int i = 12; i < 24; i++) put16(&odd[34 + 2 * i], 65535);                    // "no value" past its 12 points
    s_cars = {{"z06", z06}, {"stock", z06}, {"some", z06}, {"step", x2011}, {"swap", z06}, {"x2011", x2011}, {"both", z06}, {"turned", z06}, {"point", z06}, {"much", z06},
              {"race", race}, {"last0", last0}, {"half", half}, {"twin", z06}, {"odd", odd}, {"weak", z06}, {"torque", z06}};
    const auto dir = std::filesystem::temp_directory_path() / ("gt5 carpower " + std::to_string(GetCurrentProcessId()));
    const auto home = std::filesystem::current_path();
    std::filesystem::create_directories(dir / "mods" / "car-stats");
    std::filesystem::current_path(dir);
    if (FILE* m = fopen("mods/car-stats/mod.json", "wb")) {
        fputs("{\"name\": \"car-stats\", \"default\": true, \"cars\": {\n"
              "\"z06\": {\"power\": 20000}, \"some\": {\"power\": 600}, \"step\": {\"power\": 14000}, \"swap\": {\"power\": 20000, \"engine\": \"x2011\"},\n"
              "\"both\": {\"power\": 20000, \"torque\": \"x0.5\"}, \"turned\": {\"torque\": 3000, \"power\": \"x2\"}, \"point\": {\"power\": 20000, \"ENGINE+44:u16\": 90000},\n"
              "\"much\": {\"power\": 100000}, \"race\": {\"power\": 30000}, \"last0\": {\"power\": 20000}, \"half\": {\"power\": 20000}, \"twin\": {\"power\": 30000},\n"
              "\"odd\": {\"power\": 20000}, \"weak\": {\"power\": 20000, \"torque\": 40}, \"torque\": {\"torque\": 2000}}}\n", m);
        fclose(m);
    }
    const std::vector<uint8_t> tab = engines();
    memcpy(vm_base + DATA, tab.data(), tab.size()); wr(TABLE + 4, DATA);
    gt5_ppu_hook_note("specdb_row_id", 1, 1); gt5_ppu_hook_note("specdb_row_index", 1, 1);
    if (s_wrap) gt5_ppu_hook_note("engine_setup", P->setup, 1);
    fflush(stdout);
    s_loaded();

    const Got1 stock = run(given("stock")), fast = run(x2011);
    printf("  stock: %.2f PS, %.2f kgfm\n", stock.ps, stock.torque);
    check("a stock car: its row as it was, 411 PS from the game's code", stock.row == z06 && near_(stock.ps, 411, 0.01) && near_(fast.ps, 1504, 0.01));
    Row full = z06;
    for (int i = 0; i < 24; i++) put16(&full[34 + 2 * i], 65535);
    const Got1 none = run(full);
    printf("  every point at 65535, as before: %.2f PS\n", none.ps);
    check("the fault: every point at 65535 is no power at all in the game's code", none.ps < 1);
    Row some = z06;
    const double k = 600.0 / 411;
    for (int i = 0; i < 24; i++) put16(&some[34 + 2 * i], (int)floor(((z06[34 + 2 * i] << 8) + z06[35 + 2 * i]) * k + 0.5));
    put16(&some[28], 600); put16(&some[30], (int)floor(((z06[30] << 8) + z06[31]) * k + 0.5));
    check("600 PS: the row byte for byte what it always was", given("some") == some && near_(run(given("some")).ps, stock.ps * k));

    const Got1 big = run(given("z06"));
    int top = 0;
    for (int i = 0; i < 24; i++) top = std::max(top, (big.row[34 + 2 * i] << 8) + big.row[35 + 2 * i]);
    printf("  20,000 PS asked: %.1f PS, %.1f kgfm; the row's strongest point %d; its curve off the car's own by %.6f\n", big.ps, big.torque, top, shape(big, stock));
    check("no point of a curve is ever 65535, and it keeps its shape", top <= 65534 && top > 65000 && shape(big, stock) < 0.0001);
    if (!s_wrap) {
        check("without the wrap: the most the 16 bits hold, not nothing", near_(big.torque, 655.34, 0.0001) && big.ps > 4000);
        const Got1 weak = run(given("weak"));
        check("a second change after it still counts from there", near_(weak.torque, stock.torque * 40 / (((z06[30] << 8) + z06[31]) / 100.0), 0.002));
    } else {
        const double to = stock.ps / 411;                                            // the game's figure for this curve, for each PS of the row
        const auto ps = [&](const char* name, double want, int ratio = 0) {
            const Got1 g = run(given(name), ratio);
            const bool good = near_(g.ps, want * to, 0.002);
            char b[160]; snprintf(b, sizeof b, "%s: %.0f PS wanted, %.0f from the game's code, %.0f kgfm", name, want, g.ps, g.torque);
            check(b, good);
            return g;
        };
        ps("z06", 20000); ps("step", 14000); ps("swap", 20000); ps("twin", 30000); ps("race", 30000); ps("odd", 20000);
        ps("both", 10000); ps("weak", 411 * 40 / (((z06[30] << 8) + z06[31]) / 100.0)); ps("torque", 411 * 2000 / (((z06[30] << 8) + z06[31]) / 100.0));
        ps("turned", 2 * 411 * 3000 / (((z06[30] << 8) + z06[31]) / 100.0));
        ps("last0", 20000 * run(last0).ps / stock.ps);                               // the game fills its empty last point: a little more than its figure
        ps("half", 10000); ps("z06", 16000, 800);
        ps("much", 65535);
        const Got1 pt = run(given("point"));
        printf("  one point set to 900 kgfm after 20,000 PS: %.2f\n", pt.point[5] / stock.point[5] * ((z06[44] << 8) + z06[45]) / 100.0);
        check("a point set by its number after the power counts as kgfm x 100 too", near_(pt.point[5] / stock.point[5] * ((z06[44] << 8) + z06[45]), 90000));
        const Got1 limited = run(z06, 800), both = run(given("z06"), 800);
        printf("  the ratio the engine keeps: stock %g, 20,000 PS %g; at 80 %% %g and %g\n", stock.ratio, big.ratio, limited.ratio, both.ratio);
        check("the ratio the later releases keep in the engine is the car's own", stock.ratio == big.ratio && limited.ratio == both.ratio);
    }
    check("the interpreter ran through", !ppc_stop);
    std::filesystem::current_path(home);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad != 0;
}
#else
#include <stdio.h>
int main() { printf("car stats work in the Windows build only: nothing to test here\n"); return 0; }
#endif
