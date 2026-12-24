// test_memwatch.cpp - the game's own allocators, run from its executable, with the watch and the net (src/gt5_memwatch.cpp) and the
// larger heap (src/gt5_memroom.cpp) on them. No game, no window.
// Build: clang++ -std=c++20 -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_memwatch.cpp ../src/gt5_memwatch.cpp
// ../src/gt5_memroom.cpp ../src/gt5_raceroom.cpp ../src/gt5_scenery.cpp ../src/gt5_find.cpp; run: test_memwatch EBOOT.elf (one process a run). Exit 0 = all right.
// Faults put in on purpose: MEMTEST_FAULT=1 the hooks are left out, 2 a piece is written over the next one's header. The run must fail with either.
#include <algorithm>
#include <functional>
#include <iterator>
#include <map>
#include <stdlib.h>
#include <string>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <sys/mman.h>
#endif
#include "ppc_run.h"
#include "../src/gt5_find.h"
#include "../src/gt5_memroom.h"
#include "../src/gt5_memwatch.h"

extern "C" { uint8_t* vm_base; }
static int s_forgotten;
extern "C" void rsx_scene_forget(uint32_t, uint32_t) { s_forgotten++; }            // the renderer's kept scene (libs/video/rsx_scene.c)
static void (*s_loaded[8])(void); static int s_loaded_n;
extern "C" void ps3_on_loaded(void (*fn)(void)) { s_loaded[s_loaded_n++] = fn; }
extern "C" void cellGcmSetIoRoom(uint32_t) {}
extern "C" void cellGcmSetLocalSize(uint32_t) {}
extern "C" int gt5_ppu_hook_in_build(const char*, unsigned*, int*) { return 1; }
extern "C" uint32_t gcm_io_offset_to_ea(uint32_t) { return 0; }
#define HOOK(n) extern "C" void gt5_hook_##n(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t);
#define PRE(n) extern "C" int gt5_pre_##n(ppu_context*);
extern "C" int gt5_raceroom_gfx_short(void);
HOOK(mem_pair) PRE(race_plan) PRE(race_plan_again) HOOK(race_plan) HOOK(race_plan_again) HOOK(mem_largest) HOOK(mem_gfx_largest)
HOOK(mem_main) HOOK(mem_scene) HOOK(mem_gfx) HOOK(mem_list) HOOK(mem_graphics) PRE(mem_scene_free) PRE(mem_scene_end) PRE(mem_gfx_free) PRE(mem_gfx_end) PRE(mem_pair)

struct Hook { void (*after)(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t); int (*pre)(ppu_context*); };
static std::map<uint32_t, Hook> s_hooks;
static int s_bad, s_fault;
static uint32_t s_last_list;
static void check(const std::string& what, bool ok) { if (!ok) s_bad++; if (!ok || getenv("MEMTEST_ALL")) printf("  %-88s %s\n", what.c_str(), ok ? "ok" : "WRONG"); }

// Where things are in each release (1.00 Europe, 1.00 Asia, 2.01 Asia, 2.11, 2.17)
struct Place { int rel; uint32_t main, scene, scene_free, scene_end, gfx, gfx_free, gfx_end, list, graphics, pair, start, scene_make, gfx_make, alloc, free_, list_add, gfx_wrap, race, largest, gfx_largest, course, course_end, car_gfx; };
static const Place kPlaces[] = {
    {GT5_REL_EU100, 0xC091B8, 0xBEA324, 0xBEA974, 0xBEA214, 0xF5A5BC, 0xF5A908, 0xF5ABD8, 0xCE9448, 0xCE9D74, 0x58F780, 0xC0A5F8, 0xBEA27C, 0xF5AC40, 0xC09864, 0xC09760, 0xCE9324, 0x58DF54, 0x170080, 0xBEA8A4, 0xEACD44, 0x46AD88, 0x46C630, 0x84},
    {GT5_REL_AS100, 0xC091B8, 0xBEA324, 0xBEA974, 0xBEA214, 0xF5A5BC, 0xF5A908, 0xF5ABD8, 0xCE9448, 0xCE9D74, 0x58F784, 0xC0A5F8, 0xBEA27C, 0xF5AC40, 0xC09864, 0xC09760, 0xCE9324, 0x58DF58, 0x170080, 0xBEA8A4, 0xEACD44, 0x46AD8C, 0x46C634, 0x84},
    {GT5_REL_AS201, 0xCF44EC, 0xCD299C, 0xCD2FEC, 0xCD288C, 0x106DC0C, 0x106DB50, 0x106DCA0, 0xDDDEA8, 0xDDE7C8, 0x6267E4, 0xCF49DC, 0xCD28F4, 0x106DD08, 0xCF5968, 0xCF5858, 0xDDDD84, 0x625C3C, 0x195398, 0xCD2F1C, 0x100F8D0, 0x4FA810, 0x4FB8D0, 0x88},
    {GT5_REL_211, 0xABEA64, 0xA9EDB8, 0xA9F3CC, 0xA9ECA0, 0xDDBF7C, 0xDDBECC, 0xDDC004, 0xBB04D4, 0xBB0DD8, 0x4EEEB8, 0xABEF58, 0xA9ED08, 0xDDC0A0, 0xABFDF8, 0xABFCF0, 0xBB03B0, 0x4EE460, 0x176C44, 0xA9F308, 0xD7FB74, 0xD83D38, 0xD84B44, 0x88},
    {GT5_REL_217, 0xAC0BA8, 0xAA0EFC, 0xAA1510, 0xAA0DE4, 0xDDE094, 0xDDDFE4, 0xDDE11C, 0xBB2614, 0xBB2F18, 0x4F0A8C, 0xAC109C, 0xAA0E4C, 0xDDE1B8, 0xAC1F3C, 0xAC1E34, 0xBB24F0, 0x4F0034, 0x176DD8, 0xAA144C, 0xD81C8C, 0xD85E50, 0xD86C5C, 0x88},
};
static const Place* P;
static uint32_t s_toc;

static uint32_t s_obj;                                        // what r30 and r31 hold meanwhile
static uint64_t ppu_call(uint32_t code, uint32_t lr, std::vector<uint64_t> a)
{
    static ppu_context c;
    c = ppu_context();
    c.gpr[1] = 0x0FF00000u; c.gpr[2] = s_toc; c.gpr[13] = 0x10F07000u; c.lr = lr; c.gpr[30] = c.gpr[31] = s_obj;
    wr(0x0FF00000u, 0); wr(0x0FF00004u, 0x0FF00100u);            // a frame above, as every caller has
    wr(0x0FF00100u, 0); wr(0x0FF00104u, 0);
    for (size_t i = 0; i < a.size(); i++) c.gpr[3 + i] = a[i];
    ppc_call(code, &c);
    return c.gpr[3];
}
extern "C" uint64_t ppu_guest_call_ct(uint32_t code, uint32_t toc, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t, uint64_t, uint64_t, uint64_t)
{
    ppu_context c = ppu_context();
    static int deep;
    c.gpr[1] = 0x0FE80000u - 0x8000u * (uint32_t)deep; c.gpr[2] = toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200;
    c.gpr[3] = a0; c.gpr[4] = a1; c.gpr[5] = a2; c.gpr[6] = a3;
    deep++; ppc_call(code, &c); deep--;
    return c.gpr[3];
}

static unsigned s_sleeps;
static bool ppc_enter(uint32_t to, ppu_context* c)
{
    // An import (li r12,0; oris r12; lwz r12): the system's functions. Locks and maps say 0, "all right".
    if (rd(to) == 0x39800000u && rd(to + 4) >> 16 == 0x658Cu) {
        if ((uint32_t)c->gpr[5] >= 0x0FE00000u && (uint32_t)c->gpr[5] < 0x0FF00000u && ((uint32_t)c->gpr[3] == 0x10000 || (uint32_t)c->gpr[3] == 0x100000)) wr((uint32_t)c->gpr[5], 0x1234);   // allocate_memory: an id
        wr((uint32_t)c->gpr[1] + 0x28, (uint32_t)(c->gpr[2] >> 32)); wr((uint32_t)c->gpr[1] + 0x2C, (uint32_t)c->gpr[2]);      // the stub keeps r2 there, the caller takes it back
        c->gpr[3] = 0;
        return true;
    }
    if (const char* t = getenv("MEMTEST_TRACE")) { static int n; if (n++ < atoi(t)) printf("  call %08X (%llX %llX %llX %llX) toc %X from %08X\n", to, (unsigned long long)c->gpr[3], (unsigned long long)c->gpr[4], (unsigned long long)c->gpr[5], (unsigned long long)c->gpr[6], (unsigned)c->gpr[2], (unsigned)c->lr); }
    if (to == P->list) s_last_list = (uint32_t)c->gpr[3];
    const auto h = s_fault == 1 ? s_hooks.end() : s_hooks.find(to);
    if (h == s_hooks.end()) return false;
    const uint64_t a[4] = {c->gpr[3], c->gpr[4], c->gpr[5], c->gpr[6]};
    if (h->second.pre && h->second.pre(c)) return true;
    ppc_run(to, c);
    if (h->second.after) h->second.after(c, a[0], a[1], a[2], a[3]);
    return true;
}
static uint32_t s_area = 0x40000000u;
static bool ppc_syscall(ppu_context* c)
{
    switch ((uint32_t)c->gpr[11]) {
    case 330: { const uint32_t z = (uint32_t)c->gpr[3]; if (z == 0x20000000u) { wr((uint32_t)c->gpr[6], 0x60000000u); } else { wr((uint32_t)c->gpr[6], s_area); s_area = 0x80000000u; } break; }
    case 352: wr((uint32_t)c->gpr[3], 0x10000000u); wr((uint32_t)c->gpr[3] + 4, 0x0C000000u); break;
    case 141: if (++s_sleeps > 50) { ppc_stop = true; } break;        // "no memory": it would sleep and ask again without an end
    default: break;
    }
    c->gpr[3] = 0;
    return true;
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
static uint32_t toc_near(uint32_t code)         // of the nearest descriptor before it, among the program's own (1.00 and 2.01 have several)
{
    static const uint32_t kTocs[] = {0x01846AF0, 0x0185682C, 0x01866624, 0x018765B0, 0x01856824, 0x0186661C, 0x018765A8, 0x019DE220, 0x019EE198, 0x019FE194,
                                     0x01A0E070, 0x01A1DEE4, 0x017727C8, 0x017727E0};
    const gt5_find_segs* s = gt5_find_segments();
    uint32_t best = 0, toc = 0;
    for (uint32_t a = s->data_lo; a + 8 <= s->data_hi; a += 4) {
        const uint32_t c = rd(a), t = rd(a + 4);
        if (c <= code && c > best && c >= s->code_lo && !(c & 3u) && std::find(std::begin(kTocs), std::end(kTocs), t) != std::end(kTocs)) { best = c; toc = t; }
    }
    return toc;
}

int main(int argc, char** argv)
{
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f) { printf("test_memwatch EBOOT.elf\n"); return 1; }
    std::vector<uint8_t> d;
    fseek(f, 0, SEEK_END); d.resize((size_t)ftell(f)); fseek(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 1;
    fclose(f);
    if (const char* e = getenv("MEMTEST_FAULT")) s_fault = atoi(e);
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
    if (!P) { printf("another release\n"); return 1; }
    printf("%s\n", gt5_find_release_name());
    s_hooks = {{P->main, {gt5_hook_mem_main, nullptr}}, {P->scene, {gt5_hook_mem_scene, nullptr}}, {P->gfx, {gt5_hook_mem_gfx, nullptr}},
               {P->list, {gt5_hook_mem_list, nullptr}}, {P->graphics, {gt5_hook_mem_graphics, nullptr}}, {P->scene_free, {nullptr, gt5_pre_mem_scene_free}},
               {P->scene_end, {nullptr, gt5_pre_mem_scene_end}}, {P->gfx_free, {nullptr, gt5_pre_mem_gfx_free}}, {P->gfx_end, {nullptr, gt5_pre_mem_gfx_end}},
               {P->largest, {gt5_hook_mem_largest, nullptr}}, {P->gfx_largest, {gt5_hook_mem_gfx_largest, nullptr}}};
    for (int i = 0; i < s_loaded_n; i++) s_loaded[i]();
    gt5_memwatch_state st;

    // ---- 1. the main heap, made and filled by the game's own code
    s_toc = toc_near(P->start);
    if (getenv("MEMTEST_ALL")) printf("  toc %08X (start-up), %08X (allocate)\n", s_toc, toc_near(P->alloc));
    ppu_call(P->start, 0x10200, {});
    const uint32_t TOC_MAIN = toc_near(P->alloc);
    s_toc = TOC_MAIN;
    const uint32_t first = (uint32_t)ppu_call(P->alloc, 0x10200, {16, 100});
    check("the heap answers", !ppc_stop && first >= 0x60000000u && first < 0x80000000u);
    gt5_memwatch_look(); gt5_memwatch_numbers(&st);
    const uint64_t used0 = st.main_used;
    check("the heap has room for 488 MB", st.main_size == 0x1E800000u);
    check("and little of it is used", used0 && used0 < 8u << 20);
    std::vector<uint32_t> big;
    uint32_t top = 0; bool overlap = false;
    for (int i = 0; i < 600; i++) {
        const uint32_t p = (uint32_t)ppu_call(P->alloc, 0x10200, {128, 0x100000});
        if (!p || ppc_stop || p >= 0xB8000000u) { if (p) check("full: the last memory answers", p < 0xC0000000u); break; }
        for (uint32_t q : big) overlap |= p < q + 0x100000 && q < p + 0x100000;
        for (uint32_t k : {0u, 0xFFFF0u}) wr(p + k, p + k);        // its two ends
        big.push_back(p); top = std::max(top, p + 0x100000);
    }
    printf("  %zu pieces of 1 MB fitted, up to %08X\n", big.size(), top);
    check("more than 480 pieces of 1 MB fit (a console's size: 255 at the most)", big.size() > 480);
    check("no two overlap, all inside the 512 MB", !overlap && top <= 0x80000000u);
    bool kept = true;
    for (uint32_t p : big) for (uint32_t k : {0u, 0xFFFF0u}) kept &= rd(p + k) == p + k;
    check("what was written into them is still there", kept);
    gt5_memwatch_look(); gt5_memwatch_numbers(&st);
    check("the watch counted them", st.main_used == used0 + ((uint64_t)big.size() << 20));
    for (uint32_t p : big) ppu_call(P->free_, 0x10200, {p});
    gt5_memwatch_look(); gt5_memwatch_numbers(&st);
    check("all given back", st.main_used == used0);

    // ---- 2. where does a caller look at the answer? Every call in this executable
    const gt5_find_segs* seg = gt5_find_segments();
    int n[2][3] = {{0}}; std::vector<uint32_t> blind[2], looking[2];
    for (uint32_t a = seg->code_lo; a + 4 <= seg->code_hi; a += 4) {
        const uint32_t w = rd(a);
        if (w >> 26 != 18 || !(w & 1)) continue;
        const uint32_t t = gt5_find_call_target(a);
        for (int k = 0; k < 2; k++) if (t == (k ? P->gfx_wrap : P->scene)) {
            const int l = gt5_memwatch_looks(a + 4);
            n[k][l]++; (l ? looking : blind)[k].push_back(a + 4);
        }
    }
    printf("  calls for memory of a scene: %d never look at the answer, %d look, %d hand it on; for graphics memory %d, %d, %d\n", n[0][0], n[0][1], n[0][2], n[1][0], n[1][1], n[1][2]);
    for (const uint32_t queue : {0x00C48F78u, 0x00D3B554u, 0x00B11DE4u, 0x00B13F24u})       // the LAN message queue: works out answer + 4 first, then looks
        if (gt5_find_call_target(queue - 4) == P->scene) check("the LAN message queue looks at the answer: it may drop a message, as in the game itself", gt5_memwatch_looks(queue) == 1);
    check("both kinds of callers are found", n[0][0] > 5 && n[0][1] > 5 && n[1][0] > 5);
    if (blind[0].empty() || looking[0].empty() || blind[1].empty()) { printf("FAILED\n"); return 1; }

    // ---- 3. a scene's heap: filled, then one more
    const uint32_t H = 0x02100000u, SIZE = 0x100000u, area = (uint32_t)ppu_call(P->alloc, 0x10200, {128, SIZE});
    s_toc = toc_near(P->scene_make);
    ppu_call(P->scene_make, 0x10200, {H, area, SIZE});
    std::vector<uint32_t> in;
    for (int i = 0; i < 100; i++) {
        const uint32_t p = (uint32_t)ppu_call(P->scene, looking[0][0], {H, 30000, 128});
        if (!p) break;
        in.push_back(p); memset(vm_base + p, 0x5A, 30000);
    }
    printf("  a scene of 1 MB took %zu pieces of 30,000 bytes\n", in.size());
    check("a caller that looks still gets 0 when the scene is full", in.size() == 34 || in.size() == 33);
    if (s_fault == 2) wr(in[4] - 12, 0x12345678);              // its header lies in the 16 bytes before it: {before, next, -1 when used, ..}
    for (int i = 0; i < 4; i++) gt5_memwatch_look();
    gt5_memwatch_numbers(&st);
    check("no piece's header is written over", !st.damaged);
    const uint64_t used1 = st.main_used;
    check("it was counted as one that looks", st.failed == 1 && st.looked == 1 && !st.netted);
    std::vector<uint32_t> lent;
    for (int i = 0; i < 5; i++) lent.push_back((uint32_t)ppu_call(P->scene, blind[0][(size_t)i % blind[0].size()], {H, 200000, 128}));
    bool good = true;
    for (uint32_t p : lent) good &= p >= 0x60000000u && p < 0x7E800000u && !(p & 127u) && (p < area || p >= area + SIZE);
    check("one that never looks gets a piece of the main heap", good);
    for (uint32_t p : lent) if (p) memset(vm_base + p, 0xA5, 200000);
    gt5_memwatch_look(); gt5_memwatch_numbers(&st);
    check("five pieces lent, the main heap knows them", st.netted == 5 && st.lent == 5 && st.main_used >= used1 + 5 * 200000);
    bool whole = true;
    for (uint32_t p : in) for (int k = 0; k < 30000; k += 997) whole &= vm_base[p + (uint32_t)k] == 0x5A;
    check("nothing in the scene was touched", whole);
    ppu_call(P->scene_free, 0x10200, {H, lent[1]});
    ppu_call(P->scene_free, 0x10200, {H, in[2]});
    gt5_memwatch_numbers(&st);
    check("one given back by the game goes back to the main heap", st.lent == 4);
    const uint32_t again = (uint32_t)ppu_call(P->scene, blind[0][0], {H, 30000, 128});
    check("a piece of the scene's own given back is used again", again == in[2]);
    // One place in the code, again and again: 1024 pieces at once, or 64 MB, then it hears what the game itself would have told it
    int got = 0, none = 0;
    while (ppu_call(P->scene, blind[0][0], {H, 1024, 128})) if (++got > 3000) break;        // what is left of the scene, then the net
    for (int i = 0; i < 100; i++) none += !ppu_call(P->scene, blind[0][0], {H, 1024, 128});
    gt5_memwatch_numbers(&st);
    check("one place gets no more than 1024 pieces from the net at a time", none == 100 && got >= 1000 && got < 1100 && st.lent >= 1024 && st.lent <= 1030);
    check("another place still does", ppu_call(P->scene, blind[0].back(), {H, 1024, 128}) != 0);
    int large = 0;
    while (large < 20 && ppu_call(P->scene, blind[0][blind[0].size() / 2], {H, 20u << 20, 128})) large++;
    check("nor more than 64 MB", large == 3);
    ppu_call(P->scene_end, 0x10200, {H});
    s_toc = TOC_MAIN; ppu_call(P->free_, 0x10200, {area});
    gt5_memwatch_look(); gt5_memwatch_numbers(&st);
    check("the scene ends: all of them are back, the main heap is as before", st.lent == 0 && st.main_used == used0);

    // ---- 4. the same for graphics memory. Its lists are made by hand: a store of 64 records, one free piece
    s_toc = toc_near(P->graphics);
    ppu_call(P->graphics, blind[1][0], {128, 128});                     // nothing there yet: says where the list is
    const uint32_t L = s_last_list, R = 0x02200000u;
    check("graphics memory's list found", L > 0x01000000u && L < 0x02000000u);
    wr(0x02210000u, R);
    for (uint32_t i = 0; i < 64; i++) wr(R + 32 * i + 8, i < 63 ? R + 32 * (i + 1) : 0);
    wr(L, 0x02210000u);
    ppu_call(P->list_add, 0x10200, {L, 0xC0000000u, 0x1F800000u, 0});
    const uint32_t G = 0x02300000u, garea = (uint32_t)ppu_call(P->graphics, 0x10200, {0x400000, 128});
    check("a piece of graphics memory", garea == 0xC0000000u);
    gt5_memwatch_look(); gt5_memwatch_numbers(&st);
    check("the watch counts it: 504 MB, 4 used", st.gfx_size == 0x1F800000u && st.gfx_used == 0x400000u);
    s_toc = toc_near(P->gfx_make);
    ppu_call(P->gfx_make, 0x10200, {G, garea, 0x400000});
    s_toc = toc_near(P->gfx);
    std::vector<uint32_t> gin;
    uint32_t p = 0;
    for (int i = 0; i < 40; i++) { p = (uint32_t)ppu_call(P->gfx, blind[1][0], {G, 0x40000, 128}); if (!p || p >= garea + 0x400000u) break; gin.push_back(p); }
    check("the scene's graphics heap took 16 pieces of 256 KB", gin.size() == 16);
    check("the next one comes from graphics memory itself", p >= 0xC0400000u && p < 0xDE000000u);
    gt5_memwatch_look(); gt5_memwatch_numbers(&st);
    check("lent, and graphics memory knows it", st.lent == 1 && st.gfx_used == 0x440000u);
    ppu_call(P->gfx_free, 0x10200, {G, p});
    gt5_memwatch_look(); gt5_memwatch_numbers(&st);
    check("and given back", st.lent == 0 && st.gfx_used == 0x400000u);
    p = (uint32_t)ppu_call(P->gfx, blind[1][0], {G, 0x20000000u, 128});   // more than there is
    check("more than there is anywhere: not address 0 and nobody else's", p == 0 || (p >= 0xB8000000u && p < 0xC0000000u));

    // ---- 5. a scene's size when it is made
    ppu_context c = ppu_context();
    auto pair = [&](uint32_t from, uint32_t m, uint32_t g, uint32_t vm) { c.lr = from; c.gpr[4] = (uint64_t)m << 32 | g; c.gpr[5] = vm; gt5_pre_mem_pair(&c); return c.gpr[4]; };
    gt5_memwatch_look();
    check("a course view of 50 + 90 MB gets 75 + 135", pair(0x10000 + 0x300000, 50u << 20, 90u << 20, 0) == ((uint64_t)(75u << 20) << 32 | 135u << 20));
    check("a race's own scenes keep the plan's sizes", pair(P->race, 50u << 20, 90u << 20, 0) == ((uint64_t)(50u << 20) << 32 | 90u << 20));
    check("one in the page file keeps its size", pair(0x310000, 8u << 20, 0, 1) == (uint64_t)(8u << 20) << 32);
    check("one that wouldn't leave room keeps its size", pair(0x310000, 400u << 20, 400u << 20, 0) == ((uint64_t)(400u << 20) << 32 | 400u << 20));

    check("the renderer is told when a scene is made or ends", s_forgotten > 0);

    // ---- 6. a race's plan (src/gt5_raceroom.cpp), and what the course takes of it
    const uint32_t RACE = 0x02500000u, HOLD = 0x02510000u, M = 1u << 20, vt = gt5_find_vtable("N11GTFramework9Organizer4ImplE");
    check("the race's class", vt != 0);
    wr(RACE, vt + 8); wr(HOLD, RACE); wr(RACE + 0x70, 0x5840000); wr(RACE + 0x74, 0x404000); wr(RACE + 0x80, 0x73B8000); wr(RACE + P->car_gfx, 0x1C0000);
    uint32_t at70 = 0;
    auto plan = [&](uint32_t obj, uint32_t cars, uint32_t all, uint32_t car) { c = ppu_context(); c.gpr[3] = obj; c.gpr[4] = cars; c.gpr[5] = all; c.gpr[6] = car; const int k = gt5_pre_race_plan(&c); at70 = rd(RACE + 0x70); gt5_hook_race_plan(&c, 0, 0, 0, 0); return k; };
    plan(HOLD, 12, 0, 0);
    check("12 cars: 195 MB more for the rest, a car half as much again", c.gpr[5] == 0x5840000u + 195 * M + 12 * 0x202000u && c.gpr[6] == 0x606000u);
    check("the same for graphics memory: 220 MB more", rd(RACE + 0x80) == 0x73B8000u + 220 * M + 12 * 0xE0000u && rd(RACE + P->car_gfx) == 0x2A0000u);
    check("the race's own amount stands there meanwhile, and the game's again afterwards", at70 == c.gpr[5] && rd(RACE + 0x70) == 0x5840000u);
    const uint32_t given[2] = {(uint32_t)c.gpr[5], (uint32_t)c.gpr[6]};
    plan(HOLD, 12, given[0], given[1]);
    check("made again with the amounts the game wrote down: the same, not raised twice", c.gpr[5] == given[0] && c.gpr[6] == given[1] && rd(RACE + P->car_gfx) == 0x2A0000u);
    plan(RACE, 4, 84 * M, 0);
    check("then 4 cars with their own amount: from the game's numbers, not added twice", c.gpr[5] == 279 * M + 4 * 0x202000u && rd(RACE + 0x80) == 0x73B8000u + 220 * M + 4 * 0xE0000u);
    c = ppu_context(); c.gpr[3] = HOLD; c.gpr[4] = 0; c.gpr[5] = 0; gt5_pre_race_plan_again(&c); gt5_hook_race_plan_again(&c, 0, 0, 0, 0);
    check("made again: the amount and a car's, one register lower", c.gpr[4] == 0x5840000u + 195 * M + 4 * 0x202000u && c.gpr[5] == 0x606000u);
    const uint64_t r5 = 77; c = ppu_context(); c.gpr[3] = 0x02520000u; c.gpr[5] = r5; gt5_pre_race_plan(&c);
    check("another object: nothing changed", c.gpr[5] == r5);
    // Too little in one piece: the game's own plan, also when it is handed the larger amounts again
    std::vector<uint32_t> hold;
    s_toc = TOC_MAIN;
    while (gt5_memwatch_largest() >= 170 * M) { const uint32_t p = (uint32_t)ppu_call(P->alloc, 0x10200, {128, 32 * M}); if (!p) break; hold.push_back(p); }
    plan(HOLD, 12, given[0], given[1]);
    check("not enough in one piece: the game's own plan", hold.size() > 2 && c.gpr[5] == 0x5840000u && c.gpr[6] == 0x404000u && rd(RACE + 0x80) == 0x73B8000u && rd(RACE + P->car_gfx) == 0x1C0000u);
    s_toc = TOC_MAIN; if (!hold.empty()) { ppu_call(P->free_, 0x10200, {hold.back()}); hold.pop_back(); }
    plan(HOLD, 12, 0, 0);
    check("a little more: a second track finds room, not every model", c.gpr[5] == 0x5840000u + 45 * M + 12 * 0x202000u && gt5_memwatch_largest() < 258 * M);
    s_toc = TOC_MAIN;
    for (uint32_t p : hold) ppu_call(P->free_, 0x10200, {p});
    plan(HOLD, 12, 0, 0);
    uint32_t ask[2] = {0, 0}, other = 0;
    for (uint32_t a = P->course; a < P->course_end; a += 4) for (int k = 0; k < 2; k++) if (rd(a) >> 26 == 18 && gt5_find_call_target(a) == (k ? P->gfx_largest : P->largest)) {
        bool minus = false;
        for (uint32_t i = 1; i < 9; i++) minus |= (rd(a + 4 * i) & 0xFC1FFFFFu) == 0x3803FF70u;
        if (minus) ask[k] = a + 4; else if (!k) other = a + 4;
    }
    check("the course asks for the largest free piece in both memories", ask[0] && ask[1]);
    const uint32_t C = 0x02600000u, rest = 0x280FC00u + 195 * M;                // 40.06 MB and 195
    s_toc = TOC_MAIN; uint32_t carea = (uint32_t)ppu_call(P->alloc, 0x10200, {128, rest});
    s_toc = toc_near(P->scene_make); ppu_call(P->scene_make, 0x10200, {C, carea, rest});
    gt5_raceroom_heap(C);
    auto take = [&](uint32_t n) { return (uint32_t)ppu_call(P->scene, blind[0][0], {C, n, 128}); };
    auto largest = [&](uint32_t from) { return (uint32_t)ppu_call(P->largest, from, {C}); };
    const uint32_t files = 8 * M + 400000;
    take(files);
    const uint32_t real = largest(0x10200), told = largest(ask[0]);
    printf("  the course's heap: %.1f MB free, it is told of %.1f\n", real / 1048576.0, told / 1048576.0);
    check("the course is told of what the game's own plan would have left", told == real - 195 * M && told > 30 * M && told < 33 * M);
    check("others hear the truth", !other || largest(other) == real);
    const uint32_t first_pieces = take((told - 0x90) / 0x12000 * 0x12000);
    const uint32_t second_files = take(files), told2 = largest(ask[0]), second_pieces = take((told2 - 0x90) / 0x12000 * 0x12000);
    printf("  a second track beside it is told of %.1f MB\n", told2 / 1048576.0);
    gt5_memwatch_numbers(&st);
    check("a second track beside the first gets as many pieces, in the same heap", told2 == told && second_files > carea && second_pieces > first_pieces && second_pieces < carea + rest && !st.lent);
    // A track whose size is known: r30 or r31 -> +0x20 -> +0x48 -> +4 its file, as where the course asks
    const uint32_t O = 0x02800000u, F = 0x02810000u, ST = 0x02811000u, LI = 0x02812000u, ID = 0x02820000u;
    wr(O + 0x20, O + 0x100); wr(O + 0x148, O + 0x200); wr(O + 0x204, F);
    wr(F + 12, 2u << 16); wr(F + 16, 1u << 16); wr(F + 48, 0x02840000u); wr(F + 172, ST);
    wr(ST + 4, 0x02850000u); wr(ST + 8, 0x12000); wr(ST + 12, LI); wr(ST + 28, 1u << 16); wr(LI, ID);
    for (uint32_t i = 0; i < 3000; i++) wr(ID + 4 * i, i);
    for (const uint32_t pieces : {900u, 1350u, 3000u}) {
        s_toc = TOC_MAIN; ppu_call(P->free_, 0x10200, {carea});                   // the race before is gone when the next one is planned
        plan(HOLD, 12, 0, 0); gt5_raceroom_heap(C);
        carea = (uint32_t)ppu_call(P->alloc, 0x10200, {128, rest});
        s_toc = toc_near(P->scene_make); ppu_call(P->scene_make, 0x10200, {C, carea, rest});
        wr(LI + 4, pieces << 16);
        s_obj = O;
        const uint32_t f1 = take(files), a1 = largest(0x10200), t1 = largest(ask[0]), p1 = take((t1 - 0x90) / 0x12000 * 0x12000), f2 = take(files), t2 = largest(ask[0]);
        const uint32_t p2 = take((t2 - 0x90) / 0x12000 * 0x12000), need = pieces * 0x12000u;
        printf("  a track of %u pieces (%.1f MB): %.1f MB free, it is told of %.1f, a second one of %.1f\n", pieces, need / 1048576.0, a1 / 1048576.0, t1 / 1048576.0, t2 / 1048576.0);
        check("all of it fits", t1 >= need + 5 * M && t1 < need + 8 * M);
        if (pieces < 3000) check("and a second track the same beside it", t2 == t1);
        else {
            check("too large for two: the second one finds what is left", t2 < 10 * M);
            ppu_call(P->scene_free, 0x10200, {C, p2}); ppu_call(P->scene_free, 0x10200, {C, p1}); ppu_call(P->scene_free, 0x10200, {C, f1});
            check("and all of it when the first one has gone", largest(ask[0]) == t1);
        }
        check("everything lies in the course's heap", f1 > carea && p1 > carea && f2 > carea && p2 > carea && p2 < carea + rest && !st.lent);
        s_obj = 0;
    }
    // Graphics memory: the textures of a track, as its file has them
    const uint32_t DD = 0x02700000u, TX = 0x02A00000u, TR = 0x02A01000u, TL = 0x02A20000u, rest_gfx = 94 * M + 220 * M, gfiles = 18 * M;
    auto gtake = [&](uint32_t n) { s_toc = toc_near(P->gfx); return (uint32_t)ppu_call(P->gfx, blind[1][0], {DD, n, 128}); };
    auto glargest = [&](uint32_t from) { s_toc = toc_near(P->gfx_largest); return (uint32_t)ppu_call(P->gfx_largest, from, {DD, 128}); };
    auto gfree = [&](uint32_t p) { s_toc = toc_near(P->gfx_free); ppu_call(P->gfx_free, 0x10200, {DD, p}); };
    wr(F + 72, TX); wr(TX + 20, 700); wr(TX + 28, TR);
    for (uint32_t i = 0; i < 700; i++) { wr(TR + 32 * i + 4, 0x2B00); wr(TR + 32 * i + 24, i % 7 ? TL + 16 * i : 0); }              // every seventh is there from the start
    for (const uint32_t all : {0u, 60u, 128u, 150u, 320u}) {
        const uint32_t each = all * M / 600u;
        for (uint32_t i = 0; i < 700; i++) wr(TL + 16 * i + 12, each - 0x2B00);
        plan(HOLD, 12, 0, 0);
        s_toc = toc_near(P->gfx_make); ppu_call(P->gfx_make, 0x10200, {DD, 0xC1000000u, rest_gfx});
        gt5_raceroom_heap(DD);
        s_obj = all ? O : 0;
        const uint32_t f1 = gtake(gfiles), a1 = glargest(0x10200), t1 = glargest(ask[1]);
        check("no track there: no waiting", !gt5_raceroom_gfx_short());
        const uint32_t p1 = gtake(t1 - 2 * M), shrt = (uint32_t)gt5_raceroom_gfx_short(), t2 = glargest(ask[1]);
        printf("  textures of %u MB: %.1f MB of graphics memory free, it is told of %.1f, a second track of %.1f%s\n", all, a1 / 1048576.0, t1 / 1048576.0, t2 / 1048576.0, shrt ? ": it waits" : "");
        if (!all) check("not known: as much as the game's own plan would have left", t1 == a1 - 220 * M && !shrt);
        else if (all < 300) check("all of them fit, and it is never less than the game's own plan", t1 >= all * M + 7 * M && t1 < std::max(all * M + 12 * M, a1 - 220 * M + 1) && shrt == (all > 130));
        else check("too many: as much as there is", t1 > a1 - 2 * M && t1 < a1 && shrt);
        gfree(p1);
        check("the first track gone: no more waiting", !gt5_raceroom_gfx_short() && f1);
        s_obj = 0;
    }
    // A course view beside the race and after it: it isn't the race's second track
    const uint32_t V = 0x02710000u, varea = (s_toc = TOC_MAIN, (uint32_t)ppu_call(P->alloc, 0x10200, {128, 75 * M}));
    gt5_raceroom_heap(C);
    auto view = [&](const char* when) {
        s_toc = toc_near(P->scene_make); ppu_call(P->scene_make, 0x10200, {V, varea, 75 * M});
        const uint32_t f = (uint32_t)ppu_call(P->scene, blind[0][0], {V, 8 * M, 128}), a = (uint32_t)ppu_call(P->largest, 0x10200, {V}), t = (uint32_t)ppu_call(P->largest, ask[0], {V});
        printf("  a course view %s: %.1f MB free, it is told of %.1f\n", when, a / 1048576.0, t / 1048576.0);
        return f && t == a && a > 60 * M;
    };
    check("a course view while the race is there takes what its own memory has", view("beside the race"));
    s_toc = toc_near(P->scene_end); ppu_call(P->scene_end, 0x10200, {C});
    check("and after the race", view("after the race"));
    s_toc = toc_near(P->scene_make); ppu_call(P->scene_make, 0x10200, {C, carea, rest});
    check("a scene in the race's old place too", largest(ask[0]) == largest(0x10200));
    s_toc = TOC_MAIN; ppu_call(P->free_, 0x10200, {varea});
    // The race's own heaps, as they are made: {main object, counter, graphics object, counter}, the heap at +8 of each
    plan(HOLD, 12, 0, 0);
    const uint32_t PL = 0x02730000u; wr(PL, C - 8); wr(PL + 8, DD - 8);
    for (const uint32_t maker : {0x00310000u, P->race}) {
        c = ppu_context(); c.gpr[3] = PL; c.gpr[4] = 50ull * M << 32 | 90 * M; c.lr = maker;
        gt5_pre_mem_pair(&c); gt5_hook_mem_pair(&c, PL, 0, 0, 0);
        check(maker == P->race ? "a heap a race has made is its own" : "a heap another scene has made isn't", (largest(ask[0]) < largest(0x10200)) == (maker == P->race));
    }
    // Too little graphics memory in one piece: the game's own plan for it, the larger one for main memory
    s_toc = toc_near(P->graphics);
    std::vector<uint32_t> ghold;
    while (gt5_memwatch_gfx_largest() >= 230 * M) { const uint32_t p = (uint32_t)ppu_call(P->graphics, 0x10200, {16 * M, 128}); if (!p) break; ghold.push_back(p); }
    plan(HOLD, 12, 0, 0);
    check("not enough graphics memory: its own plan, main memory's larger one", ghold.size() > 2 && rd(RACE + 0x80) == 0x73B8000u && rd(RACE + P->car_gfx) == 0x1C0000u && c.gpr[5] > 0x5840000u + 45 * M);
    if (ppc_stop) check("the interpreter ran through", false);
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad != 0;
}
