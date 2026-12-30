// test_replay_read.cpp - src/gt5_replay_read.h against the game's own replay reader: both walk over the same made-up bits, part by part
// (the race, a car's lap times, the car itself; whole and then in steps), and have to stop at the same bit with the same numbers in
// hand. The game's functions are run from its executable (ppc_run.h); the one that hands out bits is answered here.
// Build: clang++ -std=c++20 -ffp-contract=off -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_replay_read.cpp ../src/gt5_find.cpp
// Run: test_replay_read EBOOT.elf (2.11 or 2.17: their reader knows the older kinds as well, 1.00's among them), or with an opened replay: test_replay_read file.plain. Nothing: only what
// needs neither. Exit 0 = all right.
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <initializer_list>
#include <string>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <sys/mman.h>
#endif
#define PPC_VECTORS
#include "ppc_run.h"
#include "../src/gt5_find.h"
#define private public
#include "../src/gt5_replay_read.h"
#undef private
using namespace gt5_replay;

extern "C" { uint8_t* vm_base; }
static int s_bad, s_ran;
static void check(bool good, const char* f, ...)
{
    va_list v; va_start(v, f);
    s_ran++;
    if (!good || getenv("LOUD")) { printf("  "); vprintf(f, v); printf("  %s\n", good ? "ok" : "WRONG"); }
    s_bad += !good;
    va_end(v);
}

// The functions the game's frame reader calls for each part: (…, stream, numbers, state, whole?, kind); the bit reader; the one that copies bytes.
struct Place { int rel; const char* name; uint32_t race, entry, lap, car, bits, bytes, toc; };
static const Place kPlaces[] = {
    {GT5_REL_211, "2.11", 0x3A31F8, 0x3A326C, 0x3A4BE0, 0x3A4CD8, 0x82FC04, 0x82FE04, 0x017727C8},
    {GT5_REL_217, "2.17", 0x3A3C20, 0x3A3C94, 0x3A5608, 0x3A5700, 0x831D48, 0x831F48, 0x017727E0},
};
static const Place* P;
static std::vector<uint8_t> s_bits;
static Bits s_game;                                        // where the game's side is
static const uint32_t kStream = 0x30000000, kState = 0x31000000, kOut = 0x32000000, kFlag = 0x33000000, kStack = 0x34000000;

static bool ppc_enter(uint32_t to, ppu_context* c)
{
    if (to == P->bits) { c->gpr[3] = s_game.get((int)c->gpr[4]); return true; }
    if (to == P->bytes) { for (uint32_t i = 0; i < (uint32_t)c->gpr[5]; i++) vm_base[(uint32_t)c->gpr[4] + i] = (uint8_t)s_game.get(8); return true; }
    return false;
}
static bool ppc_syscall(ppu_context*) { return false; }
static bool call(uint32_t code, std::initializer_list<uint64_t> a)
{
    ppu_context c = ppu_context();
    c.gpr[1] = kStack; c.gpr[2] = P->toc; c.lr = 0x10200; c.fpr[1] = FRAME;
    int i = 3;
    for (uint64_t v : a) c.gpr[i++] = v;
    ppc_stop = false;
    ppc_call(code, &c);
    return !ppc_stop;
}

static uint32_t s_seed = 12345;
static uint32_t rnd() { s_seed ^= s_seed << 13; s_seed ^= s_seed >> 17; s_seed ^= s_seed << 5; return s_seed; }
static void make_bits(size_t bytes, unsigned ones)         // ones: how many bits of 256 are set
{
    s_bits.resize(bytes);
    for (uint8_t& b : s_bits) { b = 0; for (int i = 0; i < 8; i++) b = (uint8_t)(b << 1 | ((rnd() >> 7 & 255) < ones)); }
}
static void putb(size_t k, bool on) { const uint8_t m = (uint8_t)(0x80 >> (k & 7)); s_bits[k >> 3] = (uint8_t)(on ? s_bits[k >> 3] | m : s_bits[k >> 3] & ~m); }
static void put32(size_t bit, uint32_t v) { for (int i = 0; i < 32; i++) putb(bit + i, v >> (31 - i) & 1); }
static void putf(size_t bit, float f) { uint32_t u; memcpy(&u, &f, 4); put32(bit, u); }
static float some(float most) { return ((float)(rnd() & 0xFFFF) / 32768.0f - 1.0f) * most; }

enum { RACE, ENTRY, LAPREC, CAR };
static const char* const kPart[] = {"the race", "lap times", "lap record", "the car"};
static bool odd(float f) { return !(fabsf(f) < 1e8f); }

// One part, whole and then `steps` steps. 0: the bits asked for something no replay has (tried again).
static int walk(int part, int kind, int steps, unsigned ones, Reader& r, int* longest)
{
    make_bits(1 << 16, ones);
    if (part == CAR) {
        for (int i = 0; i < 9; i++) putf(1 + 32 * i, some(i < 3 ? 80.0f : i < 6 ? 2000.0f : 3.0f));      // speed, place, spin
        float q[4], l = 0;
        for (float& f : q) { f = some(1.0f); l += f * f; }
        for (int i = 0; i < 4; i++) putf(1 + 32 * (9 + i), q[i] / sqrtf(l));
        putb(1 + 32 * 13 + 23, false);                 // a list of the car's: up to 7; the game has room for 9 and writes over its own place with more
    }
    s_game.set(s_bits.data(), s_bits.size());
    r.d_ = s_bits.data(); r.why_ = "";
    r.bits_.set(s_bits.data(), s_bits.size());
    r.engine_ = false;
    Car car; Entry e;
    memset(vm_base + kState, 0, 0x4000); memset(vm_base + kOut, 0, 0x4000);
    for (int step = 0; step <= steps; step++) {
        const int key = step == 0;
        const uint64_t before = r.bits_.at();
        if (part == CAR && step == 1) for (int i = 0; i < 3; i++) {        // steps of a size that means something, on both sides
            wf(kState + 0x170 + 4 * i, car.vstep[i] = fabsf(some(0.4f))); wf(kState + 0x180 + 4 * i, car.sstep[i] = fabsf(some(0.4f)));
        }
        if (part != RACE && step && rnd() % 16) putb(r.bits_.at(), true);        // it is still there
        if (part == CAR && step && rnd() % 8) {                               // mostly what a drive has: the pose in small steps, the car the same as before
            const uint64_t at = r.bits_.at();
            putb(at, true); putb(at + 1, true); putb(at + 2, true); putb(at + 15, true); putb(at + 25, rnd() % 16 == 0); putb(at + 26 + 23, false);
        }
        bool there = true;
        const uint64_t flag = kFlag, out = kOut, st = kStream, state = kState;
        // mine, as Reader::next() has it
        if (part == RACE) { if (key) r.raceKey(); else r.raceStep(); }
        else {
            there = r.bits_.bit();
            if (part == ENTRY && there) { if (key) r.entryAll(e); else r.entryStep(e); }
            if (part == LAPREC && there && (key || r.bits_.bit())) { r.bits_.skip(8 + 5 + 1); if (kind > 4) r.bits_.skip(1); if (kind > 5) r.bits_.skip(8); }
            if (part == CAR && there) { if (key) r.carKey(car); else r.carStep(car); }
        }
        if (part == CAR && (car.wheels > 4 || car.rear > 4 || car.tyres > 4)) return 0;
        if (r.bits_.over()) return 0;
        const bool ran = part == RACE ? call(P->race, {out, st, state, (uint64_t)key, (uint64_t)kind})
                       : part == ENTRY ? call(P->entry, {~0ull, 0, flag, out, st, state, (uint64_t)key, (uint64_t)kind})
                       : call(part == LAPREC ? P->lap : P->car, {flag, out, st, state, (uint64_t)key, (uint64_t)kind});
        if (!ran) { check(false, "%s: the game's code didn't run through", kPart[part]); return -1; }
        const bool same = s_game.at() == r.bits_.at() && (part == RACE || vm_base[kFlag] == there);
        check(same, "%s, kind %d, step %d: the game stopped at bit %llu, this at %llu (from %llu)", kPart[part], kind, step, (unsigned long long)s_game.at(), (unsigned long long)r.bits_.at(), (unsigned long long)before);
        if (!same) return -1;
        if (!there) return 1;
        *longest = step > *longest ? step : *longest;
        if (part == CAR) {
            const Pose& p = car.pose;
            const uint32_t o = kOut + 0x1D0;
            float off = 0; bool wild = false; int which = 0;
            auto cmp = [&](const float* m, uint32_t at, int n, float unit) { for (int i = 0; i < n; i++) { const float g = (float)rf(at + 4 * i); wild = wild || odd(m[i]) || odd(g); const float x = fabsf(g - m[i]) / (unit + fabsf(m[i])); if (x > off) { off = x; which = (int)(at - o) / 4 + i; } } };
            cmp(p.turn, o, 4, 1.0f); cmp(p.place, o + 0x10, 3, 1.0f); cmp(p.speed, o + 0x20, 3, 1.0f); cmp(p.spin, o + 0x30, 3, 1.0f);
            if (wild) return 1;                                             // a whole pose of made-up bits: from here on nobody's numbers mean anything
            check(off < 2e-5f, "the car's pose, kind %d, step %d: %.2g apart in number %d (place %.4f %.4f %.4f, the game's %.4f %.4f %.4f)", kind, step, off, which, p.place[0], p.place[1], p.place[2], rf(o + 0x10), rf(o + 0x14), rf(o + 0x18));
            if (!(off < 2e-5f)) return -1;
        }
    }
    return 1;
}

static void against_the_game()
{
    static Reader r;
    static const int kLow[] = {3, 6, 6, 12}, kHigh[] = {8, 12, 12, 24};       // the kinds a replay can have here (1.00 writes 5, 7, 7, 15; 2.11 the last ones)
    for (int part = RACE; part <= CAR; part++) for (int kind = kLow[part]; kind <= kHigh[part]; kind++) {
        r.race_ = r.entry_ = r.car_ = kind;
        int done = 0, tried = 0, longest = 0, wrong = 0;
        for (; done < 150 && tried < 6000 && wrong < 3; tried++) {
            static const unsigned kOnes[] = {128, 40, 90, 160, 12};
            const int got = walk(part, kind, 8, kOnes[tried % 5], r, &longest);
            if (got > 0) done++;
            if (got < 0) wrong++;
        }
        check(done >= 100 && longest == 8 && !wrong, "%s, kind %d: enough streams (%d of %d, up to %d steps)", kPart[part], kind, done, tried, longest);
    }
}

#ifdef _WIN32
static LONG WINAPI touched(EXCEPTION_POINTERS* e)
{
    const ULONG_PTR at = e->ExceptionRecord->ExceptionInformation[1], base = (ULONG_PTR)vm_base;
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || !vm_base || at < base || at >= base + 0x100000000ull) return EXCEPTION_CONTINUE_SEARCH;
    return VirtualAlloc((void*)(at & ~0xFFFFull), 0x10000, MEM_COMMIT, PAGE_READWRITE) ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
}
#endif
static uint64_t be(const uint8_t* p, int n) { uint64_t v = 0; while (n--) v = v << 8 | *p++; return v; }

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    static Reader r;
    {   // what isn't a replay
        std::vector<uint8_t> d(0x400, 0);
        check(!r.open(d.data(), d.size()), "zeros are turned down");
        memcpy(d.data(), "RPLY", 4);
        check(!r.open(d.data(), d.size()), "a replay without frames is turned down");
        check(!r.open(d.data(), 100), "a short one is turned down");
        d[0x266] = 2; d[0x267] = 0x80; d[0x13] = 5; d[0x17] = 7; d[0x1B] = 40;
        check(!r.open(d.data(), d.size()), "a kind it doesn't know is turned down");
        d[0x1B] = 15;
        check(r.open(d.data(), d.size()) && !r.next() && *r.why(), "a first frame that isn't whole ends it");
        for (int i = 0; i < 3000; i++) {                       // noise: whatever it says, it comes back
            d.resize(0x2000);
            for (size_t k = 0x280; k < d.size(); k++) d[k] = (uint8_t)rnd();
            d[0x280] |= 0x80; d[0x0B] = 0x6F; d[0x13] = i & 1 ? 8 : 5; d[0x17] = i & 1 ? 12 : 7; d[0x1B] = i & 1 ? 24 : 15;
            if (r.open(d.data(), d.size())) while (r.next()) {}
        }
        check(true, "noise");
    }
    for (int a = 1; a < argc; a++) {
        FILE* f = fopen(argv[a], "rb");
        if (!f) { printf("can't open %s\n", argv[a]); return 2; }
        std::vector<uint8_t> d(64u << 20);
        d.resize(fread(d.data(), 1, d.size(), f));
        fclose(f);
        if (d.size() > 4 && !memcmp(d.data(), "RPLY", 4)) {      // a real one, to its end
            check(r.open(d.data(), d.size()), "%s: %s", argv[a], r.why());
            float far_ = 0, was[3] = {0, 0, 0};
            while (r.next()) { const float* p = r.car(0).pose.place; if (r.frame() && !r.why()[0]) far_ = fmaxf(far_, hypotf(p[0] - was[0], p[2] - was[2])); memcpy(was, p, 12); }
            printf("  a replay of kinds %u/%d/%d/%d: %d frames, %d cars, bit %llu of %llu, the first car at most %.2f m in a step\n", r.file_kind(), r.race_kind(), r.entry_kind(), r.car_kind(), r.frame() + 1, r.cars(),
                   (unsigned long long)r.bits_at(), (unsigned long long)r.bits_all(), far_);
            check(!*r.why() && r.bits_all() - r.bits_at() < 64 && far_ < 3.0f, "the replay is followed to its end");
            continue;
        }
        if (!vm_base) {
#ifdef _WIN32
            vm_base = (uint8_t*)VirtualAlloc(nullptr, 0x100010000ull, MEM_RESERVE, PAGE_READWRITE);
            AddVectoredExceptionHandler(1, touched);
#else
            vm_base = (uint8_t*)mmap(nullptr, 0x100010000ull, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
#endif
        }
        const uint64_t ph = be(&d[0x20], 8); const int n = (int)be(&d[0x38], 2);
        for (int i = 0; i < n; i++) {
            const uint8_t* p = &d[ph + 0x38u * i];
            if (be(p, 4) != 1) continue;
            const uint64_t o = be(p + 8, 8), va = be(p + 16, 8), fs = be(p + 32, 8);
            if (va < 0x10000000ull && fs) memcpy(vm_base + va, &d[o], fs);
        }
        P = nullptr;
        for (const Place& p : kPlaces) if (p.rel == gt5_find_release()) P = &p;
        if (!P) { printf("%s: not a release this test knows\n", argv[a]); return 2; }
        printf("%s\n", P->name);
        against_the_game();
    }
    printf("%d checks, %d wrong\n", s_ran, s_bad);
    return s_bad ? 1 : 0;
}
