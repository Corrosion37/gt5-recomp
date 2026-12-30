// test_scenery.cpp - the game's own loader for the models along a track, run from its executable over a made-up track, with and without
// src/gt5_scenery.cpp. No game, no window, no files: a read is "done" two milliseconds after it began.
// Build: clang++ -std=c++20 -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_scenery.cpp ../src/gt5_scenery.cpp
// ../src/gt5_find.cpp; run: test_scenery EBOOT.elf. Exit 0 = all right.
#include <algorithm>
#include <map>
#include <math.h>
#include <stdlib.h>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <sys/mman.h>
#endif
#include "ppc_run.h"
#include "../src/gt5_find.h"
#include "../src/gt5_scenery.h"
extern "C" { uint8_t* vm_base; }
extern "C" int gt5_pre_scenery(ppu_context*);
extern "C" int gt5_pre_tex_clean(ppu_context*);
extern "C" int gt5_pre_tex_note(ppu_context*);
extern "C" int gt5_pre_tex_table(ppu_context*);
extern "C" int gt5_pre_tex_round(ppu_context*);
extern "C" void gt5_hook_scenery(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t);

// the loader's round, its step for the reads, start a read, is it done, two that put a piece's addresses right, new, delete, make the store, table pointer; the question
// for the largest piece in the function that puts a track together: where it comes back to; new with an alignment, the queue of file reads, "throw", the lock and its end, the textures' clean-up and three it calls
struct Place { int rel; uint32_t round, step, start, done, fix1, fix2, make, drop, store, toc, ask; int obj; uint32_t anew, queue, thrown, lock, unlock, clean, tex[3]; };
static const Place kPlaces[] = {
    {GT5_REL_EU100, 0x93C38C, 0x93B9E8, 0x93F5A4, 0x93ED28, 0x93D994, 0x93D8FC, 0xD0C6E0, 0xC09760, 0x93CFF4, 0x18765B0, 0x46B920, 31, 0xBE85A0, 0x93DAD0, 0xD20138, 0xC039D4, 0xC03874, 0x941D64, {0xCE5F80, 0x9403C8, 0xBE927C}},
    {GT5_REL_AS100, 0x93C38C, 0x93B9E8, 0x93F5A4, 0x93ED28, 0x93D994, 0x93D8FC, 0xD0C6E0, 0xC09760, 0x93CFF4, 0x18765A8, 0x46B924, 31, 0xBE85A0, 0x93DAD0, 0xD20138, 0xC039D4, 0xC03874, 0x941D64, {0xCE5F80, 0x9403C8, 0xBE927C}},
    {GT5_REL_AS201, 0xAACB4C, 0xAAC358, 0xAB182C, 0xAAF750, 0xAAE604, 0xAAE56C, 0xDF199C, 0xCF5858, 0xAAE478, 0x1A0E070, 0x4FB094, 31, 0xCD0BA4, 0xAAE764, 0xE176C8, 0xCEEBD0, 0xCEEA70, 0xAB33B4, {0xDDAA54, 0xAB1EC4, 0xCD18F4}},
    {GT5_REL_211, 0x8BC7CC, 0x8BC28C, 0x8BF0E4, 0x8BE498, 0x8BD2A8, 0x8BD218, 0xBC4078, 0xABFCF0, 0x8BD134, 0x17727C8, 0xD847CC, 30, 0xA9CF58, 0x8BD4CC, 0, 0xAB9DE4, 0xAB9C9C, 0x8C0494, {0xBACF44, 0x8BF4A0, 0xA9DD40}},
    {GT5_REL_217, 0x8BE910, 0x8BE3D0, 0x8C1228, 0x8C05DC, 0x8BF3EC, 0x8BF35C, 0xBC1974, 0xAC1E34, 0x8BF278, 0x17727E0, 0xD868E4, 30, 0xA9F09C, 0x8BF610, 0, 0xABBF28, 0xABBDE0, 0x8C25D8, {0xBAF084, 0x8C15E4, 0xA9FE84}},
};
static const Place* P;
// A texture is written into the store; the store's account of its memory is made
static uint32_t tex_note() { return P->rel == GT5_REL_AS201 ? 0xAB214Cu : P->rel == GT5_REL_211 ? 0x8BF720u : P->rel == GT5_REL_217 ? 0x8C1864u : 0x940638u; }
static uint32_t tex_table() { return P->rel == GT5_REL_AS201 ? 0xCD1BCCu : P->rel == GT5_REL_211 ? 0xA9E000u : P->rel == GT5_REL_217 ? 0xAA0144u : 0xBE9554u; }
uint32_t gt5_memwatch_own(uint32_t size, uint32_t align) { static uint32_t at = 0x05000000u; const uint32_t p = (at + align - 1u) & ~(align - 1u); at = p + size; return p; }
static uint32_t s_room;
uint32_t gt5_raceroom_textures() { return s_room; }
static int64_t s_us;
static int s_trace;                                          // MEMTEST_TRACE=n: the first n pictures of each drive
static int64_t clock_us() { return s_us += 3; }
static std::vector<int64_t> s_reads;
static uint32_t s_new = 0x02800000u;
static bool s_module;
static int s_held, s_open_reads;                             // the loader's lock; reads begun without it
static int s_bad;
static void check(const char* what, bool good) { printf("  %-86s %s\n", what, good ? "ok" : "WRONG"); s_bad += !good; }

static bool ppc_enter(uint32_t to, ppu_context* c)
{
    if (rd(to) == 0x39800000u && rd(to + 4) >> 16 == 0x658Cu) { wr((uint32_t)c->gpr[1] + 0x28, 0); wr((uint32_t)c->gpr[1] + 0x2C, (uint32_t)c->gpr[2]); c->gpr[3] = 0; return true; }
    if (to == P->lock || to == P->unlock) { if ((uint32_t)c->gpr[3] == 0x02100050u) s_held += to == P->lock ? 1 : -1; c->gpr[3] = 0; return true; }
    if (to == P->start) { s_open_reads += s_held < 1; s_reads.push_back(s_us + 2000); c->gpr[3] = s_reads.size() - 1; return true; }
    if (to == P->done) { const uint32_t i = (uint32_t)c->gpr[4]; c->gpr[3] = i < s_reads.size() && s_us >= s_reads[i]; return true; }
    if (to == P->tex[0] || to == P->tex[1] || to == P->tex[2]) { c->gpr[3] = 0; return true; }
    if (to == P->fix1 || to == P->fix2 || to == P->drop) return true;
    if (to == P->thrown && to) {
        printf("  the game's code threw an exception, called from %08X with r3 to r6 %08X %08X %08X %08X\n", (uint32_t)c->lr, (uint32_t)c->gpr[3], (uint32_t)c->gpr[4], (uint32_t)c->gpr[5], (uint32_t)c->gpr[6]);
        ppc_stop = true; return true;
    }
    if (to == P->queue) { c->gpr[3] = 0x02600000u; return true; }                          // the queue of file reads: only handed to the two above
    if (to == P->make || to == P->make - 0x44u || to == P->anew) {
        const uint32_t size = (uint32_t)c->gpr[to == P->anew ? 4 : 3], p = s_new;
        s_new += (size + 31u) & ~15u;
        if (s_new > 0x03800000u) { s_new = 0x02800000u; return ppc_enter(to, c); }
        memset(vm_base + p, 0, size); c->gpr[3] = p; return true;
    }
    return false;
}
static bool ppc_syscall(ppu_context* c) { c->gpr[3] = 0; return true; }
static uint64_t call(uint32_t code, std::vector<uint64_t> a)
{
    ppu_context c = ppu_context();
    c.gpr[1] = 0x0FE00000u; c.gpr[2] = P->toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200;
    for (size_t i = 0; i < a.size(); i++) c.gpr[3 + i] = a[i];
    ppc_call(code, &c);
    return c.gpr[3];
}
extern "C" uint64_t ppu_guest_call_ct(uint32_t code, uint32_t, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t, uint64_t, uint64_t, uint64_t) { return call(code, {a0, a1, a2, a3}); }

static void wr16(uint32_t ea, int v) { vm_base[ea] = (uint8_t)(v >> 8); vm_base[ea + 1] = (uint8_t)v; }
static int half(uint32_t ea) { return (int16_t)(vm_base[ea] << 8 | vm_base[ea + 1]); }
constexpr uint32_t L = 0x02100000u, FILE_ = 0x02110000u, T = 0x02111000u, LIST = 0x02120000u, IDS = 0x02140000u, PIECES = 0x02160000u, RECS = 0x021A0000u, ASK = 0x02200000u, STORE = 0x02300000u;
constexpr uint32_t PIECE = 0x400;
static int s_models, s_pieces;
static float s_long;
static void track(int models, int each, int store)              // a ring of models, 12 m apart; each has pieces of its own and shares one with the next
{
    memset(vm_base + L, 0, 0x200000); memset(vm_base + STORE, 0, 0x300000);
    s_models = models; s_pieces = models * each; s_long = models * 12.0f; s_reads.clear();
    wr16(FILE_ + 12, 2); wr16(FILE_ + 16, models); wr(FILE_ + 48, RECS); wr(FILE_ + 172, T);
    wr(T + 4, PIECES); wr(T + 8, PIECE); wr(T + 12, LIST); wr16(T + 28, models);
    uint32_t id = IDS;
    for (int k = 0; k < models; k++) {
        const float a = 6.2831853f * k / models, r = s_long / 6.2831853f;
        wr(LIST + 16 * k, id); wr16(LIST + 16 * k + 4, each + 1); wr16(LIST + 16 * k + 8, -1); wr16(LIST + 16 * k + 12, -1); wr16(LIST + 16 * k + 14, -1);
        for (int i = 0; i <= each; i++, id += 4) wr(id, (uint32_t)((k * each + i) % s_pieces));
        wf(RECS + 48 * k + 4, r * cosf(a)); wf(RECS + 48 * k + 12, r * sinf(a)); wr16(RECS + 48 * k + 46, 0x2000);
    }
    for (int i = 0; i < s_pieces; i++) wr16(PIECES + 32 * i + 28, -1);
    wr(L + 36, 0xFFFFFFFFu); wr(L + 40, 0xFFFFFFFFu);
    call(P->store, {L, FILE_, STORE, (uint64_t)store * PIECE});
    wr(L + 36, 0xFFFFFFFFu); wr(L + 40, 0xFFFFFFFFu);
    wr(L + 56, ASK); wr(L + 60, ASK); wr(L + 64, ASK + 8 * 4000);
    wr(L + 0x44, 1);                                           // reads may begin: the course builder says so once
}
static bool there(int k)                                       // all pieces read: a place, and not one of the two reads under way
{
    if (!vm_base[LIST + 16 * k + 11]) return false;
    for (int i = 0; i < half(LIST + 16 * k + 4); i++) {
        const uint32_t p = PIECES + 32 * rd(rd(LIST + 16 * k) + 4 * i);
        if (half(p + 28) < 0 || p == rd(rd(L + 128) + 12) || p == rd(rd(L + 136) + 12)) return false;
    }
    return true;
}

struct Drive { double missing; int reads; bool lost; };          // of the models in the picture, the part that wasn't there; pieces read
static Drive drive(double fps, double seconds, double speed, double from, int look)       // look: every so many pictures it looks back for a moment
{
    long long seen = 0, not_there = 0;
    const size_t r0 = s_reads.size();
    if (const char* t = getenv("MEMTEST_TRACE")) s_trace = atoi(t);
    double at = from;
    for (int pic = 0; pic < seconds * fps && !ppc_stop; pic++, at += speed / fps) {
        s_us += (int64_t)(1e6 / fps);
        const bool back = look && pic % look > look * 3 / 4;
        uint32_t e = ASK;
        for (int j = -20; j <= 45; j++) {
            const int k = (((int)(at / 12) + (back ? -j : j)) % s_models + s_models) % s_models;
            const float d = (float)-fabs(j * 12.0);           // how urgent: the largest first
            if (half(LIST + 16 * k + 8) < 0) { wr16(LIST + 16 * k + 8, (int)(e - ASK) / 8); wf(e, d); wr(e + 4, (uint32_t)k); e += 8; }
            if (j < 0) continue;                                   // behind the camera: asked for, not in the picture
            wr16(RECS + 48 * k + 46, half(RECS + 48 * k + 46) | 0x4000);
            seen++; not_there += !there(k);
        }
        wr(L + 60, e);
        ppu_context c = ppu_context();
        c.gpr[1] = 0x0FF00000u; c.gpr[2] = P->toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200; c.gpr[3] = L;
        if (s_module && gt5_pre_scenery(&c)) continue;
        ppc_run(P->round, &c);
        if (s_module) gt5_hook_scenery(&c, L, 0, 0, 0);
        static int before = 0, stuck = 0;
        const int list = [] { int n = 0; for (uint32_t p = rd(L + 16); p && n < 5000; p = rd(p + 4)) n++; return n; }();
        const bool odd = getenv("MEMTEST_TRACE") && list != (int)rd(L + 20) && stuck < 3;
        if (odd) { stuck++; printf("    free list has %d pieces, the count says %u (picture before: %d); first %08X\n", list, rd(L + 20), before, rd(L + 16)); }
        before = list;
        if (odd || (s_trace && s_trace-- > 0)) {
            int linked = 0, k = (int)rd(L + 40); for (; k >= 0 && k < s_models && linked < 2000; k = half(LIST + 16 * k + 12)) linked++;
            int flagged = 0, users = 0, placed = 0; for (int i = 0; i < s_models; i++) flagged += vm_base[LIST + 16 * i + 11] != 0;
            for (int i = 0; i < s_pieces; i++) { users += half(PIECES + 32 * i + 30); placed += half(PIECES + 32 * i + 28) >= 0; }
            printf("    %3d asked %u free %u waiting %u queue %08X..%08X loaded: list %d (last %d) flagged %d placed %d users %d slots %X/%08X %X/%08X reads %zu\n", pic, (e - ASK) / 8, rd(L + 20), rd(L + 32),
                   rd(L + 24), rd(L + 28), linked, (int)rd(L + 36), flagged, placed, users, rd(rd(L + 128)), rd(rd(L + 128) + 12), rd(rd(L + 136)), rd(rd(L + 136) + 12), s_reads.size());
        }
    }
    return {100.0 * not_there / (double)std::max(1ll, seen), (int)(s_reads.size() - r0), ppc_stop};
}

#ifdef _WIN32
static LONG WINAPI touch(EXCEPTION_POINTERS* e)
{
    const uintptr_t at = e->ExceptionRecord->ExceptionInformation[1], b = (uintptr_t)vm_base;
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || at < b || at >= b + 0x100000000ull) return EXCEPTION_CONTINUE_SEARCH;
    return VirtualAlloc((void*)(at & ~0xFFFFull), 0x10000, MEM_COMMIT, PAGE_READWRITE) ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
}
#endif
static uint64_t be(const uint8_t* p, int n) { uint64_t v = 0; while (n--) v = v << 8 | *p++; return v; }

int main(int argc, char** argv)
{
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f) { printf("test_scenery EBOOT.elf\n"); return 1; }
    std::vector<uint8_t> d;
    fseek(f, 0, SEEK_END); d.resize((size_t)ftell(f)); fseek(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 1;
    fclose(f);
#ifdef _WIN32
    vm_base = (uint8_t*)VirtualAlloc(nullptr, 0x100010000ull, MEM_RESERVE, PAGE_READWRITE);
    AddVectoredExceptionHandler(1, touch);
#else
    vm_base = (uint8_t*)mmap(nullptr, 0x100010000ull, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
#endif
    const uint64_t ph = be(&d[0x20], 8);
    for (uint64_t i = 0, n = be(&d[0x38], 2); i < n; i++) {
        const uint8_t* p = &d[ph + i * be(&d[0x36], 2)];
        const uint64_t off = be(p + 8, 8), va = be(p + 16, 8), sz = be(p + 32, 8);
        if (be(p, 4) == 1 && va + sz <= 0x02000000) memcpy(vm_base + va, &d[off], sz);
    }
    const int rel = gt5_find_release();
    for (const Place& p : kPlaces) if (p.rel == rel) P = &p;
    if (!P) return 1;
    printf("%s\n", gt5_find_release_name());
    gt5_scenery_clock(clock_us);
    gt5_scenery_state st;

    // The need, read behind the question for the largest free piece: object +0x20 -> +0x48 -> +4 = the track's file
    track(240, 2, 160);
    ppu_context c = ppu_context();
    c.gpr[P->obj] = 0x02700000u; wr(0x02700020u, 0x02701000u); wr(0x02701048u, 0x02702000u); wr(0x02702004u, FILE_);
    check("the need of the whole track, from the game's code behind its question", gt5_scenery_need(&c, P->ask) == 480 * PIECE);
    wr(0x02702004u, 0x02703000u);
    check("no track there: not known", gt5_scenery_need(&c, P->ask) == 0);

    // A store for a third of the track (160 pieces of 480), at 80 m/s with looks back
    for (const double fps : {30.0, 60.0, 240.0}) {
        Drive r[2];
        for (int m = 0; m < 2; m++) { s_module = m; track(240, 2, 160); drive(fps, 6, 80, 0, (int)(fps * 2)); r[m] = drive(fps, 10, 80, 480, (int)(fps * 2)); }
        gt5_scenery_numbers(&st);
        printf("  room for 160 pieces, %3.0f pictures a second: not there %.2f %% before, %.2f %% now; pieces read %d before, %d now\n", fps, r[0].missing, r[1].missing, r[0].reads, r[1].reads);
        check("the game's own loader reads and has something to show", r[0].reads > 100 && r[0].missing < 90);
        check("not worse with the module", !ppc_stop && r[1].reads > 0 && r[1].missing <= r[0].missing + 0.02);
    }
    for (const double fps : {30.0, 120.0}) {
        Drive r[2];
        for (int m = 0; m < 2; m++) { s_module = m; track(240, 2, 480); drive(fps, 10, 80, 0, (int)(fps * 2)); r[m] = drive(fps, 36, 80, 800, (int)(fps * 2)); }
        gt5_scenery_numbers(&st);
        printf("  room for the whole track, %3.0f a second: not there %.2f %% before, %.2f %% now; read ahead %u of %u pieces' models, thrown out %u\n", fps, r[0].missing, r[1].missing, st.ahead, st.all, st.gone);
        check("the game's own loader reads and has something to show", r[0].missing < 90);
        int have = 0;
        for (int k = 0; k < s_models; k++) have += there(k);
        check("the whole track is there, nothing thrown out, nothing missing", have == s_models && !st.gone && !st.again && r[1].missing == 0);
    }
    // Two tracks at once, their loaders in turn: what is known of the first one stays
    const uint32_t L2 = L + 0x1000;
    memcpy(vm_base + L2, vm_base + L, 0x100); wr(L2 + 60, rd(L2 + 56));
    bool kept = true;
    for (int i = 0; i < 40; i++) for (const uint32_t l : {L2, L}) {
        c = ppu_context(); c.gpr[3] = l; gt5_pre_scenery(&c);
        gt5_scenery_numbers(&st);
        if (l == L) kept &= st.ahead > 0 && st.most == 480;
    }
    check("a second loader beside the first: nothing forgotten", kept);
    // The same track made again at the same place, as after a replay: everything from the start
    track(240, 2, 480);
    c = ppu_context(); c.gpr[3] = L; gt5_pre_scenery(&c); gt5_scenery_numbers(&st);
    check("made again at the same place: from the start", st.ahead == 0 && st.most == 0 && !st.gone);
    // The textures' store: 32 lists of 20, unused for 0 to 1199 pictures, 160 KB each but for a few large ones; one of 700 KB finds no room
    const uint32_t S = 0x02300000u, N = 0x02310000u, R = 0x02330000u, J = 0x02340000u;
    for (int with = 0; with < 3; with++) {                       // 2: one of them, unused for 60 pictures at least (the game itself, 2.11 on)
        memset(vm_base + S, 0, 0x60000);
        int all = 0, over = 0, left = 0, young = 0;
        std::vector<int> ages;
        for (uint32_t i = 0; i < 640; i++) {
            const uint32_t t = N + 64 * i, l = S + 80 * (i / 20), k = i % 20, e = R + 64 * i;
            const int age = i % 13 == 0 ? -1 : (int)((i * 7919u) % 1200u);
            wr(t + 4, 0x100 + i); wr(t + 16, e); wr16(t + 28, age); wr(e + 4, 0x2B00); wr(e + 24, e + 32); wr(e + 32 + 12, i % 50 == 7 ? 0x00550000u : 0x28000u);
            wr(t + 32, k ? t - 64 : l); wr(t + 36, k < 19 ? t + 64 : l + 40);
            if (!k) wr(l + 36, t);
            if (k == 19) wr(l + 40 + 32, t);
            all += age >= 0; over += age >= 3; if (age >= 3) ages.push_back(age);
        }
        wr(S + 0xA20, S + 0x4000); wr(S + 0x4004, 64); wr(S + 0x4014, S + 0x5000);
        wr(S + 0xA04, S + 0x8000); wr(S + 0xA08, S + 0x8000); wr(S + 0xA0C, S + 0xC000);
        wr(S + 0xA98, J); wr(J + 12, J + 0x100); wr(J + 16, J + 0x200); wr(J + 0x104, 0x5580); wr(J + 0x20C, 0xAB000);
        c = ppu_context(); c.gpr[1] = 0x0FF00000u; c.gpr[2] = P->toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200; c.gpr[3] = S; c.gpr[4] = J + 0x300; c.gpr[5] = with == 2 ? 60 : 3; c.gpr[6] = with == 2 ? 1u : 0xFFFFFFFFu;
        if (with) gt5_pre_tex_clean(&c);
        ppc_run(P->clean, &c);
        std::sort(ages.rbegin(), ages.rend());
        int oldest_left = 0;
        for (uint32_t l = 0; l < 32; l++) for (uint32_t t = rd(S + 80 * l + 36); t != S + 80 * l + 40 && left < 2000; t = rd(t + 36)) { const int a = half(t + 28); left++; young += a >= 0 && a < 3; oldest_left = std::max(oldest_left, a); }
        const int went = 640 - left;
        if (with == 1) {                                        // one of them comes back: counted once
            uint32_t g0, k0, a0, g1, k1, a1;
            gt5_scenery_tex_numbers(&g0, &k0, &a0);
            uint32_t out = 0;
            for (uint32_t i = 0; i < 640 && !out; i++) { bool in = false; for (uint32_t l = 0; l < 32; l++) for (uint32_t t = rd(S + 80 * l + 36); t != S + 80 * l + 40; t = rd(t + 36)) in |= t == N + 64 * i; if (!in) out = N + 64 * i; }
            wr(out + 32, S); wr(out + 36, rd(S + 36)); wr(rd(S + 36) + 32, out); wr(S + 36, out); wr16(out + 28, -2);
            gt5_scenery_tex_numbers(&g1, &k1, &a1); gt5_scenery_tex_numbers(&g1, &k1, &a1);
            check("thrown out and loaded again are counted", g0 == (uint32_t)went && g1 == g0 && a0 == 0 && a1 == 1);
        }
        printf("  a texture finds no room, %d of %d unused for three pictures: %d go %s; the oldest left was used %d pictures ago\n", over, all, went, with ? "now" : "in the game's own way", oldest_left);
        if (!with) check("the game's own clean-up works here, and lets all of them go", went == over && over > 400 && young == all - over && !ppc_stop);
        else if (with == 2) check("one of them: the oldest", went == 1 && oldest_left <= ages[0] && !ppc_stop);
        else check("only what this one needs, and the ones unused for longest", went > 0 && went <= 14 && oldest_left <= ages[(size_t)went - 1] && young == all - over && !ppc_stop);
    }
    // The one in every picture, 2.11 on: none while there is room for all textures of the track (two, 1.5 MB); the oldest again when there isn't
    {
        track(240, 2, 479);                                      // another size than before: taken for another track
        const uint32_t Q = 0x02360000u;
        wr(FILE_ + 72, Q); wr16(Q + 22, 2); wr(Q + 28, Q + 0x40);
        for (uint32_t i = 0; i < 2; i++) { wr(Q + 0x40 + 32 * i + 4, 0x100); wr(Q + 0x40 + 32 * i + 24, Q + 0x100 + 32 * i); wr(Q + 0x100 + 32 * i + 12, 0xC0000); }
        c = ppu_context(); c.gpr[3] = L; gt5_pre_scenery(&c);
        const uint32_t V = Q + 0x1000, U = Q + 0x3000;
        for (uint32_t l = 0; l < 32; l++) wr(V + 80 * l + 36, V + 80 * l + 40);
        wr(V + 36, U); for (uint32_t i = 0; i < 3; i++) { wr(U + 64 * i + 16, Q + 0x40); wr16(U + 64 * i + 28, 70 + 10 * i); wr(U + 64 * i + 36, i < 2 ? U + 64 * i + 64 : V + 40); }
        auto ask = [&](uint32_t room, uint32_t most) { s_room = room; c = ppu_context(); c.gpr[3] = V; c.gpr[5] = 60; c.gpr[6] = most; return gt5_pre_tex_clean(&c); };
        check("room for all textures of the track: none goes just so", ask(2u << 20, 1) == 1);
        check("... but where one finds no room, others go", ask(2u << 20, 0xFFFFFFFFu) == 0 && c.gpr[5] >= 60);
        check("no room for all: the oldest goes", ask(1u << 20, 1) == 0 && c.gpr[5] == 90 && c.gpr[6] == 1);
        s_room = 0;
    }
    // Read ahead: 300 textures, room for all; the game's own "I need this one" takes them, and what it asks for itself goes first
    {
        const uint32_t V = 0x02300000u, Q = 0x02340000u, F = 0x02350000u, B = 0x02370000u, TN = 0x02380000u, kWord = 0x023A0000u;
        const uint32_t kAsk = P->rel == GT5_REL_AS201 ? 0xAB2C74u : P->rel == GT5_REL_211 ? 0x8C094Cu : P->rel == GT5_REL_217 ? 0x8C2A90u : 0x9418C0u;
        constexpr uint32_t kAll = 300;
        std::vector<uint32_t> in;                               // the keys that are in the store
        auto key = [](uint32_t i) { return 0x1000u + i * 37u; };
        auto lists = [&] {                                      // the store's lists of what is there, anew
            for (uint32_t l = 0; l < 32; l++) wr(V + 16 + 80 * l + 36, V + 16 + 80 * l + 40);
            std::sort(in.rbegin(), in.rend());
            for (uint32_t i = 0; i < in.size(); i++) {
                const uint32_t t = TN + 64 * i, l = V + 16 + 80 * (in[i] >> 7 & 31);
                const uint32_t which = (in[i] - 0x1000u) / 37u;
                wr(t, in[i]); wr(t + 4, 0x100 + which); wr(t + 16, Q + 0x40 + 32 * which); wr16(t + 28, 0);
                wr(t + 32, l); wr(t + 36, rd(l + 36)); wr(l + 36, t);
            }
        };
        auto make = [&](uint32_t memory) {
            memset(vm_base + V, 0, 0x40000); memset(vm_base + Q, 0, 0x10000); memset(vm_base + F, 0, 0x50000); in.clear();
            wr16(Q + 22, (int)kAll); wr(Q + 28, Q + 0x40);
            for (uint32_t i = 0; i < kAll; i++) {
                const uint32_t e = Q + 0x40 + 32 * i, large = F + 32 * i;
                wr(e + 4, 0x100 + i); wr(e + 24, large); wr(large, B + 16 * i); wr(large + 12, 0x20000); wr(B + 16 * i + 4, key(i));
            }
            vm_base[V + 0xACC] = 1; wr(V + 0xAB0, memory); wr(V + 0xABC, Q);
            wr(V + 0xA4C, V + 0xA50); wr(V + 0xA58, V + 0xA40);           // nothing asked for: as the game itself makes it
            wr(V + 0xA64, B + 0x4000); wr(V + 0xA68, B + 0x4000 + 4 * 64); wr(V + 0xA6C, B + 0x4000 + 4 * 64);
            for (uint32_t i = 0; i < 64; i++) wr(B + 0x4000 + 4 * i, B + 0x5000 + 16 * i);
            lists();
        };
        auto first = [&] { return rd(V + 0xA4C); };
        auto queued = [&] { int n = 0; for (uint32_t q = first(); q != V + 0xA50 && q && n < 100; q = rd(q + 12)) n++; return n; };
        auto round = [&] { c = ppu_context(); c.gpr[1] = 0x0FF00000u; c.gpr[2] = P->toc; c.gpr[3] = V; return gt5_pre_tex_round(&c); };
        auto serve = [&] {                                      // the store's thread: the first of the queue is read
            const uint32_t q = first(); if (q == V + 0xA50) return;
            in.push_back(rd(q)); wr(rd(q + 8) + 12, rd(q + 12)); wr(rd(q + 12) + 8, rd(q + 8));
            const uint32_t end = rd(V + 0xA68); wr(end, q); wr(V + 0xA68, end + 4);
            lists();
        };
        make(kAll * 0x20400u); wr(kWord, V);
        round();
        const bool one = queued() == 1 && (rd(first() + 4) >> 16) == 0xFFFF;
        check("one that isn't there is asked for, behind everything else", one && !ppc_stop);
        call(kAsk, {kWord, Q + 0x40 + 32 * 250, 0x7F});
        check("... what the game asks for itself comes right after it: the first is being read", queued() == 2 && rd(rd(first() + 12)) == key(250) && !ppc_stop);
        round(); check("... and nothing more is asked for in the meantime", queued() == 2);
        serve(); serve();
        const int64_t from = s_us;
        int most = 0, rounds = 0;
        for (; rounds < 3000 && in.size() < kAll; rounds++) { s_us += 16667; round(); most = std::max(most, queued()); serve(); }
        std::vector<uint32_t> had = in; std::sort(had.begin(), had.end());
        const bool once = std::adjacent_find(had.begin(), had.end()) == had.end();
        printf("  300 textures, one at a time: all there after %.1f s\n", (s_us - from) / 1e6);
        check("all 300 are read, each once, one at a time, at most 40 a second", in.size() == kAll && once && most == 1 && s_us - from > 7000000 && s_us - from < 12000000 && !ppc_stop);
        for (int i = 0; i < 300; i++) { s_us += 16667; round(); }
        check("all there: nothing is asked for any more", !queued());
        make(kAll * 0x10000u); s_us += 60000000;                 // memory for half of them
        for (int i = 0; i < 600; i++) { s_us += 16667; round(); }
        check("no room for all: the game's own choice stays", !queued());
        make(kAll * 0x20400u); wr(Q + 0x40 + 24, 0x00000010u); s_us += 60000000;    // a table that isn't one
        for (int i = 0; i < 60; i++) { s_us += 16667; round(); }
        check("a table it doesn't know: nothing is asked for", !queued() && !ppc_stop);
        make(kAll * 0x20400u); vm_base[V + 0xACC] = 0; s_us += 60000000;
        for (int i = 0; i < 60; i++) { s_us += 16667; round(); }
        check("a store that isn't in use is left alone", !queued());
        make(kAll * 0x20400u); s_us += 60000000;                 // reads that never arrive: once through, then half a minute of peace
        int asked = 0;
        for (int i = 0; i < 1200; i++) { s_us += 16667; round(); if (queued()) { asked++; const uint32_t q = first(); wr(V + 0xA4C, V + 0xA50); wr(V + 0xA58, V + 0xA40); const uint32_t end = rd(V + 0xA68); wr(end, q); wr(V + 0xA68, end + 4); } }
        check("reads that never arrive are asked for once, not again and again", asked == (int)kAll);
    }
    // Madrid's 1227 textures come into a store with 1024 places: the game's own code, without and with more places; thrown out; again, to 4000
    for (int with = 0; with < 2; with++) {
        const uint32_t V = 0x02350000u;
        auto empty = [&] {
            memset(vm_base + S, 0, 0x60000);
            for (uint32_t l = 0; l < 32; l++) { wr(S + 80 * l + 36, S + 80 * l + 40); wr(S + 80 * l + 72, S + 80 * l); }
            for (uint32_t i = 0; i < 1024; i++) wr(V + 4 * i, N + 40 * i);
            wr(S + 0xA04, V); wr(S + 0xA08, V + 4096); wr(S + 0xA0C, V + 4096);
            wr(S + 0xA20, S + 0x4000); wr(S + 0x4004, 64); wr(S + 0x4014, S + 0x5000);
        };
        auto put = [&](uint32_t from, uint32_t to) {
            for (uint32_t i = from; i < to && !ppc_stop; i++) {
                c = ppu_context(); c.gpr[1] = 0x0FF00000u; c.gpr[2] = P->toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200;
                c.gpr[3] = S; c.gpr[4] = (i * 2654435761u) >> 1; c.gpr[5] = 0x100 + i; c.gpr[6] = J; c.gpr[7] = i; c.gpr[8] = i;
                if (with && gt5_pre_tex_note(&c)) continue;
                ppc_run(tex_note(), &c);
                if (rd(4)) return;                               // address 0 has been written to
            }
        };
        auto count = [&] {                                       // every one once, in order, both ways round
            std::map<uint32_t, int> had;
            bool good = true;
            int n = 0;
            for (uint32_t l = 0; l < 32; l++) {
                uint32_t before = S + 80 * l, last = 0;
                for (uint32_t t = rd(before + 36); t != S + 80 * l + 40; t = rd(t + 36)) {
                    if (++n > 9000 || !t) return -1;
                    good &= !had[t]++ && rd(t + 32) == before && (rd(t) >> 7 & 31) == l && rd(t) >= last;
                    before = t; last = rd(t);
                }
                good &= rd(S + 80 * l + 72) == before;
            }
            return good ? n : -1;
        };
        memset(vm_base, 0, 64);
        empty(); put(0, 1227);
        if (!with) { check("the game itself writes the 1025th texture to address 0", rd(4) == 0x100 + 1024); memset(vm_base, 0, 64); continue; }
        check("1227 textures in a store made for 1024: all there, nothing at address 0", count() == 1227 && !rd(4) && !ppc_stop);
        for (uint32_t l = 0; l < 32; l++) for (uint32_t t = rd(S + 80 * l + 36); t != S + 80 * l + 40; t = rd(t + 36)) wr16(t + 28, 100);
        c = ppu_context(); c.gpr[1] = 0x0FF00000u; c.gpr[2] = P->toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200; c.gpr[3] = S; c.gpr[4] = J + 0x300; c.gpr[5] = 60; c.gpr[6] = 300;
        ppc_run(P->clean, &c);
        const int left = count();
        put(2000, 2300);
        check("300 thrown out, 300 others in their places", left == 927 && count() == 1227 && !rd(4) && !ppc_stop);
        c = ppu_context(); c.gpr[1] = 0x0FF00000u; c.gpr[2] = P->toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200; c.gpr[3] = S; c.gpr[4] = J + 0x300; c.gpr[5] = 0; c.gpr[6] = 0xFFFFFFFFu;
        for (uint32_t l = 0; l < 32; l++) for (uint32_t t = rd(S + 80 * l + 36); t != S + 80 * l + 40; t = rd(t + 36)) wr16(t + 28, 100);
        ppc_run(P->clean, &c);
        check("all of them thrown out: 1227 places are free, the list of them has grown", count() == 0 && (rd(S + 0xA08) - rd(S + 0xA04)) / 4 == 1227 && !ppc_stop);
        empty(); put(0, 4096);
        check("the store made anew: 4096 fit", count() == 4096 && !rd(4) && !ppc_stop);
        put(5000, 5003);
        check("three more: left out, and nothing at address 0", count() == 4096 && !rd(4) && !ppc_stop);
    }
    for (int with = 0; with < 2; with++) {
        memset(vm_base + J, 0, 0x100); wr(J + 0x80, 0x80000000u); wr(J + 0x84, 0x08000000u);
        c = ppu_context(); c.gpr[1] = 0x0FF00000u; c.gpr[2] = P->toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200; c.gpr[3] = J; c.gpr[4] = J + 0x80; c.gpr[5] = 0x80; c.gpr[6] = 0x800;
        if (with) gt5_pre_tex_table(&c);
        ppc_run(tex_table(), &c);
        uint32_t n = 1;                                          // the one in use from the start: all of the memory
        for (uint32_t e = rd(J + 0x20); e && n < 20000; e = rd(e + 12)) n++;
        check(with ? "the account of the memory has 8192 entries now" : "the account of the memory: the game's own 2048 entries", n == (with ? 8192u : 2048u) && rd(J + 4) == n && rd(rd(J + 0x18) + 4) == 0x08000000u && !ppc_stop);
    }
    check("every read begun under the loader's lock, and the lock is free again", !s_open_reads && !s_held);
    check("the interpreter ran through", !ppc_stop);
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad != 0;
}
