// test_memgfx.cpp - does the game know a place for all of its graphics memory? Its own graphics start-up, the table it fills there and
// its own "address -> offset", run from its executable, with the hook of src/gt5_memroom.cpp on it. Then the "wait here" jumps it writes
// where an SPU job is to put commands: do they stand there for all of main memory? No game, no window.
// Build: clang++ -std=c++20 -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_memgfx.cpp ../src/gt5_memroom.cpp ../src/gt5_find.cpp
// run: test_memgfx EBOOT.elf. Exit 0 = all right. MEMTEST_FAULT=1: the hooks are in the build but do nothing (the run must fail);
// 2: they aren't in the build (the game must keep its 256 MB of both); 3: only the one of the jumps does nothing (must fail).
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
#include "../src/gt5_memroom.h"

extern "C" { uint8_t* vm_base; }
static void (*s_loaded)(void);
static uint32_t s_told = 256u << 20;                          // what cellGcmGetConfiguration would say
static int s_bad, s_fault, s_ran, s_filled, s_jumps;
extern "C" void ps3_on_loaded(void (*fn)(void)) { s_loaded = fn; }
extern "C" void cellGcmSetIoRoom(uint32_t) {}
extern "C" void cellGcmSetLocalSize(uint32_t b) { s_told = b; }
extern "C" int gt5_ppu_hook_in_build(const char* n, unsigned*, int*) { return s_fault != 2 && (!strcmp(n, "mem_config") || !strcmp(n, "mem_jumps")); }
extern "C" uint32_t gcm_io_offset_to_ea(uint32_t io) { return io < gt5_memroom_heap() ? 0x60000000u + io : 0; }      // as in the game: block by block
extern "C" int gt5_pre_mem_jumps(ppu_context*);
extern "C" void gt5_hook_mem_config(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t);
static void check(const char* what, bool ok) { printf("  %-86s %s\n", what, ok ? "ok" : "WRONG"); if (!ok) s_bad++; }

// The graphics start-up, the part of it that asks the system, the function that fills the table, "address -> offset"; the toc; where
// the game works out the jumps' place (in the middle of a function) and the function that writes them
struct Place { int rel; uint32_t start, config, fill, offset, toc, wait, jumps; };
static const Place kPlaces[] = {
    {GT5_REL_EU100, 0xCEA5DC, 0xCF2720, 0xCE9F98, 0xCE5F80, 0x018765B0, 0xCDD93C, 0xCF1DE0},
    {GT5_REL_AS100, 0xCEA5DC, 0xCF2720, 0xCE9F98, 0xCE5F80, 0x018765A8, 0xCDD93C, 0xCF1DE0},
    {GT5_REL_AS201, 0xDDF03C, 0xDE7140, 0xDDE9EC, 0xDDAA54, 0x01A1DEE4, 0xDD22BC, 0xDE6800},
    {GT5_REL_211, 0xBB1658, 0xBB9710, 0xBB1008, 0xBACF44, 0x017727C8, 0xBA4654, 0xBB8DD0},
    {GT5_REL_217, 0xBB3798, 0xBBB850, 0xBB3148, 0xBAF084, 0x017727E0, 0xBA6794, 0xBBAF10},
};
static const Place* P;

// Only these run; whatever else they call says 0. The system's answer goes where the start-up wants it (r3: its frame + 0x9C).
static bool ppc_enter(uint32_t to, ppu_context* c)
{
    if (to == P->start || to == P->offset) return false;
    if (to == P->fill) { s_filled++; return false; }
    if (to == P->jumps) {                                      // the game's function goes on behind it: that is as far as it is run here
        if (s_fault == 1 || s_fault == 3 || !gt5_pre_mem_jumps(c)) ppc_run(to, c);
        s_jumps++;
        ppc_stop = true;
        return true;
    }
    if (to == P->config) {
        const uint64_t a[4] = {c->gpr[3], c->gpr[4], c->gpr[5], c->gpr[6]};
        s_ran++;
        ppc_run(to, c);
        if (s_fault != 1) gt5_hook_mem_config(c, a[0], a[1], a[2], a[3]);
        return true;
    }
    const uint32_t sp = (uint32_t)c->gpr[1], r3 = (uint32_t)c->gpr[3];
    wr(sp + 0x28, (uint32_t)(c->gpr[2] >> 32)); wr(sp + 0x2C, (uint32_t)c->gpr[2]);              // an import's stub keeps r2 there
    if (r3 == sp + 0x9C) { const uint32_t v[6] = {0xC0000000u, 0x60000000u, s_told, 0x100000u, 650000000u, 500000000u}; for (uint32_t i = 0; i < 6; i++) wr(r3 + 4 * i, v[i]); }
    c->gpr[3] = 0;
    return true;
}
static bool ppc_syscall(ppu_context* c) { c->gpr[3] = 0; return true; }
static uint64_t call(uint32_t code, uint64_t a0, uint64_t a1 = 0, uint64_t a2 = 0, uint64_t a3 = 0, uint64_t a4 = 0)
{
    ppu_context c = ppu_context();
    c.gpr[1] = 0x0FF00000u; c.gpr[2] = P->toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200;
    c.gpr[3] = a0; c.gpr[4] = a1; c.gpr[5] = a2; c.gpr[6] = a3; c.gpr[7] = a4;
    ppc_call(code, &c);
    return c.gpr[3];
}
// The table "address -> offset" reads: lwz rX,d(r2) or lis/addi in its first instructions.
static uint32_t table()
{
    uint32_t hi = 0;
    for (uint32_t a = P->offset; a < P->offset + 24; a += 4) {
        const uint32_t w = rd(a);
        if (w >> 26 == 32 && (w >> 16 & 31) == 2) return rd(P->toc + (uint32_t)(int32_t)(int16_t)w);
        if (w >> 26 == 15 && !(w >> 16 & 31)) hi = w << 16;
        if (w >> 26 == 14 && (w >> 16 & 31) && hi) return hi + (uint32_t)(int32_t)(int16_t)w;
    }
    return 0;
}

// 700 words at ea wait for a job; the jumps lead `away` words further. Right: one at the first word and one at every 128 bytes of where
// they lead, each to its own place there, and nothing else touched.
static uint32_t s_written;                                    // words of the last place that aren't what lay there before
static bool waits(uint32_t ea, uint32_t away)
{
    const uint32_t kWords = 700, kWriter = 0x02000100u, kFrame = 0x02001000u, kOld = 0x0BADF00Du;
    for (uint32_t i = 0; i < kWords + 64; i++) wr(ea - 128 + 4 * i, kOld);
    wr(kWriter, ea); wr(kWriter + 4, ea + 0x10000); wr(kWriter + 8, ea); wr(kWriter + 12, 0);
    wr(kFrame + 0xD8, 0); wr(kFrame + 0xDC, kWords * 4);       // how much, as the function has it: in bytes
    ppu_context c = ppu_context();
    c.gpr[1] = 0x0FF00000u; c.gpr[2] = P->toc; c.gpr[13] = 0x10F07000u; c.lr = 0x10200;
    c.gpr[17] = kWriter; c.gpr[29] = away; c.gpr[30] = ea; c.gpr[31] = kFrame;
    const int before = s_jumps;
    ppc_run(P->wait, &c);
    const bool ran = ppc_stop && s_jumps == before + 1;
    ppc_stop = false;
    if (!ran) return false;
    s_written = 0;
    for (uint32_t i = 0; i < kWords + 64; i++) s_written += rd(ea - 128 + 4 * i) != kOld;
    for (uint32_t i = 0; i < kWords + 64; i++) {
        const uint32_t at = ea - 128 + 4 * i, to = at + 4 * away, w = rd(at);
        const bool in = at >= ea && at < ea + 4 * kWords, jump = in && (at == ea || !(to & 127u));
        if (w != (jump ? 0x20000000u | (to - 0x60000000u) : kOld)) return false;
    }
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

int main(int argc, char** argv)
{
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f) { printf("test_memgfx EBOOT.elf\n"); return 1; }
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
    s_loaded();
    const char* const own = getenv("GT5_GRAPHICS_MB");
    const uint32_t want = s_fault == 2 ? 256 : own && *own ? (atoi(own) > 0 ? (uint32_t)atoi(own) : 256) : 504;
    check("the game is told of as much as this run asks for", s_told >> 20 == want && gt5_memroom_graphics() == s_told);

    const uint32_t t = table();
    check("the table's place", t >= 0x01000000u && t < 0x02000000u && !(t & 1u));
    if (!t) return 1;
    memset(vm_base + t, 0xFF, 0x4000);                         // "nothing there", as the game leaves it before
    call(P->start, 0x02100000u, 0x10000, 0x10000, 0x60000000u, 0x100000);
    check("the start-up ran: the system was asked once, the table filled for both memories", !ppc_stop && s_ran == 1 && s_filled == 2);
    uint32_t none = 0, wrong = 0, first = 0;
    for (uint32_t mb = 0; mb < want; mb++) for (uint32_t in : {0u, 0x12340u, 0xFFF80u}) {
        const uint32_t ea = 0xC0000000u + (mb << 20) + in, got = (uint32_t)call(P->offset, ea);
        if (got == 0xFFFFFFFFu) { if (!none++) first = ea; } else if (got != ea - 0xC0000000u) wrong++;
    }
    if (none) printf("  %u of %u addresses have no offset, from %08X on\n", none, want * 3, first);
    check("every address of graphics memory has its offset", !none && !wrong);
    check("the address behind it has none", (uint32_t)call(P->offset, 0xC0000000u + (want << 20)) == 0xFFFFFFFFu);
    check("main memory's first block still has its own", (uint32_t)call(P->offset, 0x60000080u) == 0x80000080u);
    // Back again, from the second half of the table: offset -> address.
    uint32_t back = 0;
    for (uint32_t mb = 0; mb < want; mb++) back += vm_base[t + 0x2000 + 2 * mb] << 8 == 0xC00 + (int)(mb & 0xF00) && vm_base[t + 0x2001 + 2 * mb] == (mb & 0xFF);
    check("and each offset its address", back == want);

    // The system's own table, which the game asks here: address >> 20 -> offset >> 20, 0xFFFF: nothing there.
    const uint32_t kSystem = 0x02010000u, heap = gt5_memroom_heap() >> 20;
    for (uint32_t i = 0; i < 0x1000; i++) { const uint32_t v = i >= 0x600 && i < 0x600 + heap ? i - 0x600 : 0xFFFFu; vm_base[kSystem + 2 * i] = (uint8_t)(v >> 8); vm_base[kSystem + 2 * i + 1] = (uint8_t)v; }
    const uint32_t cfg = rd(P->toc + (uint32_t)(int32_t)(int16_t)rd(P->config + 12));
    wr(cfg + 0x34, kSystem);
    uint32_t low = 0, high = 0, n_low = 0, n_high = 0, first_high = 0, wrote = 0;
    for (uint32_t mb = 1; mb < heap; mb++) for (uint32_t in : {0x40u, 0x7F80u, 0xFABCu}) for (uint32_t away : {0u, 1024u, 33u}) {
        const uint32_t ea = 0x60000000u + (mb << 20) + in;
        const bool ok = waits(ea, away), h = mb > 255;
        (h ? n_high : n_low)++;
        if (!ok) { if (h && !high) first_high = ea; (h ? high : low)++; if (h) wrote += s_written; }
    }
    check("commands to come below 256 MB of main memory: the graphics side waits there", n_low && !low);
    if (high) printf("  %u of %u places above it have no waiting jumps, from %08X on; words written there in all: %u\n", high, n_high, first_high, wrote);
    check(heap > 256 ? "and above 256 MB" : "there is nothing above 256 MB", heap > 256 ? n_high && !high : !n_high);
    check("both sizes are as the build can have them", gt5_memroom_heap() == (s_fault == 2 ? 0x10000000u : 0x1E800000u));
    printf("%s\n", s_bad || ppc_stop ? "FAILED" : "all ok");
    return s_bad || ppc_stop;
}
