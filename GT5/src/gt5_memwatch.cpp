// gt5_memwatch.cpp - how full the game's memories are, and a net under them (23 Dec 2026).
//
// The game shares its memory out by hand: one main heap, graphics memory, and in both of them pieces for each scene (the cars,
// the drivers, the course) that have a small heap of their own inside. All sizes were made to measure for the console. When one is
// too small, the main heap waits without an end and the others answer "address 0", which most of the callers never look at: the
// next thing written lands at the start of the memory and runs over the program.
//
// WATCH. The allocators are the game's own; after each of them runs, the heap it worked on is noted here. A thread of the port
// looks at the noted ones once a second and adds up their lists. The log gets one [memory] line when things have settled after a
// load, and one when the main heap or graphics memory passes 85 %.
//
// NET. When a scene's heap has no room, the piece is taken from the main heap (or from graphics memory) instead, and given
// back when the game gives it back or the scene ends. Callers that do look at the answer still get "no": they have a plan for it,
// some fill a heap until it is full on purpose. Whether one looks is read from its code, behind the call. When the big memories
// themselves are full, there are 128 MB of the port's own, which the graphics card cannot see: a wrong picture instead of a freeze
// or a crash. Every case is in the log, with who asked.
//
// ROOM. Scenes that are made with a fixed size (course view, showrooms, stages of the menus) get half as much again, when there
// is enough. Races have a plan of their own.
//
//   GT5_MEMORY_WATCH=0     none of it
//   GT5_MEMORY_NET=0       only the watch
//   GT5_SCENE_ROOM=N       scenes get N percent of the game's size, 100..300; not set: 150; 100: the game's own
//
// The hooks are src/native/ppu_natives.txt, mem_*.
#include <atomic>
#include <chrono>
#include <mutex>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>

#include "gt5_find.h"
#include "gt5_memroom.h"
#include "gt5_memwatch.h"
#include "ppu_context.h"

extern "C" uint8_t* vm_base;
extern "C" uint64_t ppu_guest_call_ct(uint32_t code, uint32_t toc, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                                      uint64_t a5, uint64_t a6, uint64_t a7);

namespace {

uint32_t rd32(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
double mb(uint64_t n) { return (double)n / 1048576.0; }
bool in_ram(uint32_t ea) { return ea >= 0x10000u && ea < 0xE0000000u && !(ea & 3u); }

int number(const char* name, int unset)
{
    const char* const e = getenv(name);
    return e && *e ? atoi(e) : unset;
}
bool on() { static const bool v = number("GT5_MEMORY_WATCH", 1) != 0; return v; }
bool net() { static const bool v = on() && number("GT5_MEMORY_NET", 1) != 0; return v; }

// ---- the heaps met so far ----------------------------------------------------------------------------------------------------

enum Kind : uint8_t { SCENE = 1, SCENE_GFX = 2 };
struct Heap {
    std::atomic<uint32_t> ea{0};
    std::atomic<uint8_t> dirty{0};
    uint8_t kind = 0;
    uint32_t lo = 0, size = 0, used = 0, big = 0;     // big: the largest free piece
    uint32_t by = 0;                                  // who asked it first
    uint32_t bad = 0, bad_looks = 0;                  // a piece whose header makes no sense, and in how many looks one after the other
    unsigned full = 0;
};
constexpr int kHeaps = 192;
Heap s_heap[kHeaps];
std::atomic<int> s_heaps{0};
std::atomic<uint8_t> s_quick[256];                    // of a heap's address: its place + 1
std::mutex s_lock;
std::atomic<uint32_t> s_main{0}, s_gfx{0};            // the main heap's manager; graphics memory's two lists
std::atomic<unsigned> s_failed{0}, s_seen_no{0}, s_netted{0}, s_waits{0}, s_damaged{0};

unsigned quick(uint32_t ea) { return (ea >> 4 ^ ea >> 12 ^ ea >> 20) & 255u; }

uint32_t caller(const ppu_context* ctx);
Heap* met(uint32_t ea, Kind kind, const ppu_context* ctx)
{
    const unsigned q = quick(ea);
    const unsigned at = s_quick[q].load(std::memory_order_relaxed);
    if (at && s_heap[at - 1].ea.load(std::memory_order_relaxed) == ea) {
        Heap* const h = &s_heap[at - 1];
        if (!h->dirty.load(std::memory_order_relaxed)) h->dirty.store(1, std::memory_order_relaxed);
        return h;
    }
    std::lock_guard<std::mutex> g(s_lock);
    const int n = s_heaps.load(std::memory_order_relaxed);
    int free_at = -1, i;
    for (i = 0; i < n; i++) {
        const uint32_t e = s_heap[i].ea.load(std::memory_order_relaxed);
        if (e == ea) break;
        if (!e && free_at < 0) free_at = i;
    }
    if (i == n) {
        if (free_at >= 0) i = free_at;
        else if (n < kHeaps) s_heaps.store(n + 1, std::memory_order_relaxed);
        else return nullptr;
        Heap& h = s_heap[i];
        h.kind = kind; h.by = caller(ctx); h.lo = h.size = h.used = h.big = h.bad = h.bad_looks = 0; h.full = 0;
        h.ea.store(ea, std::memory_order_release);
    }
    s_heap[i].dirty.store(1, std::memory_order_relaxed);
    if (i < 255) s_quick[q].store((uint8_t)(i + 1), std::memory_order_relaxed);
    return &s_heap[i];
}
void gone(uint32_t ea)
{
    std::lock_guard<std::mutex> g(s_lock);
    for (int i = 0; i < s_heaps.load(std::memory_order_relaxed); i++) if (s_heap[i].ea.load(std::memory_order_relaxed) == ea) s_heap[i].ea.store(0, std::memory_order_relaxed);
}

// The lists are read while the game's threads may be changing them: every step is bounded, a nonsense sum is thrown away and the
// next second looks again.
struct Sum { uint64_t size, used; uint32_t big; bool ok; uint32_t bad = 0; };      // bad: the piece it could not get past

Sum sum_scene(uint32_t h)       // {+4 start, +8 end}; a piece: {before, end, -1 when used, ..}
{
    const uint32_t lo = rd32(h + 4), hi = rd32(h + 8);
    Sum s = {0, 0, 0, false};
    if (!in_ram(lo) || !in_ram(hi) || hi <= lo) return s;
    uint32_t p = lo;
    for (int n = 0; p < hi; n++) {
        const uint32_t e = rd32(p + 4);
        if (n > 200000 || e <= p || e > hi || (e & 3u)) { s.bad = p; return s; }
        if (rd32(p + 8) == 0xFFFFFFFFu) s.used += e - p; else if (e - p > s.big) s.big = e - p;
        p = e;
    }
    s.size = hi - lo; s.ok = true;
    return s;
}
Sum sum_lists(uint32_t h)       // {+4 free pieces, +8 used ones}; a piece: {+8 next, +20 address, +24 size}
{
    Sum s = {0, 0, 0, false};
    uint64_t free_ = 0;
    for (int l = 0; l < 2; l++) {
        int n = 0;
        for (uint32_t p = rd32(h + 4 + 4 * l); p; p = rd32(p + 8)) {
            if (!in_ram(p) || ++n > 20000) return s;
            const uint32_t z = rd32(p + 24);
            if (l) s.used += z; else { free_ += z; if (z > s.big) s.big = z; }
        }
    }
    s.size = free_ + s.used; s.ok = s.size && s.size <= 0x20000000u;
    return s;
}
Sum sum_main(uint32_t mgr)      // pieces of 8 KB: a table of {first, last, list}, in pages of 512
{
    Sum s = {0, 0, 0, false};
    const uint32_t t = mgr + 0x25D0u, n = rd32(t + 12), last = rd32(t + 8);
    if (n < 3 || n > 66000 || last > 0xFFFFu) return s;
    uint32_t before = 0;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t page = rd32(t + 16 + (i >> 9) * 4);
        if (!in_ram(page)) return s;
        const uint32_t w = rd32(page + (i & 511u) * 8), a = w >> 16, b = w & 0xFFFFu;
        if (i && a > before + 1) { const uint32_t f = (a - before - 1) << 13; if (f > s.big) s.big = f; }
        if (rd32(page + (i & 511u) * 8 + 4) != 0xFFFFFFFFu) s.used += (uint64_t)(b - a + 1) << 13;
        before = b;
    }
    s.size = (uint64_t)(last + 1) << 13; s.ok = s.used <= s.size;
    return s;
}

// ---- who asked -----------------------------------------------------------------------------------------------------------------

// Return addresses: the caller, then up the chain of stack frames. Right after a function came back: it kept its return address
// in its caller's frame (every function hooked here has a frame of its own).
uint32_t caller(const ppu_context* ctx)
{
    const uint32_t kept = in_ram((uint32_t)ctx->gpr[1]) ? rd32((uint32_t)ctx->gpr[1] + 20) : 0;
    return gt5_find_in_code(kept) ? kept : (uint32_t)ctx->lr;
}
int callers(const ppu_context* ctx, uint32_t* out, int cap)
{
    int n = 0;
    out[n++] = caller(ctx);
    uint32_t sp = (uint32_t)ctx->gpr[1];
    while (n < cap && in_ram(sp)) {
        const uint32_t up = rd32(sp + 4);                 // 64-bit words, the upper half is 0
        if (rd32(sp) || up <= sp || up - sp > 0x100000u || !in_ram(up)) break;
        out[n++] = rd32(up + 20);
        sp = up;
    }
    return n;
}
void write_callers(const ppu_context* ctx, char* out, size_t cap)
{
    uint32_t a[6];
    const int n = callers(ctx, a, 6);
    size_t at = 0;
    out[0] = 0;
    for (int i = 0; i < n && at + 12 < cap; i++) at += (size_t)snprintf(out + at, cap - at, "%s%08X", i ? " < " : "", a[i]);
}

}  // namespace

// Does the code behind a call look whether the answer (r3) is 0, before it uses it? 1 yes, 0 no, 2 it hands the answer to its own
// caller. Only instructions that copy a register are followed, in one straight line with the jumps taken that are always taken. An address
// worked out from it (answer + 4) says nothing by itself: the LAN message queue does that first and looks at the answer after it. Reading or
// writing through such an address before a look is what a caller does that doesn't look.
int gt5_memwatch_looks(uint32_t pc)
{
    uint32_t have = 1u << 3, near_ = 0;                    // the registers that hold the answer; those with an address worked out from it
    for (int n = 0; n < 64; n++, pc += 4) {
        const uint32_t w = gt5_find_rd32(pc), op = w >> 26, rt = w >> 21 & 31, ra = w >> 16 & 31, rb = w >> 11 & 31, x = w >> 1 & 0x3FF;
        if (!w) return 0;
        const bool none = !ra && (op == 14 || op == 15 || op >= 32);                  // r0 stands for the number 0 there
        const bool a = !none && (have >> ra & 1u), t = have >> rt & 1u, by = !none && ((have | near_) >> ra & 1u);
        const auto lose = [&](uint32_t r) { have &= ~(1u << r); near_ &= ~(1u << r); };
        const auto worked = [&](uint32_t r, bool out) { have &= ~(1u << r); if (out) near_ |= 1u << r; else near_ &= ~(1u << r); };
        switch (op) {
        case 10: case 11:                                  // cmplwi, cmpwi (and the 64-bit ones)
            if (a && !(w & 0xFFFFu)) return 1;
            break;
        case 18:                                           // b, bl
            if (w & 1u) { have &= ~0x1FFFu; near_ &= ~0x1FFFu; if (!have) return 0; break; }     // a call: r0 to r12 are lost; as an argument it isn't looked at
            { int32_t d = (int32_t)(w & 0x03FFFFFCu); if (d & 0x02000000) d -= 0x04000000; pc += (uint32_t)d - 4u; }
            break;
        case 19:
            if (x == 16 && (rt & 20u) == 20u) return have >> 3 & 1u ? 2 : 0;       // blr
            break;
        case 14: case 15:                                  // addi, addis
            if (a && op == 14 && !(w & 0xFFFFu)) { have |= 1u << rt; near_ &= ~(1u << rt); } else worked(rt, by);
            break;
        case 30:                                           // rldicl r,s,0,32: the same number
            if (t && (w >> 2 & 7u) == 0 && rb == 0 && !(w & 2u)) { have |= 1u << ra; near_ &= ~(1u << ra); }
            else if (!t) worked(ra, near_ >> rt & 1u);
            break;
        case 21: case 24: case 25: case 28: case 29:
            if (op == 24 && t && !(w & 0xFFFFu)) { have |= 1u << ra; near_ &= ~(1u << ra); break; }        // ori r,s,0
            if (!t) worked(ra, near_ >> rt & 1u);
            break;
        case 31:
            if (x == 444) {                                // or: mr when both are the same
                if (rt == rb) { if (t) { have |= 1u << ra; near_ &= ~(1u << ra); if (w & 1u) return 1; } else worked(ra, near_ >> rt & 1u); }
                break;
            }
            if (x == 0 || x == 32) { if (a || have >> rb & 1u) return 1; break; }     // cmpw, cmplw: with a register that holds 0, or a limit
            if (x == 26) { if (t) return 1; break; }       // cntlzw: "is it 0" made into a number
            if (x == 986) { if (t) { have |= 1u << ra; near_ &= ~(1u << ra); } else worked(ra, near_ >> rt & 1u); break; }    // extsw
            if (x == 339) { lose(rt); break; }             // mflr
            if (x == 467 || x == 144 || x == 19) break;    // mtlr, mtcrf, mfcr
            if (x == 266 || x == 40) worked(rt, by || (have | near_) >> rb & 1u);                    // add, subf
            break;
        case 32: case 33: case 34: case 35: case 40: case 41: case 42: case 43: case 58:
            if (by) return 0;                              // read through it
            lose(rt);
            break;
        case 36: case 37: case 38: case 39: case 44: case 45: case 62: case 52: case 54:
            if (by) return 0;                              // written through it
            break;
        default: break;
        }
        if (!have) return 0;
    }
    return 0;
}

namespace {

bool caller_looks(const ppu_context* ctx)
{
    uint32_t a[4];
    const int n = callers(ctx, a, 4);
    for (int i = 0; i < n; i++) {
        const int l = gt5_memwatch_looks(a[i]);
        if (l != 2) return l == 1;
        // The chain's next address: the frame of the caller itself comes first.
        if (i == 0 && n < 2) return false;
    }
    return false;
}

// ---- the net -------------------------------------------------------------------------------------------------------------------

struct Calls { int rel; uint32_t alloc, free_, toc, gfx_alloc, gfx_free, gfx_toc, race_lo, race_hi; };
// alloc(align, size), free(piece); graphics memory: alloc(size, align), free(piece); where a race makes its own scenes
const Calls kCalls[] = {
    {GT5_REL_EU100, 0x00C09864, 0x00C09760, 0x018765B0, 0x00CE9D74, 0x00CE9D10, 0x018765B0, 0x0016F900, 0x00171200},
    {GT5_REL_AS100, 0x00C09864, 0x00C09760, 0x018765A8, 0x00CE9D74, 0x00CE9D10, 0x018765A8, 0x0016F900, 0x00171200},
    {GT5_REL_AS201, 0x00CF5968, 0x00CF5858, 0x01A0E070, 0x00DDE7C8, 0x00DDE764, 0x01A1DEE4, 0x00194A00, 0x00196A00},
    {GT5_REL_211, 0x00ABFDF8, 0x00ABFCF0, 0x017727C8, 0x00BB0DD8, 0x00BB0D78, 0x017727C8, 0x00176900, 0x00178C00},
    {GT5_REL_217, 0x00AC1F3C, 0x00AC1E34, 0x017727E0, 0x00BB2F18, 0x00BB2EB8, 0x017727E0, 0x00176A90, 0x00178200},
    {GT5_REL_JP211, 0x00ABFDF8, 0x00ABFCF0, 0x017727C8, 0x00BB0DD8, 0x00BB0D78, 0x017727C8, 0x00176900 - GT5_JP211_BACK, 0x00178C00 - GT5_JP211_BACK},
};
const Calls* calls()
{
    static const Calls* const c = [] {
        const int r = gt5_find_release();
        for (const Calls& k : kCalls) if (k.rel == r) return &k;
        return (const Calls*)nullptr;
    }();
    return c;
}

struct Lent { uint32_t piece, heap; bool gfx; uint32_t by, size; };
constexpr int kLent = 4096;
constexpr uint32_t kOne = 1024, kOneBytes = 64u << 20;       // so many pieces at once, or so much, for one place in the code: then it hears 0 again
Lent s_lent[kLent];
std::atomic<int> s_lents{0};

// The port's own last 128 MB: handed out from the start, 16 to 4096 bytes apart, and never taken back.
constexpr uint32_t kLast = 0xB8000000u, kLastEnd = 0xC0000000u;
std::atomic<uint32_t> s_last{kLast};
uint32_t last_piece(uint32_t size, uint32_t align)
{
    if (align < 16) align = 16;
    if ((align & (align - 1u)) || align > 0x100000u || size > kLastEnd - kLast) return 0;
    uint32_t at = s_last.load(std::memory_order_relaxed), p;
    do {
        p = (at + align - 1u) & ~(align - 1u);
        if (p > kLastEnd - size || p < kLast) return 0;
    } while (!s_last.compare_exchange_weak(at, p + ((size + 15u) & ~15u), std::memory_order_relaxed));
    return p;
}

thread_local int t_inside;        // the game's allocator is running for the net itself

void say_full(const ppu_context* ctx, const char* what, uint32_t heap, const Sum& s, uint32_t size, uint32_t align, const char* then)
{
    static std::atomic<int> said{0};
    if (said.fetch_add(1, std::memory_order_relaxed) >= 40) return;
    char who[96];
    write_callers(ctx, who, sizeof who);
    fprintf(stderr, "[memory] FULL: %s %08X (%.2f MB, %.2f used, largest free piece %u) had no %u bytes (align %u) for %s: %s\n",
            what, heap, mb(s.size), mb(s.used), s.big, size, align, who, then);
}

// A scene's heap said no.
void scene_full(ppu_context* ctx, uint32_t heap, uint32_t size, uint32_t align, bool gfx)
{
    s_failed.fetch_add(1, std::memory_order_relaxed);
    if (Heap* const h = met(heap, gfx ? SCENE_GFX : SCENE, ctx)) h->full++;
    const Sum s = gfx ? sum_lists(heap) : sum_scene(heap);
    const char* const what = gfx ? "a scene's graphics heap" : "a scene's heap";
    if (caller_looks(ctx)) {
        s_seen_no.fetch_add(1, std::memory_order_relaxed);
        static std::atomic<int> said{0};
        if (said.fetch_add(1, std::memory_order_relaxed) < 8) say_full(ctx, what, heap, s, size, align, "it looks at the answer and goes on without");
        return;
    }
    const Calls* const c = net() ? calls() : nullptr;
    const uint32_t by = caller(ctx);
    uint32_t p = 0;
    bool enough = false;
    if (c && s_lents.load(std::memory_order_relaxed)) {
        std::lock_guard<std::mutex> g(s_lock);
        uint32_t pieces = 0; uint64_t bytes = size;
        for (int i = 0, n = s_lents.load(std::memory_order_relaxed); i < n; i++) if (s_lent[i].by == by) { pieces++; bytes += s_lent[i].size; }
        enough = pieces >= kOne || (pieces && bytes > kOneBytes);
    }
    if (enough) {
        static std::atomic<int> said{0};
        if (said.fetch_add(1, std::memory_order_relaxed) < 8) say_full(ctx, what, heap, s, size, align, "this place has 1024 pieces or 64 MB from elsewhere already: it gets address 0, as in the game itself");
        return;
    }
    if (c && size && size < 0x10000000u) {
        t_inside++;
        if (gfx) p = (uint32_t)ppu_guest_call_ct(c->gfx_alloc, c->gfx_toc, size, align < 128 ? 128 : align, 0, 0, 0, 0, 0, 0);
        else {
            // The main heap itself waits when it is full (its caller does, not this function): this one answers at once.
            p = (uint32_t)ppu_guest_call_ct(c->alloc, c->toc, align < 16 ? 16 : align, size, 0, 0, 0, 0, 0, 0);
        }
        t_inside--;
        if (!p) p = last_piece(size, align);
    }
    bool noted = false;
    if (p && p - kLast >= kLastEnd - kLast) {
        std::lock_guard<std::mutex> g(s_lock);
        const int n = s_lents.load(std::memory_order_relaxed);
        if (n < kLent) { s_lent[n] = {p, heap, gfx, by, size}; s_lents.store(n + 1, std::memory_order_release); noted = true; }
    }
    if (p) { ctx->gpr[3] = p; s_netted.fetch_add(1, std::memory_order_relaxed); }
    say_full(ctx, what, heap, s, size, align, !p ? "it gets address 0 and does not look" : !noted ? "it gets a piece that will not come back"
                                              : gfx ? "taken from graphics memory instead" : "taken from the main heap instead");
}

void give_back(const Lent& l)
{
    const Calls* const c = calls();
    t_inside++;
    ppu_guest_call_ct(l.gfx ? c->gfx_free : c->free_, l.gfx ? c->gfx_toc : c->toc, l.piece, 0, 0, 0, 0, 0, 0, 0);
    t_inside--;
}
// piece: one of the net's? Then it goes back where it came from.
bool freed(uint32_t heap, uint32_t piece, bool gfx)
{
    if (!s_lents.load(std::memory_order_acquire) || !piece) return false;
    Lent l = {0, 0, false, 0, 0};
    {
        std::lock_guard<std::mutex> g(s_lock);
        const int n = s_lents.load(std::memory_order_relaxed);
        for (int i = 0; i < n; i++)
            if (s_lent[i].piece == piece && s_lent[i].heap == heap && s_lent[i].gfx == gfx) { l = s_lent[i]; s_lent[i] = s_lent[n - 1]; s_lents.store(n - 1, std::memory_order_relaxed); break; }
    }
    if (l.piece) give_back(l);
    return l.piece != 0;
}
// The heap goes away with all that is in it; so do the net's pieces of it.
void ended(uint32_t heap, bool gfx)
{
    while (s_lents.load(std::memory_order_acquire)) {
        Lent l = {0, 0, false, 0, 0};
        {
            std::lock_guard<std::mutex> g(s_lock);
            const int n = s_lents.load(std::memory_order_relaxed);
            for (int i = 0; i < n; i++) if (s_lent[i].heap == heap && s_lent[i].gfx == gfx) { l = s_lent[i]; s_lent[i] = s_lent[n - 1]; s_lents.store(n - 1, std::memory_order_relaxed); break; }
        }
        if (!l.piece) break;
        give_back(l);
    }
    gone(heap);
}

// ---- once a second -------------------------------------------------------------------------------------------------------------

Sum s_last_main, s_last_gfx;
std::atomic<uint32_t> s_gfx_big{0};

void line(const char* when)
{
    char full[400];
    size_t at = 0;
    full[0] = 0;
    // The fullest scenes: less than 5 % and less than 2 MB free. A heap that is one piece handed on (the cars' whole share) says nothing.
    int listed = 0;
    for (int i = 0; i < s_heaps.load(std::memory_order_relaxed) && listed < 5; i++) {
        const Heap& h = s_heap[i];
        const uint32_t left = h.size - h.used;
        if (!h.ea.load(std::memory_order_relaxed) || h.size < 0x80000u || left >= 0x200000u || (uint64_t)left * 20 >= h.size || !left) continue;
        const int w = snprintf(full + at, sizeof full - at, "%s%s %.2f of %.2f MB (largest free %.2f, first asked by %08X)", at ? ", " : "; nearly full: ",
                               h.kind == SCENE ? "main" : "graphics", mb(h.used), mb(h.size), mb(h.big), h.by);
        if (w < 0 || (size_t)w >= sizeof full - at) break;
        at += (size_t)w; listed++;
    }
    fprintf(stderr, "[memory] %s: main heap %.0f of %.0f MB (largest free %.0f), graphics memory %.0f of %.0f (largest free %.0f)%s\n", when,
            mb(s_last_main.used), mb(s_last_main.size), mb(s_last_main.big), mb(s_last_gfx.used), mb(s_last_gfx.size), mb(s_last_gfx.big), full);
}

void look()
{
    static uint64_t before, printed;
    static int still, lines;
    static bool high[2];
    static unsigned waits;
    if (const uint32_t m = s_main.load(std::memory_order_relaxed)) { const Sum s = sum_main(m); if (s.ok) s_last_main = s; }
    if (const uint32_t g = s_gfx.load(std::memory_order_relaxed)) {
        const Sum s = sum_lists(g);
        if (s.ok) { s_last_gfx = s; s_gfx_big.store(s.big, std::memory_order_relaxed); }
    }
    uint64_t now = s_last_main.used + s_last_gfx.used;
    for (int i = 0; i < s_heaps.load(std::memory_order_relaxed); i++) {
        Heap& h = s_heap[i];
        const uint32_t ea = h.ea.load(std::memory_order_acquire);
        if (!ea) continue;
        if (h.dirty.exchange(0, std::memory_order_relaxed)) {
            const Sum s = h.kind == SCENE ? sum_scene(ea) : sum_lists(ea);
            if (s.ok) { h.size = (uint32_t)s.size; h.used = (uint32_t)s.used; h.big = s.big; } else h.dirty.store(1, std::memory_order_relaxed);
            // The same piece in three looks: that is no list caught while it changed.
            h.bad_looks = s.bad && s.bad == h.bad ? h.bad_looks + 1 : s.bad ? 1 : 0;
            h.bad = s.bad;
            if (h.bad_looks == 3 && s_damaged.fetch_add(1, std::memory_order_relaxed) < 12)
                fprintf(stderr, "[memory] a scene's heap %08X (first asked by %08X) is written over: the piece at %08X begins with %08X %08X %08X %08X\n",
                        ea, h.by, s.bad, rd32(s.bad), rd32(s.bad + 4), rd32(s.bad + 8), rd32(s.bad + 12));
        }
        now += h.used;
    }
    const Sum* const two[2] = {&s_last_main, &s_last_gfx};
    for (int k = 0; k < 2; k++) {
        const bool h = two[k]->size && two[k]->used * 100 > two[k]->size * 85;
        if (h && !high[k]) line(k ? "graphics memory is above 85 %" : "the main heap is above 85 %");
        high[k] = h || (high[k] && two[k]->used * 100 > two[k]->size * 80);
    }
    const uint64_t d = now > before ? now - before : before - now;
    before = now;
    still = d > 1048576u ? 0 : still + 1;
    if (still == 4 && lines < 60 && (now > printed ? now - printed : printed - now) > 24u << 20) { printed = now; lines++; line("settled"); }
    const unsigned w = s_waits.load(std::memory_order_relaxed);
    if (w != waits) {
        static int said;
        if (said++ < 20) fprintf(stderr, "[memory] the main heap had no room %u times in the last second: %.0f of %.0f MB used, largest free piece %u bytes\n",
                                 w - waits, mb(s_last_main.used), mb(s_last_main.size), s_last_main.big);
        waits = w;
    }
}

void start()
{
    static std::once_flag once;
    std::call_once(once, [] {
        std::thread([] { for (;;) { std::this_thread::sleep_for(std::chrono::seconds(1)); look(); } }).detach();
    });
}

}  // namespace

void gt5_memwatch_look() { look(); }
uint32_t gt5_memwatch_own(uint32_t size, uint32_t align) { return last_piece(size, align); }
uint32_t gt5_memwatch_largest()
{
    const uint32_t m = s_main.load(std::memory_order_relaxed);
    const Sum s = m ? sum_main(m) : Sum{0, 0, 0, false};
    return s.ok ? s.big : 0;
}
uint32_t gt5_memwatch_gfx_largest()
{
    const uint32_t g = s_gfx.load(std::memory_order_relaxed);
    const Sum s = g ? sum_lists(g) : Sum{0, 0, 0, false};
    return s.ok ? s.big : 0;
}
bool gt5_memwatch_gfx_heap(uint32_t heap, uint32_t* used, uint32_t* largest)
{
    const Sum s = in_ram(heap) ? sum_lists(heap) : Sum{0, 0, 0, false};
    if (s.ok) { *used = (uint32_t)s.used; *largest = s.big; }
    return s.ok;
}
void gt5_memwatch_numbers(gt5_memwatch_state* s)
{
    s->main_used = s_last_main.used; s->main_size = s_last_main.size; s->gfx_used = s_last_gfx.used; s->gfx_size = s_last_gfx.size;
    s->failed = s_failed.load(); s->looked = s_seen_no.load(); s->netted = s_netted.load(); s->lent = (unsigned)s_lents.load(); s->damaged = s_damaged.load();
}

// ---- the hooks (after the game's function; pre: before it) ---------------------------------------------------------------------

// The main heap: r3 its manager, r4 alignment, r5 size -> r3. The callers hold its lock.
extern "C" void gt5_hook_mem_main(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    if (!on()) return;
    if (!s_main.load(std::memory_order_relaxed)) { s_main.store((uint32_t)r3, std::memory_order_relaxed); start(); }
    if (__builtin_expect((uint32_t)ctx->gpr[3] != 0, 1)) return;
    s_waits.fetch_add(1, std::memory_order_relaxed);
    if (!net() || t_inside) return;                        // inside: the scene's caller hears it
    const uint32_t p = last_piece((uint32_t)r5, (uint32_t)r4);
    if (p) ctx->gpr[3] = p;
    say_full(ctx, "the main heap", (uint32_t)r3, sum_main((uint32_t)r3), (uint32_t)r5, (uint32_t)r4,
             p ? "from the port's own last memory, which the graphics card can't see" : "nothing left anywhere: the game waits");
}
// A scene's heap: r3 the heap, r4 size, r5 alignment -> r3.
extern "C" void gt5_hook_mem_scene(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    if (!on()) return;
    if (__builtin_expect((uint32_t)ctx->gpr[3] == 0, 0)) scene_full(ctx, (uint32_t)r3, (uint32_t)r4, (uint32_t)r5, false);
    else met((uint32_t)r3, SCENE, ctx);
}
extern "C" int gt5_pre_mem_scene_free(ppu_context* ctx)
{
    return freed((uint32_t)ctx->gpr[3], (uint32_t)ctx->gpr[4], false);
}
extern "C" void gt5_hook_mem_scene_free(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
// A scene ends or begins: what the graphics side keeps of models (rsx_scene.h) is recorded again, other things will lie there.
extern "C" void rsx_scene_forget(uint32_t ea, uint32_t size);
extern "C" int gt5_pre_mem_scene_end(ppu_context* ctx) { rsx_scene_forget(0, 0); gt5_raceroom_ended((uint32_t)ctx->gpr[3]); if (on()) ended((uint32_t)ctx->gpr[3], false); return 0; }
extern "C" void gt5_hook_mem_scene_end(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
// The same for a scene's graphics heap.
extern "C" void gt5_hook_mem_gfx(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    if (!on()) return;
    if (__builtin_expect((uint32_t)ctx->gpr[3] == 0, 0)) scene_full(ctx, (uint32_t)r3, (uint32_t)r4, (uint32_t)r5, true);
    else met((uint32_t)r3, SCENE_GFX, ctx);
}
extern "C" int gt5_pre_mem_gfx_free(ppu_context* ctx)
{
    return freed((uint32_t)ctx->gpr[3], (uint32_t)ctx->gpr[4], true);
}
extern "C" void gt5_hook_mem_gfx_free(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
extern "C" int gt5_pre_mem_gfx_end(ppu_context* ctx) { rsx_scene_forget(0, 0); gt5_raceroom_ended((uint32_t)ctx->gpr[3]); if (on()) ended((uint32_t)ctx->gpr[3], true); return 0; }
extern "C" void gt5_hook_mem_gfx_end(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
// A piece from one of the graphics side's address lists: r3 the list -> r3 a record {.. +20 address}. Four lists use it; the
// one with addresses from 0xC0000000 on is graphics memory.
extern "C" void gt5_hook_mem_list(ppu_context* ctx, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    if (!on() || s_gfx.load(std::memory_order_relaxed)) return;
    const uint32_t p = (uint32_t)ctx->gpr[3];
    if (in_ram(p) && rd32(p + 20) >= 0xC0000000u) s_gfx.store((uint32_t)r3, std::memory_order_relaxed);
}
// Graphics memory: r3 size, r4 alignment -> r3 address.
extern "C" void gt5_hook_mem_graphics(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t, uint64_t)
{
    if (!on() || __builtin_expect((uint32_t)ctx->gpr[3] != 0, 1) || !net()) return;
    if (!t_inside && caller_looks(ctx)) { say_full(ctx, "graphics memory", s_gfx.load(), s_gfx.load() ? sum_lists(s_gfx.load()) : Sum{0, 0, 0, false},
                                                   (uint32_t)r3, (uint32_t)r4, "it looks at the answer and goes on without"); return; }
    const uint32_t p = last_piece((uint32_t)r3, (uint32_t)r4);
    if (p) ctx->gpr[3] = p;
    const uint32_t g = s_gfx.load(std::memory_order_relaxed);
    say_full(ctx, "graphics memory", g, g ? sum_lists(g) : Sum{0, 0, 0, false}, (uint32_t)r3, (uint32_t)r4,
             p ? "from the port's own last memory, which the graphics card can't see" : "it gets address 0");
}
// A scene is made: r4 = its size in the main heap, and in graphics memory (the two halves of the register); r5: in the page file.
static thread_local bool t_race_pair;                       // the pair being made is a race's
extern "C" int gt5_pre_mem_pair(ppu_context* ctx)
{
    rsx_scene_forget(0, 0);
    static const int pct = [] { const int p = number("GT5_SCENE_ROOM", 150); return p < 100 ? 100 : p > 300 ? 300 : p; }();
    const Calls* const c = on() ? calls() : nullptr;
    const uint32_t by = (uint32_t)ctx->lr;
    const Calls* const r = calls();
    t_race_pair = r && r->race_hi && by >= r->race_lo && by < r->race_hi;
    if (!c || !c->race_hi || pct == 100 || (ctx->gpr[5] & 0xFFu) || (by >= c->race_lo && by < c->race_hi)) return 0;
    uint32_t m = (uint32_t)(ctx->gpr[4] >> 32), g = (uint32_t)ctx->gpr[4];
    const uint32_t m0 = m, g0 = g;
    // Only from what is there: 64 MB stay for everybody else.
    const uint64_t more_m = ((uint64_t)m * pct / 100 + 0x7Fu) & ~0x7Full, more_g = ((uint64_t)g * pct / 100 + 0x7Fu) & ~0x7Full;
    const uint32_t spare = 64u << 20;
    if (m && s_last_main.big > spare && more_m < s_last_main.big - spare) m = (uint32_t)more_m;
    if (g && s_gfx_big.load() > spare && more_g < s_gfx_big.load() - spare) g = (uint32_t)more_g;
    if (m == m0 && g == g0) return 0;
    ctx->gpr[4] = (uint64_t)m << 32 | g;
    static std::atomic<int> said{0};
    if (said.fetch_add(1) < 12) fprintf(stderr, "[memory] a scene made by %08X gets %.1f MB and %.1f of graphics memory (the game's own: %.1f and %.1f)\n", by, mb(m), mb(g), mb(m0), mb(g0));
    return 0;
}
// Made: {main memory's object, its counter, graphics memory's object, its counter}; the heap lies at +8 of each.
extern "C" void gt5_hook_mem_pair(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    if (!t_race_pair || !in_ram((uint32_t)r3)) return;
    t_race_pair = false;
    const uint32_t a = rd32((uint32_t)r3), b = rd32((uint32_t)r3 + 8);
    if (in_ram(a)) gt5_raceroom_heap(a + 8);
    if (in_ram(b)) gt5_raceroom_heap(b + 8);
}
