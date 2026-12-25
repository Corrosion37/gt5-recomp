// test_menuclock.cpp - The menus' own clock (gt5_menuclock.cpp) without the game:
//   - the arithmetic by itself (gt5_menuclock.h);
//   - with an executable given: the search (every place against the address it has in the disassembly), then the game's OWN
//     functions, run from the executable by a small interpreter below, through the real wrappers: the showroom's and paint
//     room's step, held buttons, garage cards, chasing actors, the loading bar, the text cursor, the easings. Each at
//     60 pictures a second against the same without the wrappers (it must be the same to the last bit), and at 15 to
//     1000 a second against where things are at 60 at the same time. What they call beyond their own sums (drawing,
//     objects, physics) is a stand-in that notes the call;
//   - a film: its own step with a queue of decoded pictures, a decoder that writes the next one as soon as a place is given
//     back, and a graphics card that reads a picture's texture until the end of the next picture;
//   - again with a number a mod has changed: that menus then stay at 60, and nothing else changes;
//   - 2.11 and 2.17 all of this again as made-up copies of another region: the numbers elsewhere, the instructions that load
//     them changed to match.
// Build (from GT5/linux, ps3recomp beside GT5): clang++ -std=c++20 -O2 -pthread -I../src -I../../ps3recomp/runtime/ppu
//   -I../../ps3recomp/include test_menuclock.cpp ../src/gt5_menuclock.cpp ../src/gt5_find.cpp -o test_menuclock
// Run: test_menuclock [<EBOOT.elf>], once for each release. Exit 0 = everything right.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "gt5_find.h"
#include "gt5_menuclock.h"
#include "ppu_context.h"

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
enum { MC_BEGIN, MC_END, MC_LISTS, MC_SCENE, MC_PAINT, MC_FILM, MC_CARD, MC_CHASE, MC_CAR_READ, MC_CAR_STEP, MC_TEXT, MC_CALLS };
enum { MC_NUMBERS = 20 };
struct gt5_menuclock_places {
    uint32_t opd[MC_CALLS], number[MC_NUMBERS], refreshes, lists, scene, pad, chase_eased, chase_part, blink, film_streams, film_queue;
};

static const double P = 16683.0;
static int s_bad, s_checks;
#define CHECK(ok, ...) do { s_checks++; if (!(ok) && ++s_bad <= 25) { printf("  WRONG (line %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// ---- the runtime and the rest of GT5\src, by hand -------------------------------------------------------------------

static std::map<uint32_t, void (*)(ppu_context*)> s_reg;
static std::vector<void (*)(void)> s_loaded_fns;
static uint32_t s_app_ea;
static int s_fast_beat, s_high, s_screens, s_may = -1, s_on = 1;
static double s_start, s_before, s_now = 1e6;

extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
volatile unsigned g_gt5_settings_gen = 1;
double gt5_setting_float(const char* key, double d) { return strcmp(key, "GT5_MENU_CLOCK") ? d : (double)s_on; }
void ps3_on_loaded(void (*fn)(void)) { s_loaded_fns.push_back(fn); }
void ppu_register_function(uint64_t a, void (*fn)(ppu_context*)) { s_reg[(uint32_t)a] = fn; }
unsigned long long cellGcm_clock_us(void) { return (unsigned long long)s_now; }
unsigned cellGcm_refresh_us(void) { return 16683; }
int cellGcm_fast_beat_on(void) { return s_fast_beat; }
uint32_t gt5_framerate_app(void) { return s_app_ea; }
int gt5_highfps_picture(double* a, double* b) { if (!s_high || s_before <= 0) return 0; *a = s_start; *b = s_before; return 1; }
void gt5_highfps_menu_begin(void) {}
void gt5_highfps_menu_end(int may) { s_may = may; }
void gt5_highfps_screen(void) { s_screens++; }
int gt5_menuclock_find(gt5_menuclock_places* out, const char** missing);
int gt5_menuclock_ready(const char** why);
}

static const uint32_t MEM = 0x02400000;
static uint32_t rd(uint32_t ea) { const unsigned char* p = vm_base + ea; return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void wr(uint32_t ea, uint32_t v) { for (int i = 0; i < 4; i++) vm_base[ea + i] = (unsigned char)(v >> (24 - 8 * i)); }
static float rf(uint32_t ea) { const uint32_t u = rd(ea); float f; memcpy(&f, &u, 4); return f; }
static void wf(uint32_t ea, double d) { const float f = (float)d; uint32_t u; memcpy(&u, &f, 4); wr(ea, u); }

// ---- the arithmetic -------------------------------------------------------------------------------------------------

static void arithmetic()
{
    using namespace gt5mc;
    {
        Clock c;
        uint64_t n = 1000;
        CHECK(c.slow(n).beats == 1, "the first picture");
        for (int i = 0; i < 100; i++) { const Picture p = c.slow(++n); CHECK(p.beats == 1 && p.time == 1.0 && !p.fast, "60 a second"); }
        CHECK(c.slow(n += 2).beats == 2 && c.slow(n += 3).time == 3.0, "30 and 20 a second");
        CHECK(c.slow(n += 60).beats == kMostBeats, "a load between two pictures");
        CHECK(c.slow(n).beats == 1, "no refresh between two pictures: the game's own step");
        CHECK(c.slow(5).beats == 1, "the count starts over");
        n = 5;
        CHECK(c.as_it_is(n += 9).beats == 1 && c.slow(n += 1).beats == 1, "a load's faster beats leave nothing behind");
        for (const double fps : {62.94, 72.0, 90.0, 100.0, 120.0, 144.0, 165.0, 240.0, 360.0, 1000.0}) {
            Clock d;
            long whole = 0;
            double time = 0;
            int most = 0;
            for (int i = 1; i <= 20000; i++) {
                const Picture p = d.fast(0, 1e6 / fps / P);
                whole += p.beats;
                time += p.time;
                most = std::max(most, p.beats);
                CHECK(fabs((double)whole - time) < 1.0, "%.0f a second: %ld whole beats of %.2f", fps, whole, time);
            }
            CHECK(most == 1, "%.0f a second: %d beats in one picture", fps, most);
        }
        CHECK(c.fast(0, 0.0).time > 0 && c.fast(0, NAN).time > 0 && c.fast(0, 1e9).beats <= kMostBeats + 1, "nonsense");
    }
    Picture p;
    bool at60 = false;
    for (const Kind k : {EASE, STEP, PER, MOVE, LEAST}) {
        const double v = k == PER ? 60.0 : k == EASE ? 0.3 : 1 / 60.0;
        CHECK(fabs(number(k, v, p, &at60) - v) < 1e-12 && at60, "kind %d at 60", k);
    }
    CHECK(number(MOST, 1 / 30.0, p, &at60) == 0.05 && !at60, "the paint room's longest step");
    p.fast = true; p.time = 0.5; p.beats = 0;
    CHECK(fabs(1 - pow(1 - number(EASE, 0.3, p), 2) - 0.3) < 1e-12, "two half easings are one");
    CHECK(fabs(number(STEP, 0.1, p) - 0.05) < 1e-12 && fabs(number(PER, 60, p) - 120) < 1e-12 && fabs(number(MOVE, 0.016, p) - 0.008) < 1e-12 && moves(p) == 1, "half a beat");
    p.fast = false; p.time = p.beats = 3;
    CHECK(moves(p) == 3 && fabs(number(MOVE, 0.016, p) - 0.016) < 1e-12, "three springs' steps, none longer");
}

// The made-up menu's objects.
static const uint32_t APP = 0x02040000, DISPLAY = 0x02041000, MENU = 0x02042000, CTX = 0x02043000, FACE = 0x02044000, SCENE = 0x02050000,
                      PFACE = 0x02060000, PSCENE = 0x02061000, CARD = 0x02062000, CHASE = 0x02063000, BAR = 0x02065000,
                      PROGRESS = 0x02066000, TEXT = 0x02068000, RENDER = 0x0206C000, PADS = 0x0206D000, CARS = 0x0206E000,
                      EASES = 0x02070000, STACK = 0x020F0000, FIRST = 0x02030000, LAST = 0x02078000;

// ---- the game's functions, from the executable --------------------------------------------------------------------------
// A plain interpreter for what these functions use. A call goes on inside when it is a small sum of its own (no call through
// a pointer, nothing that calls on, 3 deep) or in s_inside; else it is a stand-in: s_call sees it, r3 and f1 come from s_r3, s_f1.

static uint32_t s_code_lo, s_code_hi;
static std::map<uint32_t, bool> s_inside;
static std::function<bool(uint32_t, ppu_context*)> s_call;     // true: it has set the results itself
static uint64_t s_r3 = 1;
static double s_f1;

static bool plain(uint32_t f, int deep)
{
    const auto it = s_inside.find(f);
    if (it != s_inside.end()) return it->second;
    bool ok = false;
    for (uint32_t a = f, n = 0; n < 130; a += 4, n++) {
        const uint32_t w = rd(a), op = w >> 26;
        if (w == 0x4E800421) break;                              // a call through a pointer
        if (op == 4 || (op == 31 && ((w >> 1 & 0x3FF) == 103 || (w >> 1 & 0x3FF) == 231))) break;   // vectors: drawing
        if (op == 18) {
            int32_t d = (int32_t)(w & 0x03FFFFFC);
            if (d & 0x02000000) d -= 0x04000000;
            const uint32_t t = a + (uint32_t)d;
            if (t < s_code_lo || t >= s_code_hi) break;
            if (w & 1) { if (deep >= 3 || !plain(t, deep + 1)) break; }
            else if (t < f || t > a + 0x200) { ok = deep < 3 && plain(t, deep + 1); break; }   // hands on to another
        }
        if (w == 0x4E800020) { ok = true; break; }
    }
    return s_inside[f] = ok;
}

static uint64_t rot(uint64_t v, unsigned n) { n &= 63; return n ? v << n | v >> (64 - n) : v; }
static uint64_t mask64(unsigned b, unsigned e)
{
    const uint64_t x = ~0ull >> b, y = ~0ull << (63 - e);
    return b <= e ? x & y : x | y;
}
static double dbl(uint64_t u) { double d; memcpy(&d, &u, 8); return d; }
static uint64_t raw(double d) { uint64_t u; memcpy(&u, &d, 8); return u; }

static void interpret(uint32_t pc, ppu_context* c)
{
    const uint64_t back = c->lr, END = 0xDEAD0000;
    const uint32_t first = pc;
    c->lr = END;
    uint64_t* const r = c->gpr;
    double* const f = c->fpr;
    static bool given_up = false;
    auto ea_ok = [](uint32_t ea) { return ea < MEM - 16; };
    auto set_cr = [&](unsigned bf, int v) { c->cr = (c->cr & ~(0xFu << (28 - 4 * bf))) | (uint32_t)(v < 0 ? 8 : v > 0 ? 4 : 2) << (28 - 4 * bf); };
    auto cr0 = [&](uint64_t v) { set_cr(0, (int64_t)v < 0 ? -1 : v != 0); };
    auto r64 = [&](uint32_t ea) { return (uint64_t)rd(ea) << 32 | rd(ea + 4); };
    auto w64 = [&](uint32_t ea, uint64_t v) { wr(ea, (uint32_t)(v >> 32)); wr(ea + 4, (uint32_t)v); };
    auto enter = [&](uint32_t t, bool pointer = false) -> uint32_t {                  // a call or a hand-over to t: in, or a stand-in for it
        if (t >= s_code_lo && t < s_code_hi && (uint32_t)r[3] != PADS && (uint32_t)r[3] != APP && plain(t, 0)) return t;
        if (!pointer) w64((uint32_t)r[1] + 0x28, r[2]);          // (a call into another part of the program keeps r2 there)
        if (!s_call || !s_call(t, c)) { r[3] = s_r3; f[1] = s_f1; }
        return (uint32_t)c->lr;
    };
    for (unsigned n = 0; pc != (uint32_t)END; n++) {
        if (n > 200000 || pc < s_code_lo || pc >= s_code_hi || given_up) {
            CHECK(given_up, "the interpreter got lost at %08X (from %08X)", pc, first);
            given_up = true;
            break;
        }
        const uint32_t w = rd(pc), op = w >> 26, t = w >> 21 & 31, a = w >> 16 & 31, b = w >> 11 & 31, x = w >> 1 & 0x3FF;
        const int64_t si = (int16_t)w;
        const uint32_t d = (uint32_t)((a ? r[a] : 0) + (uint64_t)si), ds = (uint32_t)((a ? r[a] : 0) + (uint64_t)(int64_t)(int16_t)(w & 0xFFFC));
        const uint32_t ix = (uint32_t)((a ? r[a] : 0) + r[b]);
        uint32_t next = pc + 4;
        bool ok = true;
        auto rc = [&](uint64_t v) { if (w & 1) cr0(v); };
        switch (op) {
        case 7: r[t] = (uint64_t)((int64_t)r[a] * si); break;
        case 8: r[t] = (uint64_t)si - r[a]; break;
        case 10: { const unsigned bf = w >> 23 & 7; const uint64_t u = w & 0xFFFF, v = w >> 21 & 1 ? r[a] : (uint32_t)r[a]; set_cr(bf, v < u ? -1 : v > u); break; }
        case 11: { const unsigned bf = w >> 23 & 7; const int64_t v = w >> 21 & 1 ? (int64_t)r[a] : (int32_t)r[a]; set_cr(bf, v < si ? -1 : v > si); break; }
        case 12: case 13: r[t] = r[a] + (uint64_t)si; if (op == 13) cr0(r[t]); break;
        case 14: r[t] = (a ? r[a] : 0) + (uint64_t)si; break;
        case 15: r[t] = (a ? r[a] : 0) + (uint64_t)(si * 65536); break;
        case 16: {
            const uint32_t bo = t, bi = a;
            if (!(bo & 4)) c->ctr--;
            const bool ctr_ok = (bo & 4) || ((c->ctr != 0) != !!(bo & 2)), cond = (bo & 16) || ((c->cr >> (31 - bi) & 1) == (bo >> 3 & 1));
            if (ctr_ok && cond) next = pc + (uint32_t)(int32_t)(int16_t)(w & 0xFFFC);
            if (w & 1) ok = false;
            break;
        }
        case 18: {
            int32_t o = (int32_t)(w & 0x03FFFFFC);
            if (o & 0x02000000) o -= 0x04000000;
            const uint32_t to = pc + (uint32_t)o;
            if (w & 1) { c->lr = pc + 4; next = enter(to); }
            else next = to > pc - 0x1000 && to < pc + 0x1000 ? to : enter(to);
            break;
        }
        case 19:
            if (x == 16 || x == 528) {
                const uint32_t bo = t, bi = a;
                const bool cond = (bo & 16) || ((c->cr >> (31 - bi) & 1) == (bo >> 3 & 1));
                if (!cond) break;
                if (x == 16) { next = (uint32_t)c->lr; break; }
                const uint32_t to = (uint32_t)c->ctr;
                if (w & 1) c->lr = pc + 4;
                next = enter(to, true);
            } else if (x == 150) {}
            else if (x == 449 || x == 193 || x == 289 || x == 257 || x == 33) {
                const uint32_t p = c->cr >> (31 - a) & 1, q = c->cr >> (31 - b) & 1;
                const uint32_t v = x == 449 ? p | q : x == 193 ? p ^ q : x == 289 ? !(p ^ q) : x == 257 ? p & q : !(p | q);
                c->cr = (c->cr & ~(1u << (31 - t))) | v << (31 - t);
            } else ok = false;
            break;
        case 20: case 21: {
            const unsigned sh = b, mb = w >> 6 & 31, me = w >> 1 & 31;
            const uint32_t v = (uint32_t)r[t], q = sh ? v << sh | v >> (32 - sh) : v;
            const uint64_t m = mask64(32 + mb, 32 + me), both = (uint64_t)q << 32 | q;
            r[a] = op == 21 ? both & m : (both & m) | (r[a] & ~m);
            rc((uint64_t)(int64_t)(int32_t)r[a]);
            break;
        }
        case 24: r[a] = r[t] | (w & 0xFFFF); break;
        case 25: r[a] = r[t] | (uint64_t)(w & 0xFFFF) << 16; break;
        case 26: r[a] = r[t] ^ (w & 0xFFFF); break;
        case 27: r[a] = r[t] ^ (uint64_t)(w & 0xFFFF) << 16; break;
        case 28: r[a] = r[t] & (w & 0xFFFF); cr0(r[a]); break;
        case 29: r[a] = r[t] & (uint64_t)(w & 0xFFFF) << 16; cr0(r[a]); break;
        case 30: {
            const unsigned sh = b | (w & 2) << 4, m6 = (w >> 6 & 31) | (w & 0x20), kind = w >> 2 & 7;
            const uint64_t q = rot(r[t], sh);
            if (kind == 0) r[a] = q & mask64(m6, 63);
            else if (kind == 1) r[a] = q & mask64(0, m6);
            else if (kind == 2) r[a] = q & mask64(m6, 63 - sh);
            else if (kind == 3) { const uint64_t m = mask64(m6, 63 - sh); r[a] = (q & m) | (r[a] & ~m); }
            else ok = false;
            rc(r[a]);
            break;
        }
        case 31:
            switch (x) {
            case 0: { const unsigned bf = w >> 23 & 7; const bool l = w >> 21 & 1; const int64_t p = l ? (int64_t)r[a] : (int32_t)r[a], q = l ? (int64_t)r[b] : (int32_t)r[b]; set_cr(bf, p < q ? -1 : p > q); break; }
            case 32: { const unsigned bf = w >> 23 & 7; const bool l = w >> 21 & 1; const uint64_t p = l ? r[a] : (uint32_t)r[a], q = l ? r[b] : (uint32_t)r[b]; set_cr(bf, p < q ? -1 : p > q); break; }
            case 266: r[t] = r[a] + r[b]; rc(r[t]); break;
            case 40: r[t] = r[b] - r[a]; rc((uint64_t)(int64_t)(int32_t)r[t]); break;
            case 104: r[t] = 0 - r[a]; rc(r[t]); break;
            case 235: r[t] = (uint64_t)((int64_t)(int32_t)r[a] * (int32_t)r[b]); rc(r[t]); break;
            case 233: r[t] = r[a] * r[b]; rc(r[t]); break;
            case 28: r[a] = r[t] & r[b]; rc((uint64_t)(int64_t)(int32_t)r[a]); break;
            case 60: r[a] = r[t] & ~r[b]; rc((uint64_t)(int64_t)(int32_t)r[a]); break;
            case 444: r[a] = r[t] | r[b]; rc((uint64_t)(int64_t)(int32_t)r[a]); break;
            case 412: r[a] = r[t] | ~r[b]; rc(r[a]); break;
            case 124: r[a] = ~(r[t] | r[b]); rc(r[a]); break;
            case 316: r[a] = r[t] ^ r[b]; rc((uint64_t)(int64_t)(int32_t)r[a]); break;
            case 24: { const unsigned s = r[b] & 63; r[a] = s > 31 ? 0 : (uint32_t)r[t] << s; rc(r[a]); break; }
            case 536: { const unsigned s = r[b] & 63; r[a] = s > 31 ? 0 : (uint32_t)r[t] >> s; rc(r[a]); break; }
            case 824: r[a] = (uint64_t)(int64_t)((int32_t)r[t] >> b); rc(r[a]); break;
            case 826: case 827: r[a] = (uint64_t)((int64_t)r[t] >> (b | (w & 2) << 4)); rc(r[a]); break;
            case 986: r[a] = (uint64_t)(int64_t)(int32_t)r[t]; rc(r[a]); break;
            case 922: r[a] = (uint64_t)(int64_t)(int16_t)r[t]; rc(r[a]); break;
            case 954: r[a] = (uint64_t)(int64_t)(int8_t)r[t]; rc(r[a]); break;
            case 339: r[t] = b == 0 ? (a == 8 ? c->lr : a == 9 ? c->ctr : 0) : 0; break;
            case 467: if (a == 8) c->lr = r[t]; else if (a == 9) c->ctr = r[t]; break;
            case 23: r[t] = rd(ix); break;
            case 87: r[t] = vm_base[ix]; break;
            case 21: r[t] = r64(ix); break;
            case 151: wr(ix, (uint32_t)r[t]); break;
            case 149: w64(ix, r[t]); break;
            case 535: f[t] = rf(ix); break;
            case 663: wf(ix, f[t]); break;
            case 20: r[t] = rd(ix); break;                          // lwarx, stwcx.: one thread
            case 150: wr(ix, (uint32_t)r[t]); set_cr(0, 0); break;
            case 598: break;                                        // sync
            case 19: r[t] = c->cr; break;                           // mfcr, mtcrf
            case 144: for (int i = 0; i < 8; i++) if (w >> (19 - i) & 1) c->cr = (c->cr & ~(0xFu << (28 - 4 * i))) | ((uint32_t)r[t] & 0xFu << (28 - 4 * i)); break;
            default: ok = false;
            }
            break;
        case 32: case 33: if (ea_ok(d)) r[t] = rd(d); if (op == 33) r[a] = d; break;
        case 34: if (ea_ok(d)) r[t] = vm_base[d]; break;
        case 36: case 37: if (ea_ok(d)) wr(d, (uint32_t)r[t]); if (op == 37) r[a] = d; break;
        case 38: if (ea_ok(d)) vm_base[d] = (unsigned char)r[t]; break;
        case 40: if (ea_ok(d)) r[t] = (uint64_t)(vm_base[d] << 8 | vm_base[d + 1]); break;
        case 44: if (ea_ok(d)) { vm_base[d] = (unsigned char)(r[t] >> 8); vm_base[d + 1] = (unsigned char)r[t]; } break;
        case 48: case 49: if (ea_ok(d)) f[t] = rf(d); if (op == 49) r[a] = d; break;
        case 50: if (ea_ok(d)) f[t] = dbl(r64(d)); break;
        case 52: case 53: if (ea_ok(d)) wf(d, f[t]); if (op == 53) r[a] = d; break;
        case 54: if (ea_ok(d)) w64(d, raw(f[t])); break;
        case 58: if (ea_ok(ds)) r[t] = (w & 3) == 2 ? (uint64_t)(int64_t)(int32_t)rd(ds) : r64(ds); if ((w & 3) == 1) r[a] = ds; break;
        case 62: if (ea_ok(ds)) w64(ds, r[t]); if (w & 1) r[a] = ds; break;
        case 59: case 63: {
            const unsigned m = w >> 6 & 31, xo = w >> 1 & 31;
            double v = 0;
            if (xo == 18) v = f[a] / f[b];
            else if (xo == 20) v = f[a] - f[b];
            else if (xo == 21) v = f[a] + f[b];
            else if (xo == 22) v = sqrt(f[b]);
            else if (xo == 25) v = f[a] * f[m];
            else if (xo == 28) v = f[a] * f[m] - f[b];
            else if (xo == 29) v = f[a] * f[m] + f[b];
            else if (xo == 30) v = -(f[a] * f[m] - f[b]);
            else if (xo == 31) v = -(f[a] * f[m] + f[b]);
            else if (op == 63 && xo == 23) v = f[a] >= 0.0 ? f[m] : f[b];
            else if (op == 63 && (x == 0 || x == 32)) { const unsigned bf = w >> 23 & 7; if (f[a] != f[a] || f[b] != f[b]) c->cr = (c->cr & ~(0xFu << (28 - 4 * bf))) | 1u << (28 - 4 * bf); else set_cr(bf, f[a] < f[b] ? -1 : f[a] > f[b]); break; }
            else if (op == 63 && x == 12) v = (float)f[b];
            else if (op == 63 && x == 72) v = f[b];
            else if (op == 63 && x == 40) v = -f[b];
            else if (op == 63 && x == 264) v = fabs(f[b]);
            else if (op == 63 && x == 136) v = -fabs(f[b]);
            else if (op == 63 && x == 846) v = (double)(int64_t)raw(f[b]);
            else if (op == 63 && (x == 815 || x == 814)) v = dbl((uint64_t)(int64_t)f[b]);
            else if (op == 63 && x == 15) v = dbl((uint64_t)(int64_t)(int32_t)f[b]);
            else { ok = false; break; }
            f[t] = op == 59 ? (double)(float)v : v;
            break;
        }
        default: ok = false;
        }
        if (!ok) { CHECK(given_up, "an instruction the interpreter doesn't know: %08X at %08X (from %08X)", w, pc, first); given_up = true; break; }
        pc = next;
    }
    c->lr = back;
}

// ---- the made-up menu ------------------------------------------------------------------------------------------------------

struct Rel {
    int id;
    const char* name;
    uint32_t code[MC_CALLS];
    uint32_t bar;                   // the loading bar's picture
    int layout;
    uint32_t shown;                 // a film's: the decoded picture for a time, which gives the earlier ones back
};
static const Rel kRel[] = {
    {GT5_REL_EU100, "Europe 1.00", {0x753CF8, 0x753D04, 0x6551A0, 0x35AB4, 0x3DBC4, 0x7402C8, 0x191C4, 0x6EB4EC, 0x31A7D0, 0x31B370, 0x734328}, 0x63791C, 0, 0x8D8E34},
    {GT5_REL_AS100, "Asia 1.00", {0x753CFC, 0x753D08, 0x6551A4, 0x35AB8, 0x3DBC8, 0x7402CC, 0x191C8, 0x6EB4F0, 0x31A7D4, 0x31B374, 0x73432C}, 0x637920, 0, 0x8D8E34},
    {GT5_REL_AS201, "Asia 2.01", {0x8066B4, 0x8066E4, 0x6F0C48, 0x36078, 0x3F88C, 0x7E5B58, 0x1888C, 0x78A5AC, 0x35EA80, 0x35F5C4, 0x7D8D98}, 0x6D3E38, 1, 0xA434E0},
    {GT5_REL_211, "2.11", {0x6A5860, 0x6A5890, 0x5A574C, 0x3160C, 0x39AB8, 0x684720, 0x17F00, 0x630894, 0x2A9048, 0x2A9AD0, 0x67829C}, 0x58B318, 2, 0x863ED4},
    {GT5_REL_217, "2.17", {0x6A7434, 0x6A7464, 0x5A7320, 0x31604, 0x39AB0, 0x6862F4, 0x17EF8, 0x632468, 0x2A91A8, 0x2A9C30, 0x679E70}, 0x58CEEC, 2, 0x866018},
};
// Fields, by layout.
struct Fields {
    uint32_t scene, pscene, card_x, card_part, card_damp, chase_to, chase_x, chase_eased, chase_pull, chase_damp, chase_part, bar_object, bar_value;
};
static const Fields kField[3] = {
    {0x2B0, 0x150, 0x80, 0xA4, 0xAC, 0x7C, 0x84, 0x9C, 0xA0, 0xA4, 0xA8, 0x2B0, 0x2B8},
    {0x21C, 0x118, 0x88, 0xAC, 0xB4, 0x84, 0x8C, 0xA4, 0xA8, 0xAC, 0xB0, 0x21C, 0x224},
    {0x224, 0x120, 0x88, 0xAC, 0xB4, 0x84, 0x8C, 0xA4, 0xA8, 0xAC, 0xB0, 0x224, 0x22C},
};
// The numbers' addresses, by release as in kRel.
static const uint32_t kPlace[5][16] = {
    {0x0183FA5C, 0x0183FCC0, 0x0183FCC4, 0x018630E8, 0x018737A0, 0x018737A4, 0x01868908, 0x0183F154,
     0x01866DC8, 0x01862238, 0x01863220, 0x0186321C, 0x01867734, 0x0186803C, 0x0186116C, 0x01861170},
    {0x0183FA58, 0x0183FCBC, 0x0183FCC0, 0x018630E0, 0x01873798, 0x0187379C, 0x01868900, 0x0183F150,
     0x01866DC0, 0x01862230, 0x01863218, 0x01863214, 0x0186772C, 0x01868034, 0x01861164, 0x01861168},
    {0x019D71CC, 0x019D7494, 0x019D7498, 0x019FCA84, 0x01A0E774, 0x01A0E778, 0x01A02864, 0x019D68A0,
     0x01A00AEC, 0x019FBA30, 0x019FCBBC, 0x019FCBB8, 0x01A015D8, 0x01A01F30, 0x019FA63C, 0x019FA640},
    {0x013E1CC0, 0x013E23D0, 0x013E23D4, 0x01469440, 0x0149CCB4, 0x0149CCB8, 0x01476980, 0x013E0488,
     0x01472AB8, 0x01466510, 0x01469788, 0x01469784, 0x014742D8, 0x01475638, 0x01463980, 0x01463984},
    {0x013E4130, 0x013E4840, 0x013E4844, 0x0146B8F0, 0x0149F194, 0x0149F198, 0x01478E30, 0x013E28F8,
     0x01474F68, 0x014689C0, 0x0146BC38, 0x0146BC34, 0x01476788, 0x01477AE8, 0x01465E30, 0x01465E34},
};
// The instructions that load them in 2.11 and 2.17: lis, lfs.
static const uint32_t kLoad[2][16][2] = {
    {{0x0314BC, 0x0314C0}, {0x039A60, 0x039A64}, {0x039A48, 0x039A54}, {0x58B42C, 0x58B434},
     {0x96E650, 0x96E654}, {0x96E668, 0x96E66C}, {0x678494, 0x6784A0}, {0x0181C8, 0x0181D4},
     {0x630A10, 0x630A1C}, {0x5519C4, 0x5519D4}, {0x58CC64, 0x58CC6C}, {0x58CC1C, 0x58CC24},
     {0x64670C, 0x646710}, {0x6641A4, 0x6641B0}, {0x51C1D8, 0x51C1E4}, {0x51C1EC, 0x51C200}},
    {{0x0314B4, 0x0314B8}, {0x039A58, 0x039A5C}, {0x039A40, 0x039A4C}, {0x58D000, 0x58D008},
     {0x970794, 0x970798}, {0x9707AC, 0x9707B0}, {0x67A068, 0x67A074}, {0x0181C0, 0x0181CC},
     {0x6325E4, 0x6325F0}, {0x553598, 0x5535A8}, {0x58E838, 0x58E840}, {0x58E7F0, 0x58E7F8},
     {0x6482E0, 0x6482E4}, {0x665D78, 0x665D84}, {0x51DDAC, 0x51DDB8}, {0x51DDC0, 0x51DDD4}},
};
static const Rel* s_rel;
static Fields s_f;
static gt5_menuclock_places s_p;
static uint32_t s_ease_fn, s_app_at, s_toc;           // a helper, the application object's global, the loading bar's r2
static int s_others;                               // stand-ins called

extern "C" gt5_func_entry function_table[MC_CALLS];
gt5_func_entry function_table[MC_CALLS];
extern "C" uint64_t function_table_count;
uint64_t function_table_count = MC_CALLS;

static int s_ran[MC_CALLS];
static std::string s_order;                        // of the car's two calls
template <int I> static void real(ppu_context* c) { s_ran[I]++; interpret(s_rel->code[I], c); }
template <int I> static void count(ppu_context* c)
{
    s_ran[I]++;
    if (I == MC_CAR_READ) { CHECK(c->gpr[3] == CARS && c->gpr[4] == 0, "a car's read: its arguments"); s_order += 'r'; }
    if (I == MC_CAR_STEP) { CHECK(c->gpr[3] == CARS && c->gpr[4] == 0 && fabs(c->fpr[1] - 1 / 60.0) < 1e-6, "a car's step: its arguments"); s_order += 's'; }
    for (int i = 0; i <= 12; i++) if (i != 1 && i != 2) c->gpr[i] = 0xBAD0 + i;     // a function doesn't keep these
    for (int i = 0; i <= 13; i++) c->fpr[i] = -1;
    c->gpr[2] = 0xBAD2;
}

static void call(uint32_t opd, uint32_t self, uint32_t second = 0, double f1 = 0)      // as the game calls a vtable's function
{
    ppu_context c = {};
    c.gpr[1] = STACK;
    c.gpr[2] = rd(opd + 4);
    c.gpr[3] = self;
    c.gpr[4] = second;
    c.fpr[1] = f1;
    const uint32_t code = rd(opd);
    if (code == opd) s_reg.at(opd)(&c);
    else for (const auto& e : function_table) if (e.addr == code) { e.func(&c); return; }
}
static double direct(uint32_t code, uint32_t toc, uint32_t self, uint32_t second = 0, double f1 = 0, double f2 = 0)     // a bl
{
    ppu_context c = {};
    c.gpr[1] = STACK;
    c.gpr[2] = toc;
    c.gpr[3] = self;
    c.gpr[4] = second;
    c.fpr[1] = f1;
    c.fpr[2] = f2;
    interpret(code, &c);
    return c.fpr[1];
}

// ---- a film --------------------------------------------------------------------------------------------------------------

static const uint32_t FILM = 0x02100000, QUEUE = 0x02110000, DECODED = 0x02110100, DECODED_SIZE = 0x18;
// Its fields: on, the clock of the beats and that of its pictures ({pictures, whole, part, step, of}).
struct FilmFields { uint32_t on, beats, pictures, streams, queue; };
static const FilmFields kFilm[3] = {{0x21C, 0x1F4, 0x208, 0x5E4, 0x6C0}, {0x1EC, 0x1C4, 0x1D8, 0x664, 0x740}, {0x1EC, 0x1C4, 0x1D8, 0x664, 0x740}};
static struct {
    unsigned picture;               // of the menu, from 1
    uint32_t next;                  // the decoder's next picture
    uint32_t holds[16];             // which one each texture holds
    unsigned drawn[16];             // the last picture of the menu that drew it, 0 = none
    int over, soonest;              // written while the card may still read it; how many pictures after it was drawn at the soonest
    int most;                       // of the decoded ones, those kept only for the card
} s_film;

// The decoder, as fast as it can: every free place gets the next picture at once.
static void decode()
{
    const uint32_t length = rd(QUEUE + 0x18);
    int kept = 0;
    for (uint32_t i = 0; i < rd(QUEUE + 0xC); i++) kept += rd(DECODED + (rd(QUEUE + 8) + i) % length * DECODED_SIZE + 0x14) > 1;
    s_film.most = std::max(s_film.most, kept);
    while (rd(QUEUE + 0xC) < length) {
        const uint32_t at = (rd(QUEUE + 8) + rd(QUEUE + 0xC)) % length, e = DECODED + at * DECODED_SIZE;
        if (s_film.drawn[at]) {
            const int later = (int)(s_film.picture - s_film.drawn[at]);
            s_film.soonest = std::min(s_film.soonest, later);
            s_film.over += later < 2;                       // the picture that drew it, or the one after: the card isn't done
        }
        s_film.drawn[at] = 0;
        s_film.holds[at] = s_film.next;
        wr(e, 0); wr(e + 4, at); wr(e + 8, 0); wr(e + 12, s_film.next * 3003); wr(e + 0x10, s_film.next++); wr(e + 0x14, 0);
        wr(QUEUE + 0xC, rd(QUEUE + 0xC) + 1);
    }
}
static void film_step(ppu_context* c)
{
    if ((uint32_t)c->gpr[3] != FILM) { count<MC_FILM>(c); return; }
    s_ran[MC_FILM]++;
    interpret(s_rel->code[MC_FILM], c);
    decode();
}

static uint32_t s_buttons, s_direction;             // what the pad has pressed; one of its directions
static double s_room[2];                            // seconds the two rooms were stepped by
static int s_room_n[2];

static bool stand_in(uint32_t, ppu_context* c)
{
    s_others++;
    const uint32_t self = (uint32_t)c->gpr[3];
    for (int i = 0; i < 2; i++)
        if (self == (i ? PSCENE + 0x30 : SCENE + 0x40)) {
            s_room[i] += c->fpr[1];
            s_room_n[i]++;
            call(s_p.opd[MC_CAR_READ], CARS, 0);     // 237594 in Europe 1.00: the car's two calls, whatever the time step is
            call(s_p.opd[MC_CAR_STEP], CARS, 0, 1.0f / 60);
        }
    if (self == PADS) { c->gpr[3] = s_buttons; c->fpr[1] = 0; return true; }
    if (self == APP) { c->gpr[3] = (uint64_t)rd(DISPLAY + 0x190 + 0x38) << 32 | rd(DISPLAY + 0x190 + 0x3C); return true; }   // microseconds since the last picture
    return false;
}

static const int kEasings[] = {5, 6, 9, 10, 12, 13, 14, 15};
struct Shot {
    double t;                                       // beats since the start
    double card, card_y, chase, chased, bar, smooth, held, fade, ease[MC_NUMBERS];
    int repeats, drawn;                             // buttons repeated so far; what the text field called: more with a cursor
    uint64_t mem;
};
struct Total { double lists = 0, time = 0; };

static uint64_t sum_of_memory()
{
    uint64_t h = 1469598103934665603ull;
    for (uint32_t a = FIRST; a < LAST; a += 8) { uint64_t v; memcpy(&v, vm_base + a, 8); h = (h ^ v) * 1099511628211ull; h ^= h >> 29; }
    return h;
}

static void reset_menu()
{
    memset(vm_base + FIRST, 0, MEM - FIRST);
    s_app_ea = APP;
    wr(s_app_at, APP);
    wr(APP + 0x9C, DISPLAY);
    wr(APP + 0x1C, 1);
    wr(FACE + s_f.scene, SCENE);
    wr(PFACE + s_f.pscene, PSCENE);
    wr(RENDER + 0x14, PADS);
    wf(CARD + s_f.card_x + 8, 100); wf(CARD + s_f.card_x + 12 + 8, 900);           // two springs: force, speed, place
    wf(CARD + s_f.card_part, 4); wf(CARD + s_f.card_damp, 1.5);
    for (int i = 0; i < 2; i++) {
        const uint32_t o = CHASE + 0x200 * i;                                       // one by a spring, one eased
        wf(o + s_f.chase_to, 500); wf(o + s_f.chase_to + 4, -300);
        wf(o + s_f.chase_pull, 40); wf(o + s_f.chase_damp, 8); wf(o + s_f.chase_part, 0.2);
        vm_base[o + s_f.chase_eased] = (unsigned char)i;
    }
    wr(BAR + s_f.bar_object, PROGRESS);
    wf(PROGRESS + 0x24, 0.08);                                                     // 8 % a second
    wr(BAR + 0x800 + s_f.bar_object, PROGRESS + 0x200);                            // another: 80 of 100 loaded
    wf(PROGRESS + 0x18, 100); wf(PROGRESS + 0x218, 100); wf(PROGRESS + 0x21C, 80);
    wr(DISPLAY + s_p.refreshes + 4, 1000);
    memset(s_ran, 0, sizeof s_ran);
    s_order.clear();
    s_room[0] = s_room[1] = 0;
    s_room_n[0] = s_room_n[1] = 0;
    s_buttons = 0;
    s_high = 0;
    s_before = 0;
    s_start = s_now;
    call(s_p.opd[MC_BEGIN], MENU);                                                  // a picture before the first, so that it has a length
    call(s_p.opd[MC_END], MENU);
}

// One picture that covers `us`, `refreshes` of them by the pacer's count.
static void picture(double us, unsigned refreshes, Total& t, Shot* out, const Shot* last)
{
    s_now += us;
    s_before = s_start;
    s_start = s_now;
    wr(DISPLAY + s_p.refreshes + 4, rd(DISPLAY + s_p.refreshes + 4) + refreshes);
    wr(DISPLAY + 0x190 + 0x38, 0);
    wr(DISPLAY + 0x190 + 0x3C, (uint32_t)(us + 0.5) + (s_high ? 700 : 0));          // what the game measured (above 60: late)
    call(s_p.opd[MC_BEGIN], MENU);
    wf(CTX + s_p.lists, rd(APP + 0x1C));                                          // MenuGameObject's slot 0x34
    call(s_p.opd[MC_LISTS], CTX);
    t.lists += rf(CTX + s_p.lists);
    s_r3 = 0;
    call(s_p.opd[MC_SCENE], FACE, RENDER);
    const uint32_t pad = SCENE + s_p.pad;
    out->repeats = (last ? last->repeats : 0) + (rd(pad + 0x48) != 0);
    out->held = (int32_t)(rd(pad + 0x58) + rd(pad + 0x5C) + rd(pad + 0x60) + rd(pad + 0x64));
    call(s_p.opd[MC_PAINT], PFACE, RENDER);
    call(s_p.opd[MC_FILM], 0x02069000);
    call(s_p.opd[MC_CARD], CARD, RENDER);
    call(s_p.opd[MC_CHASE], CHASE, RENDER);
    call(s_p.opd[MC_CHASE], CHASE + 0x200, RENDER);
    direct(s_rel->bar, s_toc, BAR, RENDER);
    direct(s_rel->bar, s_toc, BAR + 0x800, RENDER);
    s_r3 = 1;
    const int others = s_others;
    call(s_p.opd[MC_TEXT], TEXT, RENDER);
    out->drawn = s_others - others;
    s_r3 = 0;
    for (const int i : kEasings) {                                                // the helper these are all given to
        direct(s_ease_fn, 0, EASES + 0x20 * i, 0, 100.0, rf(s_p.number[i]));
        out->ease[i] = rf(EASES + 0x20 * i + 8);
    }
    wf(EASES, rf(EASES) + rf(s_p.number[11]));                                       // the option row's fade: + 0.1
    out->fade = rf(EASES);
    out->card = rf(CARD + s_f.card_x + 8);
    out->card_y = rf(CARD + s_f.card_x + 12 + 8);
    out->chase = rf(CHASE + s_f.chase_x + 8);
    out->chased = rf(CHASE + 0x200 + s_f.chase_x + 8);
    out->bar = rf(BAR + s_f.bar_value);
    out->smooth = rf(BAR + 0x800 + s_f.bar_value);
    call(s_p.opd[MC_END], MENU);
    t.time += us / P;
    out->t = t.time;
    out->mem = sum_of_memory();
}

// `beats` beats at a rate: with a shape the pacer's whole refreshes, picture by picture; else more than 60, evenly spaced.
static std::vector<Shot> play(double beats, double fps, const std::vector<int>& shape, Total& t)
{
    reset_menu();
    std::vector<Shot> s;
    s_high = shape.empty();
    unsigned rnd = 7;
    double sum = 0;
    unsigned counted = 0;
    s_buttons = s_direction;                                                       // held from the start
    for (int i = 0; t.time < beats - 1e-6; i++) {
        rnd = rnd * 1103515245u + 12345u;
        Shot q = {};
        if (s_high) {
            sum += 1e6 / fps / P;
            const unsigned c = (unsigned)sum;
            picture(1e6 / fps, c - counted, t, &q, s.empty() ? nullptr : &s.back());
            counted = c;
        } else {
            const int n = shape[i % shape.size()];
            const double off = (double)((rnd >> 16) % 400) - 15;                    // a thread's start is never quite even
            picture(n * P + off, (unsigned)n, t, &q, s.empty() ? nullptr : &s.back());
            t.time -= off / P;
            q.t = t.time;
        }
        s.push_back(q);
    }
    return s;
}

static double at(const std::vector<Shot>& s, double t, const std::function<double(const Shot&)>& get)   // between two pictures: a line
{
    if (t <= s[0].t) return get(s[0]);
    for (size_t i = 1; i < s.size(); i++)
        if (s[i].t >= t - 1e-9) {
            const double k = (t - s[i - 1].t) / (s[i].t - s[i - 1].t);
            return get(s[i - 1]) * (1 - k) + get(s[i]) * k;
        }
    return get(s.back());
}
// Beats until something is `part` of the way from `from` to `to`.
static double until(const std::vector<Shot>& s, double from, double to, double part, const std::function<double(const Shot&)>& get)
{
    double t0 = 0, v0 = 0;
    for (const Shot& q : s) {
        const double v = (get(q) - from) / (to - from);
        if (v >= part) return t0 + (q.t - t0) * (part - v0) / (v - v0);
        t0 = q.t;
        v0 = v;
    }
    return 1e9;
}

struct Speeds { double v[12]; };
static const char* const kSpeed[12] = {"lists", "showroom", "its car", "held button", "paint room", "films", "loading bar", "text cursor",
                                       "garage card", "chasing actor", "easings", "fade"};
static const double kBeats = 600;

// How fast each thing goes, 1 = as it should.
static Speeds speeds(const std::vector<Shot>& s, const Total& t)
{
    Speeds v;
    int lo = 1 << 30, cursor = 0, blinks = 0;
    for (const Shot& q : s) lo = std::min(lo, q.drawn);
    for (size_t i = 0; i < s.size(); i++) {
        const bool on = s[i].drawn > lo;
        cursor += on;
        blinks += on && (!i || s[i - 1].drawn == lo);
    }
    const double shown = (double)cursor / (double)s.size();
    CHECK(fabs(shown - 0.5) < 0.04, "the text cursor shows %.2f of the time", shown);
    double ease = 0;
    for (const int i : kEasings) {
        const double part = gt5mc::number(gt5mc::EASE, i == 5 || i == 9 || i == 15 ? 0.3 : i == 6 ? 0.2 : i == 13 ? 0.05 : i == 14 ? 0.1 : 0.4, gt5mc::Picture());
        ease += log(1 - 0.9) / log(1 - part) / until(s, 0, 100, 0.9, [&](const Shot& q) { return q.ease[i]; });
    }
    const double x[12] = {t.lists / t.time, s_room[0] * 1e6 / P / t.time, s_ran[MC_CAR_STEP] / 2.0 / t.time, s.back().repeats / t.time, s_room[1] * 1e6 / P / t.time,
                          s_ran[MC_FILM] / t.time, s.back().bar * 60 / 0.08 / t.time, blinks * 30.0 / t.time,
                          1 / until(s, 100, 960, 0.5, [](const Shot& q) { return q.card; }), 1 / until(s, 0, 500, 0.5, [](const Shot& q) { return q.chase; }),
                          ease / (double)std::size(kEasings), 10 / until(s, 0, 1, 1, [](const Shot& q) { return q.fade; })};
    memcpy(v.v, x, sizeof x);
    return v;
}

static void line(const char* what, Speeds v, const Speeds& one)
{
    printf("  %-22s", what);
    for (int i = 0; i < 12; i++) printf(" %7.2f", v.v[i] / one.v[i]);
    printf("\n");
}

// A film of film_den / film_num pictures a second in a menu whose own cover `shape` refreshes, or are drawn `fps` times a
// second (no shape). Returns the film's speed, 1 = right.
static double film(const char* what, double fps, const std::vector<int>& shape, uint32_t length, uint32_t film_num, uint32_t film_den, bool wrapped)
{
    reset_menu();
    const FilmFields& o = kFilm[s_rel->layout];
    s_film = {};
    s_film.soonest = 1 << 20;
    s_film.next = 1;
    vm_base[FILM + o.on] = 1;
    wr(FILM + o.streams, 1);
    wr(FILM + o.queue, QUEUE);
    wr(QUEUE + 0x10, DECODED); wr(QUEUE + 0x14, DECODED_SIZE); wr(QUEUE + 0x18, length);
    wr(FILM + o.beats + 12, 1001); wr(FILM + o.beats + 16, 60000);
    wr(FILM + o.pictures + 12, film_num); wr(FILM + o.pictures + 16, film_den);
    decode();
    s_high = shape.empty();
    double t = 0, sum = 0;
    unsigned counted = 0, wrong = 0, back = 0;
    uint32_t first = 0, last = 0;
    for (int i = 0; t < 600; i++) {
        unsigned n;
        double us;
        if (s_high) { us = 1e6 / fps; sum += us / P; n = (unsigned)sum - counted; counted += n; }
        else { n = (unsigned)shape[(size_t)i % shape.size()]; us = n * P; }
        s_now += us;
        s_before = s_start;
        s_start = s_now;
        wr(DISPLAY + s_p.refreshes + 4, rd(DISPLAY + s_p.refreshes + 4) + n);
        call(s_p.opd[MC_BEGIN], MENU);
        s_film.picture++;
        s_r3 = 0;
        call(s_p.opd[MC_FILM], FILM);
        t += us / P;
        const uint32_t texture = rd(FILM + 0xDC), shown = rd(FILM + 0xE8);
        if (shown) {                                       // drawn (7401C4 in Europe 1.00)
            if (!first) { first = shown; t = 0; }
            wrong += texture >= length || s_film.holds[texture] != shown;
            back += shown < last;
            last = shown;
            s_film.drawn[texture % 16] = s_film.picture;
        }
        call(s_p.opd[MC_END], MENU);
    }
    const double should = t * 1001 / 60000 * film_den / film_num, speed = (last - first) / should;
    CHECK(!s_film.over, "%s: %d of a film's pictures were written over while the card may still read them", what, s_film.over);
    CHECK(s_film.soonest >= 2 && s_film.soonest < 1 << 20, "%s: %d pictures later", what, s_film.soonest);
    CHECK(!wrong && !back, "%s: %u textures hold another picture, %u times back", what, wrong, back);
    if (wrapped) CHECK(fabs(speed - 1) < 0.01, "%s: the film's speed is %.3f", what, speed);
    return speed;
}

static void films(bool wrapped)
{
    struct Film { uint32_t num, den; };
    static const Film kFilms[] = {{1001, 30000}, {1001, 60000}, {1000, 25000}, {1001, 24000}};
    struct Shape { const char* what; double fps; std::vector<int> shape; };
    const std::vector<Shape> all = {{"60", 0, {1}}, {"30", 0, {2}}, {"20", 0, {3}}, {"15", 0, {4}}, {"40", 0, {1, 2}}, {"24", 0, {2, 3}},
                                    {"hitches", 0, {1, 1, 1, 4, 1, 3, 1, 1, 2}}, {"44 of 120", 44, {}}, {"72", 72, {}}, {"120", 119.88, {}}, {"144", 144, {}},
                                    {"240", 240, {}}, {"1000", 1000, {}}};
    printf("  films of 24, 25, 30 and 60 a second%s: their speed; how many pictures after it was drawn a place is written again, at the soonest;\n"
           "  how many decoded ones wait for the card, at most (of 9 or 11); how many were written over while it may still read them\n",
           wrapped ? "" : ", the game alone");
    for (const Shape& s : all) {
        double lo = 9, hi = 0;
        int soonest = 1 << 20, most = 0, over = 0;
        for (const Film& f : kFilms)
            for (const uint32_t length : {11u, 9u}) {
                const double v = film(s.what, s.fps, s.shape, length, f.num, f.den, wrapped);
                lo = std::min(lo, v);
                hi = std::max(hi, v);
                soonest = std::min(soonest, s_film.soonest);
                most = std::max(most, s_film.most);
                over += s_film.over;
            }
        printf("  film, %-10s speed %.3f to %.3f, soonest %d, waiting %d, written over %d\n", s.what, lo, hi, soonest, most, over);
        if (!wrapped) return;                              // at 60: what the game does by itself
    }
}

// Another region's copy of 2.11 or 2.17: each number `by` further on, or each by another distance (0), its two instructions to
// match, and something else in the old place.
static uint32_t further(int i, uint32_t by) { return by ? by : 0x60 + 0x1234 * (uint32_t)i; }
static void another_region(uint32_t by)
{
    const int k = (int)(s_rel - kRel);
    uint32_t is[16];
    for (int i = 0; i < 16; i++) { is[i] = rd(kPlace[k][i]); wr(kPlace[k][i], 0x7FC00000); }
    for (int i = 0; i < 16; i++) {
        const uint32_t to = kPlace[k][i] + further(i, by), *load = kLoad[k - 3][i];
        wr(to, is[i]);
        wr(load[0], (rd(load[0]) & 0xFFFF0000) | (to + 0x8000) >> 16);
        wr(load[1], (rd(load[1]) & 0xFFFF0000) | (to & 0xFFFF));
    }
}

static void executable(const char* path, const std::string& mode, bool region, uint32_t by)
{
    std::vector<unsigned char> d;
    FILE* f = fopen(path, "rb");
    if (!f) { CHECK(false, "%s: can't open", path); return; }
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    CHECK(fread(d.data(), 1, d.size(), f) == d.size(), "reading %s", path);
    fclose(f);
    auto be = [](const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; };
    const uint32_t ph = be(&d[0x24]);
    for (int i = 0; i < d[0x39]; i++) {
        const unsigned char* p = &d[ph + 0x38 * i];
        const uint32_t off = be(p + 12), va = be(p + 20), fs = be(p + 36);
        if (be(p) == 1 && fs && va + fs <= FIRST) memcpy(vm_base + va, &d[off], fs);
    }
    for (const Rel& r : kRel) if (r.id == gt5_find_release()) s_rel = &r;
    if (region && s_rel) another_region(by);
    const char* missing = nullptr;
    const int ok = gt5_menuclock_find(&s_p, &missing);
    CHECK(ok, "%s", missing ? missing : "?");
    if (!ok || !s_rel) { CHECK(s_rel, "%s: which release is it?", path); return; }
    printf("%s (%s%s)\n", path, s_rel->name, !region ? "" : by ? ", the numbers a little further on" : ", each number elsewhere");
    s_f = kField[s_rel->layout];
    for (int i = 0; i < MC_CALLS; i++)
        CHECK(rd(s_p.opd[i]) == s_rel->code[i], "place %d is %08X, not %08X", i, rd(s_p.opd[i]), s_rel->code[i]);
    int numbers = 0;
    uint32_t was[MC_NUMBERS];
    for (int i = 0; i < MC_NUMBERS; i++) { numbers += s_p.number[i] != 0; was[i] = rd(s_p.number[i]); }
    CHECK(numbers == 16, "%d of 16 numbers", numbers);
    for (int i = 0; i < 16; i++) {
        const uint32_t to = kPlace[s_rel - kRel][i] + (region ? further(i, by) : 0);
        CHECK(s_p.number[i] == to, "number %d is at %08X, not %08X", i, s_p.number[i], to);
    }
    const gt5_find_segs* seg = gt5_find_segments();
    if (mode.empty()) {        // what a mod can do: a descriptor that another class uses too, or another number
        uint32_t spare = seg->data_hi - 4;
        while (rd(spare) || rd(spare - 4)) spare -= 4;
        gt5_menuclock_places q;
        for (int i = 0; i < MC_CALLS; i++) {
            wr(spare, s_p.opd[i]);
            missing = nullptr;
            CHECK(!gt5_menuclock_find(&q, &missing) && missing && *missing && !q.opd[i], "place %d is another class's too", i);
        }
        wr(spare, 0);
        for (int i = 0; i < 16; i++) {
            wr(s_p.number[i], was[i] + 1);
            missing = nullptr;
            CHECK(gt5_menuclock_find(&q, &missing) && !missing && !q.number[i], "number %d is another", i);
            for (int k = 0; k < 16; k++) CHECK(k == i || q.number[k] == s_p.number[k], "number %d with another %d", k, i);
            wr(s_p.number[i], was[i]);
        }
        // A load that isn't the expected one, or leads to another number, to none, out of the program: that number isn't used.
        if (s_rel->layout == 2) for (int i = 0; i < 16; i++) {
            const uint32_t* load = kLoad[s_rel - kRel - 3][i];
            const uint32_t lis = rd(load[0]), lfs = rd(load[1]);
            const uint32_t other[][2] = {{0x60000000, lfs}, {lis, 0x60000000}, {lis ^ 1u << 21, lfs}, {lis | 3u << 16, lfs}, {lis, lfs ^ 1u << 16},
                                         {lis, lfs | 2u << 26}, {lis, lfs ^ 0x100}, {lis, lfs | 1}, {lis | 0x4000, lfs}, {(lis & 0xFFFF0000), lfs}};
            for (const auto& w : other) {
                wr(load[0], w[0]);
                wr(load[1], w[1]);
                missing = nullptr;
                CHECK(gt5_menuclock_find(&q, &missing) && !missing && !q.number[i], "number %d by %08X %08X", i, w[0], w[1]);
                for (int k = 0; k < 16; k++) CHECK(k == i || q.number[k] == s_p.number[k], "number %d with another load of %d", k, i);
            }
            wr(load[0], lis);
            wr(load[1], lfs);
        }
    }
    s_code_lo = seg->code_lo;
    s_code_hi = seg->code_hi;

    static void (*const run[MC_CALLS])(ppu_context*) = {count<0>, count<1>, count<2>, real<3>, real<4>, film_step, real<6>, real<7>, count<8>, count<9>, real<10>};
    s_inside[s_rel->shown] = true;
    for (int i = 0; i < MC_CALLS; i++) { function_table[i].addr = s_rel->code[i]; function_table[i].func = run[i]; }
    s_call = stand_in;
    auto target = [](uint32_t a) { return a + (uint32_t)((int32_t)((rd(a) & 0x03FFFFFC) << 6) >> 6); };
    // The showroom's step (its slot hands on to it), in it the function that looks at the sticks and buttons, and where the
    // application object is.
    uint32_t step = 0;
    for (uint32_t a = s_rel->code[MC_SCENE]; !step && a < s_rel->code[MC_SCENE] + 0x40; a += 4)
        if (rd(a) >> 26 == 18 && !(rd(a) & 3)) step = target(a);
    bool pads = false;
    for (uint32_t b = step; step && b < step + 0x200; b += 4) {
        const uint32_t w = rd(b);
        if (w >> 26 == 18 && (w & 3) == 1)
            for (uint32_t g = target(b), i = 0; g >= s_code_lo && g + 32 < s_code_hi && i < 8 && !pads; i++)
                if ((rd(g + 4 * i) & 0xFC1FFFFF) == (0x38030000 | s_p.pad)) { s_inside[g] = true; pads = true; }
        if (!s_app_at && (w & 0xFFE00000) == 0x81200000 && (w >> 16 & 31) == 2)
            s_app_at = rd(gt5_find_opd_toc(s_p.opd[MC_SCENE]) + (uint32_t)(int32_t)(int16_t)w);
        if (!s_app_at && (w & 0xFFFF0000) == 0x80690000) s_app_at = (rd(step) << 16) + (uint32_t)(int32_t)(int16_t)w;
    }
    CHECK(pads, "the showroom's sticks and buttons");
    CHECK(s_app_at >= seg->data_lo && s_app_at < FIRST, "the application object: %08X", s_app_at);
    // Is that the text field's count: + 1 and back into the object? What it asks before it looks at the count is whether
    // there is a cursor at all: yes.
    bool counted = false, asks = false;
    for (uint32_t a = s_rel->code[MC_TEXT]; a < s_rel->code[MC_TEXT] + 0x5A0; a += 4) {
        const uint32_t w = rd(a), t = w >> 21 & 31;
        if (!asks && w >> 26 == 32 && (w & 0xFFFF) == s_p.blink)
            for (uint32_t b = a - 4; b > a - 24; b -= 4) if (rd(b) >> 26 == 18 && (rd(b) & 1)) { s_inside[target(b)] = false; asks = true; break; }
        if (w >> 26 != 14 || (w & 0xFFFF) != 1 || (w >> 16 & 31) != t) continue;
        for (uint32_t b = a + 4; b < a + 0x30; b += 4) counted |= rd(b) >> 26 == 36 && (rd(b) >> 21 & 31) == t && (rd(b) & 0xFFFF) == s_p.blink;
    }
    CHECK(counted && asks, "the text cursor's count");
    // The helper of all the easings: place += part * (goal - place).
    static const uint32_t kEase[] = {0xFC000890, 0xF821FF71, 0xFC601090, 0xFBA10078, 0x7C7D1B78, 0x7C0802A6, 0xF80100A0, 0xC0230008, 0xFC400090};
    static const uint32_t kAll[] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    uint32_t two[2];
    CHECK(gt5_find_pattern_all(kEase, kAll, 9, two, 2) == 1, "the helper of the easings");
    s_ease_fn = two[0];
    const uint32_t bar = gt5_find_word(s_rel->bar, seg->data_lo, seg->data_hi);
    s_toc = bar ? gt5_find_opd_toc(bar) : 0;
    CHECK(s_toc, "the loading bar's function");
    if (s_bad) return;

    // Which bit is a direction: one that the showroom counts and repeats.
    for (uint32_t b = 1; b && !s_direction; b <<= 1) {
        reset_menu();
        s_buttons = b;
        Total t;
        Shot q;
        for (int i = 0; i < 40; i++) { picture(P, 1, t, &q, nullptr); if (q.held && q.repeats) s_direction = b; }
    }
    CHECK(s_direction, "a direction for the showroom");
    const char* why = nullptr;
    if (mode == "number") {                            // a mod's own loading bar: it is left alone, the menus stay at 60
        const uint32_t bar = s_p.number[5], mods = 0x3E800000;
        wr(bar, mods);
        for (auto fn : s_loaded_fns) fn();
        CHECK(gt5_menuclock_ready(&why) == 1 && why && strstr(why, "loading bar"), "it says why: %s", why ? why : "-");
        for (const std::vector<int>& shape : {std::vector<int>{1}, std::vector<int>{2}, std::vector<int>{}}) {
            Total t;
            s_may = 1;
            s_screens = 0;
            const std::vector<Shot> s = play(120, 119.88, shape, t);
            CHECK(!s_may && s_screens == (int)s.size() * 3, "the menus may go above 60 (%d of %zu)", s_screens, s.size() * 3);
            CHECK(rd(bar) == mods, "the mod's number");
            CHECK(fabs(t.lists / t.time - 1) < 0.01 && fabs(s_ran[MC_FILM] / t.time - 1) < 0.01 && fabs(s_ran[MC_CAR_STEP] / 2.0 / t.time - 1) < 0.01,
                  "the rest goes by time: lists %.2f, films %.2f, the car %.2f", t.lists / t.time, s_ran[MC_FILM] / t.time, s_ran[MC_CAR_STEP] / 2.0 / t.time);
        }
        return;
    }
    if (mode == "place") {                             // the text field's descriptor is another class's too: nothing goes in
        uint32_t spare = seg->data_hi - 4;
        while (rd(spare) || rd(spare - 4)) spare -= 4;
        wr(spare, s_p.opd[MC_TEXT]);
        for (auto fn : s_loaded_fns) fn();
        CHECK(gt5_menuclock_ready(&why) == 0 && why && strstr(why, "text cursor") && s_reg.empty(), "it says why: %s", why ? why : "-");
        for (int i = 0; i < MC_CALLS; i++) CHECK(rd(s_p.opd[i]) == s_rel->code[i], "place %d is wrapped", i);
        return;
    }

    // The game alone.
    struct Rate { const char* what; double fps; std::vector<int> shape; };
    const Rate k60 = {"60", 60, {1}}, k30 = {"30", 30, {2}}, k120 = {"120", 119.88, {}};
    Total t60, t30, t120;
    const std::vector<Shot> game60 = play(kBeats, k60.fps, k60.shape, t60);
    const Speeds one = speeds(game60, t60);
    int ran60[MC_CALLS];
    memcpy(ran60, s_ran, sizeof ran60);
    const std::string order60 = s_order;
    printf("  times real speed      ");
    for (const char* n : kSpeed) printf(" %7.7s", n);
    printf("\n");
    const std::vector<Shot> game30 = play(kBeats, k30.fps, k30.shape, t30);
    line("30, the game alone", speeds(game30, t30), one);
    const int bad = s_bad;
    const std::vector<Shot> game120 = play(kBeats, k120.fps, k120.shape, t120);
    line("120, the game alone", speeds(game120, t120), one);
    s_bad = bad;
    printf("  the game alone:\n");
    films(false);

    // With the wrappers.
    for (auto fn : s_loaded_fns) fn();
    CHECK(gt5_menuclock_ready(&why) == 2, "ready");
    s_on = 0;
    CHECK(gt5_menuclock_ready(&why) == 1 && why && !strcmp(why, "GT5_MENU_CLOCK=0"), "switched off: %s", why ? why : "-");
    s_on = 1;
    for (int i = 0; i < MC_CALLS; i++) CHECK(rd(s_p.opd[i]) == s_p.opd[i], "place %d isn't wrapped", i);
    auto same = [&](const char* what, const std::vector<Shot>& a, const std::vector<Shot>& b) {
        CHECK(a.size() == b.size(), "%s: %zu pictures, %zu", what, a.size(), b.size());
        for (size_t i = 0; i < a.size() && i < b.size(); i++)
            if (a[i].mem != b[i].mem) { CHECK(false, "%s: picture %zu isn't the game's own", what, i); break; }
        s_checks++;
    };
    {
        Total t;
        same("60 a second", game60, play(kBeats, k60.fps, k60.shape, t));
        CHECK(!memcmp(ran60, s_ran, sizeof ran60) && order60 == s_order, "60 a second: calls");
        CHECK(s_may == 1 && !s_screens, "60 a second: the menus may be drawn faster");
        for (int i = 0; i < MC_NUMBERS; i++) CHECK(rd(s_p.number[i]) == was[i] || i == 2, "60 a second: number %d", i);
    }
    const std::vector<Rate> rates = {
        {"15", 0, {4}}, {"20", 0, {3}}, k30, {"40", 0, {1, 2}}, {"45", 0, {1, 1, 2}}, {"57", 0, {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2}}, k60, {"44, 120 chosen", 44, {}}, {"72", 72, {}},
        {"100", 100, {}}, k120, {"144", 144, {}}, {"165", 165, {}}, {"240", 240, {}}, {"360", 360, {}}, {"1000", 1000, {}}};
    for (const Rate& r : rates) {
        Total t;
        const std::vector<Shot> s = play(kBeats, r.fps, r.shape, t);
        const Speeds v = speeds(s, t);
        line(r.what, v, one);
        const double a = r.shape.empty() ? 60 / r.fps : *std::max_element(r.shape.begin(), r.shape.end());      // beats a picture
        // What is counted in whole beats is right to one of them; the paint room's step ends at 1/20 s, and so does the showroom's.
        for (const int i : {0, 2, 5, 6}) CHECK(fabs(v.v[i] - 1) < 0.004, "%s: %s at %.3f", r.what, kSpeed[i], v.v[i]);
        for (const int i : {1, 4}) CHECK(fabs(v.v[i] - (a > 3 ? 3.0 / a : 1)) < 0.02, "%s: %s at %.3f", r.what, kSpeed[i], v.v[i]);
        CHECK(fabs(v.v[7] / one.v[7] - 1) < 0.03, "%s: the text cursor at %.3f", r.what, v.v[7]);
        CHECK(fabs(v.v[3] / one.v[3] - 1) < (a > 1 ? 0.07 * a : 0.03), "%s: a held button at %.3f of %.3f", r.what, v.v[3], one.v[3]);
        CHECK(s_ran[MC_CAR_READ] == s_ran[MC_CAR_STEP], "%s: a car's steps are pairs", r.what);
        for (size_t i = 0; i < s_order.size(); i++) if (s_order[i] != (i & 1 ? 's' : 'r')) { CHECK(false, "%s: a car's step without its read", r.what); break; }
        // Each picture against 60 a second at the same time.
        double w[8] = {};
        for (const Shot& q : s) {
            auto far = [&](int i, double range, const std::function<double(const Shot&)>& get) { w[i] = std::max(w[i], fabs(get(q) - at(game60, q.t, get)) / range); };
            if (q.t > kBeats - 1 || q.t < 1) continue;
            const bool whole = fabs(q.t - floor(q.t + 0.5)) < 1e-6;                  // (between two beats 60 a second has no value)
            far(0, 860, [](const Shot& x) { return x.card; });
            far(0, 860, [](const Shot& x) { return x.card_y; });
            far(1, 500, [](const Shot& x) { return x.chase; });
            far(3, 0.08 * 10, [](const Shot& x) { return x.bar; });
            if (!whole) continue;
            far(2, 500, [](const Shot& x) { return x.chased; });
            for (const int i : kEasings) far(4, 100, [i](const Shot& x) { return x.ease[i]; });
            far(5, 1, [](const Shot& x) { return x.smooth; });
            if (q.t <= 60) far(6, 60, [](const Shot& x) { return x.held; });
        }
        const bool fast = r.shape.empty();
        // (above 60 a spring is stepped finer than 1/60 s and swings a little otherwise on its way)
        CHECK(w[0] < (fast ? 0.03 : 1e-4), "%s: a garage card is %.2f %% off", r.what, w[0] * 100);
        CHECK(w[1] < (fast ? 0.06 : 1e-4), "%s: a chasing actor is %.2f %% off", r.what, w[1] * 100);
        CHECK(w[2] < 1e-4, "%s: an eased actor is %.2f %% off", r.what, w[2] * 100);
        CHECK(w[3] < 1e-3, "%s: the loading bar is %.2f %% off", r.what, w[3] * 100);
        CHECK(w[4] < 1e-4, "%s: an easing is %.2f %% off", r.what, w[4] * 100);
        CHECK(w[5] < 0.02, "%s: the loading bar's end is %.2f %% off", r.what, w[5] * 100);
        CHECK(w[6] < 0.02, "%s: how long a direction is held is %.0f %% off", r.what, w[6] * 100);
    }
    films(true);
    {   // a load's faster beats: a step a picture, as the game has it
        Total t, g;
        s_fast_beat = 1;
        same("a load", game60, play(kBeats, 60, {1}, t));
        reset_menu();
        Shot q;
        picture(P / 2, 9, g, &q, nullptr);
        CHECK(s_ran[MC_FILM] == 1 && s_ran[MC_CAR_STEP] == 2 && g.lists == 1, "a load: one step a picture");
        s_fast_beat = 0;
    }
    {   // the race's own step of a car isn't touched, whatever the menus do
        reset_menu();
        Total g;
        Shot q;
        picture(3 * P, 3, g, &q, nullptr);
        const int n = s_ran[MC_CAR_STEP], m = s_ran[MC_CAR_READ];
        call(s_p.opd[MC_CAR_READ], CARS, 0);
        call(s_p.opd[MC_CAR_STEP], CARS, 0, 1.0f / 60);
        CHECK(n == 6 && s_ran[MC_CAR_STEP] == n + 1 && s_ran[MC_CAR_READ] == m + 1, "a race's car step");
    }
    {   // switched off: the game's own, at any rate
        s_on = 0;
        g_gt5_settings_gen = g_gt5_settings_gen + 1;
        s_screens = 0;
        Total t, u;
        same("off, 60", game60, play(kBeats, 60, {1}, t));
        CHECK(s_may == 0 && s_screens == (int)game60.size() * 3, "off: the menus stay at 60 (%d)", s_screens);
        same("off, 30", game30, play(kBeats, 30, {2}, u));
        for (int i = 0; i < MC_NUMBERS; i++) CHECK(rd(s_p.number[i]) == was[i], "off: number %d", i);
        s_on = 1;
        g_gt5_settings_gen = g_gt5_settings_gen + 1;
        Total v;
        same("on again", game60, play(kBeats, 60, {1}, v));
    }
}

int main(int argc, char** argv)
{
    vm_base = (unsigned char*)calloc(1, MEM);
    arithmetic();
    std::string mode;
    bool region = false;
    uint32_t by = 0;
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "further")) { region = true; by = 0x60; }
        else if (!strcmp(argv[i], "elsewhere")) region = true;
        else mode = argv[i];
    }
    if (mode.empty()) printf("arithmetic: %d checks, %d wrong\n", s_checks, s_bad);
    if (argc > 1) executable(argv[1], mode, region, by);
    fflush(stdout);
    if (argc == 2 && !s_bad) {
        std::vector<std::string> more = {"number", "place"};       // each in a run of its own: the start is made once a run
        if (s_rel->layout == 2)
            for (const std::string copy : {"further", "elsewhere"}) for (const char* m : {"", " number", " place"}) more.push_back(copy + m);
        for (const std::string& m : more) {
            std::string run = "\"" + std::string(argv[0]) + "\" \"" + argv[1] + "\" " + m;
#ifdef _WIN32
            run = "\"" + run + "\"";                       // cmd /c takes the outer pair away
#endif
            CHECK(!system(run.c_str()), "again: %s", m.c_str());
        }
    }
    if (s_bad) printf("%d of %d WRONG\n", s_bad, s_checks);
    else printf("ok, %d checks\n", s_checks);
    return s_bad != 0;
}
